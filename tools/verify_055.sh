#!/usr/bin/env bash
# Evaluate all branches, optional orders and refits with independent real
# campaign starts. Both releases use the same seed groups and pilot.
# verify_056.sh passes 056 to enable the anchor rules and v9 log.
set -euo pipefail
cd "$(dirname "$0")/.."
dest="${1:-build/recheck-055}"
mkdir -p "$dest"
export PYTHONDONTWRITEBYTECODE=1
unset MH_PRE_LINKS MH_POLICY_MASK MH_FIGHT_TRACE MH_PACK_TRACE MH_HIGH_050 MH_HIGH_051 MH_ELITE_TRACE MH_INSURANCE_STUDY
unset MH_PRE_NAV MH_PRE_TRIALS MH_PORT_LEVEL MH_SUPPLY MH_COURSE MH_TRIALS MH_REFITS MH_TRIAL_AUDIT MH_LINK_AUDIT
unset MH_SEAS MH_HEIRLOOM MH_LOOT MH_CLAIM
export MH_LOG_AUDIT=1 MH_PRE_HEIRLOOMS=1
edition="${3:-055}"
case "$edition" in
    055) export MH_PRE_ANCHOR=1 ;;
    056) unset MH_PRE_ANCHOR ;;
    *) echo 'Unknown profile' >&2;exit 2 ;;
esac
case "${2:-}" in
    ""|--simulate)
        make build/long-study
        cp build/long-study "$dest/pilot"
        ;;
    --read) python3 tools/trial_rates.py "$dest" --edition "$edition";exit ;;
    *) echo 'Expected [directory] [--simulate or --read]' >&2;exit 2 ;;
esac
batch() {
    local name="$1" first="$2" count="$3" tides="$4" limits="$5" caps="$6" level="${7:-2}" course="${8:--1}"
    local opts=()
    if [[ $name == plain ]];then opts+=(--plain);fi
    python3 tools/route_sweep.py "$dest/$name" --exe "$dest/pilot" --tides "$tides" --limits "$limits" \
        --caps "$caps" --levels "$level" --seeds "$count" --first "$first" --jobs "${JOBS:-6}" --course "$course" "${opts[@]}" > "$dest/$name.log"
    awk -v id="$name" '{print id,$1,$2,$3,$6,$7,$8}' "$dest/$name.log" | tee -a "$dest/status.log"
}
# Three tides at 14. For each sea visit either 2, 3, 4 or all 5
# available elites, or play an ordinary mixed route without quotas.
batch main 81601 270 0,1,2 0,2,3,4,5 14
batch long 81601 180 1,2 2,3,4,5 20
batch plain 81601 270 0,1,2 5 14
batch study 81601 270 1,2 3,5 14 2 0
# The no-order arm reuses the exact same seeds, provision, tactics and
# visit budget as the seven other arms. 270 seeds span 30 full rotations.
for mask in 0 1 2 4 7 3 5 6;do
    MH_TRIALS="$mask" batch "order-$mask" 82701 270 0,1,2 3 14
done
for i in 1 2 3 4 5 6;do
    supply=$(((i-1)%3+1))
    refit=0
    if ((i>3));then refit=$((1<<(supply-1)));fi
    MH_SUPPLY="$supply" MH_REFITS="$refit" batch "pack-$i" 83801 270 2 3,5 14
done
# Early game. No class, no station or upgrades, same seeds and route.
batch new 84901 90 0 0 7,10,14 0 0
if [[ ${2:-} != --simulate ]];then python3 tools/trial_rates.py "$dest" --edition "$edition";fi
