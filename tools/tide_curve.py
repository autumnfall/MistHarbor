#!/usr/bin/env python3
"""Validate both 10,800-voyage cohorts and summarize High Tide fight and hull traces."""
import argparse
from collections import Counter, defaultdict
import csv
from pathlib import Path

from mana_rates import names, ratio, rows_from

firsts = (12001,23001)
policies = ['随机','补货','避险']

def read(root,label):
    voyages = {}
    data = defaultdict(Counter)
    for first in firsts:
        base = root / f'{label}-{first}'
        for file in sorted(base.glob('runs-1-*.csv')):
            index = {}
            for r in rows_from(file):
                key = r['seed'], r['captain'], r['mode'], r['policy']
                assert first <= key[0] < first+300 and key not in voyages
                assert r['tide']==1 and r['variant']==4 and r['policy'] in range(3)
                assert not r['over14'] and 3 <= r['longest'] <= 14
                voyages[key] = r
                index[key] = [0,0,0,0]
            path = file.with_name(file.name.replace('runs-','fights-'))
            with path.open() as f:
                for row in csv.reader(f):
                    (seed,who,branch,policy,station,node,foe,hp,after,gross,low,turns,
                     shot,maximum,gear,life,gold) = map(int,row)
                    key = seed,who,branch,policy
                    t = index[key]
                    assert t[0]<station<=30 and hp>0 and not t[3]
                    assert after or low
                    t[0]=station
                    t[1]+=1
                    t[2]+=turns
                    t[3]=not after
                    for group in ('合计', names[2*who+branch], policies[policy]):
                        c = data[group,station]
                        c['n']+=1
                        c['lost']+=not after
                        c['entry']+=hp
                        c['exit']+=after
                        c['gross']+=gross
                        c['low']+=low
                        c['turns']+=turns
                        c['elite']+=node==5
                        c['shot']+=shot
                        c['eliteLost']+=node==5 and not after
            for k, line in index.items():
                r = voyages[k]
                assert line==[r['last'],r['battles'],r['turns'],1-r['win']], (k,line)
    assert len(voyages)==10800
    return voyages,data

def summarize(root,current):
    results = []
    with (root/'high-stops.csv').open('w',encoding='utf8',newline='') as f:
        writer = csv.writer(f,lineterminator='\n')
        writer.writerow(['版本','分组','站','到达','战斗','强敌','沉没','强敌沉没','到达后沉没率%','交战沉没率%',
                         '战中低至8血或以下','平均入战血量','平均战后血量','平均实伤','平均回合','平均炮击强化'])
        for label,release in [('old','0.5.0'),('final',current)]:
            voyages,data = read(root,label)
            results.append(voyages)
            for group in ['合计',*names,*policies]:
                n = {'合计':10800}.get(group, 1800 if group in names else 3600)
                for station in range(1,31):
                    c = data[group,station]
                    assert c['lost']<=c['n']<=n
                    if station%10==0:assert c['n']==n
                    def average(k):
                        return round(c[k]/c['n'],3) if c['n'] else ''
                    writer.writerow([release,group,station,n,c['n'],c['elite'],c['lost'],c['eliteLost'],
                                     ratio(c['lost'],n),ratio(c['lost'],c['n']) if c['n'] else '',c['low'],
                                     *[average(k) for k in ['entry','exit','gross','turns','shot']]])
                    n-=c['lost']
                if group=='合计':
                    assert n==sum(x['win'] for x in voyages.values())
                    print(release, n, 'wins, losses by stage', [
                        sum(data[group,s]['lost'] for s in range(a,b+1)) for a,b in [(1,10),(11,19),(20,20),(21,29),(30,30)]])
    before,after = results
    assert before.keys()==after.keys()
    with (root/'high-pairs.csv').open('w',encoding='utf8',newline='') as f:
        writer=csv.writer(f,lineterminator='\n')
        writer.writerow(['分组','出航','原版通关','新版通关','均过','转胜','转败','均败','原版%','新版%','变化百分点'])
        for group in ['合计',*names,*policies,'首批','复测']:
            seen=Counter()
            for k,a in before.items():
                seed,who,mode,p=k
                if group in ('合计',names[2*who+mode],policies[p],'首批' if seed<firsts[1] else '复测'):
                    seen[a['win'],after[k]['win']]+=1
            n=sum(seen.values())
            both,up,down,none=[seen[k]for k in [(1,1),(0,1),(1,0),(0,0)]]
            writer.writerow([group,n,both+down,both+up,both,up,down,none,
                             ratio(both+down,n),ratio(both+up,n),ratio(up-down,n)])

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root',type=Path)
    parser.add_argument('--release',choices=['0.5.1','0.5.2'],default='0.5.2')
    args=parser.parse_args()
    summarize(args.root,args.release)
