#!/usr/bin/env python3
"""Repeat the paired all-elite search experiment without changing in-game hints."""
import argparse
import csv
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from statistics import mean, median
from subprocess import check_output

root = Path(__file__).resolve().parents[1]
build = root/'build'
report = root/'docs/trials/v049-long-chains.csv'
pilots = ('重炮压制','破蟹连射','盾壁反击','盾炮轮转','赏金火力','财富积累')
starts = (1,5001)
blocks = 100

def sample(key):
    cells, visits, captain, branch, start = key
    case = [str(x) for x in (blocks,cells,'--pool',2,captain,start,branch,6)]
    data = check_output([str(build/'long-study'),*case,str(visits)])
    if cells==10 and visits==120:
        # Require every outcome, wallet, turn count and path statistic to match
        # the standard pilot. Matching only total wins can hide a changed guide.
        assert data == check_output([str(build/'economy'),*case])
    rows = [{k:int(v) for k,v in row.items()} for row in csv.DictReader(data.decode().splitlines())]
    assert len(rows)==blocks
    for n,r in enumerate(rows):
        assert (r['captain'],r['mode'],r['seed'])==(captain,branch,start+n)
        assert (r['variant'],r['tide'])==(6,2)
        assert not r['win'] or r['elites']==15
        assert 3<=r['longest']<=cells
        assert r['turns']>=r['over10']>=r['over14']>=0
        assert (r['longest']>10)==bool(r['over10']) and (r['longest']>14)==bool(r['over14'])
        assert r['eliteTurns']>=r['protectedShots']>=r['outflanked']>=0
    return rows

def score(pool,cells,visits):
    keys = product([cells],[visits],range(3),range(2),starts)
    rows = [r for batch in pool.map(sample,keys) for r in batch]
    wins = [r for r in rows if r['win']]
    breakdown = [sum(2*r['captain']+r['mode']==i for r in wins) for i in range(6)]
    assert len(wins)>0 and len(rows)==6*len(starts)*blocks
    return [cells,visits,len(rows),*breakdown,len(wins),f'{len(wins)/len(rows):.2%}',
            *[f'{mean(r[k] for r in wins):.2f}' for k in ('turns','over10','over14')],
            f"{median(r['over10'] for r in wins):g}",sum(not r['over10'] for r in wins),
            sum(r['protectedShots'] for r in wins),sum(r['outflanked'] for r in wins)]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--jobs',type=int,default=8)
    parser.add_argument('--explore',action='store_true',help='report new results without comparing against the published table')
    args=parser.parse_args()
    settings=[(10,120),(12,120),(14,120),(20,120),(10,480),(12,480),(14,480),(20,1200)]
    if not args.explore:
        with report.open(encoding='utf8') as f:
            reference=list(csv.reader(f))
        assert len(reference)==1+len(settings)
    header=['格数上限','每起点搜索次数','出航',*pilots,'通关','通关率','通关局平均回合',
            '通关局平均超十格','通关局平均超十四格','通关局超十格中位数',
            '通关局无超十格','通关局触发增援甲','通关局绕过增援甲']
    target=build/'long-chains.csv'
    with ThreadPoolExecutor(args.jobs) as pool, target.open('w',encoding='utf8',newline='') as out:
        writer=csv.writer(out,lineterminator='\n')
        writer.writerow(header)
        if not args.explore:
            assert reference[0]==header
        for index,(cells,visits) in enumerate(settings,1):
            row=score(pool,cells,visits)
            writer.writerow(row)
            out.flush()
            print(*row,flush=True)
            if not args.explore:
                assert reference[index]==list(map(str,row)),(cells,visits,reference[index],row)
    print('PASS 1200 stock comparisons, 9600 paired voyages across 8 search settings')

if __name__=='__main__':
    main()
