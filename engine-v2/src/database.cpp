#include "etl/database.h"

#include <stdexcept>

namespace etl {

Database::Database(const std::string& conninfo) : conn_(PQconnectdb(conninfo.c_str())) {
    if (PQstatus(conn_.get()) != CONNECTION_OK)
        throw std::runtime_error(std::string("connection failed: ") + PQerrorMessage(conn_.get()));
}

Result Database::exec(const std::string& sql) {
    Result res(PQexec(conn_.get(), sql.c_str()));
    const ExecStatusType status = PQresultStatus(res.get());
    if (status != PGRES_TUPLES_OK && status != PGRES_COMMAND_OK && status != PGRES_COPY_IN)
        throw std::runtime_error(std::string("query failed: ") + PQerrorMessage(conn_.get()));
    return res;
}

void Database::copy_in(const std::string& copy_sql, const std::string& data) {
    exec(copy_sql);
    if (PQputCopyData(conn_.get(), data.data(), static_cast<int>(data.size())) != 1 ||
        PQputCopyEnd(conn_.get(), nullptr) != 1)
        throw std::runtime_error(std::string("COPY failed: ") + PQerrorMessage(conn_.get()));

    // COPY reports its errors only here, after all the data has been sent.
    // Results must be read until nullptr before the connection is usable again.
    std::string error;
    while (Result res{PQgetResult(conn_.get())}) {
        if (PQresultStatus(res.get()) != PGRES_COMMAND_OK) error = PQerrorMessage(conn_.get());
    }
    if (!error.empty()) throw std::runtime_error("COPY failed: " + error);
}

}  // namespace etl
