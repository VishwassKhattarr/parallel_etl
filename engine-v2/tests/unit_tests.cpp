#include <atomic>
#include <chrono>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>

#include "etl/bounded_queue.h"
#include "etl/transform.h"

static int failures = 0;
#define CHECK(cond)                                                                \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::cerr << __func__ << " line " << __LINE__ << ": " #cond "\n";      \
            ++failures;                                                            \
        }                                                                          \
    } while (0)

using namespace std::chrono_literals;

static void queue_loses_nothing_with_many_threads() {
    etl::BoundedQueue<int> q(8);
    constexpr int kProducers = 4, kConsumers = 4, kEach = 20000;
    std::atomic<long> sum{0}, count{0};
    std::vector<std::thread> producers, consumers;
    for (int c = 0; c < kConsumers; ++c)
        consumers.emplace_back([&] { while (auto x = q.pop()) { sum += *x; ++count; } });
    for (int p = 0; p < kProducers; ++p)
        producers.emplace_back([&, p] { for (int i = 0; i < kEach; ++i) q.push(p * kEach + i); });
    for (auto& t : producers) t.join();
    q.close();
    for (auto& t : consumers) t.join();
    const long n = kProducers * kEach;
    CHECK(count == n);
    CHECK(sum == n * (n - 1) / 2);
}

static void push_waits_while_full() {
    etl::BoundedQueue<int> q(1);
    q.push(1);
    std::atomic<bool> pushed{false};
    std::thread t([&] { q.push(2); pushed = true; });
    std::this_thread::sleep_for(50ms);
    CHECK(!pushed);
    CHECK(q.pop() == 1);
    t.join();
    CHECK(pushed);
    CHECK(q.pop() == 2);
}

static void close_drains_then_ends() {
    etl::BoundedQueue<int> q(4);
    q.push(7);
    q.close();
    CHECK(!q.push(8));
    CHECK(q.pop() == 7);
    CHECK(!q.pop().has_value());
}

static void close_wakes_blocked_threads() {
    etl::BoundedQueue<int> empty(1), full(1);
    full.push(1);
    std::thread a([&] { empty.pop(); }), b([&] { full.push(2); });
    std::this_thread::sleep_for(20ms);
    empty.close();
    full.close();
    a.join();   // the test hangs here if close() forgets to wake someone
    b.join();
}

static void queue_moves_instead_of_copying() {
    etl::BoundedQueue<std::unique_ptr<int>> q(1);   // unique_ptr cannot be copied
    q.push(std::make_unique<int>(5));
    CHECK(**q.pop() == 5);
}

static void salary_limits() {
    CHECK(etl::salary_category(69999.99) == "low");
    CHECK(etl::salary_category(70000) == "mid");
    CHECK(etl::salary_category(100000) == "mid");
    CHECK(etl::salary_category(100000.01) == "high");
}

static void transform_fields() {
    const auto c = etl::transform({1, "A", "HR", 60000, 5000.5, 2020}, 2026);
    CHECK(c.total == 65000.5);
    CHECK(c.experience_years == 6);
    CHECK(etl::transform({1, "A", "HR", 1, 1, 2030}, 2026).experience_years == 0);
}

static void copy_escaping() {
    std::string out;
    etl::append_copy_row(out, {3, "O'Brien\t\\x\n", "HR", 10, 1, "low"});
    CHECK(out == "3\tO'Brien\\t\\\\x\\n\tHR\t10.00\t1\tlow\n");
}

int main() {
    queue_loses_nothing_with_many_threads();
    push_waits_while_full();
    close_drains_then_ends();
    close_wakes_blocked_threads();
    queue_moves_instead_of_copying();
    salary_limits();
    transform_fields();
    copy_escaping();
    std::cout << (failures ? "FAILED\n" : "all unit tests passed\n");
    return failures != 0;
}
