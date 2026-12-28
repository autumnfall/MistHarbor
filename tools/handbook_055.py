#!/usr/bin/env python3
"""Bind the 0.5.5 and 0.5.6 handbook to verified, aggregate synthetic cohorts only."""
import argparse
import csv
import json
from pathlib import Path
from itertools import product
import re
from mana_rates import names
from trial_rates import packs, tides, trial

docs = Path(__file__).resolve().parents[1]/'docs'
book = docs/'captains.html'

def itinerary(folder,file,n,codes,edition):
    with (folder/f'v{edition}-{file}.csv').open(encoding='utf8') as stream:
        head,*rows=csv.reader(stream)
    assert len(rows)==7*len(codes) and head[1:4]==['流派','出航','通关']
    result={}
    for i,code in enumerate(codes):
        batch=rows[i*7:i*7+7]
        assert [r[:2] for r in batch]==[[code,name] for name in names+['合计']]
        for r in batch:
            count=int(r[2])
            assert count==n*(6 if r[1]=='合计' else 1)
            assert count==sum(int(r[j]) for j in (3,5,6,7,8))
            assert float(r[4])==round(100*int(r[3])/count,2)
        for j in (2,3,5,6,7,8):
            assert sum(int(r[j]) for r in batch[:6])==int(batch[-1][j])
        result[code]=[int(batch[-1][j]) for j in (3,5,6,7,8)]
    return result

def source(folder,edition='055'):
    """Rows contain labels and live counts, never raw seeds or player records."""
    groups = {}
    for kind,size in [('routes',33), ('orders',24), ('packs',12)]:
        with (folder/f'v{edition}-{kind}.csv').open(encoding='utf8') as stream:
            head,*rows=csv.reader(stream)
        assert head[:10]==['海况','每海强敌数0为混合','单笔上限','路线','试炼','补给','流派','局数','通关','通关率%']
        assert len(rows)==7*size
        for row in rows:
            assert len(row)==25
            sea,limit,cap,mode,order,pack,name=row[:7]
            assert mode in ['混合','主动配装','未带战术','只追同派','零建设']
            key=(kind,tides.index(sea),int(limit),int(cap),mode,[trial(i) for i in range(8)].index(order),(packs+['无']).index(pack))
            block=groups.setdefault(key,[])
            assert name==(names+['合计'])[len(block)]
            n,w=map(int,row[7:9])
            assert n>=90 and 0<=w<=n and float(row[9])==round(w*100/n,2)
            block.append([n,w])
    assert len(groups)==69 and sum(b[-1][0] for b in groups.values())==118800
    for key,rows in groups.items():
        assert len(rows)==7 and [sum(c) for c in zip(*rows[:6])]==rows[-1],key
    points=[]
    with (folder/f'v{edition}-attrition.csv').open(encoding='utf8') as f:
        curve=list(csv.reader(f))[1:]
    assert len(curve)==360
    for i,sea in enumerate(tides):
        for limit in range(2,6):
            arrivals=[]
            n,w=groups['routes',i,limit,14,'主动配装',0,0][-1]
            for row in curve:
                if row[0]!=sea or int(row[1])!=limit:continue
                day,at,lost=map(int,row[2:5])
                assert at==n and 0<=lost<=n and day==len(arrivals)+1
                arrivals.append(lost)
                n-=lost
            assert n==w and len(arrivals)==30
            points.append(arrivals)
    trips=itinerary(folder,'itineraries',45,[''.join(k) for k in product('2345',repeat=3)],edition)
    hold=itinerary(folder,'hold',180,'222,322,422,522,523,524,525,532,542,552,555,511,212,521'.split(','),edition)
    return dict(trips=trips,hold={k:v[0] for k,v in hold.items()},branch=names+['合计'],pack=packs,orders=[trial(i) for i in range(8)],
                samples=[[*k,v] for k,v in groups.items()],curve=points)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--update',action='store_true')
    parser.add_argument('--data',type=Path,default=docs/'trials')
    parser.add_argument('--book',type=Path,default=book)
    parser.add_argument('--edition',choices=['055','056'],default='055')
    args=parser.parse_args()
    raw=args.book.read_text(encoding='utf8')
    data=source(args.data,args.edition)
    if args.edition=='056':
        before=source(args.data,'055')
        assert list(before['trips'])==list(data['trips']) and list(before['hold'])==list(data['hold'])
        for old,new in zip(before['samples'],data['samples']):
            assert old[:7]==new[:7] and [r[0] for r in old[7]]==[r[0] for r in new[7]]
    config=json.dumps(data,ensure_ascii=False,separators=(',',':'))
    label='const study'+args.edition[1:]+'='
    updated,n=re.subn('^'+label+r'.*?;$', label+config+';', raw,flags=re.M)
    assert n==1
    if args.update:args.book.write_text(updated,encoding='utf8')
    elif raw!=updated:raise SystemExit(f'Run python3 tools/handbook_055.py --edition {args.edition} --update with the verified summary files.')
    print(f'PASS 118,800 simulated voyages, plus 32,400 for route selection, 6 branches and 360 stops in the {".".join(args.edition)} handbook')

if __name__=='__main__':
    main()
