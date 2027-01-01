# ConcurrentETL v2

A multithreaded ETL engine in C++17. It reads employee rows from PostgreSQL, calculates total pay, experience and salary category, and writes the results back.

This is a rewrite of the first version in [`../engine`](../engine). The web UI and the Docker setup in this repo still run the first version.

## How it works

```
extractor  -->  raw queue  -->  transformers  -->  clean queue  -->  loaders  -->  PostgreSQL
1 thread        bounded         N threads          bounded           M threads
```

- **Bounded queues:** when the database is slow, the queues fill up and the extractor waits, so memory use stays limited.
- **Reading:** each batch starts after the last id (`WHERE id > last`). `OFFSET` has to walk past every row it skips, so it gets slower as the table grows.
- **Loading:** each loader sends a batch with `COPY` into a temp table, then inserts it with `ON CONFLICT DO NOTHING`. Running the engine twice does not duplicate rows.
- **Errors:** if one thread fails, both queues close, the other threads stop, and the program exits with code 1.

## What changed from v1

| | v1 | v2 |
|---|---|---|
| Queues | unlimited | bounded |
| Reading | `LIMIT` / `OFFSET` | `WHERE id > last` |
| Loading | 1 thread, multi-row `INSERT` | M threads, `COPY` |
| Failed batch | logged, then skipped | stops the run |

## Benchmarks

Everything below ran on 2 CPU cores, with PostgreSQL 16 on the same machine.

**v1 against v2**, 200,000 rows, 2 transformers, 2 loaders in v2, median of 3 runs:

| Batch size | v1 | v2 | Speedup |
|---|---|---|---|
| 100 | 12.37 s | 1.43 s | 8.6x |
| 1,000 | 1.58 s | 0.84 s | 1.9x |
| 5,000 | 1.56 s | 0.65 s | 2.4x |

**Thread counts in v2**, 1,000,000 rows, batch size 5,000, median of 5 runs ([raw data](bench/results.csv)):

| Transformers | Loaders | Time | Rows per second |
|---|---|---|---|
| 1 | 1 | 4.15 s | 241,000 |
| 2 | 1 | 4.22 s | 237,000 |
| 4 | 1 | 4.50 s | 222,000 |
| 1 | 2 | 3.24 s | 309,000 |
| 2 | 2 | 3.17 s | 315,000 |
| 2 | 4 | 3.35 s | 299,000 |

Adding transformers does not help, because the calculation is cheap. A second loader makes it about 1.3x faster, because loading is the slow part. Four loaders are no better than two on this 2-core machine.

## Build and run

On Ubuntu or WSL:

```bash
sudo apt install build-essential cmake libpq-dev postgresql
cmake -S . -B build && cmake --build build
```

`sql/schema.sql` and the integration test **drop and recreate** `source_data` and `processed_data`, so use a throwaway database.

```bash
export DATABASE_URL="host=localhost dbname=etl user=etl password=..."
psql "$DATABASE_URL" -f sql/schema.sql
psql "$DATABASE_URL" -v rows=200000 -f sql/seed.sql
./build/etl_engine --transformers 2 --loaders 2 --batch 5000
```

| Option | Default | Meaning |
|---|---|---|
| `--transformers` | 2 | transformer threads |
| `--loaders` | 2 | loader threads |
| `--batch` | 5000 | rows per batch |
| `--queue` | 16 | batches each queue can hold |
| `--year` | 2026 | year used to calculate experience |

## Tests

```bash
./build/unit_tests
bash tests/integration.sh build/etl_engine
```

The unit tests cover the queue, the calculations and the escaping. The integration test compares the output with the same logic written in SQL, runs the engine twice, and checks that a database error stops it cleanly.

To check for data races with ThreadSanitizer:

```bash
cmake -S . -B build-tsan -DTSAN=ON && cmake --build build-tsan
./build-tsan/unit_tests
```

## Limits

- There is one extractor, so reading is not parallel.
- Each batch is its own transaction. If a run fails halfway, some batches stay loaded, and the next run adds the rest.
- If a source row changes after it was loaded, the change is not copied over, because existing ids are skipped.
