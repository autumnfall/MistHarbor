#!/usr/bin/env python3
"""Show v3 voyage results and optionally update the review's offline charts."""
import argparse
import csv
import json
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
modes = ("平潮零建设", "涨潮满建设")
roles = ("炮手", "铁卫", "私掠者")
columns = ("port1", "port2", "boss", "wins", "total_light_per_run", "gold_per_run", "turns_per_run")


def read(path):
    with path.open(encoding="utf-8") as stream:
        data = list(csv.DictReader(stream))
    cases = {(r["mode"], r["shop"], r["captain"]): r for r in data}
    assert len(cases) == len(data) == 12, path
    for row in data:
        assert int(row["runs"]) == 300, path
        assert 300 >= int(row["port1"]) >= int(row["port2"]) >= int(row["boss"]) >= int(row["wins"]) >= 0, row
        assert (float(row["shop_cost_per_run"]) == 0) == (row["shop"] == "存"), row
        assert abs(float(row["light_per_run"]) + float(row["extra_light_per_run"]) -
                   float(row["total_light_per_run"])) < .011, row
    return cases


def survey(folder):
    table = []
    for length in (7, 10):
        data = read(folder / f"v3-{length}.csv")
        for mode in modes:
            for shop in ("买", "存"):
                group = []
                for name in roles:
                    row = data[mode, shop, name]
                    group.append([float(row[k]) if "_per_run" in k else int(row[k]) for k in columns])
                table.append(group)
    return table


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--update", action="store_true", help="promote two completed reports in build/ to docs/")
    args = parser.parse_args()
    folder = root / "docs" / "trials"
    groups = survey(root / "build" if args.update else folder)
    if args.update:
        doc = root / "docs" / "captains.html"
        old = doc.read_text(encoding="utf-8")
        content = "const voyages=[\n " + ",\n ".join(json.dumps(g, separators=(",", ":")) for g in groups) + "\n];"
        new, count = re.subn(r"const voyages=\[.*?\n\];", lambda _: content, old, flags=re.S)
        assert count == 1
        for n in (7, 10):
            f = f"v3-{n}.csv"
            (folder / f).write_bytes((root / "build" / f).read_bytes())
        doc.write_text(new, encoding="utf-8")
    for index, group in enumerate(groups):
        print((7, 10)[index // 4], modes[index // 2 % 2], ("买", "存")[index % 2],
              "   ".join(f"{name} {row[3]}/300 · {row[4]:.2f} 灯火" for name, row in zip(roles, group)))


if __name__ == "__main__":
    main()
