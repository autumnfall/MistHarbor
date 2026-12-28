#!/usr/bin/env bash
# Independent of the main 118,800-run table. Synthetic starts only.
set -euo pipefail
cd "$(dirname "$0")/.."
dest="${1:-build/routes-055}"
mkdir -p "$dest"
export PYTHONDONTWRITEBYTECODE=1
options=()
case "${2:-}" in
    "") make build/long-study; cp build/long-study "$dest/pilot" ;;
    --read) options+=(--read) ;;
    *) echo 'Use [directory] [--read]' >&2;exit 2 ;;
esac
evaluate() {
    local name="$1";shift
    python3 tools/itineraries.py "$dest/$name" --exe "$dest/pilot" --profile 055 --trace --jobs "${JOBS:-5}" \
        "${options[@]}" "$@" > "$dest/$name.log"
    tail -1 "$dest/$name.log"
}
evaluate grid1 --routes grid --count 45 --first 85601
evaluate hold --routes 222,322,422,522,523,524,525,532,542,552,555,511,212,521 --count 180 --first 86101
cmp "$dest/grid1/results.csv" docs/trials/v055-itineraries.csv
cmp "$dest/hold/results.csv" docs/trials/v055-hold.csv
cmp "$dest/hold/pairs.csv" docs/trials/v055-hold-pairs.csv
echo 'PASS route grid and independent replication match the handbook'
