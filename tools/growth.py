#!/usr/bin/env python3
"""Run isolated, deterministic, multi-voyage accounts with the shipping save codec."""
from concurrent.futures import ThreadPoolExecutor
from collections import defaultdict
from itertools import product
from pathlib import Path
from statistics import median,mean
import os
import csv
import argparse
import subprocess


def scenario(job,a):
    vintage,account,style,index=job
    first=a.first+index*6
    file=a.raw / f'{vintage}-{account}-{style}-{first}.csv'
    env={k:v for k,v in os.environ.items() if not k.startswith('MH_')}
    if vintage=='056':env['MH_PRE_HEIRLOOMS']='1'
    env['MH_PRE_TASKS']='1'
    env['MH_MANA_AUDIT']='1'
    if not a.reuse:
        cmd=[a.exe,6,a.length,'--career',first,a.steps,account,style,a.route]
        data=subprocess.run(list(map(str,cmd)),env=env,capture_output=True)
        if data.returncode:raise RuntimeError((cmd,data.stderr[-500:]))
        file.write_bytes(data.stdout)
    with file.open(encoding='utf8') as f:
        rows=[{k:int(v) for k,v in line.items()} for line in csv.DictReader(f)]
    assert len(rows)==a.steps*6
    for j in range(6):
        last=None
        for i,r in enumerate(rows[j*a.steps:(j+1)*a.steps],1):
            assert r['id']==first+j and r['step']==i and r['seed']==3100+70*r['id']+i
            assert r['captain']==(i-1+r['id'])%3 and r['branch']==(i-1+r['id'])%2
            assert r['visits']==i+2*(account=='veteran') and r['recorded']==min(16,i)
            assert r['start']==(last['balance'] if last else 0)
            assert r['rank']==(last['level'] if last else 16*(account=='veteran'))
            assert r['balance']==r['start']-r['rerolls']+r['earned']-r['spent']>=0
            assert r['bonus']==6*(r['sets']-(last['sets'] if last else 0))
            assert r['seals']==r['newSeals']+(last['seals'] if last else 0)
            assert r['bound']==r['newBindings']+(last['bound'] if last else 0)
            assert r['bound']<=r['ready']<=r['seals']//2 and r['sets']<=r['seals']//3
            assert r['conversion']==r['gold']//10
            if vintage=='056':assert not (r['seals'] or r['bonus'] or r['bound'])
            if r['pack']>=7:assert last and last['bound']
            if last:
                for c in ('lessons','level','plans','seals','bound','ready','sets','badges'):
                    assert last[c]<=r[c]
            last=r
    return job[:3],rows


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('raw',type=Path)
    p.add_argument('--exe',type=Path,default=Path('build/long-study'))
    p.add_argument('--accounts',type=int,default=48)
    p.add_argument('--steps',type=int,default=36)
    p.add_argument('--length',type=int,default=14)
    p.add_argument('--first',type=int,default=0)
    p.add_argument('--route',default='532')
    p.add_argument('--jobs',type=int,default=4)
    p.add_argument('--reuse',action='store_true')
    p.add_argument('--out',type=Path)
    a=p.parse_args()
    assert 6<=a.accounts<=996 and a.accounts%6==0 and 0<=a.first<=1000-a.accounts
    assert 1<=a.steps<=60 and 3<=a.length<=20 and a.jobs>=1 and len(a.route)==3
    a.raw.mkdir(exist_ok=True,parents=True)
    groups=defaultdict(list)
    settings=[('057','fresh','tour'),('057','fresh','climb'),('057','veteran','climb'),('056','fresh','tour')]
    work=[(*combo,j) for combo,j in product(settings,range(a.accounts//6))]
    with ThreadPoolExecutor(max_workers=a.jobs) as pool:
        for key,records in pool.map(lambda x:scenario(x,a),work):
            groups[key].extend(records)
            if len(groups[key])==a.accounts*a.steps:print('Loaded',*key,len(groups[key]),flush=True)
    names=['版本','起点','节奏','强敌路线','航次','账号数','通关','建设点满','研习点满','三改装','预领出航',
           '首次解锁及以后','全部解锁','集齐全印','平均已绑定','平均印记数','平均累计结算','平均累计印记奖励',
           '平均累计重抽','平均累计消费','平均余额','余额中位数','余额达到100','余额达到300']
    result=[]
    for (version,account,style),records in groups.items():
        assert len(records)==a.accounts*a.steps
        totals=defaultdict(int)
        for i in range(1,a.steps+1):
            r=[s for s in records if s['step']==i]
            assert len({v['id'] for v in r})==a.accounts
            def num(k,value):return sum(s[k]>=value for s in r)
            for k in ('earned','bonus','rerolls','spent'):
                totals[k]+=sum(s[k] for s in r)
            assert totals['earned']-totals['rerolls']-totals['spent']==sum(s['balance'] for s in r)
            stats=[version,account,style,a.route,i,len(r),num('win',1),num('level',16),num('lessons',9),
                   num('plans',3),num('pack',7),num('bound',1),num('bound',18),num('sets',18),
                   round(mean(s['bound'] for s in r),2),round(mean(s['seals'] for s in r),2),
                   *(round(totals[k]/a.accounts,2) for k in ('earned','bonus','rerolls','spent')),
                   round(mean(s['balance'] for s in r),2),median(s['balance'] for s in r),
                   num('balance',100),num('balance',300)]
            assert len(names)==len(stats)
            result.append(stats)
            if i in (6,12,18,24,36):print(*stats[:5],*stats[7:10],*stats[11:16],stats[-3])
    if a.out:
        with a.out.open('w',encoding='utf-8-sig',newline='') as f:
            w=csv.writer(f);w.writerow(names);w.writerows(result)
    print('PASS',len(groups)*a.accounts,'account paths,',len(groups)*a.steps*a.accounts,'successive settlements and cold reloads')


if __name__=='__main__':
    main()
