"""Paired lighthouse tests on artificial accounts. No save data is read.

The experimental unit for differences is one map, not six independent
pilots. All fixed builds were chosen before the validation maps were run.
"""
import argparse
import csv
import math
import os
import subprocess
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from statistics import mean, stdev

from mana_rates import names

# Course, personal relic, first prize (0,1,2), buying rule.
# Rule 2 preserves 14 gold if insurance or fleet is owned or on offer.
PROFILES = ((3, 36, 0, 0), (3, 33, 2, 0), (3, 43, 2, 0),
            (3, 41, 0, 0), (2, 46, 0, 2), (2, 48, 0, 2))
TIDES = ('平潮', '涨潮', '黑潮')
ROUTES = ('555', '532')
GOALS = (0, 3, 3, 2)
# first, size, max chain, tides, loadouts, order policy
SUITES = {
    'baseline': (96201, 270, 14, (0, 1, 2), (0,), ('old', '000', '111', '222', '333')),
    'flags': (99451, 324, 14, (2, 1), (0, 1), ('000', '444', '555', '666')),
    'long': (98761, 180, 20, (2,), (0, 1), ('000', '444', '555', '666')),
}
EXTRA = {'edition', 'task1', 'task2', 'task3', 'flagsPaid', 'firstPrize', 'coverageDrops', 'fleetDrops'}


def launch(job, args):
    tide, route, build, code, branch = job
    first, length, cap, *_ = SUITES[args.suite]
    filename = args.folder / ('-'.join(map(str, (tide, route, cap, build, code, branch)))+'.csv')
    if not args.read:
        env = {k: v for k, v in os.environ.items() if not k.startswith('MH_')}
        env.update(MH_PRE_CONVOY='1', MH_LOG_AUDIT='1', MH_MANA_AUDIT='1', MH_NAV_AUDIT='1', MH_PORT_LEVEL='2',
                   MH_COURSE='-1', MH_SEAS=route, MH_TRIALS='0', MH_LOOT='16,0')
        if code == 'old':
            env['MH_PRE_TASKS'] = '1'
        else:
            env['MH_TASK_ROUTE'] = code
        if build:
            course, relic, prize, savings = PROFILES[branch]
            env.update(MH_COURSE=str(course), MH_HEIRLOOM=str(relic), MH_CLAIM=str(prize))
            if savings:
                env['MH_SHOP_FLOOR'] = str(savings)
        cmd = [args.exe, length, cap, '--pool', tide, branch//2, first, branch%2, 6, 120,
               '--tuning', 'CCC' if branch < 2 else 'WWW']
        ret = subprocess.run(list(map(str, cmd)), env=env, capture_output=True)
        if ret.returncode or ret.stderr:
            raise RuntimeError((job, ret.returncode, ret.stderr[-400:]))
        filename.write_bytes(ret.stdout)
    with filename.open(encoding='utf8') as f:
        data = [{k: int(v) for k, v in row.items()} for row in csv.DictReader(f)]
    assert len(data) == length
    for j, r in enumerate(data):
        expect = (first+j, branch//2, branch%2, 57 if code == 'old' else 58, tide, 5)
        assert (r['seed'], r['captain'], r['mode'], r['edition'], r['tide'], r['policy']) == expect
        assert r['longest'] <= cap and r['cells'] <= r['turns']*cap
        assert r['win'] == (r['hp'] > 0) and (not r['win'] or r['last'] == 30)
        assert r['wonBattles'] >= r['perfect'] and r['repelled'] <= r['raids']
        if code == 'old':
            continue
        prize = PROFILES[branch][2]+1 if build and r['last'] > 1 else 0
        assert r['firstPrize'] == prize
        assert 0 <= r['fleetDrops'] <= 7 and 0 <= r['coverageDrops'] <= 7
        if branch < 4:
            assert r['fleetDrops'] == r['coverageDrops'] == 0
        assert r['flagsPaid'] == sum(18 for sea, c in enumerate(code) if int(c) > 3 and r['last'] > sea*10)
        need = 0
        for sea, c in enumerate(code):
            task = r[f'task{sea+1}']
            index = int(c)
            if not index or r['last'] <= sea*10:
                assert not task
                continue
            assert task & 3 == 1+(index-1)%3 and bool(task & 16) == (index > 3)
            marks = task >> 2 & 3
            assert marks <= min(GOALS[task & 3], r['last']-sea*10) and not task & 192
            won = r['last'] > (sea+1)*10 or bool(r['win'])
            assert bool(task & 32) == (won and marks == GOALS[task & 3])
            need += marks+bool(task & 32)
        assert need <= r['wonBattles']
    return job, data


def aggregate(suite, group, rows, code, baseline, branch):
    first, n, cap, *_ = SUITES[suite]
    tide, route, build = group
    pilots = [branch] if branch >= 0 else list(range(6))
    flat = [r for b in pilots for r in rows[code, b]]
    count = len(flat)
    assert count == n*len(pilots)
    changes = [sum(rows[code, b][i]['win']-rows[baseline, b][i]['win'] for b in pilots)
               *100/len(pilots) for i in range(n)]
    delta, margin = mean(changes), 1.96*stdev(changes)/math.sqrt(n)
    def total(field):
        return sum(r.get(field, 0) for r in flat)
    wins = total('win')
    out = dict(tide=TIDES[tide], route=route, cap=cap, loadout=build, policy=code, branch=branch,
               name='六派合计' if branch < 0 else names[branch], first=first, charts=n,
               runs=count, wins=wins, pct=round(100*wins/count, 2), diff=round(delta, 2),
               low=round(delta-margin, 2), high=round(delta+margin, 2), turns=total('turns'),
               cells=total('cells'), gold=total('gold'), spending=total('paid'),
               flagCost=total('flagsPaid'), insurance=sum(r.get('coverageDrops', 0) > 0 for r in flat),
               fleet=sum(r.get('fleetDrops', 0) > 0 for r in flat))
    for i in range(1, 4):
        signed = [r['task'+str(i)] for r in flat if r.get('task'+str(i))]
        entered = sum(r['last'] > (i-1)*10 for r in flat)
        fought = sum(r['last'] >= 10*i for r in flat)
        beaten = sum(r['last'] > 10*i or r['win'] for r in flat)
        assert beaten <= fought <= entered
        for key, value in [
            ('entered', entered), ('gate', fought), ('survived', beaten), ('signed', len(signed)),
            ('ready', sum((c >> 2 & 3) == GOALS[c & 3] for c in signed)),
            ('delivered', sum(bool(c & 32) for c in signed)), ('sunk', entered-beaten),
            ('bossLost', fought-beaten), ('damage', total(f'loss{i}')), ('bossDamage', total(f'boss{i}'))]:
            out[key+str(i)] = value
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('suite', choices=SUITES)
    parser.add_argument('folder', type=Path)
    parser.add_argument('--exe', type=Path, default=Path('build/long-study'))
    parser.add_argument('--jobs', type=int, default=5)
    parser.add_argument('--read', action='store_true')
    a = parser.parse_args()
    assert 1 <= a.jobs <= 20
    a.folder.mkdir(exist_ok=True, parents=True)
    _, n, _, tides, builds, codes = SUITES[a.suite]
    jobs = list(product(tides, ROUTES, builds, codes, range(6)))
    report, rows = [], {}
    with ThreadPoolExecutor(max_workers=a.jobs) as pool:
        for job, data in pool.map(lambda j: launch(j, a), jobs):
            group, code, b = job[:3], job[3], job[4]
            rows[code, b] = data
            if a.suite == 'baseline' and code != 'old':
                for old, current in zip(rows['old', b], data):
                    assert set(current)-EXTRA == set(old)-EXTRA
                    assert all(current[k] == old[k] for k in set(old)-EXTRA), (job, old['seed'])
            if b == 5:
                group_rows = [aggregate(a.suite, group, rows, code, codes[0], x) for x in range(-1, 6)]
                report.extend(group_rows)
                print(*group, code, group_rows[0]['pct'], group_rows[0]['diff'], flush=True)
                if code == codes[-1]:
                    rows.clear()
    with (a.folder/'summary.csv').open('w', encoding='utf-8-sig', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=report[0], lineterminator='\n')
        writer.writeheader()
        writer.writerows(report)
    print('PASS', n*len(jobs), 'voyages and', len(report), 'cohort rows')


if __name__ == '__main__':
    main()
