"""Audit the published cohorts and synchronize the offline 0.5.9 guide."""
import argparse
from itertools import product
import json
from math import isclose
from pathlib import Path
import re

from convoy_059 import SERIES, TIDES, names
from handbook_058 import ROOT, load, growth, ACCOUNTS, STEPS
from commissions_058 import POLICIES, MODES

POLICY = POLICIES + tuple(p+'-aim' for p in POLICIES[1:])
BRANCH = ['六派合计',*names]
TEXT = set('tide route arm base build name'.split())
FLOAT = set('pct diff low95 high95'.split())


def pack(rows, tide, route, cap, build, arm, first, n, base, reference=None):
    assert len(rows)==7
    out=[]
    for i,r in enumerate(rows):
        assert (r['tide'],r['route'],r['build'],r['arm'],r['base'],r['name']) == (
            TIDES[tide],route,build,arm,base,BRANCH[i])
        v={k:float(x) if k in FLOAT else int(x) for k,x in r.items() if k not in TEXT}
        assert (v['first'],v['charts'],v['cap'],v['branch'])==(first,n,cap,i-1)
        runs,wins=v['runs'],v['wins']
        assert runs==v['entered1']==n*(1 if i else 6) and 0<=wins<=runs
        assert v['pct']==round(100*wins/runs,2)
        assert 3*v['turns']<=v['cells']<=cap*v['turns'] and v['longest']<=cap
        assert v['low95']<=v['diff']<=v['high95']
        control=reference[i]['w'] if reference else wins
        assert isclose(v['diff'],100*(wins-control)/runs,abs_tol=0.00500001)
        if arm==base:
            assert not any(v[k] for k in ('diff','low95','high95'))
        assert all(v[k]>=0 for k in v if k!='branch' and k not in FLOAT)
        assert v['hp']<=47*wins and v['perfect']<=v['wonBattles']
        assert v['repelled']<=v['raids']<=v['turns'] and (not v['raids'] or tide>0 and v['gate3'])
        progress=runs
        legs=[]
        for j in ('1','2','3'):
            arrived=v['gate'+j]
            passed=v['survived'+j]
            assert progress==v['entered'+j]>=arrived>=passed and v['lostAtGate'+j]==arrived-passed
            assert v['bossDamage'+j]<=v['damage'+j]
            legs.append([progress,arrived,passed])
            progress=passed
        assert progress==wins
        paid=arm in ('444','555','666')
        assert v['flagsPaid']==sum(leg[0] for leg in legs)*18*paid
        out.append(dict(n=runs,w=wins,t=legs,d=[v[k] for k in ('diff','low95','high95')],
                        a=round(v['cells']/v['turns'],3),h=round(v['hp']/wins,2) if wins else 0,
                        r=[v['repelled'],v['raids']],s=v['paid'],g=v['gold'],u=v['benefit']))
    for k,v in rows[0].items():
        if k in TEXT or k in FLOAT or k in ('first','charts','cap','branch'):
            continue
        reducer=max if k=='longest' else sum
        assert int(v)==reducer(int(row[k]) for row in rows[1:]), (arm, route, k)
    return out


def check_suite(folder,suite):
    raw=load(folder/f'v059-{suite}.csv')
    first,n,cap,tides,routes,builds,arms=SERIES[suite]
    curves={}
    ix=0
    for tide,route,build in product(tides,routes,builds):
        ref=None
        for arm in arms:
            key='-'.join(map(str,(tide,route,build,arm)))
            data=pack(raw[ix:ix+7],tide,route,cap,build,arm,first,n,arms[0],ref)
            if ref is None:
                ref=data
            curves[key]=data
            ix+=7
    assert ix==len(raw)
    return curves


def matches_old(folder,suite,data):
    # Same charts and old battle version must reproduce the published reference.
    ref='flags' if suite=='routes' else 'long'
    for row in load(folder/f'v058-{ref}.csv'):
        if row['policy']!='000':
            continue
        tide=TIDES.index(row['tide'])
        mode='fixed' if row['loadout']=='1' else 'rotate'
        record=data[f"{tide}-{row['route']}-{mode}-v58"][1+int(row['branch'])]
        assert (record['w'],record['n'],record['g'],record['s'])==tuple(
            int(row[k]) for k in ('wins','runs','gold','spending'))
        for j in range(3):
            assert record['t'][j]==[int(row[k+str(j+1)]) for k in ('entered','gate','survived')]


def assemble(folder):
    db=dict(branch=BRANCH,tide=TIDES,policies=POLICY,steps=STEPS,accounts=ACCOUNTS)
    count=0
    for suite in SERIES:
        data=check_suite(folder,suite)
        db[suite]=data
        count+=sum(group[0]['n'] for group in data.values())
    for suite in ('routes','long'):
        data=db[suite]
        matches_old(folder,suite,data)
        for key,rows in data.items():
            if not key.endswith('-v59'):
                continue
            tide,route,mode,_=key.split('-')
            for j,record in enumerate(rows):
                if mode=='fixed' and j in (0,2,3):
                    continue
                old=data[key[:-2]+'58'][j]
                if route=='555' or tide=='0':
                    assert all(record[k]==old[k] for k in record if k!='d')
                else:
                    assert record['t'][:2]==old['t'][:2] and record['t'][2][:2]==old['t'][2][:2]
    # The 14-cell no-banner control is intentionally shared across two panels.
    duplicate=0
    for key,rows in db['flags'].items():
        if key.endswith('-v59'):
            duplicate+=rows[0]['n']
            assert all(all(r[k]==z[k] for k in r if k!='d') for r,z in zip(rows,db['routes'][key]))
    assert duplicate==15552
    db['growth']=growth(folder,'059',POLICY)
    career=ACCOUNTS*STEPS*len(MODES)*len(POLICY)
    assert count==251424 and career==54432
    db['counts']=[count,duplicate,career]
    return db


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--update',action='store_true')
    opts=parser.parse_args()
    manual=ROOT/'docs/captains.html'
    db=assemble(ROOT/'docs/trials')
    raw=manual.read_text(encoding='utf8')
    content,n=re.subn(r'(?m)^const study59=.*;$',lambda _:'const study59='+json.dumps(
        db,ensure_ascii=False,separators=(',',':'))+';',raw)
    assert n==1
    if opts.update:
        manual.write_text(content,encoding='utf8')
    elif raw!=content:
        raise SystemExit('Review summaries, then run python3 tools/handbook_059.py --update.')
    print('PASS 251424 voyage rows, 15552 shared references and 54432 fresh-account runs for 0.5.9')


if __name__=='__main__':
    main()
