"""Reproduce the synthetic 0.5.9 comparisons. No real player files are read."""
import argparse
import filecmp
from pathlib import Path
import shutil

from convoy_059 import SERIES, groups
from verify_058 import call


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('root', type=Path)
    p.add_argument('--exe', type=Path, default=Path('build/long-study'))
    p.add_argument('--jobs', type=int, default=4)
    p.add_argument('--read', action='store_true', help='Recompute using the saved synthetic logs.')
    p.add_argument('--compare', action='store_true', help='Match every archived summary byte for byte.')
    p.add_argument('--only', nargs='+', choices=[*SERIES, 'growth'])
    a = p.parse_args()
    if not a.root.resolve().is_relative_to(Path('build').resolve()) or not 1 <= a.jobs <= 16:
        p.error('Choose an output directory inside build/ and 1 to 16 workers.')
    cases = list(dict.fromkeys(a.only or [*SERIES, 'growth']))
    common = ['--exe', a.exe, '--jobs', a.jobs]
    if a.read:
        common.append('--read')
    elif not a.exe.is_file():
        p.error('Run make build/long-study first.')
    out = a.root/'aggregate'
    out.mkdir(exist_ok=True, parents=True)
    count = 0
    for suite in cases:
        folder = a.root/('final-'+('careers' if suite=='growth' else suite))
        if not a.read and folder.exists():
            p.error('Choose a fresh build directory or use --read.')
        dest = out/f'v059-{suite}.csv'
        if suite=='growth':
            call('commissions_058.py',folder,'--convoy','--out',dest,*common)
            count += 14*108*36
        else:
            call('convoy_059.py',suite,folder,*common)
            shutil.copyfile(folder/'summary.csv',dest)
            count += len(list(groups(suite)))*SERIES[suite][1]
        if a.compare and not filecmp.cmp(dest,Path('docs/trials')/dest.name,shallow=False):
            raise ValueError('Cohort changed '+dest.name)
        print('PASS',dest.name,flush=True)
    print('PASS',count,'voyage rows including matched controls')


if __name__=='__main__':
    main()
