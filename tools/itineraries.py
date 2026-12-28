#!/usr/bin/env python3
"""Test precommitted per-sea elite targets. Each digit selects the first
N opportunities in that sea; the pilot cannot see later rewards or boards.
Only the offline research executable accepts --itinerary.
"""
import argparse
from collections import Counter,defaultdict
from concurrent.futures import ThreadPoolExecutor
import csv
from itertools import product
from math import sqrt
import os
from pathlib import Path
from statistics import mean,stdev
import subprocess
from mana_rates import names

def rate(w,n):
    return round(w*100/n,2) if n else ''

def write(path,cols,rows):
    with path.open('w',encoding='utf8',newline='') as f:
        writer=csv.writer(f,lineterminator='\n')
        writer.writerow(cols.split(','))
        writer.writerows(rows)

def schedule(value):
    if value=='grid':return [''.join(x) for x in product('2345',repeat=3)]
    if value=='full':return [''.join(x) for x in product('12345',repeat=3)]
    options=value.split(',')
    if len(options)!=len(set(options)) or not all(len(x)==3 and set(x)<=set('12345') for x in options):
        raise argparse.ArgumentTypeError('Expected grid, full or a list such as 222,332,555')
    return options

def main():
    arg=argparse.ArgumentParser(description=__doc__)
    arg.add_argument('folder',type=Path)
    arg.add_argument('--exe',type=Path,default=Path('build/long-study'))
    arg.add_argument('--profile',choices=('live','056','055'),default='live')
    arg.add_argument('--routes',type=schedule,default='grid')
    arg.add_argument('--tide',type=int,choices=range(3),default=2)
    arg.add_argument('--length',type=int,default=14)
    arg.add_argument('--visits',type=int,default=120)
    arg.add_argument('--first',type=int,default=85601)
    arg.add_argument('--count',type=int,default=45)
    arg.add_argument('--jobs',type=int,default=4)
    arg.add_argument('--orders',type=int,default=0,choices=range(8))
    arg.add_argument('--trace',action='store_true')
    arg.add_argument('--read',action='store_true')
    a=arg.parse_args()
    assert a.first>0 and 9<=a.count<=5000 and a.count%9==0
    assert 3<=a.length<=20 and 1<=a.visits<=1200
    raw=a.folder/'raw'
    raw.mkdir(parents=True,exist_ok=True)
    env={k:v for k,v in os.environ.items() if not k.startswith('MH_')}
    env.update(MH_LOG_AUDIT='1',MH_MANA_AUDIT='1',MH_NAV_AUDIT='1',MH_PORT_LEVEL='2',
               MH_COURSE='-1',MH_TRIALS=str(a.orders))
    if a.profile=='055':env['MH_PRE_ANCHOR']='1'
    if a.profile=='056':env['MH_PRE_HEIRLOOMS']='1'
    if a.trace:env['MH_FIGHT_TRACE']='1'
    def play(job):
        trip,b=job
        stem='-'.join(map(str,[a.tide,a.first,a.count,a.length,a.visits,a.orders,trip,b]))
        path=raw/(stem+'.csv')
        trace=raw/(stem+'.fights')
        if not a.read:
            cmd=[a.exe,a.count,a.length,'--pool',a.tide,b//2,a.first,b%2,6,a.visits,'--itinerary',trip]
            ret=subprocess.run(list(map(str,cmd)),env=env,capture_output=True)
            if ret.returncode:raise RuntimeError(f'{cmd} failed {ret.returncode}\n{ret.stderr[-750:]}')
            path.write_bytes(ret.stdout)
            if a.trace:trace.write_bytes(ret.stderr)
            else:assert not ret.stderr
        with path.open() as f:
            data=[{k:int(v) for k,v in r.items()} for r in csv.DictReader(f)]
        for j,r in enumerate(data):
            seed=r['seed']
            assert (seed,r['captain'],r['mode'],r['tide'],r['policy'])==(a.first+j,b//2,b%2,a.tide,5)
            assert ('edition' in r)==(a.profile!='055')
            if a.profile!='055':
                assert r['edition']==(57 if a.profile=='live' else 56) and r['turns']*3<=r['cells']<=r['turns']*a.length
                assert r['secured']<=r['anchors'] and r['calmed']<=r['swells']
                assert not r['anchors'] or int(trip[0])>=3 and a.tide and r['last']>=10
            assert r['orders']==a.orders and not r['refit'] and r['supply']==seed%3+1 and r['course']==seed//3%3+1
            assert r['longest']<=a.length and 1<=r['last']<=30
            assert (not r['win'] and not r['hp']) or (r['win'] and r['hp'] and r['last']==30 and
                    r['elites']==sum(map(int,trip)))
        assert len(data)==a.count
        if a.trace:
            fights=Counter()
            with trace.open() as f:
                for row in csv.reader(f):
                    s,hero,mode,policy,stop,node,foe,hp,after,hurt,low,turns,rank,maxhp,gear,life,gold=map(int,row)
                    assert a.first<=s<a.first+a.count and 2*hero+mode==b and policy==5
                    assert 1<=stop<=30 and 0<hp<=maxhp and 0<=after<=maxhp
                    fights[s]+=1
            assert [fights[r['seed']] for r in data]==[r['battles'] for r in data]
        return trip,b,data
    reports=[];index={}
    def summarize(rows):
        n=len(rows)
        def total(key):return sum(r[key] for r in rows)
        def avg(k):return round(mean(r[k] for r in rows),2)
        wins=total('win')
        def reach(d):return [r for r in rows if r['last']>=d]
        def risk(d):
            at=reach(d)
            return rate(sum(r['last']==d and not r['win'] for r in at),len(at))
        def stock(k,d):
            at=reach(d)
            return round(mean(r[k] for r in at),2) if at else ''
        at11,at21,at30=map(lambda d:len(reach(d)),[11,21,30])
        return [n,wins,rate(wins,n),n-at11,at11-at21,at21-at30,at30-wins,*map(risk,(10,19,20,29,30)),
                stock('owned10',11),stock('owned20',21),stock('owned29',30),avg('turns'),
                round(sum(total('loss'+str(i)) for i in (1,2,3))/n,2)]
    with ThreadPoolExecutor(max_workers=a.jobs) as ex:
        for trip,b,rows in ex.map(play,product(a.routes,range(6))):
            index.setdefault(trip,[]).extend(rows)
            reports.append([trip,names[b],*summarize(rows)])
            if b==5:
                line=summarize(index[trip])
                reports.append([trip,'合计',*line])
                print(trip,*line[:7],flush=True)
    write(a.folder/'results.csv','每海强敌数,流派,出航,通关,通关率%,一海沉没,二海沉没,三海途中沉没,终王沉没,10站沉没率%,19站沉没率%,20站沉没率%,29站沉没率%,30站沉没率%,到11站装备,到21站装备,到30站装备,平均回合,平均战损',reports)
    comparisons=[]
    for x,y in product(a.routes,repeat=2):
        if x==y:continue
        diff=defaultdict(int);slopes=Counter();n=len(index[x])
        for u,v in zip(index[x],index[y]):
            assert (u['seed'],u['captain'],u['mode'])==(v['seed'],v['captain'],v['mode'])
            change=v['win']-u['win'];diff[u['seed']]+=change;slopes[change]+=1
        effect=sum(diff.values())*100/n
        assert len(diff)==a.count
        width=stdev(diff.values())*sqrt(a.count)*196/n
        comparisons.append([x,y,n,slopes[1],slopes[-1],round(effect,2),round(effect-width,2),round(effect+width,2)])
    write(a.folder/'pairs.csv','基准,对照,配对数,转胜,转败,变化百分点,95%下限,95%上限',comparisons)
    print(f'PASS {sum(map(len,index.values())):,} simulations with {len(index)} precommitted routes')

if __name__=='__main__':main()
