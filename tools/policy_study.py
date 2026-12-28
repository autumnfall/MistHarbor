#!/usr/bin/env python3
"""Compare six decisions between the two 14-cell Black Tide all-elite pilots."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
from fractions import Fraction
from itertools import product
from math import comb
import os
from pathlib import Path
import subprocess
import time

from mana_rates import names, ratio, rows_from

changes = ['战利品评分', '低分刷新', '商船评分', '港口评分', '优先改炮', '沉船救人']
firsts = (12001, 23001)
masks = range(1 << len(changes))
step = 20

def jobs():
    # Interleave both cohorts and every branch, even during intermediate reads.
    return product(range(0, 480, step), range(6), firsts)

def simulate(args):
    def run(job):
        offset, branch, first = job
        seed = first + offset
        path = args.out / f'policies-{branch}-{seed}.csv'
        if path.exists() and args.resume:
            return
        cmd = [str(args.exe), str(step), '14', '--pool', '2', str(branch//2),
               str(seed), str(branch%2), '6', '120']
        buf = subprocess.check_output(cmd, env={**os.environ,'MH_MANA_AUDIT':'1','MH_POLICY_MASK':'all'})
        assert buf.count(b'\n') == step * len(masks) + 1
        tmp = path.with_suffix('.part')
        tmp.write_bytes(buf)
        tmp.replace(path)

    t = time.monotonic()
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for i, _ in enumerate(pool.map(run, jobs()), 1):
            if not i % 12:
                print(f'{i//12}/24, {i*step*len(masks)} voyages, {time.monotonic()-t:.1f}s',flush=True)


def reference(folder, first, seed, branch, mask):
    # The normal all-elite run uses variant 5. Mask 0 enables none of
    # variant 6's preferences and must reproduce every other published field.
    prefix = first + (seed-first)//40*40
    group = 3 if not mask else 4
    path = folder / f'final-{first}' / f'runs-{group}-{branch}-{prefix}.csv'
    return rows_from(path)[seed-prefix:seed-prefix+step]

def results(folder, baseline=None):
    from collections import Counter
    counts = [Counter() for _ in masks]
    win = {key:[0]*len(masks) for key in names+['首批','复测','合计']}
    by_seed = {}
    for offset, branch, first in jobs():
        start = first + offset
        path = folder / f'policies-{branch}-{start}.csv'
        batch = rows_from(path)
        assert len(batch) == step * len(masks), path
        if baseline:
            for m in [0,63]:
                for i, old in enumerate(reference(baseline,first,start,branch,m)):
                    r = batch[i*len(masks)+m]
                    assert all(r[k] == old[k] for k in old if k not in ('variant','policy')), (m,path,i)
        for i in range(step):
            seed = start + i
            rows = batch[i*len(masks):(i+1)*len(masks)]
            wins = by_seed.setdefault(seed,[0]*len(masks))
            for mask, r in enumerate(rows):
                assert (r['mask'],r['seed'],2*r['captain']+r['mode']) == (mask,seed,branch)
                assert r['variant']==6 and r['policy']==5 and r['tide']==2
                assert 3<=r['longest']<=14 and not r['over14']
                assert r['battles']>=r['castBattles']>=0
                assert r['turns']>=r['low']+r['mid']+r['high']>=r['castBattles']
                w = r['win']
                assert (w and r['hp'] and r['last']==30 and r['elites']==15) or (not w and not r['hp'])
                assert 0 <= r['improved'] <= int(r['last']>10) + int(r['last']>20)
                assert mask&2 or r['rerolls']==r['lanterns']==r['fees']==0
                assert mask&32 or not r['rescues']
                for k in (names[branch], '首批' if first==firsts[0] else '复测', '合计'):
                    win[k][mask] += w
                wins[mask] += w
                c = counts[mask]
                c['n'] += 1
                c['vs0win'] += w and not rows[0]['win']
                c['vs0loss'] += not w and rows[0]['win']
                c['third'] += bool(r['third'])
                for k in ['win','rerolls','fees','lanterns','improved','rescues','ranked','targets','markets','bought']:
                    c[k] += r[k]
                for k in [10,20,29]:
                    c[k] += r['last']>k
                c['both'] += r['improved']==2
                c['lit'] += bool(r['lanterns'])
                c['rolled'] += bool(r['rerolls'])
                if not w:
                    c[f"d{r['last']}"] += 1
    assert len(by_seed)==960 and all(c['n']==5760 for c in counts)
    return counts,win,by_seed

def effects(values):
    # Exact Shapley values over all 6! orders. The k predecessors of a decision
    # are uniformly distributed over all subsets of size k of the other five.
    import math
    p = len(changes)
    den = math.factorial(p)
    result = []
    for i in range(p):
        bit = 1 << i
        total = sum((values[m|bit]-values[m]) * (den//(p*comb(p-1,m.bit_count())))
                    for m in masks if not m&bit)
        result.append(Fraction(total,den))
    assert sum(result) == values[-1]-values[0]
    return result

def summarize(args):
    from statistics import stdev
    counts,win,by_seed = results(args.out,args.baseline)
    with (args.out/'subsets.csv').open('w',encoding='utf8',newline='') as f:
        writer = csv.writer(f,lineterminator='\n')
        writer.writerow(['组合编号',*changes,'出航','通关','通关率%','过一关','过二关','到终战','同派三件',
                         '两次改炮','普通重选次数','刷新金币','刷新灯火','用过普通重选','用过灯火','救人次数','无同派改选次数',
                         '出现同派次数','商船购买','港口购买','对基础转胜','对基础转败',*names,'首批','复测',
                         *[f'第{i}站沉没' for i in range(1,31)]])
        for m,c in enumerate(counts):
            assert c['win']==win['合计'][m]==counts[0]['win']+c['vs0win']-c['vs0loss']
            assert c['win']+sum(c[f'd{i}'] for i in range(1,31))==c['n']
            writer.writerow([m,*[int(bool(m&(1<<i))) for i in range(len(changes))],c['n'],c['win'],ratio(c['win'],c['n']),
                             *[c[k] for k in (10,20,29,'third','both','rerolls','fees','lanterns','rolled','lit','rescues',
                                              'ranked','targets','markets','bought','vs0win','vs0loss')],
                             *[win[k][m] for k in names+['首批','复测']],*[c[f'd{i}'] for i in range(1,31)]])
    rows = {k:effects(v) for k,v in win.items()}
    per_seed = [effects(v) for v in by_seed.values()]
    with (args.out/'effects.csv').open('w',encoding='utf8',newline='') as f:
        writer = csv.writer(f,lineterminator='\n')
        writer.writerow(['决策','仅开此项通关','仅开此项通关率%','仅关此项通关','仅关此项通关率%',
                         '平均贡献百分点','近似95%下界','近似95%上界','首批百分点','复测百分点',*names])
        for i,label in enumerate(changes):
            only = win['合计'][1<<i]
            off = win['合计'][63^(1<<i)]
            points = float(rows['合计'][i])*100/5760
            # Six branches reuse the same seed. Estimate sampling variation
            # over the 960 independent seed groups, never over 368,640 rows.
            se = stdev(float(x[i])*100/6 for x in per_seed)/len(per_seed)**0.5
            row = [label,only,ratio(only,5760),off,ratio(off,5760),round(points,4),
                   round(points-1.96*se,3),round(points+1.96*se,3),
                   *[ratio(float(rows[k][i]),2880) for k in ['首批','复测']],
                   *[ratio(float(rows[k][i]),960) for k in names]]
            writer.writerow(row)
            print(*row)
    print('PASS 64 subsets x 5,760 paired voyages, 960 seed groups, 720 decision orderings')

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('out',type=Path)
    parser.add_argument('--jobs',type=int,default=7)
    parser.add_argument('--exe',type=Path,default=Path('build/long-study'))
    parser.add_argument('--read',action='store_true')
    parser.add_argument('--resume',action='store_true')
    parser.add_argument('--baseline',type=Path,help='Directory with final-12001 and final-23001 from mana_rates.py')
    args = parser.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    if not args.read:
        simulate(args)
    summarize(args)

if __name__=='__main__':
    main()
