#!/usr/bin/env python3
"""Validate MH_STATION_TRACE against --pool, then group hull flows by sea."""
import argparse
import csv
from collections import Counter, defaultdict
from itertools import groupby
from pathlib import Path


def rows(path):
    with path.open(encoding='utf8') as source:
        for line in csv.DictReader(source):
            assert None not in line
            yield {key:int(value) for key,value in line.items()}


def paired(file):
    report=iter(rows(file.with_suffix('.csv')))
    for seed, stream in groupby(rows(file),key=lambda x:x['seed']):
        r=next(report)
        stops=list(stream)
        assert seed==r['seed'] and len(stops)==r['last']
        assert all(r['captain']==s['hero'] and r['mode']==s['branch'] and r['policy']==s['policy']==5 for s in stops)
        assert [s['stop'] for s in stops]==list(range(1,r['last']+1))
        assert all((a['hp'],a['maximum'],a['purse'])==(b['entry'],b['capacity'],b['gold'])
                   for a,b in zip(stops,stops[1:]))
        assert all(stops[-1][x]==r[y] for x,y in [('hp','hp'),('purse','gold'),('win','win')])
        for a,b in [('paid','paid'),('turns','turns'),('links','cells'),('crabs','slain')]:
            assert sum(s[a] for s in stops)==r[b], (seed,a,b)
        assert sum(s['casts'] for s in stops)==sum(r[k] for k in ('low','mid','high'))
        for sea in range(3):
            leg=stops[10*sea:10*sea+10]
            assert sum(s['lost'] for s in leg)==r['loss'+str(sea+1)]
            assert sum(s['lost'] for s in leg if s['stop']%10==0)==r['boss'+str(sea+1)]
        for s in stops:
            assert s['hp']==s['entry']-s['lost']-s['price']+sum(s[k] for k in
                ('revive','healed','base','cook','planks','market','camp','shore','growth'))
            assert s['incoming']==s['blocked']+s['buoy']+s['gross']
            assert s['lost']<=s['gross'] and s['growth']==s['maximum']-s['capacity']
            assert s['healed']+s['overflow']==sum(s[k] for k in
                ('tools','medic','scarab','cartographer','lamp','engineer','glass','spares'))
        yield r,stops
    assert next(report,None) is None


def analyze(paths):
    result=defaultdict(Counter)
    n=locations=0
    for path in paths:
        for r,stops in paired(path):
            n+=1
            locations+=len(stops)
            for sea in range(3):
                leg=stops[10*sea:10*sea+10]
                if not leg:continue
                travel=leg[:9]
                c=result[sea+1]
                c['reach']+=1
                c['start']+=leg[0]['entry']
                for s in travel:
                    t='elite' if s['node']==5 else 'ordinary' if s['turns'] else 'event'
                    c[t]+=1
                    c[t+'Lost']+=s['lost']
                    c[t+'Died']+=not s['hp']
                    c[t+'Clean']+=s['lost']==0
                    c[t+'Retained']+=s['hp']>=s['entry']
                    for k in ('incoming','blocked','buoy','lost','revive','healed','overflow','reused','tools','medic',
                              'scarab','cartographer','lamp','engineer','glass','spares','base','cook','unused',
                              'planks','market','shore','price','growth','turns'):
                        c[k]+=s[k]
                    if s['node']==4:
                        c['dock']+=1
                        c['dockRepair']+=s['shore']
                        c['fullDock']+=s['hp']==s['maximum']
                if len(leg)<10:continue
                gate=leg[-1]
                c['arrived']+=1
                c['entry']+=gate['entry']
                c['capacity']+=gate['capacity']
                c['full']+=gate['entry']==gate['capacity']
                c['near']+=gate['entry']>=gate['capacity']-3
                c['dead']+=not gate['hp']
                c['atGateLost']+=gate['lost']
                c['gateHeal']+=gate['healed']
                c['bossTurns']+=gate['turns']
                c['gateBonus']+=gate['bonus']
                c['camp']+=gate['camp']
                c['dockIn9']+=travel[-1]['node']==4
                c['deficit9']+=travel[-1]['capacity']-travel[-1]['entry']
                c['sail']+=gate['hp']
    assert result[1]['reach']==n>0
    return n,locations,result


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('--out',type=Path)
    opts=p.parse_args()
    groups=defaultdict(list)
    for path in sorted(opts.folder.glob('*.stations')):
        groups[path.stem.rsplit('-',1)[0]].append(path)
    assert groups
    n=locations=0
    data=[]
    for group,paths in sorted(groups.items()):
        runs,count,seas=analyze(paths)
        n+=runs
        locations+=count
        for i,c in seas.items():
            data.append(dict(group=group,sea=i,**c))
            a=max(1,c['arrived'])
            print(f"{group} {i}  {c['reach']}→{c['arrived']}→{c['arrived']-c['dead']}  "
                  f"mean {c['entry']/a:.1f}/{c['capacity']/a:.1f} full {c['full']/a:.1%}  "
                  f"loss {c['lost']/c['reach']:.1f} repairs "
                  f"{c['healed']/c['reach']:.1f}+{(c['base']+c['cook'])/c['reach']:.1f}+"
                  f"{(c['planks']+c['market']+c['shore'])/c['reach']:.1f}")
    if opts.out:
        fields=dict.fromkeys(k for row in data for k in row)
        with opts.out.open('w',encoding='utf8',newline='') as out:
            w=csv.DictWriter(out,fieldnames=list(fields),restval=0)
            w.writeheader()
            w.writerows(data)
    print('PASS',n,'voyages,',locations,'stations, hull conservation and exact journal totals')


if __name__=='__main__':
    main()
