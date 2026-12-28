#!/usr/bin/env python3
"""Run the 0.4.6 paired branch experiment with the normal economy pilot."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from itertools import product
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/branches'


def blocks():
    for modes in ((0, 1, -1), (2, 3)):
        for length, tide, first, mode, captain in product((10, 7), (2, 1, 0), (1, 5001), modes, range(3)):
            yield length, tide, first, mode, captain


def opening_blocks():
    for first, mode, captain in product((1, 5001), (4, 5, 6), range(3)):
        yield 10, 2, first, mode, captain


def filename(key):
    length, tide, first, mode, captain = key
    return OUT / f'cap{length}-sea{tide}-from{first}-policy{mode}-captain{captain}.csv'


def run(exe, key, verify):
    length, tide, first, mode, captain = key
    count = 180 if tide == 2 else 150
    dest = filename(key)
    temp = dest.with_suffix('.verify' if verify else '.tmp')
    with temp.open('wb') as output:
        subprocess.run([exe, str(count), str(length), '--branches', str(tide), str(captain),
                        str(first), str(mode)], check=True, stdout=output)
    if len(temp.read_bytes().splitlines()) != 1 + count * (4 if tide == 2 else 3):
        raise ValueError(f'incomplete experiment {key}')
    if verify:
        if temp.read_bytes() != dest.read_bytes():
            raise ValueError(f'mismatched replay {key}')
        temp.unlink()
    else:
        temp.replace(dest)
    print(dest.name, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=6)
    parser.add_argument('--openings', action='store_true', help='also run the 10-cell Black Tide opener controls')
    parser.add_argument('--only-openings', action='store_true', help='run just the separate opener controls')
    parser.add_argument('--verify', action='store_true', help='compare replays with prior results, keeping the originals')
    parser.add_argument('--pilot', type=Path, default=ROOT / 'build/economy')
    args = parser.parse_args()
    exe = args.pilot.resolve()
    OUT.mkdir(exist_ok=True, parents=True)
    if not exe.is_file() or args.jobs < 1:
        parser.error('run make build/economy first and specify at least one job')
    print(f'pilot SHA256 {sha256(exe.read_bytes()).hexdigest()}', flush=True)
    keys = [] if args.only_openings else list(blocks())
    if args.openings or args.only_openings:
        keys += list(opening_blocks())
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        list(pool.map(lambda k: run(exe, k, args.verify), keys))
    voyages = sum(720 if k[1] == 2 else 450 for k in keys)
    print(f'PASS {len(keys)} batches, {voyages:,} voyages', flush=True)


if __name__ == '__main__':
    main()
