"""Check boss counterplay in paired fights starting from the very same save."""
import csv
from itertools import product
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ROLES = ("炮手", "铁卫", "私掠者")
BOSSES = {10: "锚背龟", 20: "深渊巨钳", 30: "夜潮之主"}


def read(report):
    cases = {}
    with report.open(encoding="utf-8") as stream:
        for row in csv.DictReader(stream):
            name = row.pop("captain")
            r = {field: int(v) for field, v in row.items()}
            key = r["high"], r["careful"], r["max_chain"], name, r["boss"]
            assert key not in cases, key
            assert min(r.values()) >= 0 and r["runs"] == 100
            assert max(r["won"], r["blind_won"]) <= r["reached"] <= r["runs"]
            assert r["won"] - r["only_with_traits"] == r["blind_won"] - r["only_blind"] >= 0
            assert r["won"] + r["only_blind"] <= r["reached"]
            assert r["turns"] >= max(r["reached"], r["hurt_turns"], r["interrupts"])
            cases[key] = r
    assert set(cases) == set(product(range(2), range(2), (7, 10), ROLES, BOSSES))
    for key, row in cases.items():
        if key[-1] > 10:
            assert row["reached"] <= cases[key[:-1] + (key[-1] - 10,)]["won"]
    return cases


live = read(ROOT / "build/tactics.csv")
saved = read(ROOT / "docs/trials/tactics.csv")
assert saved == live, "new boss results differ from the documented run"
for stop, name in BOSSES.items():
    attempts = [v for k, v in live.items() if k[-1] == stop]
    reached, wins, blind, won_only, lost_only = (
        sum(r[field] for r in attempts)
        for field in ("reached", "won", "blind_won", "only_with_traits", "only_blind")
    )
    assert won_only > lost_only and wins > blind, name
    print(f"PASS {name} {reached} same-board pairs, {wins} victories vs {blind} ignoring traits "
          f"({won_only} only with strategy, {lost_only} only without)")
print("PASS 2400 automated voyages, both routing policies, both tides, three captains, two chain limits")
