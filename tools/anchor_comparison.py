#!/usr/bin/env python3
"""Compare 0.5.5 and 0.5.6 with identical synthetic starts on each fixed route.

Reads only the independent 180-seed cohorts from verify_routes_055.sh and
verify_routes_056.sh. Exports aggregate counts and confidence intervals.
"""
import argparse
from collections import defaultdict
import csv
from math import sqrt
from pathlib import Path
from statistics import mean,stdev
from mana_rates import names

trips='222,322,422,522,523,524,525,532,542,552,555,511,212,521'.split(',')
def rate(x,n):
    return round(100*x/n,2) if n else ''
def avg(a):
    return round(mean(a),2) if a else ''

def read(folder,code,b,extended):
    stem=folder/'hold'/'raw'/f'2-86101-180-14-120-0-{code}-{b}'
    with stem.with_suffix('.csv').open() as f:
        rows=[{k:int(v) for k,v in row.items()} for row in csv.DictReader(f)]
    first={}
    with stem.with_suffix('.fights').open() as f:
        for line in csv.reader(f):
            s,hero,branch,policy,day,node,foe,hp,after,hurt,low,turns,level,cap,gear,life,gold=map(int,line)
            if day!=10:continue
            assert s not in first and foe==3 and (hero*2+branch)==b and policy==5
            first[s]=(hp,turns,after)
    assert len(rows)==180
    for j,r in enumerate(rows):
        s=r['seed']
        assert s==86101+j and r['tide']==2 and r['captain']*2+r['mode']==b and r['policy']==5
        assert not r['orders'] and not r['refit'] and r['supply']==1+s%3 and r['course']==1+s//3%3
        assert ('edition' in r)==extended and (s in first)==(r['last']>=10)
        if extended:
            assert r['edition']==56 and r['secured']<=r['anchors']
            assert r['calmed']<=r['swells'] and (code[0]>'2' or not r['anchors'])
        if s in first:
            r['entry'],r['gateTurns'],r['leave']=first[s]
            assert (r['leave']==0)==(r['last']==10)
    return rows

def compare(code,name,old,new):
    n=len(new)
    changes=defaultdict(int)
    gain=loss=0
    for a,b in zip(old,new):
        assert [a[k] for k in ('seed','captain','mode','supply','course')]==[b[k] for k in ('seed','captain','mode','supply','course')]
        diff=b['win']-a['win']
        changes[a['seed']]+=diff
        gain+=diff>0;loss+=diff<0
    assert len(changes)==180
    diff=100*(gain-loss)/n
    width=196*stdev(changes.values())*sqrt(len(changes))/n
    wins=lambda rows:sum(r['win'] for r in rows)
    assert wins(new)-wins(old)==gain-loss
    oldgate=[r for r in old if 'entry' in r]
    newgate=[r for r in new if 'entry' in r]
    def total(key):return sum(r[key] for r in new)
    def bossAvg(key):return [avg([r[key] for r in group]) for group in (oldgate,newgate)]
    return [code,name,n,wins(old),wins(new),rate(wins(old),n),rate(wins(new),n),gain,loss,round(diff,2),
        round(diff-width,2),round(diff+width,2),len(newgate),sum(r['last']==10 for r in newgate),
        *bossAvg('entry'),*bossAvg('gateTurns'),*bossAvg('boss1'),
        total('anchors'),total('secured'),rate(total('secured'),total('anchors')),
        total('swells'),total('calmed'),rate(total('calmed'),total('swells')),
        round(total('cells')/total('turns'),2),round(total('slain')/n,2)]

def main():
    a=argparse.ArgumentParser(description=__doc__)
    a.add_argument('old',type=Path);a.add_argument('new',type=Path)
    a.add_argument('--output',type=Path)
    args=a.parse_args()
    header='每海强敌数,流派,配对局数,旧通关,新通关,旧通关率%,新通关率%,转胜,转败,变化百分点,95%下限,95%上限,新版抵达首领一,首领一沉没,旧入战船体,新入战船体,旧首领一回合,新首领一回合,旧首领一战损,新首领一战损,落锚,化解,解锚率%,涌潮,打断,退潮率%,每回合连格,平均破蟹'.split(',')
    path=args.output or args.new/'anchor-comparison.csv'
    with path.open('w',encoding='utf8',newline='') as f:
        out=csv.writer(f,lineterminator='\n');out.writerow(header)
        for code in trips:
            old=[];new=[]
            for b,name in enumerate(names):
                a=read(args.old,code,b,False);z=read(args.new,code,b,True)
                out.writerow(compare(code,name,a,z))
                old.extend(a);new.extend(z)
            total=compare(code,'合计',old,new)
            assert len(total)==len(header) and total[2]==1080
            out.writerow(total)
    print('PASS 15,120 paired starts, 98 groups, first guardian damage, actual anchor and swell responses')

if __name__=='__main__':main()
