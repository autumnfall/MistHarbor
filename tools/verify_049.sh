#!/usr/bin/env bash
# Reproduce the 0.4.9 campaigns without replacing any published data.
set -euo pipefail
cd "$(dirname "$0")/.."
dest="${1:-build/recheck-049}"
flags=()
case "${2:-}" in
  --read) flags+=(--read) ;;
  '') make build/economy build/long-study ;;
  *) echo 'usage: bash tools/verify_049.sh [output-directory] [--read]' >&2; exit 2 ;;
esac

measure() {
    local name=$1 length=$2 route=$3
    shift 3
    local cmd=(python3 -B tools/deep_rates.py "$dest/$name" --length "$length" --jobs "${JOBS:-6}")
    if [[ $name == *-480 ]]; then cmd+=(--visits 480)
    elif [[ $length == 14 ]]; then cmd+=(--visits 120); fi
    if [[ $route != mix ]]; then cmd+=(--tides 2 --seeds 240 --route "$route"); fi
    if [[ $name == hold* ]]; then cmd+=(--starts 30001 35001); fi
    "${cmd[@]}" "${flags[@]}" "$@"
    local metric ref
    for metric in branches curve reach items foes; do
        ref="docs/trials/v049-$name-$metric.csv"
        if [[ $metric == branches || -e $ref ]]; then cmp "$ref" "$dest/$name/$metric.csv"; fi
    done
}

measure main14 14 mix
measure hold14 14 mix
measure main10 10 mix
measure short7 7 mix
for route in two three four; do measure "${route}14" 14 "$route"; done
measure hold-four14 14 four
for prefix in '' hold-; do
    measure "${prefix}force14" 14 equipped
    measure "${prefix}force14-480" 14 equipped
    measure "${prefix}elite14" 14 elite
    measure "${prefix}force10" 10 equipped
done
# Optional: repeat the paired pre-change runs, using a known 0.4.8 pilot.
if [[ -n ${MH_PRIOR_PILOT:-} ]]; then
    measure prior-main14 14 mix --pilot "$MH_PRIOR_PILOT"
    measure prior-force14 14 equipped --pilot "$MH_PRIOR_PILOT"
    measure prior-elite14 14 elite --pilot "$MH_PRIOR_PILOT"
fi
python3 -B tools/deep_summary.py
