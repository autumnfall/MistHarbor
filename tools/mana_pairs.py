#!/usr/bin/env python3
"""Compare matching 0.4.9 and 0.5.0 Black Tide voyages, all elites with active purchases."""
import argparse
import csv
from pathlib import Path
from statistics import mean, median
from mana_rates import names, rows_from, ratio

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('old', type=Path, help='0.4.9 published pressure/traces or reference study root')
parser.add_argument('new', type=Path, help='0.5.0 study with cross-{1,5001,30001,35001}/')
parser.add_argument('out', type=Path)
args = parser.parse_args()
starts = (1,5001,30001,35001)

def index(files):
    table={}
    for path in files:
        for r in rows_from(path):
            assert r['policy']==5 and r['tide']==2 and r['variant']==6
            key=(2*r['captain']+r['mode'], r['seed'])
            assert key not in table and r['longest']<=14
            assert not r['win'] or r['elites']==15
            table[key]=r
    assert set(table)=={(b,s) for b in range(6) for n in starts for s in range(n,n+240)}
    return table

traces=[f for label in ('force14','hold-force14') for f in args.old.glob(label+'-*-*.csv')]
old=index(traces if traces else (f for p in ['force14','hold-force14'] for f in (args.old/p).glob('equipped-14-*.csv')))
new=index(f for first in starts for f in (args.new/f'cross-{first}').glob('runs-*.csv'))
assert sum(r['win'] for r in old.values())==3437

def numbers(rows):
    wins=[r for r in rows if r['win']]
    gold=[r['gold'] for r in wins]
    return [len(wins),ratio(len(wins),len(rows)),round(mean(gold),2),median(gold)]

args.out.parent.mkdir(parents=True,exist_ok=True)
with args.out.open('w',encoding='utf8',newline='') as dest:
    w=csv.writer(dest,lineterminator='\n')
    w.writerow('流派,配对数,旧版通关,旧版通关率%,旧版胜局均金,旧版胜局中位金,新版通关,新版通关率%,新版胜局均金,新版胜局中位金,两版都通关,仅旧版通关,仅新版通关,都沉没,双通旧版中位金,双通新版中位金,双通余金差中位数'.split(','))
    for b,build in enumerate(names+['合计']):
        keys=[k for k in old if k[0]==b or b==6]
        both=[k for k in keys if old[k]['win'] and new[k]['win']]
        a=numbers([old[k] for k in keys])
        z=numbers([new[k] for k in keys])
        row=[build,len(keys),*a,*z,len(both),a[0]-len(both),z[0]-len(both),len(keys)-a[0]-z[0]+len(both),
             median(old[k]['gold'] for k in both),median(new[k]['gold'] for k in both),
             median(new[k]['gold']-old[k]['gold'] for k in both)]
        w.writerow(row)
        print(*row)
