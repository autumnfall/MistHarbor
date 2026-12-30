# Run the 0.6.0 school in the program extracted from the CIA. Trial and
# cancel must leave every byte untouched, including the voyage RNG.
export OLD_3DS=1
slot="$work/arts/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
cp build/art-school.sav "$slot.sav"
simulate arts-try arts "$work/harbor.cxi" artmenu=A...@154,96.-..@218,216.-.. \
    artlist=X...@154,161.-.. artmock=X...l.. \
    artcast=@25,25.@63,25.@101,25.@139,25.@177,25.@139,63.@101,63.@63,63.@25,63. \
    artturn=-.................... artmenuout=S... artreturn=@156,136.-.. \
    artbefore=@217,216.-... artcancel=B...
cmp "$slot.sav" build/art-school.sav
simulate arts-buy arts "$work/harbor.cxi" artshop=A...@154,96.-..@218,216.-..X...@154,161.-.. \
    artcost=@217,216.-... artlearned=@237,216.-......
cmp "$slot.sav" build/art-open.sav
simulate arts-free arts "$rom" artequipped=A...@154,96.-..@218,216.-..X... \
    artbasic=@158,33.-..@217,216.-.....
cmp "$slot.sav" build/art-original.sav
echo 'PASS Old 3DS CIA free trial, cancel, one-time charge and cold 3DSX swap to original'
# A 0.5.9 campaign must use the original raid rules, even after an
# upgrade. Its exported history keeps the original 75-column schema.
slot="$work/carry12/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
cp tests/fixtures/v12-logbook.bin "$slot.sav"
simulate v12-book carry12 "$rom" v12files=@263,164.-.. v12journal=@236,216.-.. v12export=X..........
cmp "$slot.sav" tests/fixtures/v12-logbook.bin
cmp "${slot}s.csv" build/convoy-voyages.csv
cp tests/fixtures/v12-ambush.bin "$slot.sav"
simulate v12-raid carry12 "$rom" v12raid=A.... v12hold=@25,63.@63,63.@101,63... v12repel=-.....................
cmp "$slot.sav" tests/fixtures/v12-held.bin
echo 'PASS Old 3DS v12 retained a 75-column journal and byte-exact night defense'
unset OLD_3DS
