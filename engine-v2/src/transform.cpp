#include "etl/transform.h"

#include <algorithm>
#include <cstdio>

namespace etl {

std::string salary_category(double salary) {
    if (salary < 70000) return "low";
    if (salary <= 100000) return "mid";
    return "high";
}

Compensation transform(const Employee& e, int current_year) {
    return {e.id,
            e.name,
            e.department,
            e.salary + e.bonus,
            std::max(0, current_year - e.join_year),
            salary_category(e.salary)};
}

// In COPY text format a tab ends a column and a newline ends a row, so those
// characters inside a value have to be escaped with a backslash.
static void append_escaped(std::string& out, const std::string& value) {
    for (char ch : value) {
        switch (ch) {
            case '\\': out += "\\\\"; break;
            case '\t': out += "\\t"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            default: out += ch;
        }
    }
}

void append_copy_row(std::string& out, const Compensation& c) {
    char number[64];
    out += std::to_string(c.id);
    out += '\t';
    append_escaped(out, c.name);
    out += '\t';
    append_escaped(out, c.department);
    std::snprintf(number, sizeof number, "\t%.2f\t%d\t", c.total, c.experience_years);
    out += number;
    out += c.category;
    out += '\n';
}

}  // namespace etl
