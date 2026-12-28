# ConcurrentETL

A multithreaded ETL engine in C++17 that reads rows from PostgreSQL, transforms them and loads them back, using bounded queues between the stages.

```
            raw queue                    clean queue
 extractor ──────────▶ transformers (N) ──────────▶ loaders (M) ──▶ PostgreSQL
 1 thread   (bounded)                    (bounded)   COPY + ON CONFLICT
```

- **Backpressure:** queues have a size limit, so a slow database cannot fill up memory
- **Keyset pagination:** `WHERE id > last`, not `OFFSET`, which re-reads every skipped row
- **Bulk loading:** each loader uses `COPY` into a temp table, then inserts, so running twice is safe
- **Clean failure:** if one thread fails, the rest stop and the program exits with the error

## Results

1,000,000 rows, batch size 5,000, median of 5 runs. 2 CPU cores, with PostgreSQL 16 on the same machine.

| Transformers | Loaders | Seconds | Rows per second |
|---|---|---|---|
| 1 | 1 | 4.15 | 241,000 |
| 4 | 1 | 4.50 | 222,000 |
| 1 | 2 | 3.24 | 309,000 |
| 2 | 2 | **3.17** | **315,000** |
| 2 | 4 | 3.35 | 299,000 |

The transformation is cheap, so extra transformers do not help. The database is the bottleneck, so a second loader does (1.3×). With only 2 cores shared with PostgreSQL, four loaders are no better than two.

Against the first version of this engine (single loader, `INSERT`, `OFFSET`), on 200,000 rows, median of 3:

| Batch size | First version | This version | Speedup |
|---|---|---|---|
| 100 | 15.5 s | 1.69 s | 9.2× |
| 1,000 | 2.07 s | 0.88 s | 2.3× |
| 5,000 | 1.98 s | 0.73 s | 2.7× |

## Run it

Needs a C++17 compiler, CMake and libpq (`sudo apt install build-essential cmake libpq-dev postgresql`).

```bash
cmake -S . -B build && cmake --build build
export DATABASE_URL="host=localhost dbname=etl user=etl password=..."
psql "$DATABASE_URL" -f sql/schema.sql
psql "$DATABASE_URL" -v rows=200000 -f sql/seed.sql
./build/etl_engine --transformers 2 --loaders 2 --batch 5000
```

`sql/schema.sql`, the integration test and the benchmark **drop and recreate the tables**, so use a throwaway database.

## Test it

```bash
./build/unit_tests                          # queue, transformation, escaping
tests/integration.sh build/etl_engine       # compares the output with the same logic in SQL
bench/run.sh build/etl_engine               # reproduces the first table
cmake -S . -B build-tsan -DTSAN=ON && cmake --build build-tsan && ./build-tsan/unit_tests
```

## Limits

- One extractor, so reading is not parallel
- Each batch is its own transaction. A failed run can leave some batches loaded; running again fills in the rest
- Changed source rows are not updated, because existing ids are skipped
