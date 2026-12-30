#!/usr/bin/env python3
"""Paired full-voyage trials for 0.5.9. Rerun using --read to audit raw games."""
import argparse
import csv
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from math import sqrt
import os
from pathlib import Path
from statistics import mean, stdev
import subprocess

from banners_058 import PROFILES, TIDES, ROUTES
from mana_rates import names

# (start, number of independently numbered charts, path cap, tides, routes,
#  provisioning policy, experimental arms). One chart is shared by six builds.
SERIES = {
    'routes': (99451, 324, 14, (2, 1, 0), ROUTES, ('rotate', 'fixed'), ('v58', 'v59')),
    'long': (98761, 180, 20, (2, 1, 0), ROUTES, ('rotate', 'fixed'), ('v58', 'v59')),
    'supply': (82081, 270, 14, (2, 1), ROUTES, ('open',), ('pay','none','flask','buoy','bounty','battery','spares')),
    'cargo': (83431, 270, 14, (2, 1), ROUTES, ('carry',), ('gold','powder','shields')),
    'curve': (84781, 216, 14, (2, 1), ('532','533','534','535','555'), ('rotate','fixed'), ('v59',)),
    'first6': (86311, 216, 6, (0,), ROUTES, ('port',), ('empty','grown')),
    'first7': (86311, 216, 7, (0,), ROUTES, ('port',), ('empty','grown')),
    'first8': (86311, 216, 8, (0,), ROUTES, ('port',), ('empty','grown')),
    'first10': (86311, 216, 10, (0,), ROUTES, ('port',), ('empty','grown')),
    'first14': (86311, 216, 14, (0,), ROUTES, ('port',), ('empty','grown')),
    'flags': (99451, 324, 14, (2, 1), ROUTES, ('rotate','fixed'), ('v59','444','555','666')),
}
PACK = ('none', 'pay', 'flask', 'buoy', 'bounty', 'battery', 'spares')
PRIZE = ('gold', 'powder', 'shields')


def groups(suite):
    start, n, cap, tides, routes, builds, arms = SERIES[suite]
    return product(tides, routes, builds, arms, range(6))


def run(job, a):
    tide, route, build, arm, b = job
    first, count, cap, *_ = SERIES[a.suite]
    path = a.folder / ('-'.join(map(str, job))+'.csv')
    env = {k:v for k,v in os.environ.items() if not k.startswith('MH_')}
    flags = arm if arm.isdecimal() else '000'
    env.update(MH_PRE_ARTS='1', MH_LOG_AUDIT='1', MH_MANA_AUDIT='1', MH_NAV_AUDIT='1', MH_PORT_LEVEL='2',
               MH_COURSE='-1', MH_SEAS=route, MH_TRIALS='0', MH_LOOT='16,0', MH_TASK_ROUTE=flags)
    if arm=='v58':
        env['MH_PRE_CONVOY']='1'
    claim, course, item, pack = -1, -1, -1, -1
    if arm=='empty':
        # An untouched harbor has no beacon, no signs, no lamps or supplies.
        del env['MH_TASK_ROUTE']
        env.update(MH_PORT_LEVEL='0',MH_COURSE='0',MH_START_FRESH='1')
        course=pack=0
    if build=='open':
        pack=PACK.index(arm)
        env.update(MH_SUPPLY=str(pack if pack<4 else pack-3), MH_REFITS=str(0 if pack<4 else 1<<(pack-4)))
    if build in ('fixed','carry'):
        course, item, claim, reserve = PROFILES[b]
        if build=='carry':
            # Keep the relic, rotate courses, no banking rule; vary only the first prize.
            course, claim, reserve = -1, PRIZE.index(arm), 0
        env.update(MH_COURSE=str(course), MH_HEIRLOOM=str(item), MH_CLAIM=str(claim))
        if reserve:
            env['MH_SHOP_FLOOR']=str(reserve)
    if not a.read:
        cmd=[a.exe, count, cap, '--pool', tide, b//2, first, b%2, 6, 120, '--tuning', 'CCC' if b<2 else 'WWW']
        result=subprocess.run(list(map(str,cmd)), env=env, capture_output=True)
        if result.returncode or result.stderr:
            raise RuntimeError((job, result.returncode, result.stderr[-500:]))
        path.write_bytes(result.stdout)
    with path.open(encoding='utf8') as f:
        raw=[{k:int(v) for k,v in row.items()} for row in csv.DictReader(f)]
    assert len(raw)==count
    for i,r in enumerate(raw):
        seed=first+i
        expect=(seed,b//2,b%2,tide,5,58 if arm=='v58' else 59)
        assert tuple(r[k] for k in ('seed','captain','mode','tide','policy','edition'))==expect, (job,seed)
        assert r['longest']<=cap and r['cells']<=cap*r['turns'] and r['wonBattles']>=r['perfect']
        assert r['win']==(r['hp']>0) and (not r['win'] or r['last']==30 and r['elites']==sum(map(int,route)))
        assert r['repelled']<=r['raids'] and (tide or not r['raids'])
        assert not r['orders'] and r['course']==(course if course!=-1 else 1+seed//3%3)
        if arm=='empty':
            assert 'flagsPaid' not in r and not r['refit'] and not r['supply']
            r['flagsPaid']=0
        else:
            assert r['firstPrize']==(claim+1 if r['last']>1 else 0)
            assert r['flagsPaid']==sum(18 for sea,c in enumerate(flags) if c!='0' and r['last']>sea*10)
            if flags=='000':
                assert not any(r['task'+str(j)] for j in range(1,4))
        if item>=0:
            assert r['supply']==item-32+7 and r['benefit']==1 and not r['refit']
        else:
            assert r['supply']+3*r['refit']==(pack if pack>=0 else 1+seed%3)
    return job,raw


def summarize(suite, group, arm, branch, data):
    tide,route,build=group
    first,n,cap,*_,arms=SERIES[suite]
    base=arms[0]
    pilots=range(6) if branch==-1 else [branch]
    flat=[r for b in pilots for r in data[arm,b]]
    def total(field):
        return sum(r[field] for r in flat)
    differences=[100*mean(data[arm,b][i]['win']-data[base,b][i]['win'] for b in pilots) for i in range(n)]
    delta,margin=mean(differences),1.96*stdev(differences)/sqrt(n)
    wins=total('win')
    ref=sum(r['win'] for b in pilots for r in data[base,b])
    assert len(flat)==n*len(pilots) and abs(delta-(wins-ref)*100/len(flat))<1e-9
    out=dict(tide=TIDES[tide],route=route,cap=cap,build=build,arm=arm,branch=branch,
             name='六派合计' if branch<0 else names[branch],first=first,charts=n,runs=len(flat),
             wins=wins,pct=round(100*wins/len(flat),2),base=base,diff=round(delta,2),
             low95=round(delta-margin,2),high95=round(delta+margin,2))
    for field in ('turns','cells','hp','gold','paid','perfect','wonBattles','low','mid','high',
                  'raids','repelled','flasks','absorbed','benefit','lastHit','flagsPaid'):
        out[field]=total(field)
    out['openingLosses']=sum(r['last']==1 and not r['win'] for r in flat)
    out['longest']=max(r['longest'] for r in flat)
    for j in range(1,4):
        entering=sum(r['last']>10*(j-1) for r in flat)
        boss=sum(r['last']>=10*j for r in flat)
        alive=sum(r['last']>10*j or r['win'] for r in flat)
        assert entering>=boss>=alive
        for key,val in [('entered',entering),('gate',boss),('survived',alive),('lostAtGate',boss-alive),
                        ('damage',total('loss'+str(j))),('bossDamage',total('boss'+str(j)))]:
            out[key+str(j)]=val
    return out


def control(job, old, new):
    tide,route,build,arm,b=job
    assert arm=='v59'
    # A shield picked before the first fight's reward may change any later decision.
    if build=='fixed' and PROFILES[b][2]:
        return
    for before,after in zip(old,new):
        if tide and route[-1]!='5' and before['last']==30:
            assert after['last']==30
            for k in ('loss1','loss2','boss1','boss2','hull3','limit3','anchors','secured'):
                assert before[k]==after[k], (job,k,before['seed'])
        else:
            assert not [k for k in before if k!='edition' and before[k]!=after[k]], (job,before['seed'])


def audit(a):
    a.folder.mkdir(parents=True,exist_ok=True)
    cases=list(groups(a.suite))
    report,data=[],{}
    arms=SERIES[a.suite][-1]
    with ThreadPoolExecutor(max_workers=a.jobs) as pool:
        for job,rows in pool.map(lambda j:run(j,a),cases):
            group,arm,b=job[:3],job[3],job[4]
            data[arm,b]=rows
            if arm=='v59' and arms[0]=='v58':
                control(job,data['v58',b],rows)
            if b==5:
                block=[summarize(a.suite,group,arm,k,data) for k in range(-1,6)]
                print(*group,arm,block[0]['pct'],block[0]['diff'],flush=True)
                report.extend(block)
                if arm==arms[-1]:
                    data.clear()
    with (a.folder/'summary.csv').open('w',encoding='utf-8-sig',newline='') as f:
        out=csv.DictWriter(f,fieldnames=report[0],lineterminator='\n')
        out.writeheader()
        out.writerows(report)
    print('PASS',len(cases)*SERIES[a.suite][1],'voyages,',len(report),'comparisons',flush=True)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('suite',choices=SERIES)
    parser.add_argument('folder',type=Path)
    parser.add_argument('--exe',type=Path,default=Path('build/long-study'))
    parser.add_argument('--jobs',type=int,default=4)
    parser.add_argument('--read',action='store_true')
    opts=parser.parse_args()
    assert 1<=opts.jobs<=16
    audit(opts)
