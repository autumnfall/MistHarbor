#!/usr/bin/env bash
# Rebuild locally, or re-read the completed raw data without running the pilots.
set -euo pipefail
export MH_PRE_LINKS=1
cd "$(dirname "$0")/.."
out="${1:-build/recheck-051}"
jobs="${JOBS:-7}"
mkdir -p "$out"
unset MH_POLICY_MASK MH_FIGHT_TRACE MH_PACK_TRACE MH_HIGH_050 MH_ELITE_TRACE MH_INSURANCE_STUDY
export MH_HIGH_051=1
make build/long-study
build/long-study --weights >"$out/items.csv"
cmp "$out/items.csv" docs/trials/v051-weights.csv
if [[ -z "${2:-}" ]]; then
    for first in 12001 23001; do
        python3 -B tools/mana_rates.py "$out/final-$first" "$first" 300 480 --black 360 --jobs "$jobs" --trace-high --trace-pack
        MH_HIGH_050=1 python3 -B tools/mana_rates.py "$out/old-$first" "$first" 300 --groups 1 --trace-high --jobs "$jobs"
    done
    python3 -B tools/high_elites.py "$out/high-elites" --release 0.5.1 --jobs "$jobs"
    python3 -B tools/insurance_study.py "$out" --jobs "$jobs"
    python3 -B tools/policy_study.py "$out/factorial" --jobs "$jobs" --baseline "$out"
elif [[ "$2" == "--read" ]]; then
    python3 -B tools/high_elites.py "$out/high-elites" --release 0.5.1 --read
    python3 -B tools/insurance_study.py "$out" --read
    python3 -B tools/policy_study.py "$out/factorial" --read --baseline "$out"
else
    echo 'Usage: tools/verify_051.sh [study_directory [--read]]' >&2
    exit 2
fi
for pair in '12001 main' '23001 hold'; do
    read -r first name <<< "$pair"
    python3 -B tools/mana_rates.py "$out/verified-$first" --read "$out/final-$first"
    cmp "$out/verified-$first/rates.csv" "docs/trials/v051-$name.csv"
    python3 -B tools/mana_rates.py "$out/old-check-$first" --read "$out/old-$first"
    grep '^涨潮,' "docs/trials/v050-$name.csv" >"$out/old-check-$first/old.csv"
    tail -n +2 "$out/old-check-$first/rates.csv" | cmp - "$out/old-check-$first/old.csv"
done
python3 -B tools/mana_rates.py "$out/verified" --read "$out/final-12001" "$out/final-23001"
cmp "$out/verified/rates.csv" docs/trials/v051-combined.csv
python3 -B tools/tide_curve.py "$out" --release 0.5.1
python3 -B tools/first_port.py "$out"
cmp "$out/high-elites/high-elites.csv" docs/trials/v051-high-elites.csv
for file in high-stops high-pairs inventory insurance; do
    cmp "$out/$file.csv" "docs/trials/v051-$file.csv"
done
for file in subsets effects; do
    cmp "$out/factorial/$file.csv" "docs/trials/v051-$file.csv"
done
echo 'PASS archived 0.5.1 data, 0.5.0 checkpoints, paired High Tide including the all-elite route and full Black Tide factorial'
