#pragma once
#include <libpq-fe.h>

#include <memory>
#include <string>

namespace etl {

struct ResultDeleter {
    void operator()(PGresult* r) const { PQclear(r); }
};
using Result = std::unique_ptr<PGresult, ResultDeleter>;

// Owns one PostgreSQL connection. A libpq connection must not be used by two
// threads at once, so every thread that talks to the database makes its own.
class Database {
public:
    explicit Database(const std::string& conninfo);   // throws std::runtime_error

    Result exec(const std::string& sql);              // throws on SQL errors
    void copy_in(const std::string& copy_sql, const std::string& data);

private:
    struct ConnDeleter {
        void operator()(PGconn* c) const { PQfinish(c); }
    };
    std::unique_ptr<PGconn, ConnDeleter> conn_;
};

}  // namespace etl
