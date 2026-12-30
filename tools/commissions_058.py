"""Repeated 0.5.8 or 0.5.9 voyages, with only earned honors and lamp income.

Compare optional lighthouse orders over the identical 0.5.7 fresh starts.
The native process re-encodes, decodes and compares every checkpoint.
"""
from concurrent.futures import ThreadPoolExecutor
from collections import defaultdict
from itertools import product
from pathlib import Path
from statistics import median
import os
import csv
import argparse
import subprocess

MODES = ('tour', 'climb')
POLICIES = ('skip', 'free', 'reserve', 'always')
TITLES = tuple(hero+order+'称号' for hero in ('炮手', '铁卫', '私掠者') for order in ('疾航', '破甲', '引潮'))


def scenario(job, a):
    style, column, first = job
    convoy = getattr(a, 'convoy', False)
    policy = column if column < 4 else column-3
    path = a.raw / f'{style}-{column}-{first}.csv'
    if not a.read:
        env = {k: v for k, v in os.environ.items() if not k.startswith('MH_')}
        env.update(MH_PRE_ARTS='1', MH_CAREER_TASKS=str(policy), MH_MANA_AUDIT='1')
        if not convoy:
            env['MH_PRE_CONVOY'] = '1'
        elif column >= 4:
            env['MH_CAREER_AIM'] = '1'
        cmd = [a.exe, 6, 14, '--career', first, a.steps, 'fresh', style, '532']
        data = subprocess.run(list(map(str, cmd)), env=env, capture_output=True)
        if data.returncode or data.stderr:
            raise RuntimeError((job, data.returncode, data.stderr[-500:]))
        path.write_bytes(data.stdout)
    with path.open(encoding='utf8') as f:
        rows = [{k: int(v) for k, v in line.items()} for line in csv.DictReader(f)]
    assert len(rows) == a.steps*6
    for j in range(6):
        previous = defaultdict(int)
        for i, r in enumerate(rows[j*a.steps:(j+1)*a.steps], 1):
            assert r['id'] == first+j and r['step'] == i and r['seed'] == 3100+70*r['id']+i
            assert (r['captain'], r['branch']) == ((i-1+r['id']) % 3, (i-1+r['id']) % 2)
            assert r['visits'] == i and r['recorded'] == min(16, i)
            assert (r['start'], r['rank']) == (previous['balance'], previous['level'])
            assert r['balance'] == r['start']-r['rerolls']-r['flagCost']+r['earned']-r['spent'] >= 0
            assert r['bonus'] == 6*(r['sets']-previous['sets'])
            assert r['seals'] == r['newSeals']+previous['seals']
            assert r['bound'] == r['newBindings']+previous['bound']
            assert r['bound'] <= r['ready'] <= r['seals']//2 and r['sets'] <= r['seals']//3
            assert r['conversion'] == r['gold']//10
            assert not r['prize'] or (r['pack'] >= 7 and r['stop'] > 1 and r['prize'] == 3)
            if r['pack'] >= 7:
                assert previous['bound']
            for c in ('lessons', 'level', 'plans', 'seals', 'bound', 'ready', 'sets', 'badges', 'honors', 'titles'):
                assert previous[c] <= r[c]
            mask, expense, gained = previous['mask'], 0, 0
            for sea in range(3):
                code = r[f'task{sea+1}']
                if not code:
                    continue
                task, n = code & 3, (code >> 2) & 3
                goal = [0, 3, 3, 2][task]
                assert policy and 0 < code < 128 and task and n <= goal and r['stop'] > sea*10
                offset = (r['captain']*3+task-1)*3
                bit = 1 << (offset+sea)
                if code & 16:
                    assert policy >= 2 and (mask >> offset) & 7
                    expense += 18
                    assert r['start']-expense >= (90 if policy == 2 else 0)
                if code & 32:
                    assert n == goal and r['stop'] >= 10*(sea+1)
                    gained += 3
                assert bool(code & 64) == (bool(code & 32) and not mask & bit)
                if code & 64:
                    mask |= bit
            assert (r['flagCost'], r['taskPay']) == (expense, gained)
            assert r['mask'] == mask and r['honors'] == mask.bit_count()
            assert r['honors'] == r['newHonors']+previous['honors']
            assert r['titles'] == sum((mask >> (3*k) & 7) == 7 for k in range(9))
            assert r['earned'] >= gained+r['bonus']+r['conversion']
            previous = r
    return (style, column), rows


def aggregate(style, policy, records, a):
    assert len(records) == a.accounts*a.steps
    totals = defaultdict(int)
    for step in range(1, a.steps+1):
        rows = [s for s in records if s['step'] == step]
        assert len({v['id'] for v in rows}) == a.accounts
        def num(k, threshold):
            return sum(s[k] >= threshold for s in rows)
        def total(k):
            return sum(s[k] for s in rows)
        for k in ('win', 'earned', 'bonus', 'rerolls', 'spent', 'flagCost', 'taskPay'):
            totals[k] += total(k)
        totals['signed'] += sum(bool(r[f'task{i}']) for i in range(1, 4) for r in rows)
        assert totals['earned']-totals['rerolls']-totals['spent']-totals['flagCost'] == total('balance')
        by_title = [sum((s['mask'] >> (3*i) & 7) == 7 for s in rows) for i in range(len(TITLES))]
        assert sum(by_title) == total('titles') and min(by_title) >= num('titles', 9)
        key = POLICIES[policy] if policy < 4 else POLICIES[policy-3]+'-aim'
        yield [style, key, step, len(rows), total('win'), totals['win'],
               num('level', 16), num('lessons', 9), num('plans', 3), num('bound', 1),
               num('bound', 18), num('sets', 18), total('bound'), total('seals'), num('honors', 1),
               num('titles', 1), num('titles', 9), total('titles'), total('honors'),
               totals['signed'], totals['taskPay']//3, totals['flagCost']//18,
               *(totals[k] for k in ('earned', 'taskPay', 'flagCost', 'rerolls', 'spent')),
               total('balance'), median(r['balance'] for r in rows), num('balance', 100), num('balance', 300), *by_title]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('raw', type=Path)
    p.add_argument('--exe', type=Path, default=Path('build/long-study'))
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--accounts', type=int, default=108)
    p.add_argument('--steps', type=int, default=36)
    p.add_argument('--jobs', type=int, default=4)
    p.add_argument('--read', action='store_true')
    p.add_argument('--convoy', action='store_true', help='0.5.9 rules, with three additional task-aware policies')
    p.add_argument('--reference', type=Path, help='Optional folder of matched 0.5.7 career CSVs')
    a = p.parse_args()
    assert 6 <= a.accounts <= 996 and a.accounts % 6 == 0 and 1 <= a.steps <= 60 and a.jobs >= 1
    a.raw.mkdir(exist_ok=True, parents=True)
    groups = defaultdict(list)
    assert not (a.convoy and a.reference)
    work = list(product(MODES, range(7 if a.convoy else len(POLICIES)), range(0, a.accounts, 6)))
    with ThreadPoolExecutor(max_workers=a.jobs) as pool:
        for key, records in pool.map(lambda x: scenario(x, a), work):
            if a.reference and key[1] == 0:
                with (a.reference/f'057-fresh-{key[0]}-{records[0]["id"]}.csv').open() as f:
                    base = list(csv.DictReader(f))
                assert len(base) == len(records)
                for current, old in zip(records, base):
                    assert all(current[k] == int(v) for k, v in old.items()), (key, current['id'], current['step'])
            groups[key].extend(records)
            if len(groups[key]) == a.steps*a.accounts:
                print('Loaded', key, len(groups[key]), flush=True)
    a.out.parent.mkdir(exist_ok=True, parents=True)
    with a.out.open('w', encoding='utf-8-sig', newline='') as f:
        writer = csv.writer(f, lineterminator='\n')
        writer.writerow(['节奏','委托策略','航次','账号','当局通关','累计通关','满建设','满研习','三改装','解锁预领','全预领','全传承',
                         '已绑定合计','遗物印记合计','取得首印','取得称号','全称号','称号合计','委托印记合计',
                         '累计接取','累计交付','累计升旗','累计结算灯火','累计交付灯火','累计升旗灯火','累计重选灯火','累计建设解锁',
                         '结余合计','余额中位数','余额至少100','余额至少300',*TITLES])
        for key, records in groups.items():
            writer.writerows(aggregate(*key, records, a))
    print('PASS', a.accounts*a.steps*len(groups), 'voyages, cold restarts, seals, settlements and balance accounting')


if __name__ == '__main__':
    main()
