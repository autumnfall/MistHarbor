#!/usr/bin/env bash
# Commit to the first N elite offers before seeing the route, rewards or board.
set -euo pipefail
cd "$(dirname "$0")/.."
dest="${1:-build/routes-056}"
mkdir -p "$dest"
export PYTHONDONTWRITEBYTECODE=1
options=()
case "${2:-}" in
    "") make build/long-study; cp build/long-study "$dest/pilot" ;;
    --read) options+=(--read) ;;
    --simulate) make build/long-study; cp build/long-study "$dest/pilot" ;;
    *) echo 'Use [directory] [--read or --simulate]' >&2;exit 2 ;;
esac
evaluate() {
    local name="$1";shift
    python3 tools/itineraries.py "$dest/$name" --exe "$dest/pilot" --profile 056 --trace --jobs "${JOBS:-5}" \
        "${options[@]}" "$@" > "$dest/$name.log"
    tail -1 "$dest/$name.log"
}
evaluate grid1 --routes grid --count 45 --first 85601
evaluate hold --routes 222,322,422,522,523,524,525,532,542,552,555,511,212,521 --count 180 --first 86101
if [[ ${2:-} != --simulate ]];then
    cmp "$dest/grid1/results.csv" docs/trials/v056-itineraries.csv
    cmp "$dest/hold/results.csv" docs/trials/v056-hold.csv
    cmp "$dest/hold/pairs.csv" docs/trials/v056-hold-pairs.csv
    echo 'PASS route grid and independent replication match the handbook'
fi
