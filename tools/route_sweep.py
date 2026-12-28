#!/usr/bin/env python3
"""Stress ship and route choices with the real settlement and a bounded, visible-board player."""
import argparse, csv, os, subprocess
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from statistics import mean
from mana_rates import names

def parse(s):
    return [int(v) for v in s.split(',')]

def main():
    arg=argparse.ArgumentParser(description=__doc__)
    arg.add_argument('folder',type=Path)
    arg.add_argument('--exe',type=Path,default=Path('build/long-study'))
    arg.add_argument('--tides',type=parse,default=[2])
    arg.add_argument('--limits',type=parse,default=[2,3,4,5])
    arg.add_argument('--caps',type=parse,default=[14])
    arg.add_argument('--levels',type=parse,default=[2])
    arg.add_argument('--seeds',type=int,default=90)
    arg.add_argument('--first',type=int,default=67001)
    arg.add_argument('--visits',type=int,default=120)
    arg.add_argument('--course',type=int,default=-1)
    arg.add_argument('--jobs',type=int,default=6)
    arg.add_argument('--read',action='store_true')
    arg.add_argument('--plain',action='store_true',help='same-branch priorities only, all elites')
    a=arg.parse_args()
    a.folder.mkdir(exist_ok=True,parents=True)
    assert all(x in (0,2,3,4,5) for x in a.limits)
    assert all(3<=x<=20 for x in a.caps)
    assert not a.plain or a.limits==[5]
    def run(task):
        tide,limit,length,level,build,start,n=task
        file=a.folder/('-'.join(map(str,task))+'.csv')
        variant=5 if a.plain else {0:4,2:7,3:8,4:9,5:6}[limit]
        if not a.read:
            env={**os.environ,'MH_MANA_AUDIT':'1','MH_NAV_AUDIT':'1',
                'MH_PORT_LEVEL':str(level),'MH_COURSE':str(a.course)}
            cmd=[a.exe,n,length,'--pool',tide,build//2,start,build%2,variant,a.visits]
            raw=subprocess.check_output(list(map(str,cmd)),env=env)
            file.write_bytes(raw)
        with file.open(encoding='utf8') as stream:
            rows=[{k:int(v) for k,v in row.items()} for row in csv.DictReader(stream)]
        policies=1 if limit else 3+(tide==2)
        assert len(rows)==policies*n and len({(r['seed'],r['policy']) for r in rows})==len(rows)
        for r in rows:
            assert start<=r['seed']<start+n
            assert (r['tide'],r['captain'],r['mode'],r['variant'])==(tide,build//2,build%2,variant)
            assert 3<=r['longest']<=length and (r['win']==0 or r['last']==30 and r['hp']>0)
            if limit and r['win']:assert r['elites']==3*limit
        return task[:5],rows

    lines=[]
    jobs=[]
    for group in product(a.tides,a.limits,a.caps,a.levels,range(6)):
        for j in range(0,a.seeds,30):
            jobs.append((*group,a.first+j,min(30,a.seeds-j)))
    groups={}
    with ThreadPoolExecutor(max_workers=a.jobs) as ex:
        for key,rows in ex.map(run,jobs):
            groups.setdefault(key,[]).extend(rows)
            groups.setdefault(key[:4]+(6,),[]).extend(rows)
    for key,rows in sorted(groups.items()):
        n=len(rows)
        passed=sum(r['win'] for r in rows)
        deaths=Counter(r['last'] for r in rows if not r['win'])
        def gate(d):
            at=sum(r['last']>=d for r in rows)
            return round(100*deaths[d]/at,2) if at else ''
        avg=lambda k:round(mean(r[k] for r in rows),2)
        line=[*key[:-1],(names+['合计'])[key[-1]],n,passed,round(100*passed/n,2),
              *[gate(i) for i in (10,19,20,25,26,27,29,30)],
              avg('turns'),avg('gear'),avg('surges'),avg('broken'),avg('longest')]
        lines.append(line)
        if key[-1]==6:print(*line)
    with (a.folder/'report.csv').open('w',encoding='utf8',newline='') as h:
        w=csv.writer(h,lineterminator='\n')
        w.writerow('海况,每海强敌数0为混合,连线上限,建设,流派,出航,通关,通关率%,10站沉没率%,19站沉没率%,20站沉没率%,25站沉没率%,26站沉没率%,27站沉没率%,29站沉没率%,30站沉没率%,回合,装备,涌潮,退潮,最长连线'.split(','))
        w.writerows(lines)
if __name__=='__main__':main()
