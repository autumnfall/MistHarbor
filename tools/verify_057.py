#!/usr/bin/env python3
"""Run or re-read all public 0.5.7 cohorts and compare only aggregate files."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys

from handbook_057 import STUDIES, ACCOUNTS, DOCS, source


def call(tool,*args):
    subprocess.run([sys.executable,'-B','tools/'+tool,*map(str,args)],check=True)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path,help='dedicated directory under build')
    p.add_argument('--exe',type=Path,default=Path('build/long-study'))
    p.add_argument('--jobs',type=int,default=5)
    p.add_argument('--read',action='store_true',help='reuse all raw logs in root')
    p.add_argument('--compare',action='store_true',help='check against docs/trials')
    a=p.parse_args()
    assert a.root.resolve().is_relative_to(Path('build').resolve()) and 0<a.jobs<=20
    if not a.read:
        if any(a.root.glob('final-*')):raise SystemExit('Choose a fresh build directory or use --read.')
        if not a.exe.is_file():raise SystemExit('Run make build/long-study first.')
    common=['--exe',a.exe,'--jobs',a.jobs]
    replay=['--read'] if a.read else []
    folder=a.root/'aggregate'
    folder.mkdir(exist_ok=True,parents=True)

    def dest(study):return folder/f'v057-{study}.csv'

    for k,(first,n) in STUDIES.items():
        path=a.root/('final-'+k)
        call('balance_057.py',k,path,*common,'--first',first,'--count',n,*replay,*(['--ledger'] if k=='sea' else []))
        shutil.copyfile(path/'summary.csv',dest(k))
    call('growth.py',a.root/'final-growth',*common,'--accounts',ACCOUNTS,'--out',dest('growth'),*(['--reuse'] if a.read else []))
    call('station_review.py',a.root/'final-sea'/'raw','--out',dest('stations'))
    call('gate_replay.py',a.root/'final-sea',a.root/'final-forks',*common,*replay)
    shutil.copyfile(a.root/'final-forks'/'summary.csv',dest('forks'))
    call('wealth_057.py',a.root/'final-sea',a.root/'final-wealth',*common,*replay)
    shutil.copyfile(a.root/'final-wealth'/'summary.csv',dest('wealth'))
    info=source(folder)
    if a.compare:
        for k in (*STUDIES,'growth','stations','forks','wealth'):
            file=dest(k)
            assert file.read_bytes()==(DOCS/'trials'/file.name).read_bytes(),k
        call('handbook_057.py')
    print('PASS',info['simulated'],'voyages,',info['careers'],'career steps, aggregate CSVs in',folder)


if __name__=='__main__':
    main()
