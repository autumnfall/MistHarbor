# Cold starts from a private SD profile. Includes a v10 run that must
# still settle using the 0.5.7 rules and export the original 56 fields.
slot="$work/orders/Azahar/sdmc/3ds/MistHarbor/voyage"
mkdir -p "$(dirname "$slot")"
cp tests/fixtures/v10-logbook.bin "$slot.sav"
simulate v10book orders "$rom" v10-record=@263,164.-.. v10-page=@236,216.-.. v10-export=X..........
cmp "${slot}s.csv" build/folio-voyages.csv
cmp "$slot.sav" tests/fixtures/v10-logbook.bin
cp tests/fixtures/v10-ambush.bin "$slot.sav"
simulate v10raid orders "$rom" v10-boss=A....l.. v10-action=@25,63.@63,63.@101,63... v10-repel=-.....................
cmp "$slot.sav" tests/fixtures/v10-spent.bin
echo 'PASS Old 3DS exact v10 journal, CSV and previous night attack'
cp build/lighthouse.sav "$slot.sav"
simulate flagcancel orders "$rom" flag-chart=A... flag-list=l... flag-select=D... flag-ask=Y.... flag-back=B..B....
cmp "$slot.sav" build/lighthouse.sav
simulate freeorders orders "$rom" free-chart=A... free-list=@196,216.-... free-select=@145,94.-... free-yes=@148,216.-.........
cmp "$slot.sav" build/free.sav
cp build/lighthouse.sav "$slot.sav"
simulate flagyes orders "$rom" orders=A...l.D... orders-cost=@257,216.-.. orders-yes=@231,216.-.........
cmp "$slot.sav" build/flag.sav
cmp "$slot.prev" build/lighthouse.sav
simulate flagload orders "$rom" orders-reload=A....l... orders-locked=Y...B....
cmp "$slot.sav" build/flag.sav
cp build/commission.sav "$slot.sav"
simulate delivery orders "$rom" orders-record=@263,164.-.. orders-page=@236,216.-.. orders-summary=l... orders-defense=Y... orders-receipt=@248,174.-... orders-export=X..........
build/file_test --csv build/commission.sav >"$work/delivery.csv"
cmp "${slot}s.csv" "$work/delivery.csv"
cmp "$slot.sav" build/commission.sav
echo 'PASS Old 3DS touch and keys, free and paid commissions, cancel, cold restart, delivery and 75-column report'
cp build/cash.sav "$slot.sav"
simulate nocash orders "$rom" order-port=A... order-pay=A... order-cancel=B....
cmp "$slot.sav" build/cash.sav
simulate cashier orders "$rom" order-pier=A... order-ask=@146,36.-... order-debit=A.........
cmp "$slot.sav" build/debit.sav
cmp "$slot.prev" build/cash.sav
simulate cashbook orders "$rom" pay-record=@263,164.-.. pay-page=@236,216.-.. pay-receipt=l... pay-export=X..........
build/file_test --csv build/debit.sav >"$work/debit.csv"
cmp "${slot}s.csv" "$work/debit.csv"
cmp "$slot.sav" build/debit.sav
echo 'PASS Old 3DS dual threshold warning, cancel, pay, exact backup and reload with two receipt counters'
