#include "etl/pipeline.h"

#include <atomic>
#include <chrono>
#include <exception>
#include <stdexcept>
#include <mutex>
#include <thread>
#include <vector>

#include "etl/bounded_queue.h"
#include "etl/database.h"
#include "etl/transform.h"

namespace etl {
namespace {

// Remembers the first exception thrown by any thread. An exception that leaves
// a std::thread kills the program, so it has to be carried back by hand.
class FirstError {
public:
    void capture() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!error_) error_ = std::current_exception();
    }
    void rethrow_if_any() {
        if (error_) std::rethrow_exception(error_);
    }

private:
    std::mutex mutex_;
    std::exception_ptr error_;
};

// Reads the source in primary-key order. "WHERE id > last" lets the index jump
// straight to the next batch; OFFSET would re-read every row it skips.
void extract(const Config& cfg, BoundedQueue<RawBatch>& raw, std::atomic<long>& rows_read) {
    Database db(cfg.conninfo);
    std::string where;
    while (true) {
        Result res = db.exec(
            "SELECT id, name, department, salary, bonus, EXTRACT(YEAR FROM join_date)::int "
            "FROM source_data " + where + " ORDER BY id LIMIT " + std::to_string(cfg.batch_size));
        const int n = PQntuples(res.get());
        if (n == 0) return;

        RawBatch batch;
        batch.reserve(n);
        for (int i = 0; i < n; ++i) {
            auto field = [&](int col) { return PQgetvalue(res.get(), i, col); };
            batch.push_back({std::stoi(field(0)), field(1), field(2), std::stod(field(3)),
                             std::stod(field(4)), std::stoi(field(5))});
        }
        where = "WHERE id > " + std::to_string(batch.back().id);
        if (!raw.push(std::move(batch))) return;   // closed: another thread failed
        rows_read += n;
    }
}

void transform_worker(const Config& cfg, BoundedQueue<RawBatch>& raw,
                      BoundedQueue<CleanBatch>& clean) {
    while (auto batch = raw.pop()) {
        CleanBatch out;
        out.reserve(batch->size());
        for (const Employee& e : *batch) out.push_back(transform(e, cfg.current_year));
        if (!clean.push(std::move(out))) return;
    }
}

// COPY is the fastest way in, but it cannot skip rows that already exist. So
// each batch is copied to a private temp table and then inserted with
// ON CONFLICT DO NOTHING, which makes it safe to run the pipeline twice.
void load_worker(const Config& cfg, BoundedQueue<CleanBatch>& clean, std::atomic<long>& loaded) {
    Database db(cfg.conninfo);
    db.exec("CREATE TEMP TABLE staging (LIKE processed_data)");
    std::string buffer;
    while (auto batch = clean.pop()) {
        buffer.clear();
        for (const Compensation& c : *batch) append_copy_row(buffer, c);
        db.exec("BEGIN");
        db.copy_in("COPY staging FROM STDIN", buffer);
        Result res = db.exec("INSERT INTO processed_data SELECT * FROM staging "
                             "ON CONFLICT (id) DO NOTHING");
        const long inserted = std::stol(PQcmdTuples(res.get()));
        db.exec("TRUNCATE staging");
        db.exec("COMMIT");
        loaded += inserted;
    }
}

}  // namespace

Stats run_pipeline(const Config& cfg) {
    if (cfg.transformers < 1 || cfg.loaders < 1 || cfg.batch_size < 1)
        throw std::invalid_argument("threads and batch size must be at least 1");

    BoundedQueue<RawBatch> raw(cfg.queue_capacity);
    BoundedQueue<CleanBatch> clean(cfg.queue_capacity);
    std::atomic<long> rows_read{0}, loaded{0};
    FirstError error;

    // Closing both queues wakes every waiting thread, so one failure can never
    // leave the others blocked forever.
    auto guarded = [&](auto work) {
        try {
            work();
        } catch (...) {
            error.capture();
            raw.close();
            clean.close();
        }
    };

    const auto start = std::chrono::steady_clock::now();

    std::thread extractor([&] {
        guarded([&] { extract(cfg, raw, rows_read); });
        raw.close();
    });
    std::vector<std::thread> transformers, loaders;
    for (int i = 0; i < cfg.transformers; ++i)
        transformers.emplace_back([&] { guarded([&] { transform_worker(cfg, raw, clean); }); });
    for (int i = 0; i < cfg.loaders; ++i)
        loaders.emplace_back([&] { guarded([&] { load_worker(cfg, clean, loaded); }); });

    // Shutdown follows the data: no more input, then no more clean batches.
    extractor.join();
    for (auto& t : transformers) t.join();
    clean.close();
    for (auto& t : loaders) t.join();

    error.rethrow_if_any();
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
    return {rows_read, loaded, elapsed.count()};
}

}  // namespace etl
