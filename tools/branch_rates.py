#!/usr/bin/env python3
"""Validate the paired 0.4.6 pilot logs, then write the branch study tables."""
import argparse
from collections import Counter, defaultdict, namedtuple
import csv
from itertools import product
from math import sqrt
from statistics import mean, stdev

from run_branches import ROOT, blocks, filename, opening_blocks

TRIALS = ROOT / 'docs' / 'trials'
CAPTAINS = ('炮手', '铁卫', '私掠者')
TIDES = ('平潮', '涨潮', '黑潮')
NAMES = (('重炮压制', '破蟹连射'), ('盾壁反击', '盾炮轮转'), ('赏金火力', '财富积累'))
ITEMS = (((35, 36, 37), (32, 33, 34)), ((38, 43, 40), (39, 41, 42)), ((44, 45, 46), (47, 48, 49)))
ROUTES = ('随机', '补给优先', '避险', '避险兼猎强敌')
Row = namedtuple('Row', 'length tide policy captain seed mode opening last win branch0 branch1 '
                 'second third rolls fee lamps changed hp gold turns payout gear')


def read_block(key):
    length, tide, first, mode, captain = key
    n = 180 if tide == 2 else 150
    expected = set(product(range(first, first+n), range(4 if tide == 2 else 3)))
    rows = {}
    with filename(key).open(encoding='ascii', newline='') as fp:
        data = csv.reader(fp)
        assert next(data) == list(Row._fields), key
        for cells in data:
            r = Row(*map(int, cells))
            pair = (r.seed, r.policy)
            assert pair not in rows and pair in expected, (key, r)
            assert (r.length, r.tide, r.mode, r.captain) == (length, tide, mode, captain), r
            assert r.win in (0, 1) and 1 <= r.last <= 30 and (not r.win or r.last == 30), r
            assert 0 <= r.hp and r.win == (r.hp > 0) and min(r.gold, r.payout) >= 0, r
            assert 0 <= r.branch0 <= 3 and 0 <= r.branch1 <= 3 and r.gear >= r.branch0+r.branch1, r
            assert (r.opening == -1) == (r.last == 1), r
            assert 0 <= r.fee <= 4*r.rolls and r.fee % 4 == 0 and r.lamps >= 0, r
            assert mode in (2, 3) or not (r.lamps or r.fee or r.rolls), r
            if mode >= 4:
                assert r.changed in (0, 1), r
            if mode == -1 or mode == 6:
                assert r.second == r.third == 0, r
                if mode == -1:
                    assert not r.changed, r
                else:
                    assert r.opening < 20, r
            else:
                b = mode % 2
                assert r.opening == -1 or r.opening in ITEMS[captain][b], r
                count = (r.branch0, r.branch1)[b]
                assert (count >= 1) == (r.opening != -1), r
                assert (count >= 2) == bool(r.second) and (count == 3) == bool(r.third), r
                assert 0 <= r.second <= r.last and (not r.third or r.second <= r.third <= r.last), r
            rows[pair] = r
    assert rows.keys() == expected, key
    return rows


def progression(rows):
    return (len(rows), sum(r.last > 10 for r in rows), sum(r.last > 20 for r in rows), sum(r.win for r in rows))


def check_control(data):
    # Check all full-build counts against both original seed batches and their combined publication.
    for first, name in ((1, 'rates'), (5001, 'holdout'), (0, 'combined')):
        checked = set()
        with (TRIALS / f'v046-{name}.csv').open(encoding='utf-8-sig', newline='') as fp:
            for line in list(csv.reader(fp))[1:]:
                if line[1] != '2':
                    continue
                key = int(line[0]), TIDES.index(line[2]), CAPTAINS.index(line[3])
                rows = [r for r in data[key][-1].values() if not first or first <= r.seed < first+180]
                assert progression(rows) == tuple(map(int, line[6:10])), (name, key, progression(rows), line)
                checked.add(key)
        assert checked == data.keys()
    # Independently recover old per-policy and per-sector losses from the original enemy tables.
    historic, current = Counter(), Counter()
    for length, first, kind in product((7, 10), (1, 5001), ('waves', 'black')):
        name = ('v046-holdout-' if first == 5001 else '') + f'{kind}-{length}.csv'
        with (TRIALS / name).open(encoding='utf-8-sig', newline='') as fp:
            for row in csv.DictReader(fp):
                if row['level'] == '2':
                    k = length, first, int(row['hard']), int(row['captain']), int(row['policy']), int(row['sector'])
                    historic[k] += int(row['lost'])
    for (length, tide, captain), group in data.items():
        for r in group[-1].values():
            if not r.win:
                current[length, 1 if r.seed < 5001 else 5001, tide, captain, r.policy, (r.last-1)//10+1] += 1
    assert sum((historic-current).values()) == sum((current-historic).values()) == 0, (historic-current, current-historic)
    print('PASS control matches 54 published rows and all per-route sector losses across 8 enemy tables')


def load():
    data = defaultdict(lambda: defaultdict(dict))
    for key in blocks():
        length, tide, _, mode, captain = key
        dest = data[length, tide, captain][mode]
        rows = read_block(key)
        assert dest.keys().isdisjoint(rows)
        dest.update(rows)
    assert len(data) == 18
    for group in data.values():
        assert set(group) == {-1, 0, 1, 2, 3}
        for mode in range(4):
            assert group[mode].keys() == group[-1].keys()
            for k, r in group[mode].items():
                random = group[-1][k]
                assert (r.opening == -1) == (random.opening == -1)
                assert r.opening == group[mode % 2][k].opening
                if not (r.changed or r.rolls or r.lamps):
                    assert r._replace(mode=-1, second=0, third=0) == random, (random, r)
    count = sum(len(block) for group in data.values() for block in group.values())
    assert count == 97200
    print(f'PASS {count:,} paired voyages, legal openings, inventory, fees, stages and no-op choices')
    check_control(data)
    return data


def pct(n, d):
    return f'{100*n/d:.1f}%'


def paired(a, b):
    """Percentage-point difference. One observation per seed, averaging that seed's route policies."""
    assert a.keys() == b.keys()
    by_seed = defaultdict(list)
    flips = Counter()
    for k, r in a.items():
        d = r.win - b[k].win
        flips[d] += 1
        by_seed[r.seed].append(d)
    assert len({len(v) for v in by_seed.values()}) == 1
    diffs = [100*mean(v) for v in by_seed.values()]
    value = mean(diffs)
    half = 1.96*stdev(diffs)/sqrt(len(diffs))
    return [flips[1], flips[-1], *(f'{x:+.2f}' for x in (value, value-half, value+half))]


def summary(group, b, refresh):
    mode = b + (2 if refresh else 0)
    rows = list(group[mode].values())
    n, first, second, wins = progression(rows)
    complete = sum(bool(r.third) for r in rows)
    dual = sum(r.branch0 == r.branch1 == 3 for r in rows)
    base_wins = sum(r.win for r in group[-1].values())
    base_full = sum((r.branch0, r.branch1)[b] == 3 for r in group[-1].values())
    def avg(field):
        return f'{mean(getattr(r, field) for r in rows):.2f}'
    return [
        n, first, second, wins, pct(wins, n), pct(base_wins, n), pct(base_full, n),
        pct(sum(bool(r.second) for r in rows), n), pct(sum(0 < r.third <= 10 for r in rows), n),
        pct(sum(0 < r.third <= 20 for r in rows), n), complete, pct(complete, n), pct(dual, n),
        pct(sum(bool(r.rolls or r.lamps) for r in rows), n), avg('rolls'), avg('fee'), avg('lamps'),
        pct(sum(bool(r.lamps) for r in rows), n),
        *paired(group[mode], group[-1]), *paired(group[mode], group[b]),
    ]


def output(name, header, lines):
    path = TRIALS / f'v046-{name}.csv'
    with path.open('w', encoding='utf-8', newline='') as fh:
        writer = csv.writer(fh, lineterminator='\n')
        writer.writerow(header)
        for row in lines:
            assert len(row) == len(header)
            writer.writerow(row)
    print(f'{len(lines)} rows in {path.relative_to(ROOT)}')


def write_tables(data):
    rates, comparisons, routes = [], [], []
    for length, tide, c in product((10, 7), range(3), range(3)):
        group = data[length, tide, c]
        prefix = [length, TIDES[tide], CAPTAINS[c]]
        for refresh, label in enumerate(('只优先', '优先并重选')):
            a, b = 2*refresh, 2*refresh+1
            for branch in (0, 1):
                rates.append([*prefix, NAMES[c][branch], label, *summary(group, branch, refresh)])
            for start in (0, 1, 5001):
                def subset(mode):
                    return {k: v for k, v in group[mode].items() if not start or start <= k[0] < start+180}
                x, y = subset(a), subset(b)
                comparisons.append([*prefix, label, *NAMES[c], start or '合并', len(x),
                                    sum(r.win for r in x.values()), sum(r.win for r in y.values()), *paired(x, y)])
        for p in range(4 if tide == 2 else 3):
            for mode in (-1, 0, 1, 2, 3):
                rows = [r for r in group[mode].values() if r.policy == p]
                n, first, second, wins = progression(rows)
                label = '随机' if mode == -1 else ('只优先' if mode < 2 else '优先并重选')
                name = '无' if mode == -1 else NAMES[c][mode % 2]
                routes.append([*prefix, ROUTES[p], label, name, n, first, second, wins, pct(wins, n),
                               sum(r.branch0 == 3 for r in rows), sum(r.branch1 == 3 for r in rows),
                               sum(r.rolls for r in rows), sum(r.fee for r in rows), sum(r.lamps for r in rows)])
    common = ['连线格数上限', '难度', '船长']
    diff = ['反败为胜', '由胜转败', '净增百分点', '配对下限', '配对上限']
    output('branches', [*common, '目标流派', '方式', '出航', '过第一关', '过第二关', '通关', '通关率',
                        '随机通关率', '随机同派三件率', '至少两件率', '首港结束前三件率', '第二港结束前三件率',
                        '三件局数', '三件率', '双流派齐全率', '有重选局占比', '每局普通重选次数',
                        '每局重选金币', '每局重选灯火', '用灯局占比', *['比随机'+s for s in diff],
                        *['比只优先'+s for s in diff]], rates)
    output('branch-pairs', [*common, '方式', '流派甲', '流派乙', '起始种子', '每派出航',
                            '甲通关', '乙通关', *['甲比乙'+s for s in diff]], comparisons)
    output('branch-routes', [*common, '路线偏好', '方式', '目标流派', '出航', '过第一关',
                             '过第二关', '通关', '通关率', '第一流派三件局数', '第二流派三件局数',
                             '普通重选总次数', '重选总金币', '重选总灯火'], routes)


def opening_controls(data):
    """Hold all later choices random to separate the first reward from subsequent targeting."""
    openings = defaultdict(lambda: defaultdict(dict))
    for key in opening_blocks():
        length, tide, _, mode, c = key
        rows = read_block(key)
        openings[c][mode].update(rows)
    results = []
    for c in range(3):
        group = data[10, 2, c]
        initial = openings[c]
        assert len(initial) == 3 and all(v.keys() == group[-1].keys() for v in initial.values())
        # Reconstruct the random policy by following the arm that drew
        # exactly its opening. Every downstream endpoint must agree.
        for k, r in group[-1].items():
            for b in (0, 1):
                assert initial[4+b][k].opening == group[b][k].opening
            same = [v[k] for v in initial.values() if v[k].opening == r.opening]
            assert len(same) == (3 if r.opening < 0 else 1)
            for x in same:
                assert x._replace(mode=-1, second=0, third=0) == r, (x, r)
        for b in (0, 1):
            arm = initial[4+b]
            for a, ref, comparison in ((arm, initial[6], '首战专属比首战船员'),
                                       (group[b], arm, '全程优先比仅首战优先')):
                n, one, two, wins = progression(a.values())
                _, base1, base2, base_wins = progression(ref.values())
                results.append([CAPTAINS[c], NAMES[c][b], comparison, n,
                                one, two, wins, pct(wins, n), base1, base2, base_wins,
                                pct(base_wins, n), *paired(a, ref)])
    print('PASS 12,960 opening controls reconstruct all 4,320 random 10-cell Black Tide voyages')
    output('branch-openings', ['船长', '目标流派', '对比', '各组出航', '实验过一关', '实验过二关',
                               '实验通关', '实验通关率', '对照过一关', '对照过二关', '对照通关',
                               '对照通关率', '反败为胜', '由胜转败', '净增百分点', '配对下限', '配对上限'], results)


if __name__ == '__main__':
    if not __debug__:
        raise SystemExit('Run without -O so integrity checks are enabled.')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--openings', action='store_true', help='also check the separate opener controls')
    args = parser.parse_args()
    voyages = load()
    write_tables(voyages)
    if args.openings:
        opening_controls(voyages)
