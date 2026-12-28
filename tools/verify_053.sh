#!/usr/bin/env bash
# Replay both cohorts, or audit an existing study without replaying battles.
set -euo pipefail
cd "$(dirname "$0")/.."
out="${1:-build/recheck-053}"
jobs="${JOBS:-7}"
unset MH_PRE_LINKS MH_POLICY_MASK MH_FIGHT_TRACE MH_PACK_TRACE MH_HIGH_050 MH_HIGH_051 MH_ELITE_TRACE MH_INSURANCE_STUDY
unset MH_SUPPLY MH_COURSE MH_NAV_AUDIT MH_PORT_LEVEL
export MH_LINK_AUDIT=1 MH_PRE_NAV=1
mkdir -p "$out"
make build/long-study
build/long-study --weights >"$out/items.csv"
cmp "$out/items.csv" docs/trials/v053-weights.csv
case "${2:-}" in
    "")
        for first in 12001 23001; do
            python3 -B tools/mana_rates.py "$out/final-$first" "$first" 300 480 --black 360 --jobs "$jobs" --trace-high --trace-pack
        done
        ;;
    --read) ;;
    *) echo 'Usage: tools/verify_053.sh [study_directory [--read]]' >&2; exit 2 ;;
esac
for pair in '12001 main' '23001 hold'; do
    read -r first name <<< "$pair"
    python3 -B tools/mana_rates.py "$out/verified-$first" --read "$out/final-$first"
    cmp "$out/verified-$first/rates.csv" "docs/trials/v053-$name.csv"
done
python3 -B tools/mana_rates.py "$out/verified" --read "$out/final-12001" "$out/final-23001"
cmp "$out/verified/rates.csv" docs/trials/v053-combined.csv
python3 -B tools/link_audit.py "$out"
cmp "$out/links.csv" docs/trials/v053-links.csv
cmp "$out/attrition.csv" docs/trials/v053-attrition.csv
python3 -B tools/mana_handbook.py
