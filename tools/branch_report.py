#!/usr/bin/env python3
"""Pack the local 0.4.6 route and opener tables into the standalone playtest report."""
import argparse
import csv
from itertools import product
import json
from pathlib import Path
import re
from branch_rates import CAPTAINS, NAMES, ROOT, ROUTES, TIDES, TRIALS, pct


def rows(suffix):
    with (TRIALS / f'v046-{suffix}.csv').open(encoding='utf-8-sig', newline='') as fp:
        return list(csv.DictReader(fp))


def collect():
    records = rows('branch-routes')
    index = rows('branches')
    openings = rows('branch-openings')
    assert len(records) == 300 and len(index) == 72 and len(openings) == 12
    labels = [[CAPTAINS[c], name] for c in range(3) for name in NAMES[c]]
    samples = {}
    for length, t, i in product((10, 7), range(3), range(6)):
        tide, (captain, branch) = TIDES[t], labels[i]
        cohort = [r for r in records if int(r['连线格数上限']) == length and r['难度'] == tide
                  and r['船长'] == captain and r['目标流派'] in ('无', branch)]
        for p, route in enumerate(('全部路线', *ROUTES)):
            if p == 4 and t < 2:
                continue
            entry = []
            for mode in ('随机', '只优先', '优先并重选'):
                group = [r for r in cohort if r['方式'] == mode and (not p or r['路线偏好'] == route)]
                assert len(group) == (1 if p else (4 if t == 2 else 3))
                fields = ['出航', '过第一关', '过第二关', '通关', ('第一', '第二')[i % 2] + '流派三件局数',
                          '重选总灯火', '重选总金币']
                n, one, two, wins, full, lamps, fees = [sum(int(r[k]) for r in group) for k in fields]
                assert n >= one >= two >= wins >= 0 and 0 <= full <= n
                if p == 0 and mode != '随机':
                    check, = [r for r in index if int(r['连线格数上限']) == length and r['难度'] == tide
                              and r['目标流派'] == branch and r['方式'] == mode]
                    assert [n, one, two, wins, full] == [int(check[k]) for k in
                                                        ('出航', '过第一关', '过第二关', '通关', '三件局数')]
                    assert pct(entry[0][3], n) == check['随机通关率']
                    assert pct(entry[0][4], n) == check['随机同派三件率']
                entry.append([n, one, two, wins, full, lamps, fees, pct(wins, n), pct(full, n)])
            samples[f'{length}/{p}/{i}/{t}'] = entry
    assert len(samples) == 156
    first = []
    for i, (_, name) in enumerate(labels):
        a, b = [r for r in openings if r['目标流派'] == name]
        assert a['实验通关'] == b['对照通关']
        assert int(b['实验通关']) == samples[f'10/0/{i}/2'][1][3]
        first.append([a['对照通关率'], a['实验通关率'], b['实验通关率']])
    return dict(labels=labels, tides=TIDES, samples=samples, first=first)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, default=ROOT / 'exports' / '0.4.6')
    args = parser.parse_args()
    manual = (args.out / 'MistHarbor-Design.html').read_text(encoding='utf-8')
    banner = re.search(r'url\((data:image/webp;base64,[a-zA-Z0-9+/=]+)\)', manual)[1]
    template = (ROOT / 'tools' / 'branch_report.html').read_text(encoding='utf-8')
    assert template.count('%%BANNER%%') == template.count('%%VOYAGES%%') == 1
    raw = json.dumps(collect(), ensure_ascii=False, separators=(',', ':'))
    assert '<' not in raw
    html = template.replace('%%VOYAGES%%', raw).replace('%%BANNER%%', banner)
    dest = args.out / 'MistHarbor-Trials.html'
    dest.write_text(html, encoding='utf-8')
    print(f'PASS all 156 combinations and opener controls packed in {dest.name} ({dest.stat().st_size:,} bytes)')
