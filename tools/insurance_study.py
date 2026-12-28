#!/usr/bin/env python3
"""Retain gold after acquiring Insurance. Compare actual matches, leaving repairs and play unchanged."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
from itertools import product
import os
from pathlib import Path
import subprocess

from mana_rates import names,ratio,rows_from

cases=[(10,20,1),(10,20,0),(10,1,1),(14,20,1),(10,1,0)]
firsts=[12001,23001]

def simulate(root,jobs):
    target=root/'reserve'
    target.mkdir(parents=True,exist_ok=True)
    def run(job):
        (keep,day,branch),first,offset=job
        cmd=['build/long-study','30','14','--pool','1','2',str(first+offset),str(branch),'4','120']
        env={**os.environ,'MH_MANA_AUDIT':'1','MH_INSURANCE_STUDY':f'{keep},{day}'}
        buf=subprocess.check_output(cmd,env=env)
        assert buf.count(b'\n')==91
        (target/f'{keep}-{day}-{branch}-{first+offset}.csv').write_bytes(buf)
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        list(pool.map(run,product(cases,firsts,range(0,300,30))))

def collect(files,branch):
    index={}
    for f in files:
        for r in rows_from(f):
            assert (r['captain'],r['mode'],r['tide'],r['variant'])==(2,branch,1,4)
            assert 3<=r['longest']<=14 and not r['over14']
            k=r['seed'],r['policy']
            assert k not in index
            index[k]=r
    assert len(index)==1800
    return index

def summarize(root):
    with (root/'insurance.csv').open('w',encoding='utf8',newline='') as out:
        w=csv.writer(out,lineterminator='\n')
        w.writerow(['流派','持海险后预留金币','起始站','路线','出航','原通关','留金通关','转胜','转败','原通关率%','留金通关率%','变化百分点','首批胜','复测胜'])
        for keep,day,branch in cases:
            before=collect((p for first in firsts for p in
                            (root/f'final-{first}').glob(f'runs-1-{4+branch}-*.csv')),branch)
            after=collect((root/'reserve').glob(f'{keep}-{day}-{branch}-*.csv'),branch)
            assert before.keys()==after.keys()
            if day==20:
                assert all(after[k]==v for k,v in before.items() if v['last']<=20)
            for p,label in enumerate(['随机','补货','避险','合计']):
                keys=[k for k in before if p==3 or k[1]==p]
                n=len(keys)
                a,b=[sum(rows[k]['win'] for k in keys) for rows in (before,after)]
                up=sum(after[k]['win'] and not before[k]['win'] for k in keys)
                down=sum(before[k]['win'] and not after[k]['win'] for k in keys)
                assert up-down==b-a
                row=[names[4+branch],keep,day,label,n,a,b,up,down,ratio(a,n),ratio(b,n),ratio(b-a,n),
                     *[sum(after[k]['win'] for k in keys if first<=k[0]<first+300) for first in firsts]]
                w.writerow(row)
                if p==3:print(*row)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root',type=Path)
    parser.add_argument('--jobs',type=int,default=7)
    parser.add_argument('--read',action='store_true')
    args=parser.parse_args()
    if not args.read:
        simulate(args.root,args.jobs)
    summarize(args.root)
