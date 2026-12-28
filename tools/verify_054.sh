#!/usr/bin/env bash
# Matched starts for provision and academy balancing. Each arm uses the
# same captain / route policy / preferred branch / seed and hint budget.
set -euo pipefail
cd "$(dirname "$0")/.."
out="${1:-build/recheck-054}"
mkdir -p "$out"
export PYTHONDONTWRITEBYTECODE=1
unset MH_PRE_LINKS MH_POLICY_MASK MH_FIGHT_TRACE MH_PACK_TRACE MH_HIGH_050 MH_HIGH_051 MH_ELITE_TRACE MH_INSURANCE_STUDY
unset MH_PRE_NAV MH_PORT_LEVEL MH_SUPPLY MH_COURSE MH_TRIALS MH_REFITS MH_TRIAL_AUDIT
export MH_PRE_TRIALS=1
export MH_LINK_AUDIT=1 MH_NAV_AUDIT=1
case "${2:-}" in
    ""|--simulate)
        make build/long-study
        cp build/long-study "$out/pilot"
        for first in 41001 52001; do
            for course in 0 1 2 3 old; do
                if test "$course" = old; then
                    unset MH_COURSE
                    export MH_PRE_NAV=1
                else
                    unset MH_PRE_NAV
                    export MH_COURSE="$course"
                fi
                for supply in 1 2 3; do
                    dir="$out/$first-$course-$supply"
                    MH_SUPPLY=$supply python3 tools/mana_rates.py "$dir" "$first" 80 160 --jobs "${JOBS:-8}" --exe "$out/pilot" > "$dir.log"
                    echo "first=$first style=$course supply=$supply $(tail -1 "$dir.log")"
                done
            done
        done
        test "${2:-}" != --simulate || exit 0
        ;;
    --read) ;;
    *) echo 'Usage: tools/verify_054.sh [directory [--read|--simulate]]' >&2; exit 2 ;;
esac
python3 tools/nav_rates.py "$out"
