#!/usr/bin/env python3
"""Paired Corsair sensitivity analysis. Only the order to skip purchases changes."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import csv
import math
import os
from statistics import mean,stdev
import subprocess

from balance_057 import TIDES
from mana_rates import names

POLICIES=['常规购买','保留 10 金','保留 14 金','仅保海险','海险 10 舰队 14','第 20 站起保留 10']


def read(file):
    with file.open(encoding='utf8') as source:
        return [{k:int(v) for k,v in row.items()} for row in csv.DictReader(source)]


def one(case,a):
    tide,route,b,policy=case
    stem=f'{tide}-{route}-live-{b}'
    original=a.base/'raw'/(stem+'.csv')
    base=read(original)
    path=a.folder/f'{stem}-{policy}.csv'
    n=len(base)
    first=base[0]['seed']
    if not a.read:
        env={k:v for k,v in os.environ.items() if not k.startswith('MH_')}
        env.update(MH_PRE_TASKS='1',MH_SHOP_FLOOR=str(policy),MH_LOG_AUDIT='1',MH_MANA_AUDIT='1',MH_NAV_AUDIT='1',MH_PORT_LEVEL='2',
                   MH_COURSE='-1',MH_SEAS=route,MH_TRIALS='0',MH_LOOT='16,0')
        cmd=[a.exe,n,14,'--pool',tide,b//2,first,b%2,6,120,'--tuning','WWW']
        data=subprocess.run(list(map(str,cmd)),env=env,capture_output=True)
        if data.returncode or data.stderr:raise RuntimeError((case,data.stderr[-420:]))
        path.write_bytes(data.stdout)
    if not policy:assert path.read_bytes()==original.read_bytes()
    rows=read(path)
    assert len(rows)==n
    for i,(r,old) in enumerate(zip(rows,base)):
        assert (r['seed'],r['captain'],r['mode'],r['edition'],r['tide'])==(first+i,b//2,b%2,57,tide)
        assert r['orders']==0 and r['longest']<=14
        assert all(r[k]==old[k] for k in ('course','supply','refit','policy','orders'))
        if r['win']:assert r['elites']==sum(map(int,route)) and r['last']==30 and r['hp']
    wins=sum(x['win'] for x in rows)
    diff=[100*(r['win']-x['win']) for r,x in zip(rows,base)]
    better,worse=diff.count(100),diff.count(-100)
    delta=mean(diff)
    width=1.96*stdev(diff)/math.sqrt(n)
    assert wins==sum(x['win'] for x in base)+better-worse
    result=dict(tide=TIDES[tide],route=route,branch=b,name=names[b],policy=policy,selection=POLICIES[policy],
                first=first,n=n,wins=wins,rate=round(100*wins/n,2),won_after_loss=better,lost_after_win=worse,
                diff=round(delta,2),low=round(delta-width,2),high=round(delta+width,2))
    for key in ('gold','paid','gear','crew','personal','turns'):
        result[key]=round(mean(r[key] for r in rows),2)
    for k in ('10','20','29'):
        subset=[r for r in rows if r['last']>int(k)]
        result['reach'+k]=len(subset)
        result['owned'+k]=round(mean(r['owned'+k] for r in subset),2) if subset else ''
    return result


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('base',type=Path)
    p.add_argument('folder',type=Path)
    p.add_argument('--exe',type=Path,default=Path('build/long-study'))
    p.add_argument('--jobs',type=int,default=4)
    p.add_argument('--read',action='store_true')
    a=p.parse_args()
    a.folder.mkdir(exist_ok=True,parents=True)
    assert 1<=a.jobs<=20
    jobs=[(tide,path,b,i) for tide in (2,1) for path in ('555','532') for b in (5,4) for i in range(len(POLICIES))]
    table=[]
    with ThreadPoolExecutor(max_workers=a.jobs) as pool:
        for i,row in enumerate(pool.map(lambda x:one(x,a),jobs)):
            table.append(row)
            if (i+1)%6==0:print(row['tide'],row['route'],row['name'],*[r['rate'] for r in table[-6:]],flush=True)
    with (a.folder/'summary.csv').open('w',encoding='utf8',newline='') as f:
        w=csv.DictWriter(f,fieldnames=table[0].keys(),lineterminator='\n')
        w.writeheader()
        w.writerows(table)
    print('PASS',sum(r['n'] for r in table if r['policy']),'alternatives and',
          sum(r['n'] for r in table if not r['policy']),'identical controls')


if __name__=='__main__':
    main()
