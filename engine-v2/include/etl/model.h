#pragma once
#include <string>
#include <vector>

namespace etl {

struct Employee {            // one row of source_data
    int id = 0;
    std::string name;
    std::string department;
    double salary = 0;
    double bonus = 0;
    int join_year = 0;
};

struct Compensation {        // one row of processed_data
    int id = 0;
    std::string name;
    std::string department;
    double total = 0;
    int experience_years = 0;
    std::string category;
};

using RawBatch = std::vector<Employee>;
using CleanBatch = std::vector<Compensation>;

}  // namespace etl
