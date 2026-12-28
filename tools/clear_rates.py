#!/usr/bin/env python3
"""Account for recorded voyages by captain with equal weight per routing policy."""
import argparse
import csv
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
from waves import read, reconcile, PROFILES  # noqa: E402

CAPTAINS = ('炮手', '铁卫', '私掠者')
TIDES = ('平潮', '涨潮', '黑潮')


def groups(directory, prefix, full_only=False):
    standard = [p for p in PROFILES if not full_only or p[0] == 2]
    for cap in (7, 10):
        for stem, profiles, policies, sample in [('waves', standard, 3, 150), ('black', [(2, 2)], 4, 180)]:
            data = read(directory / f'{prefix}{stem}-{cap}.csv', cap, profiles, policies)
            totals = reconcile(data, profiles, policies, sample)
            for tier, tide in profiles:
                for who, captain in enumerate(CAPTAINS):
                    left = sample * policies
                    checkpoints = []
                    for sector in range(1, 4):
                        left -= sum(v['lost'] for k, v in data.items()
                                    if k[:2] == (tier, tide) and k[3:5] == (who, sector))
                        checkpoints.append(left)
                    wins = sum(totals[tier, tide, lane, who] for lane in range(policies))
                    assert wins == left and 0 <= left <= sample * policies
                    yield [cap, tier, TIDES[tide], captain, sample, policies, sample * policies,
                           *checkpoints, f'{wins / (sample * policies):.1%}']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prefix', default='', help='Archived CSV prefix, e.g. v045-')
    parser.add_argument('--build', action='store_true', help='Read freshly simulated build/*.csv')
    parser.add_argument('--holdout', action='store_true', help='Use separate full-upgrade seeds starting at 5001')
    parser.add_argument('--combined', action='store_true', help='Pool the two full-upgrade cohorts')
    args = parser.parse_args()
    if args.combined and (args.prefix or args.holdout or args.build):
        parser.error('--combined reads both recorded cohorts in docs/trials')
    folder = ROOT / ('build' if args.build else 'docs/trials')
    if args.holdout and args.build:
        folder /= '046-holdout'
    prefix = 'v046-holdout-' if args.holdout and not args.build else args.prefix
    rows = list(groups(folder, prefix, args.holdout))
    expected = (18, 9720) if args.holdout else (30, 15120)
    assert (len(rows), sum(r[6] for r in rows)) == expected
    if args.combined:
        other = list(groups(folder, 'v046-holdout-', True))
        rows = [r for r in rows if r[1] == 2]
        assert len(other) == len(rows) == 18
        for a, b in zip(rows, other):
            assert a[:7] == b[:7]
            for i in (4, 6, 7, 8, 9):
                a[i] += b[i]
            a[10] = f'{a[9] / a[6]:.1%}'
        assert sum(r[6] for r in rows) == 19440
    out = csv.writer(sys.stdout, lineterminator='\n')
    out.writerow(['连线格数上限', '建设等级', '难度', '船长', '每种策略种子数', '选路策略数', '出航',
                  '通过第一关', '通过第二关', '通关', '通关率'])
    out.writerows(rows)


if __name__ == '__main__':
    main()
