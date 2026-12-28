-- usage: psql -v rows=200000 -f sql/seed.sql
-- Deterministic data (no random()), so every run loads exactly the same rows.
-- Every 1000th name has a quote, a tab and a backslash, to test escaping.
INSERT INTO source_data
SELECT i,
       CASE WHEN i % 1000 = 0 THEN E'O''Brien\t\\' || i ELSE 'Employee ' || i END,
       (ARRAY['Engineering','Sales','HR','Finance','Support'])[1 + i % 5],
       40000 + (i * 7919::bigint) % 90000,
       (i * 104729::bigint) % 15000,
       DATE '2005-01-01' + (i % 7300)
FROM generate_series(1, :rows) AS i;
ANALYZE source_data;
