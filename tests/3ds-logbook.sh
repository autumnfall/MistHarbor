# Sourced by 3ds.sh with a private simulator home and the regular controls.
slot="$work/logbook/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
cp build/career.sav "$slot.sav"
simulate career logbook "$rom" medals=X... rates=l.... select-sea=U... rates-back=@37,17.-... more-rates=@37,17.-.... exit=B...
cmp "$slot.sav" build/career.sav
echo 'PASS Old 3DS career switch by L and touch, independent of active voyage'
for mode in mission midcast; do
    cp "build/$mode.sav" "$slot.sav"
    steps=YYYY
    if [[ $mode == mission ]];then steps=YYYYYYYYYYYYYY;fi
    simulate "hint-$mode" logbook "$rom" "hint-start-$mode=A...X...." "hint-compare-$mode=YD..." \
        "hint-select-$mode=AD..." "hint-trace-$mode=$steps..." "hint-fire-$mode=A......................"
    cmp "$slot.sav" "build/$mode-shot.sav"
done
echo 'PASS Old 3DS commission comparison and 14-cell trace with real saves for both witnesses'
cp tests/fixtures/v11-logbook.bin "$slot.sav"
simulate v11journal logbook "$rom" oldfiles=@263,164.-.. oldrecords=@236,216.-.. oldexport=X.........
cmp "$slot.sav" tests/fixtures/v11-logbook.bin
cmp "${slot}s.csv" build/task-voyages.csv
cp tests/fixtures/v11-ambush.bin "$slot.sav"
simulate v11raid logbook "$rom" oldraid=A.... hold=@25,63.@63,63.@101,63... oldrepel=-.....................
cmp "$slot.sav" tests/fixtures/v11-held.bin
echo 'PASS Old 3DS native v11 CSV and three-coin night response on the old rules'
cp build/logbook.sav "$slot.sav"
simulate journal logbook "$rom" files=@263,164.-.. journal=@236,216.-.. older=R.. \
    sunk=R.. defense=Y... ledger=@160,174.-... completed=R.. exported=X..........
cmp "$slot.sav" build/logbook.sav
cmp "${slot}s.csv" build/voyages.csv
simulate journalrotate logbook "$rom" returnfiles=@263,164.-.. journalagain=@236,216.-.. \
    savedtable=@198,216.-............ checked=B... exited=B...
cmp "$slot.sav" build/logbook.sav
cmp "${slot}s.csv" build/voyages.csv
cmp "${slot}s.prev.csv" build/voyages.csv
cp build/journal.sav "$slot.sav"
simulate plans logbook "$rom" pick=A.. supplies=A.. trials=@261,216.-.. crabs=@131,37.-.. \
    wind=@131,94.-.. ration=@131,155.-.. refits=@261,216.-.. battery=@152,95.-.. paid=@233,216.-.........
cmp "$slot.sav" build/refitted.sav
simulate battery logbook "$rom" again=A.. start=A.. options=@260,216.-.. \
    double=@150,37.-.. wind=@150,93.-.. hunger=@150,154.-.. changed=B.. \
    charged=@150,98.-......... chart=A..........
build/file_test "$slot.sav" 2 0
simulate verifybattery logbook "$rom" records=@263,164.-.. details=@230,216.-.. finalcsv=X..........
python3 - "${slot}s.csv" <<'PY'
import csv,sys
with open(sys.argv[1],encoding='utf-8-sig') as f: entries=list(csv.DictReader(f))
assert len(entries)==4
row=entries[0]
assert [row[k] for k in ('记录类型','状态','补给','补给累计数值','双蟹','逆风','缺粮')]==['随航记录','进行中','蓄电池','1','1','1','1']
assert [r['状态'] for r in entries[1:]]==['放弃','沉没','通关']
PY
cp build/anchored.sav "$slot.sav"
simulate anchor logbook "$rom" guard=A..... three-ward=@25,139.@63,139.@101,139.. four-ward=@139,139.. secured=-.....................
cmp "$slot.sav" build/secured.sav
simulate afteranchor logbook "$rom" new-log=@263,164.-.. new-page=@236,216.-.. new-details=Y... new-export=X..........
build/file_test --csv build/secured.sav >"$work/secured.csv"
cmp "${slot}s.csv" "$work/secured.csv"
cmp "$slot.sav" build/secured.sav
echo 'PASS Old 3DS four wards, v12 cold resume, anchor counters and final mitigation match native exports'
cp tests/fixtures/v8-logbook.bin "$slot.sav"
simulate oldbook logbook "$rom" old-record=@263,164.-.. old-page=@236,216.-.. legacy-defense=Y... old-export=X.........
cmp "${slot}s.csv" build/legacy-voyages.csv
cmp "$slot.sav" tests/fixtures/v8-logbook.bin
echo 'PASS Old 3DS archived v8 checkpoint and 38-column CSV unchanged'
echo 'PASS Old 3DS journal, X and touch exact CSV, rotation, trial refit, triple challenge, cold start and unchanged saves'
cp tests/fixtures/v9-anchored.bin "$slot.sav"
simulate oldanchor logbook "$rom" oldguard=A..... v9-three=@25,139.@63,139.@101,139.. v9-four=@139,139.. v9-hit=-.....................
cmp "$slot.sav" tests/fixtures/v9-secured.bin
echo 'PASS Old 3DS v9 anchor gesture byte-identical to the previous build'
# Enter the same second attack with the spell off or on. In the
# second case, using the three coins for a spell spends the rescue.
for mode in held spent; do
    cp build/ambush.sav "$slot.sav"
    keys="";if [[ $mode == spent ]];then keys="l..";fi
    simulate "raid-$mode" logbook "$rom" "raid-in-$mode=A....$keys" \
        "raid-move-$mode=@25,63.@63,63.@101,63..." "raid-done-$mode=-....................."
    cmp "$slot.sav" "build/$mode.sav"
    simulate "raid-log-$mode" logbook "$rom" "files-$mode=@263,164.-.." "summary-$mode=@236,216.-.." \
        "detail-$mode=Y..." "export-$mode=X.........."
    build/file_test --csv "build/$mode.sav" >"$work/$mode.csv"
    cmp "${slot}s.csv" "$work/$mode.csv"
    cmp "$slot.sav" "build/$mode.sav"
done
echo 'PASS Old 3DS identical coin strokes, cast, held mana, rescue, cold restart and raid CSV'
cp build/folio.sav "$slot.sav"
simulate bind logbook "$rom" folio-port=@80,125.-.. folio-preview=Y... focus-bind=A... bound=A.........
cmp "$slot.sav" build/bound.sav
cmp "$slot.prev" build/folio.sav
simulate carry logbook "$rom" warden=A.. pack=A.. folio-list=@196,216.-.. ram=@140,35.-.. claimed=@196,216.-.........
build/file_test "$slot.sav" 1 0
simulate inherited logbook "$rom" new-record=@263,164.-.. new-journal=@236,216.-.. ram-benefit=Y... ram-export=X.........
python3 - "${slot}s.csv" <<'PY'
import csv,sys
with open(sys.argv[1],encoding='utf-8-sig') as f: row,=csv.DictReader(f)
assert [row[k] for k in ('记录类型','状态','船长','补给','补给累计数值','船员与遗物','航程规则')]==['随航记录','进行中','铁卫','撞角','1','撞角','0.5.9']
PY
cp build/claim.sav "$slot.sav"
simulate claimlog logbook "$rom" claim-files=@263,164.-.. claim-mixed=@236,216.-.. claim-both=X.........
cmp "${slot}s.csv" build/claim.csv
cmp "$slot.sav" build/claim.sav
simulate supplies logbook "$rom" claim-cards=A... claim-powder=@144,92.-...........
build/file_test "$slot.sav" 1 1
cmp "$slot.prev" build/claim.sav
cmp "$slot.sav" build/powder.sav
echo 'PASS Old 3DS folio, controller unlock, backup, cold start, Ram on touch, mixed CSV, first prize'
