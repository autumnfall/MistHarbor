"""Verify live simulation reports and the separate pre-release comparison."""
import csv
import json
import pathlib
import re
import sys

base = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(base / "tools"))
from compare import survey

page = (base / "docs" / "captains.html").read_text(encoding="utf-8")
trials = base / "docs" / "trials"
for length in (7, 10):
    file = f"v3-{length}.csv"
    assert (base / "build" / file).read_text("utf-8") == (trials / file).read_text("utf-8"), file
live = json.loads(re.search(r"const voyages=(\[.*?\n\]);", page, re.S)[1])
assert live == survey(trials)
print("PASS v3 played results, 7200 voyages, 24 rows and 168 displayed measurements")
table = json.loads(re.search(r"const data=(\[.*?\n\]);", page, re.S)[1])


def rows(path):
    with (trials / path).open(encoding="utf-8") as stream:
        data = {(item["mode"], item["shop"], item["captain"]): item for item in csv.DictReader(stream)}
    assert len(data) == 12 and all(int(r["runs"]) == 300 for r in data.values())
    return data


current = rows("legacy.csv")
proposed = rows("passives.csv")
control = rows("coin-damage.csv")
for m, mode in enumerate(("平潮零建设", "涨潮满建设")):
    for j, shop in enumerate(("买", "存")):
        for k, role in enumerate(("炮手", "铁卫", "私掠者")):
            case = mode, shop, role
            a, b = current[case], proposed[case]
            values = [int(a["wins"]), int(b["wins"]), float(a["gold_per_run"]),
                      float(b["gold_per_run"]), float(b["extra_light_per_run"]), float(b["total_light_per_run"])]
            assert table[2*m+j][k] == values, (case, values)
            if k != 2:
                assert control[case] == b, (case, "only the corsair should change")
for sample in (control, proposed):
    row = sample["平潮零建设", "买", "私掠者"]
    assert f'通关 {row["wins"]} 局，平均余金 {row["gold_per_run"]}' in page
print("PASS archived charts, 12 rows, 72 values and the independent corsair comparison")
