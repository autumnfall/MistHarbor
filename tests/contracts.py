"""Compare identical voyage seeds with free supplies and two contract policies."""
import csv
from pathlib import Path

root = Path(__file__).resolve().parents[1]
for length in (7, 10):
    path = root / 'build' / f'contracts-{length}.csv'
    groups = {}
    with path.open(encoding='utf8') as stream:
        for row in csv.DictReader(stream):
            r = {k: int(v) for k, v in row.items()}
            key = r['policy'], r['captain'], r['seed']
            group = groups.setdefault(key, {})
            strategy = r['option']
            assert r['length'] == length and min(r.values()) >= 0
            assert strategy < 3 and strategy not in group
            assert max(key[:2]) < 3 and 1 <= r['seed'] <= 150
            assert r['crew'] + r['relic'] <= r['available'] <= r['eligible'] <= 9
            assert not r['crew'] or strategy == 1
            assert not r['relic'] or strategy == 2
            assert r['paid'] == 8*r['crew'] + 18*r['relic']
            assert r['won'] == int(r['hp'] > 0) and r['hp'] <= 41
            group[strategy] = r
    assert len(groups) == 1350
    for seed, group in groups.items():
        assert set(group) == {0, 1, 2}
        for strategy in (1, 2):
            if not group[strategy]['paid']:
                assert group[strategy] == dict(group[0], option=strategy), seed
    result = []
    for strategy in range(3):
        rows = [group[strategy] for group in groups.values()]
        sums = [sum(r[k] for r in rows) for k in ('eligible','available','crew','relic','paid','won','light','hp')]
        result.append(sums)
    baseline = root / 'docs' / 'trials' / f'contracts-{length}.csv'
    assert result == [[int(item) for item in row] for row in list(csv.reader(baseline.open()))[1:]]
    if length == 10:
        with (root/'docs/trials/shops.csv').open() as stream:
            zero = [r for r in csv.DictReader(stream) if r['sector']=='3' and r['level']=='0']
        assert sum(int(r['none']) for r in zero) == result[0][0]
        assert sum(int(r['clear']) for r in zero) == result[0][5]
    print('PASS', length, 'tiles, 1350 three-way comparisons. Wins, lights', [r[5:7] for r in result])
