"""Reconcile the same voyages under choices available in the combat HUD."""
import csv
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def read(path, length):
    rows = {}
    with path.open(encoding='utf-8') as stream:
        for row in csv.DictReader(stream):
            values = {k: int(v) for k, v in row.items()}
            key = values['hard'], values['captain'], values['style']
            assert key not in rows
            assert values['length'] == length
            assert 0 <= values['wins'] <= values['final'] <= values['port2'] <= values['port1'] <= values['runs'] == 100
            assert 0 <= values['switches'] <= values['options'] <= values['turns']
            assert 0 <= values['shuffles'] <= values['turns'] and 0 <= values['low'] <= values['turns']
            assert values['unspent'] >= 0
            if key[2] in (0, 5, 6):
                assert not values['switches']
            if key[2] < 5:
                assert not values['shuffles']
            rows[key] = values
    assert set(rows) == {(h, c, s) for h in range(2) for c in range(3) for s in range(7)}
    return rows


trial = []
for length in (7, 10):
    name = f'plans-{length}.csv'
    rows = read(ROOT / 'build' / name, length)
    assert rows == read(ROOT / 'docs' / 'trials' / name, length), name
    for hard in range(2):
        fields = 'wins', 'final', 'switches', 'shuffles', 'turns', 'options'
        trial.append([[sum(rows[hard, who, s][col] for who in range(3)) for col in fields] for s in range(7)])
        wins = [sum(rows[hard, who, style]['wins'] for who in range(3)) for style in range(7)]
        count = sum(rows[hard, who, 0]['options'] for who in range(3))
        turns = sum(rows[hard, who, 0]['turns'] for who in range(3))
        print(f'PASS length {length} tide {hard} offers {count}/{turns}, wins per 300 for each priority {wins}')

manual = ROOT / 'docs/captains.html'
html = manual.read_text(encoding='utf-8')
pattern = r"const planTrials=(\[.*?\]);"
if sys.argv[1:] == ['--update-table']:
    html, count = re.subn(pattern, 'const planTrials=' + json.dumps(trial, separators=(',', ':')) + ';', html)
    assert count == 1
    manual.write_text(html, encoding='utf-8')
assert json.loads(re.search(pattern, html)[1]) == trial
print('PASS 8400 voyages, seven play styles and four live manual filters')
