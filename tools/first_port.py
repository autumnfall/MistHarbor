#!/usr/bin/env python3
"""Compare inventories on paired departures from the first port, before later attrition."""
import argparse
import csv
from pathlib import Path
from statistics import mean
from mana_rates import rows_from, ratio, names

def inventory(root,group):
    by_key={}
    for first in (12001,23001):
        base=root/f'final-{first}'
        files=list(base.glob(f'packs-{group}-*.csv'))
        assert len(files)==72
        for file in sorted(files):
            runs=rows_from(file.with_name(file.name.replace('packs','runs')))
            expected={(r['seed'],r['captain'],r['mode']):r for r in runs if r['last']>10}
            with file.open() as source:
                for row in csv.reader(source):
                    seed,who,branch,p,hp,gold,shot,*items=map(int,row)
                    key=(seed,who,branch)
                    assert key not in by_key and p==group+1
                    assert len(items)==58 and all(x in (0,1) for x in items)
                    assert sum(items)==expected.pop(key)['owned10']
                    by_key[key]=items+[hp,gold,shot,sum(items)]
            assert not expected
    return by_key

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root',type=Path)
    root=parser.parse_args().root
    a,b=[inventory(root,i) for i in [3,4]]
    paired=sorted(a.keys() & b.keys())
    print('Reached sea two',len(a),len(b),'paired',len(paired))
    with (root/'items.csv').open(encoding='utf8') as f:
        names_gear=[r['name'] for r in csv.DictReader(f)]
    assert len(names_gear)==58
    with (root/'inventory.csv').open('w',encoding='utf8',newline='') as dest:
        w=csv.writer(dest,lineterminator='\n')
        w.writerow(['组别','共同通过第一关','持有或均值','普通组','全开组','差值','普通持有率%','全开持有率%','持有率变化百分点'])
        for i,group in enumerate([*names,'合计']):
            keys=[k for k in paired if i==6 or 2*k[1]+k[2]==i]
            n=len(keys)
            for j,label in enumerate(names_gear+['船体','金币','炮击强化次数','总件数']):
                one,two=[[rows[k][j] for k in keys] for rows in (a,b)]
                if j<58:
                    x,y=sum(one),sum(two)
                    w.writerow([group,n,label,x,y,y-x,ratio(x,n),ratio(y,n),ratio(y-x,n)])
                else:
                    x,y=mean(one),mean(two)
                    w.writerow([group,n,label,round(x,3),round(y,3),round(y-x,3),'','',''])
            if i==6:
                for j in [21,29,31,25,14,18,19,7]:
                    print(names_gear[j],*[ratio(sum(rows[k][j] for k in keys),n) for rows in (a,b)])

if __name__=='__main__':
    main()
