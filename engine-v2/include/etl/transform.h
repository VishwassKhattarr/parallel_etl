#pragma once
#include <string>

#include "etl/model.h"

namespace etl {

std::string salary_category(double salary);
Compensation transform(const Employee& e, int current_year);

// Appends one row in PostgreSQL COPY text format, escaping special characters.
void append_copy_row(std::string& out, const Compensation& c);

}  // namespace etl
