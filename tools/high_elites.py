#!/usr/bin/env python3
"""Stress-test High Tide on the same 15-elite route as the Black Tide comparison."""
import argparse
import csv
from concurrent.futures import ThreadPoolExecutor
from itertools import product
import os
from pathlib import Path
import subprocess
from mana_rates import names, ratio, rows_from

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('directory', type=Path)
    p.add_argument('--read', action='store_true')
    p.add_argument('--release', choices=('0.5.1','0.5.2'), default='0.5.2')
    p.add_argument('--prior-dir', type=Path, help='Reuse the preceding release’s completed all-elite runs')
    p.add_argument('--jobs', type=int, default=7)
    p.add_argument('--exe', type=Path, default=Path('build/long-study'))
    args = p.parse_args()
    args.directory.mkdir(parents=True, exist_ok=True)
    seeds = [s + offset for s in [12001, 23001] for offset in range(0, 480, 40)]
    versions = ('0.5.0', '0.5.1') if args.release == '0.5.1' else ('0.5.1', '0.5.2')
    jobs = list(product(seeds, range(6), (5, 6), versions))
    def path(job):
        return args.directory / ('all-{}-{}-{}-{}.csv'.format(*job))
    def pilot(job):
        start, b, variant, version = job
        if version == versions[0] and args.prior_dir:
            path(job).write_bytes((args.prior_dir / path(job).name).read_bytes())
            return
        env = {k:v for k,v in os.environ.items() if not k.startswith('MH_')}
        env['MH_MANA_AUDIT'] = '1'
        if version == '0.5.0':
            env['MH_HIGH_050'] = '1'
        elif version == '0.5.1':
            env['MH_HIGH_051'] = '1'
        cmd = [str(args.exe), '40', '14', '--pool', '1', str(b//2), str(start), str(b%2), str(variant), '120']
        data = subprocess.check_output(cmd, env=env)
        assert data.count(b'\n') == 41
        path(job).write_bytes(data)
    if not args.read:
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            list(pool.map(pilot, jobs))
    observations = {}
    for job in jobs:
        start, b, v, version = job
        rows = rows_from(path(job))
        assert len(rows) == 40
        for seed, r in enumerate(rows, start):
            assert (r['tide'], r['variant'], r['policy'], 2*r['captain'] + r['mode'], r['seed']) == (1, v, v-1, b, seed)
            assert 3 <= r['longest'] <= 14 and not r['over14']
            assert (r['last'] == 30 and r['hp'] > 0 and r['elites'] == 15) if r['win'] else (r['hp'] == 0)
            key = (version,v,b,seed)
            assert key not in observations
            observations[key] = r
    assert len(observations) == 23040
    with (args.directory/'high-elites.csv').open('w', encoding='utf8', newline='') as f:
        out = csv.writer(f, lineterminator='\n')
        out.writerow(['涨潮全强敌','版本','分组','出航','通关','通关率%','第一关沉没','第二关途中沉没','巨钳沉没','第三关途中沉没','终战沉没','到终战','到达后终战沉没率%','相对旧版转胜','相对旧版转败',
                      *[f'第{s}站沉没' for s in range(1,31)], *[f'第{s}站到达后沉没率%' for s in range(1,31)]])
        for v, label in [(5,'普通'), (6,'主动配装')]:
            for version in versions:
                for group, name in enumerate(names + ['六派合计','首批','复测']):
                    pairs = [(r,observations[versions[0],v,b,s]) for (k,w,b,s),r in observations.items()
                             if k == version and w == v and (group == b or group == 6 or group == 7 + int(s >= 23001))]
                    assert len(pairs) == (960 if group < 6 else 5760 if group == 6 else 2880)
                    wins = sum(r['win'] for r,_ in pairs)
                    losses = [sum(not r['win'] and lo < r['last'] <= hi for r,_ in pairs)
                              for lo, hi in [(0,10),(10,19),(19,20),(20,29),(29,30)]]
                    assert sum(losses) + wins == len(pairs)
                    gained = sum(r['win'] and not old['win'] for r,old in pairs)
                    lost = sum(old['win'] and not r['win'] for r,old in pairs)
                    by_stop = [0]*30
                    for r,_ in pairs:
                        if not r['win']:
                            by_stop[r['last']-1] += 1
                    at_risk, rates = len(pairs), []
                    for n in by_stop:
                        rates.append(ratio(n,at_risk))
                        at_risk -= n
                    assert at_risk == wins
                    row = [label,version,name,len(pairs),wins,ratio(wins,len(pairs)),*losses,
                           wins+losses[-1],ratio(losses[-1],wins+losses[-1]),gained,lost,*by_stop,*rates]
                    if group == 6:
                        print(*row[:15], 'late risks', *rates[-6:],flush=True)
                    out.writerow(row)
    # A fight number has several possible map positions. Count encounters,
    # not arrivals at a stop, and only include actual engagements.
    with (args.directory/'high-waves.csv').open('w', encoding='utf8', newline='') as f:
        out = csv.writer(f, lineterminator='\n')
        out.writerow(['选法','版本','第三关第几场强敌','对手','交战','沉没','交战后沉没率%'])
        for v,label in [(5,'普通'),(6,'主动配装')]:
            for version in versions:
                runs = [r for (k,w,_,_),r in observations.items() if k==version and w==v]
                for i in range(1,6):
                    field = 'third'+str(i)
                    fought = [r for r in runs if r[field]]
                    assert all(r[field] in (9,13,14) and r['elites']>=10+i for r in fought)
                    assert len(fought) == sum(r['elites']>=10+i for r in runs)
                    for id_,foe in [(0,'合计'),(9,'沉舰鲸'),(13,'铁拳虾'),(14,'幽帆号')]:
                        rows = [r for r in fought if not id_ or r[field]==id_]
                        dead = sum(r['eliteDeath'] and r['elites']==10+i for r in rows)
                        if not id_ and i==5:
                            assert dead == sum(r['last']==29 for r in runs)
                        out.writerow([label,version,i,foe,len(rows),dead,ratio(dead,len(rows))])

if __name__=='__main__':
    main()
