"""Re-run or independently summarize the published lighthouse comparisons.

Only synthetic CSVs are inputs. The optional 0.5.7 reference checks every
pre-existing column from the two fresh-start long-term cohorts.
"""
from pathlib import Path
import argparse
import filecmp
import subprocess
import shutil
import sys
from banners_058 import SUITES


def call(tool, *args):
    subprocess.run([sys.executable, '-B', 'tools/'+tool, *map(str, args)], check=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('root', type=Path)
    p.add_argument('--exe', type=Path, default=Path('build/long-study'))
    p.add_argument('--jobs', type=int, default=5)
    p.add_argument('--read', action='store_true', help='Only read the synthetic raw logs.')
    p.add_argument('--compare', action='store_true', help='Require exact matches with docs/trials.')
    p.add_argument('--reference', type=Path, help='Optional 0.5.7 final-growth folder.')
    a = p.parse_args()
    if not a.root.resolve().is_relative_to(Path('build').resolve()) or not 1 <= a.jobs <= 20:
        p.error('Choose an output directory inside build/ and 1 to 20 workers.')
    if not a.read:
        if any(a.root.glob('final-*')):
            p.error('Choose a fresh build directory or use --read.')
        if not a.exe.is_file():
            p.error('Run make build/long-study first.')
    common = ['--exe', a.exe, '--jobs', a.jobs]
    if a.read:
        common.append('--read')
    out = a.root/'aggregate'
    out.mkdir(exist_ok=True, parents=True)
    for suite in SUITES:
        folder = a.root/('final-'+suite)
        call('banners_058.py', suite, folder, *common)
        shutil.copyfile(folder/'summary.csv', out/f'v058-{suite}.csv')
    ref = ['--reference', a.reference] if a.reference else []
    call('commissions_058.py', a.root/'final-careers', '--out', out/'v058-growth.csv', *common, *ref)
    if a.compare:
        for name in [*SUITES, 'growth']:
            filename = f'v058-{name}.csv'
            if not filecmp.cmp(out/filename, Path('docs/trials')/filename, shallow=False):
                raise ValueError('Cohort changed '+filename)
            print('PASS', filename)


if __name__ == '__main__':
    main()
