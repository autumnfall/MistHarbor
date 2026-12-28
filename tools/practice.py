#!/usr/bin/env python3
"""Build a read-only, standalone Black Tide practice page from regular voyages."""
from argparse import ArgumentParser
from base64 import b64encode, b64decode
from collections import defaultdict
from hashlib import sha256
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from subprocess import check_output
import json
import re
from deep_rates import BRANCHES, ELITES, ROLES

SAMPLES = 88
VARIANTS = {2: 7, 3: 8, 4: 9, 5: 6}
BUILD = Path("build")


def capture(pair):
    branch, limit = pair
    captain, mode = divmod(branch, 2)
    args = list(map(str, (SAMPLES, 14, "--pool", 2, captain, 1, mode, VARIANTS[limit], 120)))
    run = check_output([BUILD/"practice-starts", *args]).decode().splitlines()
    # Recording a checkpoint must not consume any of the voyage RNG or alter play.
    audit = [line for line in run if not line.startswith("@")]
    assert len(audit) == SAMPLES + 1
    assert audit == check_output([BUILD/"long-study", *args]).decode().splitlines()
    for line in run:
        if not line.startswith("@"):
            continue
        fields = line[1:].split(",")
        seed, day, style, foe, rank, hp, full, gold, life, armor, a, b, c, gear, shield = map(int, fields[:15])
        assert style == branch and 0 < hp <= full and 1 <= seed <= SAMPLES
        if foe == 8:
            assert day == 20 and limit == rank and not armor
        else:
            if limit != 5:
                continue
            assert foe in ELITES and 21 <= day < 30 and 1 <= rank <= 5
        items = fields[15:18]
        saved = bytes.fromhex(fields[18])
        assert len(set(items)) == 3 and len(saved) == 2048 and saved[:5] == b"SMH1\x05"
        opening = list(map(int, fields[19].split()))
        assert 3 <= len(opening) <= 14 and len(set(opening)) == len(opening)
        assert all(0 <= n < 36 for n in opening)
        after = sha256(bytes.fromhex(fields[20])).hexdigest()
        board = dict(opening=opening, after=after, seed=seed, day=day, hp=hp, full=full, gold=gold, life=life, armor=armor,
                     attacks=[a, b, c], gear=gear, shield=shield,
                     data=b64encode(saved).decode("ascii"))
        yield f"{branch}-{foe}-{rank}", items, board


def setup(pair):
    return list(capture(pair))


def collect(target):
    buckets = defaultdict(list)
    items = {}
    with ThreadPoolExecutor(4) as jobs:
        for chunk in jobs.map(setup, product(range(6), VARIANTS)):
            for key, relics, board in chunk:
                branch = int(key.split("-")[0])
                assert items.setdefault(branch, relics) == relics
                buckets[key].append(board)
    expected = {f"{i}-{foe}-{rank}" for i in range(6) for foe in (8, *ELITES)
                for rank in range(2 if foe == 8 else 1, 6)}
    assert set(buckets) == expected, sorted(expected - set(buckets))
    sets = {}
    for key, rows in buckets.items():
        # Use three different recorded entries. Never restore hull or replace gear.
        rows.sort(key=lambda r: (-r["hp"]/r["full"], r["seed"]))
        assert len(rows) >= 3, (key, len(rows))
        first = max(rows, key=lambda r: len(r["opening"]))
        rows.remove(first)
        sets[key] = [first, rows[(len(rows)-1)//2], rows[len(rows)*5//6]]
        assert len({r["seed"] for r in sets[key]}) == 3
    names = [dict(name=name, role=ROLES[i//2], items=items[i]) for i, name in enumerate(BRANCHES)]
    result = dict(branches=names, enemies={8: "深渊巨钳", **ELITES}, sets=sets)
    print("Actual 14-tile first boards:", sum(len(v[0]["opening"]) == 14 for v in sets.values()))
    target.write_text(json.dumps(result, ensure_ascii=False, separators=(",", ":")), encoding="utf8")
    print("PASS", len(sets), "matchups,", len(sets)*3, "actual saves,",
          len(VARIANTS)*6*SAMPLES, "voyages match the original pilot")


def render(target, game):
    source = game.read_text(encoding="utf8")
    wasm = re.search(r"const payload='([A-Za-z0-9+/=]+)'", source)[1]
    assert b64decode(wasm, validate=True) == (BUILD/"game.wasm").read_bytes()
    icon = re.search(r'data:image/png;base64,([A-Za-z0-9+/=]+)', source)[1]
    licenses = re.search(r'<template id="licenses">.*?</template>', source, re.S)[0]
    release = re.search(r'Release\[\]="([0-9.]+)"', Path("src/app.hpp").read_text(encoding="utf8"))[1]
    page = Path("platform/web/practice.html").read_text(encoding="utf8")
    data = (BUILD/"practice.json").read_text(encoding="utf8").replace("<", "\\u003c")
    manual = game.with_name("MistHarbor-Design.html").read_text(encoding="utf8")
    faces = re.search(r'\.face\{[^}]+?url\((data:image/webp;base64,[^ )]+)\)', manual)[1]
    for tag, value in (("ICON", icon), ("FACES", faces), ("RELEASE", release), ("WASM", wasm), ("DRILLS", data), ("LICENSES", licenses)):
        token = "__"+tag+"__"
        assert token in page
        page = page.replace(token, value)
    assert not any(k in page for k in ("localStorage", "sessionStorage", "indexedDB", "AudioContext"))
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(page, encoding="utf8")
    print("Built", target, target.stat().st_size, "bytes")


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("target", type=Path)
    parser.add_argument("--game", type=Path, help="verified game to reuse when packaging")
    options = parser.parse_args()
    if options.game:
        render(options.target, options.game)
    else:
        collect(options.target)
