#!/usr/bin/env python3
"""Evaluate all six builds with full meta, live shops and optional same-turn casts."""
import argparse, csv, hashlib, os, subprocess
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from statistics import mean, median
from collections import Counter

names=['重炮压制','破蟹连射','盾壁反击','盾炮轮转','赏金火力','财富积累']
cols=['平潮','涨潮','黑潮','黑潮全强敌','黑潮全强敌配装']
def ratio(num,den):
    return round(100*num/max(den,1),2)
def rows_from(path):
    with path.open(encoding='utf8') as src:
        return [{k:int(v) for k,v in row.items()} for row in csv.DictReader(src)]
def summarize(paths,output):
    groups={}
    keys=set()
    for path in paths:
        for row in rows_from(path):
            i=row['tide'] if row['variant']==4 else row['variant']-2
            b=2*row['captain']+row['mode']
            k=i,b,row['seed'],row['policy']
            assert k not in keys,k
            assert 3<=row['longest']<=14 and row['turns']>=row['over10'] and not row['over14']
            assert row['turns']>=row['low']+row['mid']+row['high']>=row['castBattles']
            assert 0<row['battles']<=row['turns'] and 0<=row['castBattles']<=row['battles']
            assert not row['win'] or (row['last']==30 and row['hp']>0 and row.get('elites',15)==15)
            assert (row['gold']>=0 and (row['win'] or row['hp']==0))
            keys.add(k)
            for j in [b,6]:
                groups.setdefault((i,j),[]).append(row)
    with output.open('w',encoding='utf8',newline='') as dest:
        w=csv.writer(dest,lineterminator='\n')
        w.writerow('难度,流派,出航,通关,通关率%,过一关,过二关,到终战,战斗,施法战斗,施法战占比%,低档,中档,高档,总回合,超过10格,达14格航程,通关余金均值,通关余金中位,通关港口购入均值,通关商船购入均值,同派三件出航,通关余血均值'.split(','))
        for (i,j),rows in sorted(groups.items()):
            win=[r for r in rows if r['win']]
            n=len(rows)
            def total(k):return sum(r[k] for r in rows)
            def avg(k):return round(mean(r[k] for r in win),2) if win else ''
            def after(station):return sum(r['last']>station for r in rows)
            line=[cols[i],(names+['合计'])[j],n,len(win),ratio(len(win),n),after(10),after(20),after(29),total('battles'),
                  total('castBattles'),ratio(total('castBattles'),total('battles')),total('low'),total('mid'),total('high'),
                  total('turns'),total('over10'),sum(r['longest']==14 for r in rows),avg('gold'),
                  median(r['gold'] for r in win) if win else '',avg('bought'),avg('markets'),sum(r['third']>0 for r in rows),avg('hp')]
            w.writerow(line)
            print(cols[i],line[1],line[4],line[10:14],line[17:21],Counter(r['last'] for r in rows if not r['win']).most_common(4))
    return len(keys)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('out',type=Path)
    p.add_argument('first',type=int,nargs='?',default=1001)
    p.add_argument('seeds',type=int,nargs='?',default=60)
    p.add_argument('stress',type=int,nargs='?',default=100)
    p.add_argument('--black',type=int)
    p.add_argument('--trace-high',action='store_true',help='Save per-fight High Tide data for tide_curve.py')
    p.add_argument('--trace-pack',action='store_true',help='Save first-port inventories for all-elite pilots')
    p.add_argument('--jobs',type=int,default=7)
    p.add_argument('--exe',type=Path,default=Path('build/long-study'))
    p.add_argument('--read',nargs='+',type=Path)
    p.add_argument('--groups',nargs='+',type=int,default=list(range(5)))
    a=p.parse_args()
    a.out.mkdir(parents=True,exist_ok=True)
    def run(job):
        i,b,start,n=job
        variant=4 if i<3 else i+2
        path=a.out/f'runs-{i}-{b}-{start}.csv'
        cmd=[str(a.exe),str(n),'14','--pool',str(min(i,2)),str(b//2),str(start),str(b%2),str(variant),'120']
        env={**os.environ,'MH_MANA_AUDIT':'1'}
        if (i==1 and a.trace_high) or (i>=3 and a.trace_pack):
            env['MH_FIGHT_TRACE' if i==1 else 'MH_PACK_TRACE']='1'
            kind='fights' if i==1 else 'packs'
            trace=a.out/f'{kind}-{i}-{b}-{start}.csv'
            with trace.open('wb') as output:
                buf=subprocess.check_output(cmd,env=env,stderr=output)
        else:
            buf=subprocess.check_output(cmd,env=env)
        path.write_bytes(buf)
        assert buf.count(b'\n')-1==n*(3 if i<2 else 4 if i==2 else 1)
        return path
    if a.read:
        paths=[f for path in a.read for f in sorted(path.glob('runs-*.csv'))]
    else:
        jobs=[]
        for i,b in product(a.groups,range(6)):
            seeds=a.stress if i>=3 else (a.black or a.seeds) if i==2 else a.seeds
            for offset in range(0,seeds,40):
                jobs.append((i,b,a.first+offset,min(40,seeds-offset)))
        with ThreadPoolExecutor(max_workers=a.jobs) as ex:
            paths=list(ex.map(run,jobs))
    out=a.out/'rates.csv'
    count=summarize(paths,out)
    print(count,hashlib.sha256(out.read_bytes()).hexdigest())
if __name__=='__main__':main()
