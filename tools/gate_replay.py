#!/usr/bin/env python3
"""Replay only the encountered guardians. Check primary logs against a saved control run."""
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import csv
import math
import os
import subprocess

from mana_rates import names

MODES=('current','patch5','full','charge3','fullcharge','fixed','cap10','cap20')


def one(params,a):
    tide,path,b=params
    stem=f'{tide}-{path}-live-{b}'
    report=a.base/'raw'/(stem+'.csv')
    replay=a.folder/(stem+'.gates')
    normal=a.folder/(stem+'.csv')
    with report.open() as f:
        rows=[{k:int(v) for k,v in row.items()} for row in csv.DictReader(f)]
    first=rows[0]['seed']
    if not a.read:
        env={k:v for k,v in os.environ.items() if not k.startswith('MH_')}
        env.update(MH_PRE_TASKS='1',MH_GATE_REPLAY='1',MH_LOG_AUDIT='1',MH_MANA_AUDIT='1',MH_NAV_AUDIT='1',
                   MH_PORT_LEVEL='2',MH_COURSE='-1',MH_SEAS=path,MH_TRIALS='0',MH_LOOT='16,0')
        cmd=[a.exe,len(rows),14,'--pool',tide,b//2,first,b%2,6,120,'--tuning','CCC' if b<2 else 'WWW']
        ret=subprocess.run(list(map(str,cmd)),env=env,capture_output=True)
        if ret.returncode:raise RuntimeError((cmd,ret.stderr[-550:]))
        normal.write_bytes(ret.stdout)
        replay.write_bytes(ret.stderr)
    # Whole voyages, including any later choices and random draws, must be unchanged.
    assert normal.read_bytes()==report.read_bytes(),stem
    gates=defaultdict(list)
    with replay.open() as f:
        items=iter(csv.reader(f))
        for j,r in enumerate(rows):
            assert (r['seed'],r['tide'],r['captain'],r['mode'],r['edition'])==(first+j,tide,b//2,b%2,57)
            for stop in range(10,r['last']+1,10):
                seed,captain,mode,i,hp,limit,mp,elites,gear,*data=map(int,next(items))
                sea=stop//10
                assert (seed,captain,mode,i,elites)==(first+j,b//2,b%2,stop,int(path[sea-1]))
                assert r[f'hull{sea}']==hp and r[f'limit{sea}']==limit and 0<hp<=limit<=47
                assert 0<=mp<=9 and 0<=gear<=58 and len(data)==len(MODES)*2
                caps,turns=data[::2],data[1::2]
                assert int(caps[0]>0)==int(r['last']>stop or r['win'])
                assert min(caps)>=0 and max(caps)<=limit and min(turns)>0
                if hp==limit:assert caps[1]==caps[2]==caps[0] and caps[3]==caps[4]
                if mp==9:assert caps[3]==caps[0] and caps[4]==caps[2]
                gates[stop].append((seed,b,hp,limit,mp,caps,turns))
        assert next(items,None) is None
    return (tide,path),len(rows),gates


def compare(tide,path,stop,b,seeds,source):
    records=[r for r in source if b==-1 or r[1]==b]
    size=len(records)
    if not size:return
    total=sum(hp for _,_,hp,*_ in records)
    cap=sum(limit for _,_,_,limit,*_ in records)
    for idx,key in enumerate(MODES):
        wins=helped=harmed=base=full=fullwins=turns=0
        maps=defaultdict(list)
        for seed,branch,hp,limit,mp,caps,lens in records:
            original,won=int(caps[0]>0),int(caps[idx]>0)
            wins+=won
            base+=original
            helped+=won>original
            harmed+=original>won
            full+=hp==limit
            fullwins+=won*(hp==limit)
            turns+=lens[idx]
            maps[seed].append(won-original)
        assert base+helped-harmed==wins
        # The denominator is the number of encounters in this cohort, not
        # the number of seeds. Include zero-encounter maps as zero influence.
        delta=(wins-base)/size
        squares=sum((sum(g)-delta*len(g))**2 for g in maps.values())
        margin=1.96*math.sqrt(squares*seeds/(seeds-1))/size
        yield dict(tide=tide,route=path,stop=stop,branch=b,name=names[b] if b>=0 else '六派合计',
                   variant=key,seeds=seeds,encounters=size,entry=round(total/size,2),capacity=round(cap/size,2),
                   full=full,full_wins=fullwins,original=base,wins=wins,won_after_loss=helped,lost_after_win=harmed,
                   win_pct=round(100*wins/size,2),paired_pp=round(delta*100,2),lo_pp=round((delta-margin)*100,2),
                   hi_pp=round((delta+margin)*100,2),turns=round(turns/size,2))


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('base',type=Path)
    p.add_argument('folder',type=Path)
    p.add_argument('--jobs',type=int,default=4)
    p.add_argument('--exe',type=Path,default=Path('build/long-study'))
    p.add_argument('--read',action='store_true')
    p.add_argument('--paths',default='555,532')
    p.add_argument('--tides',default='21')
    a=p.parse_args()
    a.folder.mkdir(exist_ok=True,parents=True)
    assert a.base.resolve()!=a.folder.resolve() and (a.base/'raw').resolve()!=a.folder.resolve()
    jobs=[(int(t),path,b) for t in a.tides for path in a.paths.split(',') for b in range(6)]
    assert 1<=a.jobs<=20 and len(set(jobs))==len(jobs)
    assert all(t in (0,1,2) and len(path)==3 and set(path)<=set('2345') for t,path,_ in jobs)
    buckets=defaultdict(list)
    count=encounters=0
    with ThreadPoolExecutor(max_workers=a.jobs) as pool:
        for j,((tide,path),seeds,rows) in enumerate(pool.map(lambda job:one(job,a),jobs)):
            count+=seeds
            for stop,ledger in rows.items():
                encounters+=len(ledger)
                buckets[tide,path,stop,seeds].extend(ledger)
            if j%6==5:print('checked',tide,path,count,encounters,flush=True)
    table=[]
    for (tide,path,stop,seeds),source in buckets.items():
        assert len({(x[0],x[1]) for x in source})==len(source)
        for b in range(-1,6):
            table.extend(compare(tide,path,stop,b,seeds,source))
    with (a.folder/'summary.csv').open('w',encoding='utf8',newline='') as f:
        w=csv.DictWriter(f,fieldnames=table[0].keys(),lineterminator='\n')
        w.writeheader()
        w.writerows(table)
    print('PASS',count,'byte-identical voyages,',encounters,'guardian encounters and',encounters*len(MODES),'replays')


if __name__=='__main__':
    main()
