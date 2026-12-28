#!/usr/bin/env bash
# Reproduce 0.5.2, with the pre-0.5.1 mixed route and 0.5.1 elite route as comparisons.
set -euo pipefail
export MH_PRE_LINKS=1
cd "$(dirname "$0")/.."
out="${1:-build/recheck-052}"
jobs="${JOBS:-7}"
unset MH_POLICY_MASK MH_FIGHT_TRACE MH_PACK_TRACE MH_HIGH_050 MH_HIGH_051 MH_ELITE_TRACE MH_INSURANCE_STUDY
mkdir -p "$out"
make build/long-study
build/long-study --weights >"$out/items.csv"
cmp "$out/items.csv" docs/trials/v051-weights.csv
case "${2:-}" in
    "")
        for first in 12001 23001; do
            python3 -B tools/mana_rates.py "$out/final-$first" "$first" 300 480 --black 360 --jobs "$jobs" --trace-high --trace-pack
            MH_HIGH_050=1 python3 -B tools/mana_rates.py "$out/old-$first" "$first" 300 --groups 1 --trace-high --jobs "$jobs"
        done
        python3 -B tools/high_elites.py "$out/high-elites" --release 0.5.2 --jobs "$jobs"
        python3 -B tools/insurance_study.py "$out" --jobs "$jobs"
        ;;
    --read)
        python3 -B tools/high_elites.py "$out/high-elites" --release 0.5.2 --read
        python3 -B tools/insurance_study.py "$out" --read
        ;;
    *)
        echo 'Usage: tools/verify_052.sh [study_directory [--read]]' >&2
        exit 2
esac
for pair in '12001 main' '23001 hold'; do
    read -r first name <<< "$pair"
    python3 -B tools/mana_rates.py "$out/verified-$first" --read "$out/final-$first"
    cmp "$out/verified-$first/rates.csv" "docs/trials/v052-$name.csv"
    diff <(grep -v '^涨潮,' "docs/trials/v051-$name.csv") <(grep -v '^涨潮,' "$out/verified-$first/rates.csv")
    python3 -B tools/mana_rates.py "$out/old-check-$first" --read "$out/old-$first"
    tail -n +2 "$out/old-check-$first/rates.csv" | cmp - <(grep '^涨潮,' "docs/trials/v050-$name.csv")
done
python3 -B tools/mana_rates.py "$out/verified" --read "$out/final-12001" "$out/final-23001"
cmp "$out/verified/rates.csv" docs/trials/v052-combined.csv
python3 -B tools/tide_curve.py "$out" --release 0.5.2
python3 -B tools/first_port.py "$out"
cmp "$out/inventory.csv" docs/trials/v051-inventory.csv
for label in high-stops high-pairs insurance; do
    cmp "$out/$label.csv" "docs/trials/v052-$label.csv"
done
for label in high-elites high-waves; do
    cmp "$out/high-elites/$label.csv" "docs/trials/v052-$label.csv"
done
# The gain/loss columns depend on the choice of reference version.
diff <(grep -F ',0.5.1,' docs/trials/v051-high-elites.csv | cut -d, -f1-13,16-) \
     <(grep -F ',0.5.1,' "$out/high-elites/high-elites.csv" | cut -d, -f1-13,16-)
python3 -B tools/mana_handbook.py
echo 'PASS 0.5.2 rates, checkpoints, both elite policies, decision panel and per-rival High Tide curves'
