"""Check 5,400 independent routing trials and their three sector checkpoints."""
import csv
from itertools import product
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def read(report):
    rows = {}
    with report.open(encoding="utf-8") as stream:
        for row in csv.DictReader(stream):
            r = {k: int(v) for k, v in row.items()}
            key = tuple(r[k] for k in ("level", "hard", "policy", "captain", "sector"))
            assert key not in rows, key
            assert min(r.values()) >= 0 and r["runs"] == 150 and r["length"] == 10
            assert r["runs"] >= r["reached"] >= r["boss"] >= r["clear"], key
            assert r["ports"] == (r["clear"] if r["sector"] < 3 else 0), key
            assert r["none"] <= r["shortlist"] <= r["prizes"], key
            assert r["empty"] <= r["shortshop"] <= r["shops"], key
            assert r["late_empty"] <= r["late"] <= r["shops"], key
            assert r["late_empty"] <= r["empty"] and r["missing"] <= r["ports"], key
            assert max(r["bought"], r["repairs"]) <= r["shops"], key
            assert r["turns"] >= max(r[k] for k in ("wounds", "free", "kills", "danger")), key
            assert r["injury"] >= r["wounds"], key
            rows[key] = r
    assert set(rows) == {(*mode, *case) for mode in [(0, 0), (1, 0), (2, 0), (2, 1)]
                         for case in product(range(3), range(3), range(1, 4))}
    for key, row in rows.items():
        assert row["reached"] == (150 if key[-1] == 1 else rows[key[:-1] + (key[-1] - 1,)]["clear"])
    return rows


def totals(cases, prefix, *fields):
    return tuple(sum(r[field] for k, r in cases.items() if k[-1] == 3 and k[:len(prefix)] == prefix)
                 for field in fields)


live = read(ROOT / "build/shops.csv")
assert live == read(ROOT / "docs/trials/shops.csv"), "routing trials differ from the recorded results"
previous = read(ROOT / "docs/trials/v033-shops.csv")
empty, shops = totals(live, (), "empty", "shops")
assert shops and not empty, "late merchants should still have permanent items in this sample"
for sample in (previous, live):
    dry, visits = totals(sample, (0, 0, 2), "late_empty", "late")
    print(f"PASS {'previous' if sample is previous else 'current'} no stock at stop 28, "
          f"safe route with no upgrades {dry}/{visits}")
print(f"PASS 5400 voyages, 108 checkpoints, {shops} third-sector markets, {empty} empty")
