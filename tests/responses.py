"""Check legal counter opportunities separately from the autopilot's win rate."""
from collections import Counter
import csv
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
STAGES = ('early', 'last', 'theft', 'dive')
MEASURES = ('seen', 'finish', 'chosen', 'shown', 'possible', 'pending', 'linked', 'stopped', 'counter_only')


def read(path, limit):
    rows = {}
    for raw in csv.DictReader(path.open(encoding='utf-8')):
        stage = raw.pop('threat')
        v = {k: int(x) for k, x in raw.items()}
        key = v['tide'], v['policy'], v['captain'], v['sector'], stage
        assert key not in rows and stage in STAGES and v['length'] == limit
        assert all(0 <= x < 3 for x in key[:3]) and key[3] in (1, 2, 3)
        assert 0 <= v['finish'] <= v['chosen'] <= v['shown'] <= v['possible'] <= v['seen']
        assert 0 <= v['pending'] <= v['seen']-v['possible']
        assert 0 <= v['stopped'] <= min(v['possible'], v['linked'])
        assert 0 <= v['counter_only'] <= min(v['linked']-v['stopped'], v['seen']-v['possible'])
        assert stage=='theft' or not v['pending']
        assert stage=='dive' or not v['linked']
        rows[key] = Counter({k: v[k] for k in MEASURES})
    for key, record in rows.items():
        if key[-1] == 'theft':
            dives = rows.get(key[:-1]+('dive',), Counter())
            assert record['pending'] == dives['linked'], key
        if key[-1] in ('last', 'dive'):
            prev = rows[key[:-1]+('early' if key[-1]=='last' else 'theft',)]
            assert record['seen'] <= prev['seen']-prev['chosen'], key
    return rows


def results(rows, tide, stage):
    return sum((v for k, v in rows.items() if k[0]==tide and k[-1]==stage), Counter())


def check():
    for limit in (7, 10):
        name = f'responses-{limit}.csv'
        live = read(ROOT/'build'/name, limit)
        assert live == read(ROOT/'docs'/'trials'/name, limit)
        for tide in range(3):
            for stage in STAGES:
                v = results(live, tide, stage)
                assert v['seen'] and v['possible']
                print(limit, tide, stage, *(v[k] for k in MEASURES))
        total = sum(live.values(), Counter())
        print(f"PASS {limit} tiles, {total['seen']} warnings, {total['finish']} direct finishes, "
              f"{total['shown']}/{total['possible']} available responses in the menu")


if __name__ == '__main__':
    check()
