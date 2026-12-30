"""Reproduce the 0.6.0 paired active-skill trials, without any player data.

One map is the unit of comparison. For a given map, tide, route and build
we run all three slots from the start. Only the active skill changes.
Use --read to audit an existing run, or --resume after an interruption.
"""
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from itertools import product
from math import sqrt
from pathlib import Path
from statistics import mean, stdev
import argparse
import csv
import io
import os
import subprocess

from banners_058 import PROFILES, ROUTES, TIDES
from mana_rates import names

# None of the fitting charts are included. Harder searches use a shared
# prefix for paired sensitivity checks, never added to the headline counts.
FIRST = 74251
LIMIT = 14
SERIES = {
    'arts': (1080, 120, (2, 1, 0), 'fixed'),
    'deep': (324, 360, (2, 1, 0), 'fixed'),
    'expert': (216, 960, (2,), 'fixed'),
    'rotate': (324, 120, (2,), 'rotate'),
}
CHUNK = 108
SKILLS = (('舷侧齐射', '压制齐射', '引火连射'), ('紧急布防', '震甲反击', '轮班布防'),
          ('夺炮令', '夹击令', '回流令'))
HEROES = ('炮手', '铁卫', '私掠者')


def require(valid, note):
    if not valid:
        raise ValueError(note)


def run_batch(job, folder, args, depth, build):
    tide, route, branch, form, start = job
    hero, variant = divmod(branch, 2)
    path = folder / ('-'.join(map(str, job)) + '.csv')
    course, item, claim, reserve = PROFILES[branch] if build == 'fixed' else (-1, -1, -1, 0)
    generate = not (args.read or (args.resume and path.exists()))
    if generate:
        env = {k: v for k, v in os.environ.items() if not k.startswith('MH_')}
        env.update(MH_PORT_LEVEL='2', MH_COURSE=str(course), MH_SEAS=route, MH_TRIALS='0',
                   MH_TASK_ROUTE='000', MH_LOOT='16,0', MH_NAV_AUDIT='1', MH_LOG_AUDIT='1',
                   MH_MANA_AUDIT='1', MH_ART_AUDIT='1', MH_ACTIVE_FORM=str(form))
        if item >= 0:
            env.update(MH_HEIRLOOM=str(item), MH_CLAIM=str(claim))
        if reserve:
            env['MH_SHOP_FLOOR'] = str(reserve)
        cmd = [args.exe, CHUNK, LIMIT, '--pool', tide, hero, start, variant, 6, depth,
               '--tuning', 'CCC' if not hero else 'WWW']
        result = subprocess.run(list(map(str, cmd)), env=env, capture_output=True)
        if result.returncode or result.stderr:
            raise RuntimeError((job, result.returncode, result.stderr[-500:]))
        raw = result.stdout
    else:
        raw = path.read_bytes()
    rows = [{k: int(v) for k, v in row.items()}
            for row in csv.DictReader(io.StringIO(raw.decode('utf-8')))]
    require(len(rows) == CHUNK, path)
    for i, r in enumerate(rows):
        seed = start + i
        key = (path, seed)
        require(tuple(r[k] for k in ('seed', 'tide', 'captain', 'mode', 'form', 'edition', 'policy', 'variant'))
                == (seed, tide, hero, variant, form, 60, 5, 6), key)
        require(r['win'] == int(r['hp'] > 0) and 1 <= r['last'] <= 30, key)
        require(not r['win'] or (r['last'] == 30 and r['elites'] == sum(map(int, route))), key)
        require(not r['over14'] and 3 <= r['longest'] <= LIMIT and
                3 * r['turns'] <= r['cells'] <= LIMIT * r['turns'], key)
        require(r['wonBattles'] >= r['perfect'] and r['castBattles'] <= r['battles'], key)
        require(r['raidSaves'] <= r['repelled'] <= r['raids'] and (tide or not r['raids']), key)
        require(not any(r[k] for k in ('orders', 'flagsPaid', 'task1', 'task2', 'task3', 'refit')), key)
        require(r['firstPrize'] == (claim + 1 if r['last'] > 1 else 0), key)
        require(r['supply'] == (item - 32 + 7 if item >= 0 else 1 + seed % 3), key)
        require(r['course'] == (course if course >= 0 else 1 + seed // 3 % 3), key)
        require(r['procs'] <= r['low'] + r['mid'] + r['high'], key)
        require(r['wardUsed'] <= r['relief'] and r['artMana'] <= r['refund'], key)
        effect = (('artCut', 'artMana'), ('artDamage', 'relief'), ('artDamage', 'artMana'))
        for k in ('artCut', 'artMana', 'artDamage', 'relief'):
            require(bool(r[k]) == bool(form and r['procs'] and k == effect[hero][form - 1]), key)
    if generate:
        tmp = path.with_suffix('.tmp')
        tmp.write_bytes(raw)
        tmp.replace(path)
    return job, rows


def summarize(suite, tide, route, branch, form, rows, ref, rival=None):
    count, depth, _, policy = SERIES[suite]
    hero = branch // 2
    require(len(rows) == len(ref) == count, 'cohort length')
    require(all(r['seed'] == b['seed'] == FIRST + i for i, (r, b) in enumerate(zip(rows, ref))),
            'unmatched charts')
    changes = [r['win'] - base['win'] for r, base in zip(rows, ref)]
    delta = 100 * mean(changes)
    margin = 196 * stdev(changes) / sqrt(count)

    def total(k):
        return sum(r[k] for r in rows)
    wins = total('win')
    low, mid, high = (total(k) for k in ('low', 'mid', 'high'))
    result = dict(tide=TIDES[tide], route=route, branch=branch, name=names[branch],
                  captain=HEROES[hero], form=form, skill=SKILLS[hero][form],
                  policy=policy, cap=LIMIT, depth=depth, first=FIRST, runs=count,
                  wins=wins, pct=round(100 * wins / count, 2), baseWins=sum(r['win'] for r in ref),
                  gained=changes.count(1), lost=changes.count(-1),
                  diff=round(delta, 2), low95=round(delta - margin, 2), high95=round(delta + margin, 2),
                  longest=max(r['longest'] for r in rows), casts=low + mid + high)
    for k in ('turns', 'cells', 'battles', 'castBattles', 'low', 'mid', 'high', 'procs', 'artCut',
              'artDamage', 'artMana', 'relief', 'wardUsed', 'raids', 'repelled', 'raidSaves',
              'perfect', 'wonBattles', 'paid', 'hp', 'gold', 'slain'):
        result[k] = total(k)
    for sea in range(1, 4):
        gate = 10 * sea
        entered = sum(r['last'] > gate - 10 for r in rows)
        reached = sum(r['last'] >= gate for r in rows)
        passed = sum(bool(r['win']) or r['last'] > gate for r in rows)
        require(entered >= reached >= passed >= wins, 'impossible gate counts')
        for k, value in [('entered', entered), ('gate', reached), ('survived', passed),
                         ('lostAtGate', reached - passed), ('damage', total('loss' + str(sea))),
                         ('bossDamage', total('boss' + str(sea)))]:
            result[k + str(sea)] = value
    if suite == 'arts':
        # Preserve the exact control prefix for each separate sensitivity test.
        for n in sorted({spec[0] for name, spec in SERIES.items() if name != 'arts'}):
            require(0 < n <= count, 'invalid matched control length')
            result['first' + str(n) + 'Wins'] = sum(r['win'] for r in rows[:n])
    # Compare the two upgrades on paired charts as well. For the initial
    # spell the rival is itself, just as for the primary control columns.
    if rival is None:
        require(not form, 'missing alternative spell')
        rival = rows
    require(len(rival) == count and all(r['seed'] == s['seed'] and
            s['form'] == (3 - form if form else 0) for r, s in zip(rows, rival)), 'unmatched rival')
    result['beatOther'] = sum(r['win'] > s['win'] for r, s in zip(rows, rival))
    result['lostOther'] = sum(r['win'] < s['win'] for r, s in zip(rows, rival))
    # Do not compare a partial population with all departures. Isolate the
    # same maps on which both this spell and the initial spell reached 30.
    final = [(r, s) for r, s in zip(rows, ref) if r['last'] == s['last'] == 30]
    result['bothAtFinal'] = len(final)
    result['winsBothAtFinal'] = sum(r['win'] for r, _ in final)
    result['baseWinsBothAtFinal'] = sum(s['win'] for _, s in final)
    result['hullBothAtFinal'] = sum(r['hull3'] for r, _ in final)
    result['baseHullBothAtFinal'] = sum(s['hull3'] for _, s in final)
    return result


def write_table(path, rows):
    tmp = path.with_suffix('.tmp')
    with tmp.open('w', encoding='utf-8-sig', newline='') as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]))
        w.writeheader()
        w.writerows(rows)
    tmp.replace(path)


def run(suite, args):
    count, depth, tides, policy = SERIES[suite]
    require(count % CHUNK == 0, 'incomplete block')
    folder = args.root / suite
    key = folder / 'engine.sha256'
    if not args.read:
        stamp = sha256(args.exe.read_bytes()).hexdigest()
        if folder.exists():
            require(args.resume and key.read_text().strip() == stamp,
                    'Choose a new folder or resume with the identical simulator.')
        else:
            folder.mkdir(parents=True)
            key.write_text(stamp + '\n')
    table = []
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for tide, route in product(tides, ROUTES):
            jobs = product([tide], [route], range(6), range(3), range(FIRST, FIRST + count, CHUNK))
            data = {(b, f): [] for b in range(6) for f in range(3)}
            for job, rows in pool.map(lambda x: run_batch(x, folder, args, depth, policy), jobs):
                data[job[2], job[3]].extend(rows)
            for (branch, form), rows in data.items():
                rival = data[branch, 3 - form] if form else None
                table.append(summarize(suite, tide, route, branch, form, rows, data[branch, 0], rival))
            print('PASS', suite, TIDES[tide], route, 18 * count, 'voyages', flush=True)
    path = args.root / ('v060-' + suite + '.csv')
    write_table(path, table)
    if args.compare:
        require(path.read_bytes() == (Path('docs/trials') / path.name).read_bytes(), path)
    print('PASS', path, len(table), 'rows', sum(r['runs'] for r in table), 'voyages', flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('root', type=Path)
    p.add_argument('--jobs', type=int, default=4)
    p.add_argument('--exe', type=Path, default=Path('build/long-study'))
    p.add_argument('--only', choices=SERIES, nargs='+')
    p.add_argument('--compare', action='store_true')
    modes = p.add_mutually_exclusive_group()
    modes.add_argument('--read', action='store_true')
    modes.add_argument('--resume', action='store_true')
    args = p.parse_args()
    if not (1 <= args.jobs <= 16 and args.root.resolve().is_relative_to(Path('build').resolve())):
        p.error('Choose a directory in build/ and 1 to 16 workers.')
    for suite in dict.fromkeys(args.only or SERIES):
        run(suite, args)


if __name__ == '__main__':
    main()
