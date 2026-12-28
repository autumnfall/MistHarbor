#!/usr/bin/env python3
"""Reconcile gross damage and hull changes with each actual third-sea encounter."""
import argparse
import csv
import os
import subprocess
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path

from deep_rates import BRANCHES, ELITES, rate

TABLES = Path("docs/trials")
HEADER = ("seed", "rank", "foe", "before", "after", "wounds", "low", "turns")


def measure(key):
    tag, branch, start = key
    captain, mode = divmod(branch, 2)
    name = cache / f"{tag}-{branch}-{start}"
    log = name.with_suffix(".log")
    sample = name.with_suffix(".csv")
    if not args.read:
        exe = args.prior if tag.startswith("prior") else Path("build/long-study")
        cmd = [exe, "240", "14", "--pool", "2", str(captain), str(start), str(mode), "6", "120"]
        result = subprocess.run(cmd, capture_output=True, env=dict(os.environ, MH_ELITE_TRACE="1"), check=True)
        sample.write_bytes(result.stdout)
        log.write_bytes(result.stderr)
    with sample.open() as f:
        games = {int(row["seed"]):row for row in csv.DictReader(f)}
    assert set(games) == set(range(start, start+240))
    for game in games.values():
        assert tuple(int(game[k]) for k in ("tide","captain","mode","policy")) == (2,captain,mode,5)
    with log.open() as f:
        events = [{k:int(n) for k,n in row.items()} for row in csv.DictReader(f, fieldnames=HEADER)]
    keys = set()
    for e in events:
        seed, rank = e["seed"], e["rank"]
        assert (seed, rank) not in keys
        keys.add((seed, rank))
        game = games[seed]
        assert 1 <= rank <= 5 and int(game["third"+str(rank)]) == e["foe"] in ELITES
        assert 0 < e["before"] <= 47 and 0 <= e["after"] <= 47
        assert e["wounds"] >= max(0, e["before"]-e["after"]) and e["low"] in [0,1]
        assert (e["after"]==0) == (int(game["elites"]) == 10+rank and game["eliteDeath"]=="1")
        assert e["turns"] > 0 and (e["after"] or e["low"])
        e["branch"] = branch
    assert len(keys) == sum(max(0, int(g["elites"])-10) for g in games.values())
    return events


def report(writer, label, events, refs):
    for i,branch in enumerate(["全部", *BRANCHES]):
        for rank in range(1, 6):
            rows = [e for e in events if e["rank"]==rank and (not i or e["branch"]==i-1)]
            n = len(rows)
            dead = sum(e["after"]==0 for e in rows)
            ref = [r for r in refs if r["流派"]==branch and r["海域"]=="3" and r["本海第几场强敌"]==str(rank)]
            assert n==sum(int(r["进入"]) for r in ref) and dead==sum(int(r["沉没"]) for r in ref)
            def avg(field):
                return f'{sum(e[field] for e in rows)/n:.2f}'
            values = [label, branch, rank, n, avg("turns"), avg("before"), avg("after"), avg("wounds"),
                      f'{sum(max(0,e["before"]-e["after"]) for e in rows)/n:.2f}',
                      rate(sum(not e["wounds"] for e in rows), n),rate(sum(e["low"] for e in rows), n),dead,rate(dead,n)]
            if not i:
                print(*values, flush=True)
            writer.writerow(values)


if __name__=="__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("dest", type=Path)
    p.add_argument("--jobs", type=int, default=6)
    p.add_argument("--read", action="store_true")
    p.add_argument("--prior", type=Path, help="optional pilot compiled against the 0.4.8 game rules")
    args = p.parse_args()
    cache = args.dest / "traces"
    cache.mkdir(parents=True, exist_ok=True)
    groups = [("force14", (1,5001)), ("hold-force14", (30001,35001))]
    if args.prior:
        groups.insert(0, ("prior-force14", (1,5001)))
    with ThreadPoolExecutor(args.jobs) as jobs, (args.dest/"pressure.csv").open(
            "w", encoding="utf8", newline="") as out:
        writer = csv.writer(out,lineterminator="\n")
        writer.writerow(["组别","流派","强敌顺序","入战","平均回合","入战船体","战后船体","格挡后伤害","平均净损失","无伤率","低船体率","沉没","沉没率"])
        for tag, starts in groups:
            references = TABLES / f"v049-{tag}-curve.csv"
            with references.open(encoding="utf8") as f:
                refs = list(csv.DictReader(f))
            data = [r for part in jobs.map(measure, product([tag],range(6),starts)) for r in part]
            report(writer, tag, data, refs)
            if tag=="force14":
                main, base = data, refs
            if tag=="hold-force14":
                report(writer, "合计", main+data, base+refs)
    print("PASS measured arrival, damage, critical hull and deaths match the 14-tile cohorts")
