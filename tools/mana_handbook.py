#!/usr/bin/env python3
"""Rebuild or check the 0.5.3 playtest panel from paired trials and 64 decision subsets."""
import argparse
import csv
import json
import re
from pathlib import Path
from mana_rates import names, cols

root = Path(__file__).resolve().parents[1]
docs = root / 'docs'
book = docs / 'captains.html'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--update', action='store_true')
args = parser.parse_args()

def read_group(label, release='v053'):
    source = docs / 'trials' / f'{release}-{label}.csv'
    with source.open(encoding='utf8') as fp:
        rows = list(csv.reader(fp))[1:]
    group = []
    assert len(rows) == 35
    for i, mode in enumerate(cols):
        block = []
        for j, build in enumerate(names + ['合计']):
            row = rows[7 * i + j]
            assert row[:2] == [mode, build]
            item = [int(row[k]) for k in [3,2,8,9,11,12,13]]
            item += [float(row[k]) for k in [17,18,19,20]]
            win,n,battles,casts,low,mid,high = item[:7]
            assert 0 < win <= n and 0 < casts <= battles and casts <= low + mid + high
            assert round(100 * win / n, 2) == float(row[4])
            block.append(item)
        for k in range(7):
            assert sum(r[k] for r in block[:6]) == block[6][k]
        group.append(block)
    return group

legacy = read_group('combined', 'v052')
all_runs, main, hold = [read_group(label) for label in ['combined', 'main', 'hold']]
for i, size in enumerate([900, 900, 1440, 480, 480]):
    for j in range(7):
        a, b = main[i][j], hold[i][j]
        assert a[1] == b[1] == size * (6 if j == 6 else 1)
        assert [x+y for x,y in zip(a[:7],b[:7])] == all_runs[i][j][:7]
def read_csv(label):
    # The Black Tide scoring experiment is common to 0.5.1 and 0.5.2.
    prefix='v051' if label in ('subsets','weights') else 'v052'
    with (docs/'trials'/f'{prefix}-{label}.csv').open(encoding='utf8') as f:
        return list(csv.reader(f))[1:]

def decision_table():
    subsets = read_csv('subsets')
    assert len(subsets)==64
    out=[]
    for mask,row in enumerate(subsets):
        n=list(map(int,row[:9]))
        assert n==[mask,*[(mask>>i)&1 for i in range(6)],5760,n[8]]
        passed=[int(x) for x in row[10:13]]
        builds=[int(x) for x in row[27:33]]
        assert sum(builds)==n[8] and all(0<=x<=960 for x in builds)
        assert 5760>=passed[0]>=passed[1]>=passed[2]>=n[8]
        out.append([n[8],*builds,*passed])
    for mask,mode in [(0,3),(63,4)]:
        assert out[mask][:7]==[legacy[mode][j][0] for j in (6,0,1,2,3,4,5)]
    return out

def tide_table():
    stops=read_csv('high-stops')
    out=[]
    for group in ['合计',*names,'随机','补货','避险']:
        versions=[]
        for version in ['0.5.0','0.5.2']:
            rows=[r for r in stops if r[:2]==[version,group]]
            assert [int(r[2]) for r in rows]==list(range(1,31))
            n=int(rows[0][3])
            periods=[]
            for start,end in ((1,10),(11,19),(20,20),(21,29),(30,30)):
                lost=sum(int(r[6])for r in rows[start-1:end])
                assert n==int(rows[start-1][3]) and lost<n
                periods.append([lost,n])
                n-=lost
            if version=='0.5.2' and group in names+['合计']:
                assert n==legacy[1][(names+['合计']).index(group)][0]
            versions.append(periods)
        out.append(versions)
    return out

def elite_table():
    rows = read_csv('high-waves')
    voyages = read_csv('high-elites')
    assert len(rows) == 80
    results = []
    for policy in ['普通','主动配装']:
        groups = []
        clears = []
        for release in ['0.5.1','0.5.2']:
            trip, = [r for r in voyages if r[:3]==[policy,release,'六派合计']]
            assert int(trip[3])==5760
            clears.append(int(trip[4]))
        for foe in ['合计','沉舰鲸','铁拳虾','幽帆号']:
            series = []
            for wave in range(1,6):
                pair = []
                for release in ['0.5.1','0.5.2']:
                    row, = [r for r in rows if r[:4]==[policy,release,str(wave),foe]]
                    reached,lost = map(int,row[4:6])
                    assert 0<=lost<reached<=5760
                    pair.append([lost,reached])
                series.append(pair)
            groups.append(series)
        for i in range(5):
            for j in range(2):
                assert groups[0][i][j]==[sum(g[i][j][k] for g in groups[1:]) for k in range(2)]
        results.append([groups,clears])
    return results

def insurance_note():
    row, = [r for r in read_csv('insurance') if r[:4]==['财富积累','10','20','合计']]
    assert int(row[4])==1800 and int(row[5])==legacy[1][5][0]
    return [int(row[5]),int(row[6])]

def linked_table():
    with (docs / 'trials/v053-links.csv').open(encoding='utf8') as fp:
        rows = list(csv.reader(fp))[1:]
    assert len(rows) == 35
    result = []
    for i, mode in enumerate(cols):
        block = []
        for j, build in enumerate(names + ['合计']):
            row = rows[7*i+j]
            assert row[:2] == [mode, build]
            counts = list(map(int, row[2:]))
            assert len(counts)==12 and counts[:2]==all_runs[i][j][1:3]
            assert all(count>=0 for count in counts)
            block.append(counts)
        assert [sum(c) for c in zip(*block[:6])] == block[6]
        result.append(block)
    return result

def score_table(current=False):
    if current:
        with (docs / 'trials/v053-weights.csv').open(encoding='utf8') as fp:
            rows = list(csv.reader(fp))[1:]
    else:
        rows=read_csv('weights')
    assert [int(r[0]) for r in rows]==list(range(58))
    assert len(set(r[1]for r in rows))==58
    return [[score,[r[1] for r in rows if int(r[2])==score]]
            for score in sorted({int(r[2])for r in rows},reverse=True)]

text = book.read_text(encoding='utf8')
fresh = text
for key,source in [('currentTrials',[all_runs, main, hold]),('policyTrials',decision_table()),
                   ('tideTrials',tide_table()),('policyWeights',score_table()),
                   ('currentWeights',score_table(True)),('currentLinks',linked_table()),
                   ('eliteTrials',elite_table()),('insuranceTrials',insurance_note())]:
    data=json.dumps(source,separators=(',', ':'),ensure_ascii=False)
    fresh, changed = re.subn(r'^const '+key+'=.*?;$', 'const '+key+'='+data+';', fresh, flags=re.M)
    assert changed == 1

if args.update:
    book.write_text(fresh, encoding='utf8')
elif text != fresh:
    raise SystemExit('Stale 0.5.3 playtest panel. Run python3 tools/mana_handbook.py --update')
print('PASS 50,400 voyages, 6 branches, 5 routes, two independent cohorts and the 0.5.3 handbook')
