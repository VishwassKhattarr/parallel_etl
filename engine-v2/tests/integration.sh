#!/usr/bin/env bash
# Needs a throwaway database: this drops and recreates the two tables.
# usage: DATABASE_URL=... tests/integration.sh build/etl_engine
set -euo pipefail
engine=$1
sql() { psql "$DATABASE_URL" -v ON_ERROR_STOP=1 -qAt "$@"; }
fail() { echo "FAIL: $1"; exit 1; }

sql -f sql/schema.sql 2>/dev/null
sql -v rows=20500 -f sql/seed.sql
"$engine" --transformers 3 --loaders 3 --batch 1000 >/dev/null

# The same transformation written in SQL. Any difference means a bug.
expected="SELECT id, name, department, salary + bonus, GREATEST(0, 2026 - EXTRACT(YEAR FROM join_date))::int,
  CASE WHEN salary < 70000 THEN 'low' WHEN salary <= 100000 THEN 'mid' ELSE 'high' END FROM source_data"
diff=$(sql -c "SELECT count(*) FROM (($expected EXCEPT TABLE processed_data) UNION ALL (TABLE processed_data EXCEPT ($expected))) d")
[ "$diff" = 0 ] || fail "$diff rows differ from the SQL version"
echo "ok: 20500 rows match the SQL version"

"$engine" | grep -q "loaded=0 " || fail "second run inserted rows again"
echo "ok: running twice adds nothing"

sql -c "TRUNCATE processed_data; ALTER TABLE processed_data ADD CONSTRAINT boom CHECK (id < 5000)"
if timeout 20 "$engine" --batch 500 2>/dev/null; then fail "bad load reported success"; else code=$?; fi
[ "$code" = 1 ] || fail "expected exit 1 on a load error, got $code (124 means it hung)"
echo "ok: a loader error stops the pipeline cleanly"
sql -c "ALTER TABLE processed_data DROP CONSTRAINT boom; TRUNCATE processed_data"
