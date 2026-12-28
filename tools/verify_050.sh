#!/usr/bin/env bash
# Recreate or re-read the 0.5.0 study without replacing the published data.
set -euo pipefail
export MH_PRE_LINKS=1
cd "$(dirname "$0")/.."
out="${1:-build/recheck-050}"
jobs="${JOBS:-7}"
if [[ ! -n "${2:-}" ]]; then
    export MH_HIGH_050=1
    make build/long-study
    for first in 12001 23001; do
        python3 -B tools/mana_rates.py "$out/final-$first" "$first" 300 480 --black 360 --jobs "$jobs"
    done
elif [[ "$2" != "--read" ]]; then
    echo 'Usage: tools/verify_050.sh [study_directory [--read]]' >&2
    exit 2
fi
for pair in '12001 main' '23001 hold'; do
    read -r first name <<< "$pair"
    python3 -B tools/mana_rates.py "$out/verified-$first" --read "$out/final-$first"
    cmp "$out/verified-$first/rates.csv" "docs/trials/v050-$name.csv"
done
python3 -B tools/mana_rates.py "$out/verified" --read "$out/final-12001" "$out/final-23001"
cmp "$out/verified/rates.csv" docs/trials/v050-combined.csv
echo 'PASS 0.5.0 matched all three archived summaries'
