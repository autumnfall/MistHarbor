"""Validate per-enemy pressure without treating a scripted clear rate as a player target."""
import csv
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TRIALS = ROOT / 'docs/trials'
SAMPLE = 150
BOSS = {1: 3, 2: 8, 3: 10}
PROFILES = [(0, 0), (1, 0), (2, 0), (2, 1)]


def read(path, length, profiles=PROFILES, policies=3):
    rows = {}
    with path.open(encoding='utf-8') as stream:
        for values in csv.DictReader(stream):
            r = {k: int(v) for k, v in values.items()}
            build = r['level'], r['hard']
            sector, foe = r['sector'], r['foe']
            key = build + (r['policy'], r['captain'], sector, foe)
            assert key not in rows and build in profiles and r['length'] == length
            assert r['policy'] < policies and r['captain'] < 3 and sector in BOSS and foe <= 14
            assert min(r.values()) >= 0
            n = r['battles']
            assert n > 0 and n <= r['entry'] <= 47 * n
            assert n <= r['turns'] and r['wounds'] <= r['strikes'] <= r['turns']
            assert r['wounds'] <= r['damage'] and r['net_loss'] <= r['entry']
            assert r['quick'] <= n and r['perfect'] + r['lost'] <= n
            assert r['lost'] <= r['danger'] <= n
            assert r['countered'] + r['finish'] <= r['visible'] <= r['turns']
            rows[key] = r
    return rows


def reconcile(rows, profiles=PROFILES, policies=3, sample=SAMPLE):
    wins = {}
    # Every departure either reaches the guard or sinks on a normal event.
    for level, hard in profiles:
        for route in range(policies):
            for captain in range(3):
                left = sample
                for sector, guard in BOSS.items():
                    prefix = level, hard, route, captain, sector
                    deaths = sum(r['lost'] for k, r in rows.items() if k[:-1] == prefix and k[-1] != guard)
                    boss = rows.get(prefix + (guard,), Counter())
                    assert deaths + boss['battles'] == left, prefix
                    left = boss['battles'] - boss['lost']
                wins[level, hard, route, captain] = left
    return wins


def summary(data, match):
    group = Counter()
    for key, row in data.items():
        if match(key):
            group.update(row)
    n = group['battles']
    return 'N={} turns={:.2f} hurt={:.2f} hull loss={:.2f} under 9 HP={:.1%}'.format(
        n, group['turns'] / n, group['damage'] / n, group['net_loss'] / n, group['danger'] / n)


if __name__ == '__main__':
    for length in (7, 10):
        old = read(TRIALS / f'v036-waves-{length}.csv', length)
        new = read(ROOT / 'build' / f'waves-{length}.csv', length)
        assert new == read(TRIALS / f'waves-{length}.csv', length)
        for data in (old, new):
            reconcile(data)
        for name, select in [
            ('early snail', lambda k: k[-2:] == (1, 7)),
            ('deep non-boss', lambda k: k[-2] == 3 and k[-1] != 10),
        ]:
            print(f'{length} {name} 0.3.6 {summary(old, select)}')
            print(f'{length} {name} live  {summary(new, select)}')
        print('PASS', SAMPLE * len(PROFILES) * 9, 'voyages and', sum(r['battles'] for r in new.values()), 'encounters')
