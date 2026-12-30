#!/usr/bin/env bash
# Run after make check 3ds. Use a temporary simulator home, never a real SD card.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${THREEDS_SDK:?Point THREEDS_SDK at the directory containing libretro.h and libretro/}"
core="$THREEDS_SDK/libretro/azahar_libretro.so"
out="${1:-exports}"
rom="$out/MistHarbor.3dsx"
work="$(mktemp -d "${TMPDIR:-/tmp}/mist-harbor-XXXXXX")"
echo "Simulator files: $work"
mkdir -p build/frames
g++ -std=c++17 -O2 -Wall -Wextra -Werror -I"$THREEDS_SDK" tests/azahar.cpp "$core" -o build/azahar-test
export LD_LIBRARY_PATH="$THREEDS_SDK/libretro:${LD_LIBRARY_PATH:-}"
unset OLD_3DS
simulate() {
    local label="$1" profile="$2" rom="$3"
    shift 3
    export HOME="$work/$profile"
    export XDG_CONFIG_HOME="$HOME/config" XDG_DATA_HOME="$HOME/data" XDG_CACHE_HOME="$HOME/cache"
    mkdir -p "$HOME"
    if ! timeout 360 build/azahar-test "$rom" "$HOME" "$@" >"build/az-$label.log" 2>&1; then
        tail -n 30 "build/az-$label.log"
        return 1
    fi
    grep '^captured' "build/az-$label.log"
    slot="$HOME/Azahar/sdmc/3ds/MistHarbor/voyage"
}
simulate touch main "$rom" select=A. fork=S... fight=A.... study=@101,101.-.. dismiss=B.. \
    a=@25,139. b=@25,101. c=@63,101. crab=@101,101. \
    chain=@139,139.@177,177.@215,215. prize=-.... map=A....
build/file_test "$slot.sav" 1 1
build/file_test "$slot.prev" 3 0

# Two-step fishing net on physical screen geometry. Compare the full ARM
# checkpoint to a seven-cell gesture; the untouched middle cell must survive.
export OLD_3DS=1
slot="$work/mana/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
build/file_test --cast >"$work/cast.sav"
build/file_test --bank >"$work/bank.sav"
for mode in shoulder touch cancel; do
    build/file_test --mana >"$slot.sav"
    case "$mode" in
        shoulder) keys="l.." ;;
        touch) keys="@276,147.-.." ;;
        cancel) keys="l.l.." ;;
    esac
    simulate "mana-$mode" mana "$rom" "mana$mode=A....$keys" \
        "high$mode=@25,25.@63,25.@101,25.@139,25..." \
        "mid$mode=@101,25..." "cast$mode=-..........."
    cmp "$slot.sav" "$work/$(if [[ $mode == cancel ]];then echo bank;else echo cast;fi).sav"
done
echo 'PASS Old 3DS shoulder and touch cast, downgrade on undo, saving instead, v6 exact MP and refund'
slot="$work/links/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
build/file_test --boarding >"$slot.sav"
simulate board links "$rom" linkopen=A.... shortgold=@25,25.@63,25.@101,25.@139,25.-... \
    moregold=@139,63.-... boarded=@139,25.-... twowards=@177,25.@215,25. linked=-.............
cmp "$slot.sav" build/landed.sav
simulate boardload links "$rom" linkresume=A....
cmp "$slot.sav" build/landed.sav
build/file_test --boarding >"$slot.sav"
simulate compare links "$rom" linkdeck=A.... selectcolor=Y... freshdeck=@236,48.-.... olddeck=@276,78.-... \
    keptdeck=@276,155.-..........
cmp "$slot.sav" build/olddeck.sav
build/file_test --boarding >"$slot.sav"
simulate decknew links "$rom" linkdeck=A... selectcolor=Y... newdeck=@236,48.-..........
cmp "$slot.sav" build/newdeck.sav
build/file_test --seek >"$slot.sav"
simulate seek links "$rom" linkcamp=A... seek=@160,217.-... swapped=A...........
cmp "$slot.sav" build/sought.sav
echo 'PASS Old 3DS four coins, explicit boarding, two-ward finish, restart, both compass choices and camp replacement'
slot="$work/net/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
build/file_test --net >"$slot.sav"
build/file_test --jump >"$work/jump.sav"
simulate net net "$rom" netboard=A... netcast=@25,139.@25,101.@63,101.@101,101.-... \
    netstart=@177,101.-... netsecond=@177,139.-... netprize=@177,177.-.............
cmp "$slot.sav" "$work/jump.sav"
# Keep the stylus down all the way across the intervening shield. Even
# several frames at its centre must not commit the neighbouring square.
slot="$work/netdrag/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
build/file_test --net >"$slot.sav"
simulate netdrag netdrag "$rom" netopen=A... netanchor=@25,139.@25,101.@63,101.@101,101. \
    netnear=@139,101... netfar=@177,101. netchain=@177,139.@177,177. netdone=-.............
cmp "$slot.sav" "$work/jump.sav"
echo 'PASS Old 3DS continuous net drag across shield matches lift and retap'
slot="$work/deep/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
build/file_test --deep >"$slot.sav"
build/file_test --folded >"$work/folded.sav"
simulate deep deep "$rom" deepready=A... calibration=@139,25.@101,25.. deepbridge=@63,25.@25,25.-.. \
    wrap=@215,25.. deepfire=-............. deepresult=.........
cmp "$slot.sav" "$work/folded.sav"
simulate deepload deep "$rom" deepresume=A.....
cmp "$slot.sav" "$work/folded.sav"
echo 'PASS Old 3DS calibrated shell, lift, wrap and restart match native v6 bytes'
slot="$work/shelf/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
build/file_test --shelf >"$slot.sav"
build/file_test --refresh >"$work/refresh.sav"
simulate shelf shelf "$rom" shelf=A... fresh=@95,216.-...
cmp "$slot.sav" "$work/refresh.sav"
echo 'PASS Old 3DS net jump, piercing, cover and camp shelf reroll match desktop'

# Inspect the restored log
# and pause menu without assuming a specific route chosen by the system clock.
export OLD_3DS=1
simulate resume main "$rom" resume=A... log=X.. menu=BS.. saved=B..
build/file_test "$slot.sav" 1 1

# Start a drill while a real route is suspended. Visit the practice loadout,
# win the default high-tide Night Tide duel and inspect the last-turn report.
cp "$slot.sav" "$work/before-drill.sav"
simulate eclipse main "$rom" medals=X.. darkpage=U.. guardian=Y.. dusk=A.. darkblow=XAXAX...
cmp "$slot.sav" "$work/before-drill.sav"
simulate training main "$rom" training=DA... opponents=X... tide=DDRX... loadout=Y... \
    duel=BA... drillwave=XAXA.............. drillblock=X.. duelresult=AXAXAXA............. \
    duelreport=X.. retry=BA... leavepractice=S... backtolive=@148,139.-..A...
cmp "$slot.sav" "$work/before-drill.sav"
echo 'PASS practice with a suspended voyage, no change to the SD save'
simulate trydeep main "$rom" deepmenu=DAXDDRY.. trycannon=X... tryguard=X... trygold=X... \
    tryboard=X... trycharge=X... trypilot=X... tryoriginal=X... deeploaded=XBA... deepplan=X... deepcommit=A.............
cmp "$slot.sav" "$work/before-drill.sav"
echo 'PASS six optional loadouts and one real move, without writes to the live SD save'
simulate learn main "$rom" lessons=DADDA.. follow=XD.. tracing=@25,139.@25,101.@101,101.-.. \
    traceundo=B.. traced=YYYYY.. earned=A... ten=YX.. tenguide=DYYYYYYYYYY.. tenclear=A... \
    danger=Y... unsafe=X.. mixed=Y... escaped=XDYYYYYYYYYY.. survived=A...
cmp "$slot.sav" "$work/before-drill.sav"
echo 'PASS guided controls, iron crab, survival training and untouched SD save'

# Examine both deep-water responses on real handheld layout geometry.
simulate reef main "$rom" warden=DAD... shoal=XDDD... bite=A... shellstudy=@63,63.-.. \
    retreat=BX.. plans=Y.. choosing=D.. strikeplan=A.. returned=YUA.. blocked=A.............. \
    strong=SX... playback=YA.. oldblow=RR.. turned=R.. slowfinish=R.. replayback=B.. returnhome=BB.S... exitreef=@148,139.-..
cmp "$slot.sav" "$work/before-drill.sav"
simulate squid main "$rom" inkselect=DAXDDDR... ink=A.. clearink=X... inkreturn=A...............
cmp "$slot.sav" "$work/before-drill.sav"
simulate boxer main "$rom" opponents2=DADX... rivals=@96,216.-.. boxerselect=D.. boxer=A... punch=XA................ feint=X.. punched=A...............
cmp "$slot.sav" "$work/before-drill.sav"
simulate snail main "$rom" shellsel=DADXDDDDDD... snail=A... snailplan=X... shellhit=A............... shellrecap=SX...
cmp "$slot.sav" "$work/before-drill.sav"
simulate charge main "$rom" eelsel=DADXDDDDDDR... eel=A... cut=X... calmer=A...............
cmp "$slot.sav" "$work/before-drill.sav"
simulate plunge main "$rom" gullsel=DADXU... gull=A... raid=XA............... loot=X... dive=A............... intercept=X... returnedgold=A............... raidlog=SX...
cmp "$slot.sav" "$work/before-drill.sav"
simulate bag main "$rom" drawfirst=DAXL... drawsecond=@245,171.-.. drawtide=X.. drawplay=A...
cmp "$slot.sav" "$work/before-drill.sav"
simulate ship main "$rom" ghostsel=DADXDDDDDR... ghost=A... fogplan=X... fogafter=A...............
cmp "$slot.sav" "$work/before-drill.sav"
echo 'PASS crab inspection, tactical comparison, paged practice, deep water controls and preservation of the live voyage'

# Export, preview and cancel without touching the live file. Check both
# copies and the independent undo point across multiple cold starts.
slot="$work/archive/Azahar/sdmc/3ds/MistHarbor/voyage"
card="$(dirname "$slot")"
mkdir -p "$card"
build/file_test --first >"$slot.sav"
cp "$slot.sav" "$work/first.sav"
build/file_test --end >"$card/import.sav"
simulate archive archive "$rom" archive=@263,164.-.. export=A.. savedcopy=RA.. \
    incoming=@125,107.-.. declined=A..
cmp "$card/export.sav" "$work/first.sav"
cmp "$slot.sav" "$work/first.sav"
test ! -e "$card/before.sav"
simulate imported archive "$rom" preview=@263,164.-..DA... applied=RA....
cmp "$slot.sav" "$card/import.sav"
cmp "$card/before.sav" "$work/first.sav"
simulate recover archive "$rom" restore=@263,164.-..DDA... recovered=RA... resumed=A....
cmp "$slot.sav" "$work/first.sav"
cmp "$card/before.sav" "$card/import.sav"
echo 'PASS Old 3DS SD export, cancel, confirmed import and undo across cold starts'

# Optional current-version, muted exports from a separate test device.
for checkpoint in "${@:2}"; do
    cp "$checkpoint" "$card/import.sav"
    simulate cross archive "$rom" crossin=@263,164.-..DA... crossok=RA... crossout=@263,164.-..ARA..
    cmp "$card/export.sav" "$checkpoint"
    cmp "$slot.sav" "$checkpoint"
    echo "PASS 3DS imported and re-exported $checkpoint"
done

# Buy a crew member and rest at the first port, then leave after a cold start.
slot="$work/camp/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
cp tests/fixtures/v2-camp.bin "$slot.sav"
simulate camp camp "$rom" camp=A... bought=A... rest=Y.. rested=A...
build/file_test "$slot.sav" 9 2 1 7
build/file_test "$slot.prev" 9 2 0 7
simulate sail camp "$rom" portload=A... second=@277,216.-..
build/file_test "$slot.sav" 1 3 1 7

# Upgrade the same tile in both ports. Reopen the actual ARM checkpoint,
# enter the next battle and drag three shields on the lower screen.
slot="$work/wards/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
cp tests/fixtures/v2-camp.bin "$slot.sav"
simulate upgrades wards "$rom" startport=A...Y.. tune1=@151,102.-.. ward1=@238,50.-.. \
    passage=@278,216.-..AXAAADAAXAXAXAA.. tune2=Y..@151,102.-.. ward2=@238,50.-.........
build/file_test "$slot.sav" 9 5 2 0 0 4
simulate wards wards "$rom" restoredward=A.. boardward=@278,216.-..A.. \
    shield10=@25,25.@63,25.@101,63. spentward=-....
build/file_test "$slot.prev" 2 6 2 0 0 4 10
build/file_test "$slot.sav" 2 6 2 0 0 4

# The preview and cancellation preserve the original prize. Paying for
# the selected relic must match one desktop action, including future RNG.
slot="$work/contract/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
build/file_test --contract >"$slot.sav"
cp "$slot.sav" "$work/before-pay.sav"
build/file_test --signed >"$work/signed.sav"
simulate contract contract "$rom" bargain=A... loan=Y... relic=D... nofee=B...
cmp "$slot.sav" "$work/before-pay.sav"
simulate payment contract "$rom" confirmprice=AYD... bought=A....
cmp "$slot.sav" "$work/signed.sav"
echo 'PASS Old 3DS contract preview, cancellation and exact payment'

# Use only touches and actual control buttons to play 27 forks, two ports
# and all three bosses. Compare the full checkpoint with the host simulation.
slot="$work/full/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
build/file_test --first >"$slot.sav"
build/file_test --end >"$work/expected.sav"
build/file_test --route >"$work/controls"
mapfile -t controls <"$work/controls"
simulate voyage full "$rom" "${controls[@]}" finishedlog=Y... exportall=X......... backtoend=B.. finalreport=X.. finalback=B..
build/file_test --csv "$work/expected.sav" > "$work/end.csv"
cmp "${slot}s.csv" "$work/end.csv"
build/file_test "$slot.sav" 8 29
cmp "$slot.sav" "$work/expected.sav"
echo 'PASS Old 3DS full 30 stops, matching desktop save and payout'

slot="$work/alert/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
build/file_test --alert >"$slot.sav"
build/file_test --flank >"$work/flank.sav"
simulate alert alert "$rom" reinforced=A..... armor=@25,139.@25,101.@25,63.@63,63.. \
    bypass=@101,63.@101,101.@101,139.@101,177.. outflank=-.................
cmp "$slot.sav" "$work/flank.sav"
echo 'PASS Old 3DS 30-point escort, crab, shield continuation and ghost fog match the host'
slot="$work/rising/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
cp build/rising.sav "$slot.sav"
simulate rising rising "$rom" high-wave=A.... high-detail=Y... high-fight=A.... high-turn=XA..................
cmp "$slot.sav" build/rising-hit.sav
simulate risingagain rising "$rom" high-cold=A.....
cmp "$slot.sav" build/rising-hit.sav
cp tests/fixtures/v6-high-051.bin "$slot.sav"
simulate highcarry rising "$rom" high-051=A.... high-051-next=XA..................
cmp "$slot.sav" tests/fixtures/v6-high-051-next.bin
cp tests/fixtures/v6-high-gate.bin "$slot.sav"
simulate highlegacy rising "$rom" high-legacy=A.... high-resume=XA..................
cmp "$slot.sav" build/high-resume.sav
echo 'PASS Old 3DS fifth High Tide elite, cold restart, 0.5.1 ghost and 0.5.0 gate match native saves'
for example in slam v5-slam v5-alert; do
    slot="$work/$example/Azahar/sdmc/3ds/MistHarbor/voyage"
    mkdir -p "$(dirname "$slot")"
    case "$example" in
        slam) before=build/slam.sav; after=build/parry.sav ;;
        v5-slam) before=tests/fixtures/v5-slam.bin; after=tests/fixtures/v5-parry.bin ;;
        v5-alert) before=tests/fixtures/v5-alert.bin; after=tests/fixtures/v5-flank.bin ;;
    esac
    cp "$before" "$slot.sav"
    simulate "$example" "$example" "$rom" "${example}-intent=A....." "${example}-shot=@25,139.@25,101.@25,63.@63,63.." \
        "${example}-shield=@101,63.@101,101.@101,139.@101,177.." "${example}-after=-................."
    cmp "$slot.sav" "$after"
done
echo 'PASS Old 3DS new claw slam and both 0.4.8 fights match saved forecasts byte for byte'
slot="$work/legacyblack/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
cp tests/fixtures/v4-night.bin "$slot.sav"
simulate legacyblack legacyblack "$rom" older=A.... oldboss=XAXAXAXAXAXA..........
cmp "$slot.sav" tests/fixtures/v4-night-win.bin
echo 'PASS Old 3DS v4 ongoing 0.4.7 boss and payout unchanged byte-for-byte'

# v7. A completed subject is eligible, but doesn't spend any lamps until
# Learn is pressed. The equipped choice must survive a second cold start.
slot="$work/academy/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
build/file_test --academy >"$slot.sav"
build/file_test --trained >"$work/trained.sav"
simulate academy academy "$rom" harborstudy=@80,125.-.. choosecourse=@158,216.-.. learned=@198,216.-...
cmp "$slot.sav" "$work/trained.sav"
simulate embark academy "$rom" selectedcourse=A.. supplies=A.. flask=@150,100.-.. atsea=X..
build/file_test "$slot.sav" 1 0
echo 'PASS Old 3DS v7 study, lamp purchase, equipped course, cold restart and provision'

source tests/3ds-logbook.sh
source tests/3ds-orders.sh

# A synthetic v13 checkpoint at the final boss. Reuse the full-strength
# drill board in the real campaign to check the award and save on the ARM.
slot="$work/dark/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
build/file_test --dark >"$slot.sav"
build/file_test --eclipse >"$work/eclipse.sav"
simulate dark dark "$rom" stormready=X.. duskstart=BA.. darkfury=XAXAX... darksea=AXAXA............. darkend=XAXA.... darklog=X.. darkreplay=YARRRR.. returnlog=B..
build/file_test "$slot.sav" 8 29
cmp "$slot.sav" "$work/eclipse.sav"
simulate night dark "$rom" blackmedal=X.. blackcaptain=A..
cmp "$slot.sav" "$work/eclipse.sav"
echo 'PASS Old 3DS v13 reinforced Black Tide, seven hits, medal, payment, cold restart and unlock'
unset OLD_3DS

# After a cold start, exercise both music and effects independently. The
# frontend measures samples and discards them without touching host audio.
export CHECK_AUDIO=1
simulate music tunes "$rom" tuneon=@75,164.-...... tuneoff=@75,164.-.....
simulate fx tunes "$rom" fxon=@161,164.-...... fxfire=A.A.A.XA.......
unset CHECK_AUDIO
grep '^Audio frames ' build/az-{music,fx}.log
echo 'PASS Azahar silent default, opt-in music and opt-in effects'

# Exercise the executable in our unencrypted CIA without installing anything.
ctrtool --contents="$work/part" "$out/MistHarbor.cia" >build/az-cia-info.log
cp "$work"/part.0000.* "$work/harbor.cxi"
simulate cia cia "$work/harbor.cxi" selected=A.. codex=Y... track=R.. harbor=B.A.... board=A.. example=X. award=A....
build/file_test "$slot.sav" 3 0
build/file_test "$slot.prev" 2 0

# The original reward screen must accept both a coin and a lamp roll.
cp tests/fixtures/v1-prize.bin "$slot.sav"
simulate upgrade cia "$work/harbor.cxi" legacy=A.. redraft=@60,216.-.. light=@158,216.-.. rerolled=@235,135.-...
build/file_test "$slot.sav" 3 0 0 0 12
build/file_test "$slot.prev" 3 0 0 0 13
echo 'PASS Azahar touch, buttons, SD saves, camp, cold resume, v1 migration, light and packaged executable'

# Replay all 30 stops on the executable read from the actual CIA as well.
# Keep its save, exports and backup independent of the .3dsx profile.
export OLD_3DS=1
slot="$work/packed/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
build/file_test --first >"$slot.sav"
simulate voyage-cia packed "$work/harbor.cxi" "${controls[@]}" packed-log=Y... packed-orders=l... packed-export=X........
cmp "$slot.sav" "$work/expected.sav"
cmp "${slot}s.csv" "$work/end.csv"
unset OLD_3DS
echo 'PASS packaged CIA executable, 30 stops, native end checkpoint and CSV match the 3DSX'
source tests/3ds-arts.sh
