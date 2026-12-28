#!/usr/bin/env python3
"""Compare discovery, acquisitions and wins under four offline reward policies."""
import argparse
import csv
from collections import defaultdict, namedtuple
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from statistics import mean
import subprocess

from branch_rates import ROOT, TRIALS, TIDES, pct, paired, read_block
from run_branches import filename

OUT = ROOT / 'build' / 'pool'
VARIANTS = ('现行', '每港至多两件', '每港至多一件', '首港后每第二次狩猎改为物资')


def keys():
    return product((0, 1, 2, 3), (2, 1, 0), (1, 5001), (0, 1), range(3))


def path(key):
    return OUT / ('pool-' + '-'.join(map(str, key)) + '.csv')


def simulate(exe, key):
    v, tide, first, mode, captain = key
    n = 180 if tide == 2 else 150
    target = path(key)
    tmp = target.with_suffix('.tmp')
    with tmp.open('wb') as f:
        subprocess.run([exe, str(n), '10', '--pool', str(tide), str(captain), str(first),
                        str(mode), str(v)], stdout=f, check=True)
    if len(tmp.read_bytes().splitlines()) != 1 + n * (4 if tide == 2 else 3):
        raise ValueError(key)
    tmp.replace(target)
    print(target.name, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pilot', type=Path, default=ROOT / 'build/economy')
    parser.add_argument('--jobs', type=int, default=6)
    parser.add_argument('--report-only', action='store_true')
    args = parser.parse_args()
    OUT.mkdir(exist_ok=True, parents=True)
    if not args.report_only:
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            list(pool.map(lambda k: simulate(args.pilot.resolve(), k), keys()))
        print('PASS 144 batches, 77,760 voyages', flush=True)
    report()


def read(key):
    v, tide, first, mode, captain = key
    n = 180 if tide == 2 else 150
    expected = set(product(range(first, first+n), range(4 if tide == 2 else 3)))
    records = {}
    with path(key).open(encoding='ascii', newline='') as fp:
        data = csv.reader(fp)
        Record = namedtuple('Record', next(data))
        for line in data:
            r = Record(*map(int, line))
            pair = r.seed, r.policy
            assert pair in expected and pair not in records
            assert (r.variant, r.tide, r.captain, r.mode) == (v, tide, captain, mode)
            assert 0 <= r.crew <= r.seenCrew <= 20
            assert 0 <= r.common <= r.seenCommon <= 12
            assert 0 <= r.personal <= r.seenPersonal <= 6
            assert r.gear == r.crew+r.common+r.personal
            assert r.seenTotal == r.seenCrew+r.seenCommon+r.seenPersonal
            assert 0 <= r.lateOld <= r.lateMenus <= r.lateSlots
            assert 0 <= r.lateFresh <= r.lateSlots
            assert r.bought <= (6, 4, 2, 6)[v] and (r.swapped == 0 or v == 3)
            if r.last > 20:
                assert r.seen10 <= r.seen20 <= r.seenTotal
                assert r.owned10 <= r.owned20 <= r.gear
                assert r.seen20+r.lateFresh == r.seenTotal
            if r.last == 30:
                assert r.seenTotal == r.seen29 and r.owned29 == r.gear
            records[pair] = r
    assert expected == set(records)
    if v == 0:
        # Optional cross-check against the unmodified run_branches.py logs.
        old_key = (10, tide, first, mode, captain)
        if filename(old_key).exists():
            for pair, old in read_block(old_key).items():
                r = records[pair]
                for k in ('last', 'win', 'gear', 'third', 'gold', 'hp', 'turns'):
                    assert getattr(old, k) == getattr(r, k), (pair, k)
                assert r.personal == old.branch0+old.branch1
    return {(seed, policy, captain, mode): r for (seed, policy), r in records.items()}


def summarize(rows, control):
    # Exposure is measured on eventual wins and separately on everyone
    # reaching the last boss. Neither is the denominator for clear rates.
    wins = [r for r in rows.values() if r.win]
    final = [r for r in rows.values() if r.last == 30]
    n = len(rows)
    keys = ('owned10', 'owned20', 'gear', 'crew', 'common', 'personal', 'seen10', 'seen20',
            'seenTotal', 'seenCrew', 'seenCommon', 'seenPersonal', 'lateFresh', 'bought', 'swapped')
    def ratio(data, numerator, denominator):
        return pct(sum(getattr(r, numerator) for r in data), sum(getattr(r, denominator) for r in data))
    return [n, len(final), len(wins), pct(len(wins), n), *paired(rows, control),
            *(f'{mean(getattr(r, k) for r in wins):.2f}' for k in keys),
            pct(sum(r.personal == 6 for r in wins), len(wins)),
            pct(sum(r.seenPersonal == 6 for r in wins), len(wins)),
            pct(sum(r.seenTotal == 38 for r in wins), len(wins)),
            ratio(wins, 'lateOld', 'lateMenus'), ratio(wins, 'lateFresh', 'lateSlots'),
            pct(sum(bool(r.third) for r in rows.values()), n),
            f'{mean(r.seenTotal for r in final):.2f}', ratio(final, 'lateOld', 'lateMenus')]


def report():
    groups = defaultdict(dict)
    for key in keys():
        v, tide = key[:2]
        current = groups[tide, v]
        rows = read(key)
        assert current.keys().isdisjoint(rows)
        current.update(rows)
    assert sum(len(g) for g in groups.values()) == 77760
    counts = [5304, 4603, 4099]
    assert [sum(r.win for r in groups[t, 0].values()) for t in range(3)] == counts
    header = ['难度', '试验', '出航', '到达终战', '通关', '通关率', '败转胜', '胜转败',
              '比现行差值百分点', '配对下限', '配对上限', '离开首港持有', '离开第二港持有', '通关持有',
              '船员', '通用遗物', '专属遗物', '离开首港见过', '离开第二港见过', '总见过',
              '见过船员', '见过通用遗物', '见过专属', '第三关首次见到', '两港购买', '替换物资战',
              '两派全拿', '见过全部专属', '见过全部38件', '第三关无新品界面', '第三关新品卡位',
              '全部出航目标三件率', '到达终战平均见过', '到达终战第三关无新品界面']
    dest = TRIALS / 'v046-pool-study.csv'
    with dest.open('w', newline='', encoding='utf-8') as fp:
        writer = csv.writer(fp, lineterminator='\n')
        writer.writerow(header)
        for t, v in product(range(3), range(4)):
            entry = [TIDES[t], VARIANTS[v], *summarize(groups[t, v], groups[t, 0])]
            assert len(entry) == len(header)
            writer.writerow(entry)
    # Fixed-route ceiling only. Each spare would occupy one display slot
    # on a menu with zero novelty. Do not predict strength or win rate.
    with (TRIALS / 'v046-pool-reserve.csv').open('w', newline='', encoding='utf-8') as fp:
        writer = csv.writer(fp, lineterminator='\n')
        writer.writerow(['难度', '每局预留数', '基线通关局', '第三关有物品界面', '原全旧界面', '可补新品界面上限',
                         '全旧占比下限', '每局平均可补上限'])
        for t in range(3):
            wins = [r for r in groups[t, 0].values() if r.win]
            total = sum(r.lateMenus for r in wins)
            old = sum(r.lateOld for r in wins)
            for limit in range(5):
                spare = sum(min(r.lateOld, limit) for r in wins)
                writer.writerow([TIDES[t], limit, len(wins), total, old, spare,
                                 pct(old-spare, total), f'{spare/len(wins):.2f}'])
    print('PASS seed, ownership, exposure and paired outcome checks across 77,760 voyages')


if __name__ == '__main__':
    if not __debug__:
        raise SystemExit('Run without -O to enable data validation')
    main()
