#pragma once
#include <cstddef>
#include <string>

namespace etl {

struct Config {
    std::string conninfo;
    int transformers = 2;
    int loaders = 2;
    int batch_size = 5000;
    std::size_t queue_capacity = 16;
    int current_year = 2026;
};

struct Stats {
    long read = 0;
    long loaded = 0;     // rows actually inserted (existing ids are skipped)
    double seconds = 0;
};

// Runs the whole pipeline. If any thread fails, the others are stopped and the
// first error is rethrown here.
Stats run_pipeline(const Config& config);

}  // namespace etl
