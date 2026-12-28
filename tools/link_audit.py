#!/usr/bin/env python3
"""Check the 0.5.3 two-cohort design and count committed equipment effects."""
import argparse
import csv
from collections import Counter, defaultdict
from pathlib import Path

from mana_rates import cols, names, rows_from

metrics = ['battles', 'turns', 'boarded', 'mates', 'dives', 'openings', 'pearls',
           'ammo', 'mixes', 'keeps', 'seeks']
labels = ['战斗', '回合', '跳帮破蟹', '副炮手续炮', '潜水员收尾', '账房开战',
          '采珠回蓝', '熔金炮打出弹数', '洗牌总次数', '罗盘留原盘', '寻宝换货']


def audit(root):
    totals = defaultdict(Counter)
    attrition = defaultdict(Counter)
    for first in (12001, 23001):
        keys = set()
        for path in sorted((root / f'final-{first}').glob('runs-*.csv')):
            for row in rows_from(path):
                branch = 2 * row['captain'] + row['mode']
                group = row['tide'] if row['variant'] == 4 else row['variant'] - 2
                key = (group, branch, row['seed'], row['policy'])
                assert key not in keys, key
                keys.add(key)
                assert row['tide'] == min(group, 2)
                assert all(row[f] >= 0 for f in metrics)
                assert row['boarded'] <= row['battles'] and row['openings'] <= row['battles']
                assert max(row['dives'], row['pearls']) <= 2 * row['battles']
                assert row['mates'] <= row['turns']
                assert row['ammo'] <= row['low'] + 2 * row['mid'] + 3 * row['high']
                assert row['keeps'] <= row['mixes'] <= 4 * row['battles']
                assert row['seeks'] <= 1 + (row['last'] - 1) // 10
                assert not row['over14'] and 3 <= row['longest'] <= 14
                for b in (branch, 6):
                    counts = totals[group, b]
                    counts['runs'] += 1
                    counts['win'] += row['win']
                    counts.update({k: row[k] for k in metrics})
                    if not row['win']:
                        assert 1 <= row['last'] <= 30
                        attrition[group, b][row['last']] += 1
        expected = {(i, b, first + j, policy)
                    for i, n in enumerate((300, 300, 360, 480, 480))
                    for policy in (range(3) if i < 2 else range(4) if i == 2 else [i + 1])
                    for b in range(6) for j in range(n)}
        assert keys == expected, (first, len(expected - keys), len(keys - expected))
    with (root / 'verified/rates.csv').open(encoding='utf8') as src:
        rates = {(r[0], r[1]): (int(r[2]), int(r[3])) for r in list(csv.reader(src))[1:]}
    assert len(rates) == 35
    with (root / 'links.csv').open('w', newline='', encoding='utf8') as out:
        writer = csv.writer(out, lineterminator='\n')
        writer.writerow(['难度', '流派', '出航', *labels])
        for (i, b), data in sorted(totals.items()):
            label = cols[i], (names + ['合计'])[b]
            assert rates[label] == (data['runs'], data['win'])
            writer.writerow([*label, data['runs'], *(data[k] for k in metrics)])
    # Count losses against the number that actually reached that stop.
    with (root / 'attrition.csv').open('w', newline='', encoding='utf8') as out:
        writer = csv.writer(out, lineterminator='\n')
        writer.writerow(['难度', '流派', '站点', '抵达', '沉没', '通过', '到站后沉没率%'])
        for (i, b), data in sorted(totals.items()):
            reached = data['runs']
            for station in range(1, 31):
                lost = attrition[i, b][station]
                assert 0 <= lost <= reached
                writer.writerow([cols[i], (names + ['合计'])[b], station, reached, lost,
                                 reached - lost, round(100 * lost / reached, 2) if reached else ''])
                reached -= lost
            assert reached == data['win']
    overall = sum((totals[i, 6] for i in range(5)), Counter())
    assert overall['runs'] == 50400 and all(overall[k] for k in metrics)
    print('PASS 50,400 unique route, seed and build combinations, legal usage counts')
    print(' '.join(f'{name} {overall[k]}' for name, k in zip(labels, metrics)))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('study', type=Path)
    audit(parser.parse_args().study)
