#!/usr/bin/env python3
"""Separate the three coins from the squall upgrade in two economic controls.

CCC (cannon) and CCW (ward plus 3 gold) are legal choices from tuning.py.
The other two arms change only the three coins in the research process.
"""
import argparse
import csv
import os
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from math import sqrt
from pathlib import Path
from statistics import stdev
import subprocess
from mana_rates import names
from trial_rates import tides

def main():
    arg=argparse.ArgumentParser(description=__doc__)
    arg.add_argument('folder',type=Path)
    arg.add_argument('--exe',type=Path,default=Path('build/long-study'))
    arg.add_argument('--jobs',type=int,default=4)
    arg.add_argument('--read',action='store_true')
    arg.add_argument('--simulate',action='store_true')
    a=arg.parse_args()
    base=a.folder/'raw'
    assert base.is_dir() and not (a.read and a.simulate)
    env={k:v for k,v in os.environ.items() if not k.startswith('MH_')}
    env.update(MH_PRE_HEIRLOOMS='1',MH_LOG_AUDIT='1',MH_NAV_AUDIT='1',MH_MANA_AUDIT='1',MH_PORT_LEVEL='2',MH_COURSE='-1')
    controls=['ward-only','cannon-with-coins']
    labels={'CCC':'炮','CCW':'盾加3金',controls[0]:'盾无金（假设）',controls[1]:'炮加3金（假设）'}
    def run(job):
        t,p,b=job
        path=base/f'{t}-{p}-{b}.csv'
        cmd=[a.exe,270,14,'--pool',t,b//2,81601,b%2,6,120,'--storm-control',p]
        result=subprocess.run(list(map(str,cmd)),env=env,capture_output=True)
        if result.returncode:raise RuntimeError(f'{cmd}: {result.stderr[-640:]}')
        assert not result.stderr
        path.write_bytes(result.stdout)
    if not a.read:
        with ThreadPoolExecutor(max_workers=a.jobs) as pool:
            for _ in pool.map(run,product((1,2),controls,(2,3,0,1,4,5))):pass
    if a.simulate:
        print('PASS 6,480 counterfactual voyages, awaiting legal outcomes from tuning.py')
        return
    rows={}
    for t,p,b in product((1,2),labels,range(6)):
        with (base/f'{t}-{p}-{b}.csv').open() as f:
            data=[{k:int(v) for k,v in row.items()} for row in csv.DictReader(f)]
        assert len(data)==270
        for j,r in enumerate(data):
            s=81601+j
            assert (r['tide'],r['captain'],r['mode'],r['policy'],r['seed'])==(t,b//2,b%2,5,s)
            assert r['edition']==56 and r['supply']==1+s%3 and r['course']==1+s//3%3
            assert r['longest']<=14 and not r['orders'] and not r['refit']
            assert r['win']==int(bool(r['hp'])) and (not r['win'] or r['elites']==15)
        rows[t,p,b]=[r['win'] for r in data]
    with (a.folder/'storm.csv').open('w',encoding='utf8',newline='') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow('海况,流派,基准,比较项,配对数,基准通关,比较通关,转胜,转败,变化百分点,95%下限,95%上限'.split(','))
        choices=[('CCC','CCW'),('CCC',controls[0]),(controls[0],'CCW'),('CCC',controls[1]),(controls[1],'CCW')]
        for t,b,(l,r) in product((1,2),range(7),choices):
            branches=range(6) if b==6 else [b]
            bySeed=Counter();won=lost=start=end=0
            for i in branches:
                for j,(u,v) in enumerate(zip(rows[t,l,i],rows[t,r,i])):
                    bySeed[j]+=v-u
                    won+=v>u;lost+=v<u;start+=u;end+=v
            n=len(branches)*270
            assert len(bySeed)==270 and end-start==won-lost
            effect=100*(won-lost)/n;width=196*stdev(bySeed.values())*sqrt(270)/n
            out.writerow([tides[t],(names+['合计'])[b],labels[l],labels[r],n,start,end,won,lost,
                          round(effect,2),round(effect-width,2),round(effect+width,2)])
    print('PASS 6,480 real choices and 6,480 simulated controls isolating squall gold')

if __name__=='__main__':main()
