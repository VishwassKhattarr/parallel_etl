# Deployment

The backend starts the C++ engine as a child process, so both have to run in the same container. The frontend is a static site and can be hosted anywhere.

Never commit `.env`. It holds the database password.

## Backend and engine on a server

1. Install Docker: `curl -fsSL https://get.docker.com | sh`
2. Clone this repo on the server.
3. Run `cp .env.example .env` and fill in your database details.
4. Run `docker compose up -d --build`. The API starts on port 3001.
5. Point a domain or an Nginx reverse proxy at that port.

## Backend and engine on Railway or Render

1. Create a service from this repo. Both platforms can build the `Dockerfile`.
2. Add the variables from `.env.example` in the platform's dashboard.

## Scheduled runs

Set `RUN_PIPELINE_CRON` in `.env` to a cron expression. This runs the pipeline every 6 hours:

```
RUN_PIPELINE_CRON=0 */6 * * *
```

Logs go to `/app/cron/pipeline.log`. Remove the variable to run the pipeline only by hand.

To start one run yourself:

```bash
docker exec parallel_etl /app/cron/run_pipeline.sh
```

## Frontend

```bash
cd frontend
npm install
echo "VITE_API_URL=https://your-backend-domain.com" > .env.production
npm run build
```

Host the `dist` folder on Vercel, Netlify or any static host.

The backend accepts requests from any website by default. Once the frontend is live, limit `cors()` in `backend/index.js` to your frontend's domain.
