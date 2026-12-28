#include <cstdlib>
#include <iostream>
#include <string>

#include "etl/pipeline.h"

static int usage(const char* prog) {
    std::cerr << "usage: DATABASE_URL=... " << prog
              << " [--transformers N] [--loaders N] [--batch N] [--queue N] [--year Y]\n";
    return 2;
}

int main(int argc, char** argv) {
    etl::Config cfg;
    try {
        for (int i = 1; i < argc; i += 2) {
            if (i + 1 >= argc) return usage(argv[0]);
            const std::string flag = argv[i];
            const int value = std::stoi(argv[i + 1]);
            if (flag == "--transformers") cfg.transformers = value;
            else if (flag == "--loaders") cfg.loaders = value;
            else if (flag == "--batch") cfg.batch_size = value;
            else if (flag == "--queue" && value > 0) cfg.queue_capacity = value;
            else if (flag == "--year") cfg.current_year = value;
            else return usage(argv[0]);
        }
    } catch (const std::exception&) {
        return usage(argv[0]);
    }

    // The connection string comes from the environment and never from the code,
    // so a password cannot end up in git.
    const char* url = std::getenv("DATABASE_URL");
    if (!url) return usage(argv[0]);
    cfg.conninfo = url;

    try {
        const etl::Stats s = etl::run_pipeline(cfg);
        std::cout << "read=" << s.read << " loaded=" << s.loaded << " seconds=" << s.seconds
                  << " rows_per_second=" << static_cast<long>(s.read / s.seconds) << "\n";
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}
