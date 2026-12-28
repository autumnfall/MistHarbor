#!/usr/bin/env python3
"""Replay the eight cannon/ward policies on paired 0.5.6 all-elite starts.
Bits are decisions at port 1, port 2 and every squall, always fixed in advance.
"""
import argparse
import csv
import os
import subprocess
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from math import sqrt
from pathlib import Path
from statistics import mean,stdev
from mana_rates import names
from trial_rates import tides

plans=[''.join(chars) for chars in product('CW',repeat=3)]
def pct(w,n):
    return round(100*w/n,2) if n else ''

def main():
    arg=argparse.ArgumentParser(description=__doc__)
    arg.add_argument('root',type=Path)
    arg.add_argument('--exe',type=Path,default=Path('build/long-study'))
    arg.add_argument('--first',type=int,default=81601)
    arg.add_argument('--count',type=int,default=270)
    arg.add_argument('--jobs',type=int,default=4)
    arg.add_argument('--main',type=Path,help='compare all CCC rows to the release sweep')
    arg.add_argument('--read',action='store_true')
    args=arg.parse_args()
    assert args.first>0 and args.count%9==0 and 9<=args.count<=5000
    env={k:v for k,v in os.environ.items() if not k.startswith('MH_')}
    env.update(MH_PRE_HEIRLOOMS='1',MH_LOG_AUDIT='1',MH_NAV_AUDIT='1',MH_MANA_AUDIT='1',MH_COURSE='-1',MH_PORT_LEVEL='2')
    raw=args.root/'raw';raw.mkdir(exist_ok=True,parents=True)
    def run(job):
        tide,plan,b=job
        path=raw/f'{tide}-{plan}-{b}.csv'
        fights=raw/f'{tide}-{plan}-{b}.fights'
        if not args.read:
            cmd=[args.exe,args.count,14,'--pool',tide,b//2,args.first,b%2,6,120,'--tuning',plan]
            proc=subprocess.run(list(map(str,cmd)),env={**env,'MH_FIGHT_TRACE':'1'},capture_output=True)
            if proc.returncode:raise RuntimeError(f'{cmd}: {proc.stderr[-700:]}')
            path.write_bytes(proc.stdout);fights.write_bytes(proc.stderr)
        with path.open() as f:
            rows=[{k:int(v) for k,v in row.items()} for row in csv.DictReader(f)]
        trace=defaultdict(list)
        with fights.open() as f:
            for line in csv.reader(f):
                data=list(map(int,line));seed,hero,branch,policy,day=data[:5]
                assert 2*hero+branch==b and policy==5 and 1<=day<=30
                trace[seed].append(data)
        reference=[]
        if args.main and plan=='CCC':
            for i in range(0,args.count,30):
                n=min(30,args.count-i)
                with (args.main/f'{tide}-5-14-2-{b}-{args.first+i}-{n}.csv').open() as f:
                    reference.extend({k:int(v) for k,v in row.items()} for row in csv.DictReader(f))
            assert rows==reference
        assert len(rows)==args.count and len(trace)==args.count
        for j,r in enumerate(rows):
            s=r['seed']
            assert r['edition']==56 and r['tide']==tide and 2*r['captain']+r['mode']==b
            assert r['policy']==5 and s==args.first+j and not r['orders'] and not r['refit']
            assert r['supply']==s%3+1 and r['course']==s//3%3+1
            assert len(trace[s])==r['battles'] and r['longest']<=14
            assert r['last']==trace[s][-1][4] and sum(x[11] for x in trace[s])==r['turns']
            assert r['win']==int(bool(r['hp'])) and (not r['win'] or r['elites']==15)
            late=[x for x in trace[s] if x[4]>=21]
            r['late']=len(late);r['lateRounds']=sum(x[11] for x in late)
            r['entry']=late[0][7] if late else 0
            r['lateBoss']=sum(x[11] for x in late if x[4]==30)
        return job,rows
    data={}
    reports=[]
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for (t,p,b),rows in pool.map(run,product((1,2),plans,(2,3,0,1,4,5))):
            data[t,p,b]=rows
            if b==5:
                print(t,p,[sum(r['win'] for r in data[t,p,i]) for i in range(6)],flush=True)
    for t,p,b in product((1,2),plans,range(7)):
        branches=range(6) if b==6 else [b]
        rows=[r for i in branches for r in data[t,p,i]]
        base=[r for i in branches for r in data[t,'CCC',i]]
        n=len(rows);gain=loss=0;d=defaultdict(int)
        for l,r in zip(base,rows):
            assert l['seed']==r['seed']
            delta=r['win']-l['win']
            gain+=delta>0;loss+=delta<0;d[l['seed']]+=delta
        assert len(d)==args.count
        effect=100*(gain-loss)/n
        width=196*stdev(d.values())*sqrt(len(d))/n
        at3=[r for r in rows if r['late']]
        late=sum(r['late'] for r in rows)
        won=sum(r['win'] for r in rows)
        reports.append([tides[t],p,*['炮' if x=='C' else '盾' for x in p],(names+['合计'])[b],
            n,won,pct(won,n),gain,loss,round(effect,2),round(effect-width,2),round(effect+width,2),
            len(at3),round(mean(r['entry'] for r in at3),2) if at3 else '',late,
            round(sum(r['lateRounds'] for r in at3)/late,2) if late else '',
            round(mean(r['loss3'] for r in at3),2) if at3 else '',
            sum(r['last']==30 and not r['win'] for r in rows)])
    with (args.root/'tuning.csv').open('w',encoding='utf8',newline='') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow('海况,方案,初港,次港,风暴,流派,出航,通关,通关率%,转胜,转败,相对全炮变化百分点,95%下限,95%上限,进三海,三海首战入场船体,三海战斗,三海每战回合,进三海后累计战损均值,终王沉没'.split(','))
        out.writerows(reports)
    print(f'PASS {len(data)*args.count:,} voyages, 8 paired port and storm policies, 6 branches in 2 tides')

if __name__=='__main__':main()
