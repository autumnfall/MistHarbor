#!/usr/bin/env python3
"""Paired 0.5.7 voyage comparisons with the same crew and shop policy.

Never reads save data. Every process starts from a fresh synthetic harbor.
The same seed is shared by all six branches. Summarize paired differences
at seed level so six pilots on one chart do not count as independent maps.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
from dataclasses import dataclass
import math
import os
from pathlib import Path
from statistics import mean, stdev
import subprocess

from mana_rates import names
from station_review import paired

SUPPLIES=('无补给','预支薪金','蓄能瓶','应急浮舱','悬赏状','蓄电池','备件箱')
PRIZES=('3 金','火药','盾板')
TIDES=('平潮','涨潮','黑潮')
BANDS=('1-9','10','11-19','20','21-29','30')


@dataclass(frozen=True)
class Case:
    label:str
    route:str
    tide:int=2
    variant:int=57
    length:int=14
    plan:str='mixed'
    pack:int=-1
    slot:int=-1
    prize:int=-1
    orders:int=0

    def stem(self,branch):
        return f'{self.tide}-{self.route}-{self.label}-{branch}'


def groups(study):
    if study=='sea':
        for tide in (2,1,0):
            for route in ('555','532','222','333','444'):
                yield [Case('live',route,tide),Case('prior',route,tide,56)]
    if study=='choices':
        for route in ('555','532'):
            yield [Case('advance',route,pack=1),Case('bare',route,pack=0),
                   *[Case(f'kit{p}',route,pack=p) for p in range(2,7)],
                   *[Case(f'relic{s}p{p}',route,slot=s,prize=p) for p in (2,0,1) for s in range(3)]]
    if study=='orders':
        for route in ('555','532'):
            yield [Case('regular',route),*[Case(f'trial{k}',route,orders=k) for k in range(1,8)]]
    if study=='pilot':
        for tide in (2,1):
            for route in ('555','532'):
                yield [Case('live',route,tide),Case('short',route,tide,length=10),
                       Case('expert',route,tide,length=20),
                       *[Case(p,route,tide,plan=p) for p in ('CCC','WWW','CCA','WWA')]]
    if study=='navigation':
        for i in '2345':
            for j in '2345':
                yield [Case('live',i+j+k) for k in '2345']


def pct(a,b):
    return round(100*a/b,2) if b else ''


def equipment(root,exe,read):
    path=root/'index.csv'
    if not read:
        path.write_bytes(subprocess.check_output([exe,'--weights']))
    with path.open(encoding='utf8') as file:
        pool=list(csv.DictReader(file))
    slots=[]
    for branch in range(6):
        pieces=[(int(item['id']),item['name']) for item in pool
                if (int(item['id'])-32)//6==branch//2 and int(item['branch'])==branch%2]
        assert len(pieces)==3 and len({p for p,_ in pieces})==3
        slots.append(pieces)
    assert len({piece for trio in slots for piece in trio})==18
    return slots


def simulate(job,args,gear):
    case,b=job
    env={k:v for k,v in os.environ.items() if not k.startswith('MH_')}
    env.update(MH_LOG_AUDIT='1',MH_MANA_AUDIT='1',MH_NAV_AUDIT='1',MH_PORT_LEVEL='2',
               MH_COURSE='-1',MH_SEAS=case.route,MH_TRIALS=str(case.orders))
    if case.variant<=57:env['MH_PRE_TASKS']='1'
    if case.variant==56:env['MH_PRE_HEIRLOOMS']='1'
    if args.ledger:env['MH_STATION_TRACE']='1'
    pack=case.pack
    if case.slot>=0:
        item=gear[b][case.slot][0]
        env.update(MH_HEIRLOOM=str(item),MH_CLAIM=str(case.prize))
        pack=item-32+7
    elif pack>=0:
        env['MH_SUPPLY']=str(pack-3 if pack>3 else pack)
        if pack>3:env['MH_REFITS']=str(1<<(pack-4))
    # Two upgrade preferences in port. At a storm take the visible relic
    # when entering at 16+ hull, otherwise take the preferred upgrade.
    plan=('CCA' if b<2 else 'WWA') if case.plan=='mixed' else case.plan
    if plan[2]=='A':
        env['MH_LOOT']='16,0'
        plan=plan[:2]+plan[1]
    raw=args.folder/'raw'
    path=raw/(case.stem(b)+'.csv')
    trace=path.with_suffix('.stations')
    if not args.read:
        cmd=[args.exe,args.count,case.length,'--pool',case.tide,b//2,args.first,b%2,6,120,'--tuning',plan]
        ret=subprocess.run(list(map(str,cmd)),env=env,capture_output=True)
        if ret.returncode:raise RuntimeError((case,b,ret.returncode,ret.stderr[-550:]))
        if args.ledger:trace.write_bytes(ret.stderr)
        else:assert not ret.stderr
        path.write_bytes(ret.stdout)
    with path.open(encoding='utf8') as file:
        rows=[{k:int(v) for k,v in r.items()} for r in csv.DictReader(file)]
    assert len(rows)==args.count
    for i,r in enumerate(rows):
        seed=args.first+i
        assert (r['seed'],r['captain'],r['mode'],r['policy'],r['variant'])==(seed,b//2,b%2,5,6)
        assert (r['tide'],r['orders'],r['edition'])==(case.tide,case.orders,case.variant)
        assert r['course']==seed//3%3+1 and r['supply']+3*r['refit']==(pack if pack>=0 else seed%3+1)
        assert r['longest']<=case.length and 3*r['turns']<=r['cells']<=case.length*r['turns']
        assert r['secured']<=r['anchors'] and r['calmed']<=r['swells']
        assert not r['anchors'] or (r['last']>=10 and case.route[0]>'2' and case.tide)
        assert bool(r['win'])==bool(r['hp']) and 1<=r['last']<=30
        if r['win']:assert r['last']==30 and r['elites']==sum(map(int,case.route))
        if case.slot>=0:assert r['benefit']==1 and r['personal']>=1
        if case.variant==57:
            assert r['repelled']<=r['raids'] and (not r['raids'] or r['last']==30 and case.tide)
            for n in '123':
                hp,cap=r['hull'+n],r['limit'+n]
                assert (0<hp<=cap<=47 if r['last']>=int(n)*10 else hp==cap==0)
    if args.ledger:
        checks=0
        for r,stops in paired(trace):
            assert r==rows[checks]
            checks+=1
            if case.variant==57:
                for index,s in enumerate(stops[9::10],1):
                    assert s['entry']==r[f'hull{index}'] and s['capacity']==r[f'limit{index}']
        assert checks==len(rows)
    return case,b,rows

def summarize(case,blocks,reference,base,branch,args,gear):
    flat=[r for block in blocks for r in block]
    n=len(flat)
    assert all(len(block)==args.count for block in (*blocks,*base))
    def total(key):
        return sum(r[key] for r in flat)
    def avg(key):
        return round(total(key)/n,2)
    wins=total('win')
    deaths=[0]*6
    for r in flat:
        if not r['win']:
            deaths[2*((r['last']-1)//10)+int(r['last']%10==0)]+=1
    assert sum(deaths)+wins==n
    # One paired difference per map, after averaging the selected pilots.
    differences=[100*sum(x[i]['win']-y[i]['win'] for x,y in zip(blocks,base))/len(blocks)
                 for i in range(args.count)]
    diff=mean(differences)
    margin=1.96*stdev(differences)/math.sqrt(args.count)
    title='六派合计' if branch<0 else names[branch]
    supply=SUPPLIES[case.pack] if case.pack>=0 else '轮换'
    if case.slot>=0:supply='同派专属' if branch<0 else gear[branch][case.slot][1]
    result=dict(case=case.label,version=case.variant,tide=TIDES[case.tide],route=case.route,
                branch=branch,name=title,first=args.first,seeds=args.count,cap=case.length,
                visits=120,orders=case.orders,plan=case.plan,supply=supply,
                slot=case.slot,prize=PRIZES[case.prize] if case.prize>=0 else '',
                n=n,wins=wins,pct=pct(wins,n),
                baseline=reference.route if args.study=='navigation' else reference.label,
                paired_pp=round(diff,2),low_pp=round(diff-margin,2),high_pp=round(diff+margin,2))
    result.update({'sunk_'+k:d for k,d in zip(BANDS,deaths)})
    result.update(turns=avg('turns'),longest=avg('longest'),cells_per_turn=round(total('cells')/total('turns'),3),
                  over10=total('over10'),casts_low=total('low'),casts_mid=total('mid'),casts_high=total('high'),
                  gear=avg('gear'),gold=avg('gold'),paid=avg('paid'),benefit=avg('benefit'),
                  anchors=total('anchors'),secured=total('secured'),swells=total('swells'),calmed=total('calmed'),
                  raids=total('raids') if case.variant==57 else '',repelled=total('repelled') if case.variant==57 else '')
    for sea in '123':
        k='sea'+sea+'_'
        arrived=[r for r in flat if r['last']>=10*int(sea)]
        count=len(arrived)
        result[k+'arrived']=count
        result[k+'cleared']=count-deaths[2*int(sea)-1]
        result[k+'full']=sum(r['hull'+sea]==r['limit'+sea] for r in arrived) if case.variant==57 else ''
        for field in ('hull','limit','boss','loss'):
            reported=case.variant==57 or field in ('boss','loss')
            result[k+field]=round(mean(r[field+sea] for r in arrived),2) if reported and count else ''
    gate=[r for r in flat if r['last']==30]
    result['gear29']=round(mean(r['owned29'] for r in gate),2) if gate else ''
    return result


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('study',choices=['sea','choices','orders','pilot','navigation'])
    parser.add_argument('folder',type=Path)
    parser.add_argument('--exe',type=Path,default=Path('build/long-study'))
    parser.add_argument('--first',type=int,default=96201)
    parser.add_argument('--count',type=int,default=180)
    parser.add_argument('--jobs',type=int,default=5)
    parser.add_argument('--ledger',action='store_true')
    parser.add_argument('--read',action='store_true')
    args=parser.parse_args()
    assert 0<args.first<=100000 and 9<=args.count<=5000 and not args.count%9 and 0<args.jobs<=32
    root=args.folder
    (root/'raw').mkdir(parents=True,exist_ok=True)
    gear=equipment(root,args.exe,args.read)
    panels=list(groups(args.study))
    tasks=[(c,b) for panel in panels for c in panel for b in range(6)]
    assert tasks and len({c.stem(b) for c,b in tasks})==len(tasks)
    report=[]
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        results=pool.map(lambda task:simulate(task,args,gear),tasks)
        for panel in panels:
            for case in panel:
                blocks=[]
                for index in range(6):
                    current,b,rows=next(results)
                    assert current==case and b==index
                    blocks.append(rows)
                if case==panel[0]:base=blocks
                merged=summarize(case,blocks,panel[0],base,-1,args,gear)
                report.append(merged)
                for b in range(6):
                    report.append(summarize(case,[blocks[b]],panel[0],[base[b]],b,args,gear))
                assert sum(r['wins'] for r in report[-6:])==merged['wins']
                print(case.tide,case.route,case.label,merged['pct'],[r['pct'] for r in report[-6:]],flush=True)
        assert next(results,None) is None
    path=root/'summary.csv'
    with path.open('w',encoding='utf8',newline='') as target:
        w=csv.DictWriter(target,fieldnames=report[0],lineterminator='\n')
        w.writeheader()
        w.writerows(report)
    print('PASS',len(tasks)*args.count,'voyages,',len(report)//7,'conditions with 6 branches,',path)


if __name__=='__main__':
    main()
