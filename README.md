# ConcurrentETL

A multithreaded ETL pipeline in C++17 and PostgreSQL. It reads employee rows, calculates total pay, experience and salary category, and writes the results back. A small web app can start a run, show the live logs and chart the results.

**Live demo:** https://parallel-etl.vercel.app

## What is in this repo

| Folder | What it is |
|---|---|
| [`engine-v2`](engine-v2) | The current engine: bounded queues, parallel loaders, `COPY`, tests and benchmarks |
| [`engine`](engine) | The first version. The web app and Docker image still use this one |
| [`backend`](backend) | Node.js and Express API that starts the engine and streams its logs |
| [`frontend`](frontend) | React dashboard |
| [`cron`](cron) | Scripts for scheduled runs inside Docker |

## How the engine works

```
extractor  -->  raw queue  -->  transformers  -->  clean queue  -->  loaders  -->  PostgreSQL
```

Each stage runs on its own threads and passes batches of rows through thread-safe queues. In v2 the queues have a size limit, so a slow database makes the extractor wait instead of filling up memory.

## Results

200,000 rows on 2 CPU cores, with PostgreSQL on the same machine, median of 3 runs:

| Batch size | v1 | v2 | Speedup |
|---|---|---|---|
| 100 | 12.37 s | 1.43 s | 8.6x |
| 1,000 | 1.58 s | 0.84 s | 1.9x |
| 5,000 | 1.56 s | 0.65 s | 2.4x |

The slow part is loading, so a second loader thread helps and extra transformer threads do not. The [v2 README](engine-v2/README.md) has the full benchmarks, design notes and known limits.

## Run it

**The v2 engine:** follow the steps in the [v2 README](engine-v2/README.md#build-and-run).

**The web app**, which uses v1:

```bash
cp .env.example .env      # add your PostgreSQL details
docker compose up --build # API on http://localhost:3001

# in a second terminal
cd frontend
npm install
npm run dev
```

The app's database setup button **drops and recreates** `source_data` and `processed_data`, so use a throwaway database.

To put it on a server, see the [deployment guide](docs/DEPLOY.md).
