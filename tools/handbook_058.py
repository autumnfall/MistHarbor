"""Audit the aggregate lighthouse trials and synchronize the bundled guide."""
import argparse
import csv
import io
import json
from itertools import product
from pathlib import Path
import re

from banners_058 import PROFILES, ROUTES, SUITES, TIDES, names
from commissions_058 import MODES, POLICIES, TITLES

ROOT = Path(__file__).resolve().parents[1]
ACCOUNTS, STEPS = 108, 36


def catalog():
    raw = (ROOT/'src/commissions.cpp').read_text(encoding='utf8').split('missions[Assignments]={', 1)[1].split('};', 1)[0]
    result = []
    for fields, labels, required in re.findall(r'\{([^{}]+),\s*\{([^{}]+)\},([0-9])\}', raw):
        words, = csv.reader(io.StringIO(fields.strip()))
        titles, = csv.reader(io.StringIO(labels.strip()))
        assert len(words) == 5 and len(titles) == 3
        result.append([*words, titles, int(required)])
    assert len(result) == 4 and [r[-1] for r in result] == [0, 3, 3, 2]
    assert len(set(title for m in result[1:] for title in m[5])) == 9
    return result[1:]


def load(path):
    with path.open(encoding='utf-8-sig') as f:
        return list(csv.DictReader(f))


def balances(folder, suite):
    first, charts, cap, tides, builds, codes = SUITES[suite]
    rows = load(folder/f'v058-{suite}.csv')
    groups = list(product(tides, ROUTES, builds, codes))
    assert len(rows) == len(groups)*7
    result, total = {}, 0
    categories = ('entered', 'gate', 'survived', 'signed', 'ready', 'delivered', 'sunk', 'bossLost', 'damage', 'bossDamage')
    tally = ['runs', 'wins', 'turns', 'cells', 'gold', 'spending', 'flagCost', 'insurance', 'fleet']
    tally += [f'{metric}{sea}' for sea in range(1, 4) for metric in categories]
    for i, (tide, route, build, code) in enumerate(groups):
        parts = rows[i*7:i*7+7]
        key = f'{tide}-{route}-{build}-'
        output = []
        for b, item in enumerate(parts, -1):
            assert (item['tide'], item['route'], item['policy']) == (TIDES[tide], route, code)
            assert item['name'] == ('六派合计' if b < 0 else names[b])
            r = {k: int(v) for k, v in item.items() if k not in ('tide', 'name', 'route', 'policy', 'pct', 'diff', 'low', 'high')}
            assert (r['cap'], r['loadout'], r['branch'], r['first'], r['charts']) == (cap, build, b, first, charts)
            n, w = r['runs'], r['wins']
            assert 0 <= w <= n == (charts if b >= 0 else charts*6)
            assert round(100*w/n, 2) == float(item['pct'])
            assert 3*r['turns'] <= r['cells'] <= cap*r['turns']
            assert 0 <= r['insurance'] <= n and 0 <= r['fleet'] <= n
            if 0 <= b < 4:
                assert not r['insurance'] and not r['fleet']
            free, paid = code in ('111', '222', '333'), code in ('444', '555', '666')
            assert r['flagCost'] == (18*sum(r[f'entered{s}'] for s in range(1, 4)) if paid else 0)
            expected = w if code == codes[0] else result[key+codes[0]][b+1]['w']
            delta, lo, hi = [float(item[k]) for k in ('diff', 'low', 'high')]
            assert lo <= delta <= hi and abs(delta-100*(w-expected)/n) <= .00501 and abs(lo+hi-2*delta) <= .021
            assert r['entered1'] == n and r['survived3'] == w
            seas = []
            for sector in range(1, 4):
                enter, gate, survived, signed, ready, done, sunk, boss_loss, damage, boss = (
                    r[f'{metric}{sector}'] for metric in categories)
                assert 0 <= done <= ready <= signed == (enter if free or paid else 0)
                assert 0 <= done <= survived <= gate <= enter and boss_loss == gate-survived and sunk == enter-survived
                if sector != 3:
                    assert r[f'entered{sector+1}'] == survived
                assert damage >= boss >= 0
                seas.append([enter, gate, survived, ready, done])
            row = dict(n=n, w=w, d=[delta, lo, hi], t=seas, avg=round(r['cells']/r['turns'], 2),
                       lamps=r['flagCost'], falls=[r['insurance'], r['fleet']])
            if suite == 'baseline' and code != 'old':
                old = result[key+'old'][b+1]
                assert all(row[k] == old[k] for k in ('n', 'w', 'd', 'avg', 'lamps'))
                assert [x[:3] for x in row['t']] == [x[:3] for x in old['t']]
            output.append(row)
        for k in tally:
            assert int(parts[0][k]) == sum(int(r[k]) for r in parts[1:]), (key, code, k)
        result[key+code] = output
        total += output[0]['n']
    return result, total


def growth(folder, edition='058', policies=POLICIES):
    raw = load(folder/f'v{edition}-growth.csv')
    assert len(raw) == len(MODES)*len(policies)*STEPS
    summary = {}
    for i, (mode, plan) in enumerate(product(MODES, policies)):
        steps = []
        won, known, last_titles, last_unlocked = 0, 0, 0, 0
        for j, r in enumerate(raw[i*STEPS:i*STEPS+STEPS], 1):
            assert (r['节奏'], r['委托策略']) == (mode, plan)
            row = {k: int(v) for k, v in r.items() if k not in ('节奏','委托策略','余额中位数')}
            assert row['航次'] == j and row['账号'] == ACCOUNTS
            assert min(row.values()) >= 0 and row['当局通关'] <= ACCOUNTS
            won += row['当局通关']
            assert row['累计通关'] == won
            assert row['累计结算灯火'] == row['累计升旗灯火']+row['累计建设解锁']+row['累计重选灯火']+row['结余合计']
            assert row['累计升旗']*18 == row['累计升旗灯火'] and row['累计交付']*3 == row['累计交付灯火']
            assert row['累计升旗'] <= row['累计接取'] <= 3*j*ACCOUNTS
            assert known <= row['委托印记合计'] <= min(27*ACCOUNTS, row['累计交付'])
            assert last_titles <= row['称号合计'] <= row['委托印记合计']//3
            counts = [row[k] for k in TITLES]
            assert sum(counts) == row['称号合计'] and max(counts) <= row['取得称号']
            assert min(counts) >= row['全称号'] and (not steps or all(
                a <= b for a, b in zip(steps[-1]['by'], counts)))
            assert row['全称号'] <= row['取得称号'] <= row['取得首印'] <= ACCOUNTS
            assert last_unlocked <= row['已绑定合计'] <= 18*ACCOUNTS
            assert row['全预领'] <= row['解锁预领'] <= ACCOUNTS
            assert row['全传承']*54 <= row['遗物印记合计'] <= ACCOUNTS*54
            assert row['全预领']*18 <= row['已绑定合计'] <= row['解锁预领']*18
            assert row['余额至少300'] <= row['余额至少100'] <= ACCOUNTS
            assert plan != 'skip' or not row['累计接取']
            assert plan not in ('skip', 'free', 'free-aim') or not row['累计升旗']
            known, last_titles, last_unlocked = row['委托印记合计'], row['称号合计'], row['已绑定合计']
            steps.append(dict(w=won, med=float(r['余额中位数']), n=row['全预领'], all=row['全称号'],
                              seals=known, titles=last_titles, orders=row['累计接取'], paid=row['累计升旗'],
                              done=row['累计交付'], by=counts, earned=row['累计结算灯火'], spend=row['累计建设解锁'],
                              roll=row['累计重选灯火'], left=row['结余合计'], ports=row['满建设']))
        summary[mode+'-'+plan] = steps
    return summary


def source(path):
    out = dict(branch=['六派合计'] + names, tide=TIDES, accounts=ACCOUNTS,
               steps=STEPS, profiles=PROFILES, codes={}, growth=growth(path))
    simulated = 0
    seen = set()
    for suite, (first, maps, _, _, _, variants) in SUITES.items():
        assert not seen.intersection(range(first, first+maps))
        seen.update(range(first, first+maps))
        out[suite], total = balances(path, suite)
        out['codes'][suite] = variants
        simulated += total
    # Same pathing, mix and chart set as the preceding edition.
    compared = set()
    for r in load(ROOT/'docs/trials/v057-sea.csv'):
        if r['case'] != 'live' or r['route'] not in ROUTES:
            continue
        key = f"{TIDES.index(r['tide'])}-{r['route']}-0-old"
        branch = int(r['branch'])+1
        assert (key, branch) not in compared
        compared.add((key, branch))
        row = out['baseline'][key][branch]
        assert (int(r['first']), int(r['seeds']), int(r['cap'])) == SUITES['baseline'][:3]
        assert (r['name'], int(r['n']), int(r['wins'])) == (out['branch'][branch], row['n'], row['w'])
    assert len(compared) == len(TIDES)*len(ROUTES)*7
    assert simulated == 128088
    out.update(simulated=simulated, careers=len(out['growth'])*STEPS*ACCOUNTS)
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--data', type=Path, default=ROOT/'docs/trials')
    p.add_argument('--book', type=Path, default=ROOT/'docs/captains.html')
    p.add_argument('--update', action='store_true')
    a = p.parse_args()
    data = source(a.data)
    raw = content = a.book.read_text(encoding='utf8')
    for key, obj in [('commissions58', catalog()), ('study58', data)]:
        payload = json.dumps(obj, ensure_ascii=False, separators=(',', ':'), allow_nan=False)
        assert '<' not in payload and '\\' not in payload
        prefix = 'const '+key+'='
        content, n = re.subn('^'+prefix+r'.*?;$', prefix+payload+';', content, flags=re.M)
        assert n == 1
    if a.update:
        a.book.write_text(content, encoding='utf8')
    elif raw != content:
        raise SystemExit('Run python3 tools/handbook_058.py --update after verifying study summaries.')
    print('PASS 9 titles, {:,} paired voyages, {:,} continuing settlements and prior edition controls in 0.5.8'.format(
        data['simulated'], data['careers']))


if __name__ == '__main__':
    main()
