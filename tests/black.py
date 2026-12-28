"""Reconcile all deaths at sea and each captain's remaining clears in Black Tide."""
from waves import ROOT, TRIALS, read, reconcile

PROFILE = [(2, 2)]
POLICIES = ('random', 'trade', 'avoid', 'hunt')
SAMPLE = 180

for length in (7, 10):
    path = f'black-{length}.csv'
    data = read(ROOT / 'build' / path, length, PROFILE, len(POLICIES))
    assert data == read(TRIALS / path, length, PROFILE, len(POLICIES))
    wins = reconcile(data, PROFILE, len(POLICIES), SAMPLE)
    for i, name in enumerate(POLICIES):
        per_captain = [wins[2, 2, i, j] for j in range(3)]
        print(length, name, per_captain, f'{sum(per_captain)}/{3*SAMPLE}')
    print('PASS', SAMPLE * 3 * len(POLICIES), 'Black Tide voyages and',
          sum(row['battles'] for row in data.values()), 'encounters')
