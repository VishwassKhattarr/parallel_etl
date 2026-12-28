# Study guide: ConcurrentETL

Read the files in this order. For each one: read, close it, rewrite it, run the tests.

| Order | File | Rewrite from memory? |
|---|---|---|
| 1 | `include/etl/bounded_queue.h` | **Yes, the whole class** |
| 2 | `src/pipeline.cpp`, `run_pipeline` | **Yes, the thread setup and shutdown order** |
| 3 | `src/pipeline.cpp`, `extract` and `load_worker` | Yes, the two SQL ideas |
| 4 | `src/database.cpp` | Read, then explain it aloud |
| 5 | `src/transform.cpp` | Read once |

To practise, delete the body of `push`, `pop` and `close`, then make `./build/unit_tests` pass again.

## Why each choice, and what else was possible

**Bounded queue, not unlimited.** The reader is faster than the database writer. Without a limit, waiting batches pile up in memory. *Alternative:* a lock-free queue. It is harder to get right and would not help, because threads spend their time waiting on the database and not on the lock.

**Two condition variables.** `not_full_` is for producers and `not_empty_` for consumers. *Alternative:* one variable with `notify_all`. It works, but wakes threads that have nothing to do.

**`std::optional` from `pop`.** `nullopt` can only mean "closed and empty". The first version returned an empty batch to mean "finished", so a real empty batch would have ended a thread early.

**`WHERE id > last`, not `OFFSET`.** `OFFSET 100000` makes PostgreSQL walk past 100,000 rows and throw them away, every time. Total work grows with the square of the row count. *The catch:* it needs a unique, sorted column.

**`COPY` through a temp table.** `COPY` avoids parsing a large SQL statement, but fails if a row already exists. The temp table plus `ON CONFLICT DO NOTHING` keeps the speed and allows re-runs.

**One connection per thread.** A libpq connection cannot be used by two threads at the same time.

**`unique_ptr` with a custom deleter.** The connection and results free themselves, even when an exception is thrown. The first version's `DBConnection` could be copied, which would have closed the same connection twice.

## Remember these

1. `wait` takes a condition, because a thread can wake up for no reason (a *spurious wakeup*).
2. `wait` releases the lock while sleeping. That is why it needs `unique_lock` and not `lock_guard`.
3. An exception that escapes a `std::thread` ends the whole program. Catch it, store it, rethrow it after `join`.
4. Shutdown follows the data: join the extractor, join the transformers, **then** close the clean queue, then join the loaders. Close it earlier and batches are lost.
5. More threads only help at the bottleneck. Here that is loading.

## Questions an interviewer may ask

1. What deadlocks if `pop` forgets `not_full_.notify_one()`?
2. Why is the lock released before `notify_one`? Is it still correct if it is not?
3. Why did 4 transformers make it slower?
4. The process is killed halfway. What is in the database, and what happens on the next run?
5. How would you make the extractor parallel? *(Hint: split the id range.)*
6. Why is the speedup from 2 loaders 1.3× and not 2×?

## Make it yours

Pick one and do it without help:

- **Easy:** print how often each queue was full, to show where the bottleneck is
- **Medium:** update changed rows with `ON CONFLICT DO UPDATE`
- **Hard:** parallel extractors, each with its own id range, then benchmark again
