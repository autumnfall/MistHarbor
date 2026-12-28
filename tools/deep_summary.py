#!/usr/bin/env python3
"""Reconcile branch/elite studies and their interactive tables in the manual."""
from pathlib import Path
from argparse import ArgumentParser
from itertools import product
import io
import json
import re
import csv
from deep_rates import BRANCHES, ROLES, TIDES, CARDS, ELITES, rate

root=Path(__file__).resolve().parents[1]
trial=root/'docs'/'trials'
parser=ArgumentParser(description=__doc__)
parser.add_argument('--update',type=Path,help='use summaries produced with tools/deep_rates.py')
args=parser.parse_args()
# Validate the entire set before replacing even one published reference.
pending={}
def read(label,table='branches'):
    previous=label=='prior-force10'
    base='v048-candidate-equipped' if previous else 'v049-'+label
    file=trial/(base+'-'+table+'.csv')
    path=file
    if args.update and not previous:
        path=args.update/label/(table+'.csv')
        pending[file]=path.read_bytes()
    with path.open(encoding='utf8') as f:
        return list(csv.DictReader(f))

curves={}
opponents={}
def validate_foes(label,cap,curve):
    rows=read(label,'foes')
    assert len(rows)==15
    checks=[]
    for i in range(5):
        split=rows[3*i:3*i+3]
        assert [r['对手'] for r in split]==list(ELITES.values())
        column=[]
        for r in split:
            assert (int(r['格数']),r['难度'],int(r['末海第几场强敌']))==(cap,'黑潮',i+1)
            d,n=int(r['沉没']),int(r['进入'])
            assert 0<=d<=n and r['本场沉没率']==rate(d,n)
            column.append((d,n))
        assert tuple(map(sum,zip(*column)))==tuple(curve[i+1][1:])
        checks.append(column)
    opponents[label]=checks

def combined_foes(cap):
    groups=[opponents[k+str(cap)] for k in ('force','hold-force')]
    result=[]
    for i in (2,3,4):
        battles=[]
        for j in range(3):
            d,n=map(sum,zip(*(group[i][j] for group in groups)))
            battles.append([rate(d,n),d,n])
        result.append(battles)
    return result

def validate_curve(label,totals,cap):
    rows=read(label,'curve')
    labels=['全部',*BRANCHES]
    assert len(rows)==len(labels)*18
    columns=['进入','胜利','沉没']
    result=[]
    for index,name in enumerate(labels):
        curve=rows[index*18:index*18+18]
        ceiling=480 if index else 2880
        assert int(curve[0]['进入'])==ceiling
        # Store the second guardian followed by the entire last sea.
        result.append([[r['本场沉没率'],int(r['沉没']),int(r['进入'])] for r in curve[11:]])
        fights=dead=boss=0
        for i,row in enumerate(curve):
            rank=str(i%6+1) if i%6<5 else '首领'
            assert (row['流派'],row['难度'],row['格数'])==(name,'黑潮',str(cap))
            assert (row['本海第几场强敌'],int(row['海域']))==(rank,i//6+1)
            n,w,d=[int(row[k]) for k in columns]
            assert n<=ceiling and n==w+d and min(n,w,d)>=0
            assert row['本场沉没率']==rate(d,n)
            ceiling=w
            if rank=='首领':
                boss+=d
            else:
                fights+=n
                dead+=d
            if not index:
                for field in columns:
                    assert int(row[field])==sum(int(rows[j*18+i][field]) for j in range(1,7))
        group=totals if not index else totals[index-1:index]
        for actual,field in [(fights,'遇强敌'),(dead,'强敌战败'),(boss,'首领战败'),(ceiling,'通关')]:
            assert actual==sum(int(row[field]) for row in group)

    curves[label]=result
    if not label.startswith('prior-'):validate_foes(label,cap,result[0])

def validate_reach(label,rows,cap):
    data=read(label,'reach')
    assert len(rows)==len(data)
    summary=[]
    for r,raw in zip(rows,data):
        assert all(r[k]==raw[k] for k in ('格数','难度','流派','出航'))
        n,m,f,g=[int(raw[k]) for k in ('出航','计回合笔数','进入巨钳','巨钳沉没')]
        assert n>=f>=g>=0 and f-g==int(r['过第二关']) and raw['巨钳沉没率']==rate(g,f)
        if label=='prior-main14':
            assert raw['达到上限局数']==raw['超过十格笔数']=='—'
        else:
            hit,longer=[int(raw[k]) for k in ('达到上限局数','超过十格笔数')]
            assert 0<=hit<=n and (hit if cap>10 else 0)<=longer<=m
            if cap<=10: assert longer==0
            summary.append(hit)
    return [sum(summary) if summary else None,sum(int(r['出航']) for r in rows)]

samples=[]
def study(label,cap,elite=False):
    rows=read(label)
    if 'force' in label:
        validate_curve(label,rows,cap)
    if not elite:
        samples.append(validate_reach(label,rows,cap))
    out={}
    for r in rows:
        b=BRANCHES.index(r['流派'])
        t=TIDES.index(r['难度'])
        assert r['船长']==ROLES[b//2] and int(r['格数'])==cap
        n,a,m,f,w=[int(r[k]) for k in ('出航','过第一关','过第二关','到达终战','通关')]
        assert (t,b) not in out and n>=a>=m>=f>=w and r['通关率']==rate(w,n)
        assert n==(480 if elite else 1440 if t==2 else 900)
        if elite:
            assert t==2
            early,late,deaths,boss=[int(r[k]) for k in ('倒在前二强敌','倒在后三强敌','强敌战败','首领战败')]
            assert early+late==deaths and deaths+boss<=n-w
            assert r['强敌无伤率']==rate(int(r['无伤战']),int(r['遇强敌']))
        out[t,b]=[w,n]
    assert set(out)==set(product([2] if elite else range(3),range(6)))
    if not elite:
        items=read(label,'items')
        assert len(items)==24
        for t,tide in enumerate(TIDES):
            reached=sum(int(r['过第二关']) for r in rows if r['难度']==tide)
            cards=[r for r in items if r['难度']==tide]
            assert [r['新品'] for r in cards]==CARDS
            assert sum(int(r['预留']) for r in cards)==3*reached
            for r in cards:
                assert int(r['抵达末关'])==reached
                reserved,seen,taken,used=[int(r[k]) for k in ('预留','展示','获得','触发局数')]
                assert reached>=reserved>=seen>=taken>=used>=0
                assert r['获得后触发率']==rate(used,taken)
    return out

total=0
matrix=[]
for label,cap in [('main14',14),('hold14',14),('prior-main14',14),('main10',10),('short7',7)]:
    rows=study(label,cap)
    total+=sum(n for _,n in rows.values())
    matrix.append([[rows[t,b] for t in range(3)] for b in range(6)])
    print(label,' '.join(tide+' '+rate(sum(rows[t,b][0] for b in range(6)),sum(rows[t,b][1] for b in range(6)))
        for t,tide in enumerate(TIDES)))

routes=['two14','three14','four14','force14','prior-force14','hold-force14',
        'prior-elite14','elite14','hold-elite14','prior-force10','force10','hold-force10']
stress=[]
for label in routes:
    rows=study(label,10 if label.endswith('10') else 14,elite=True)
    group=[rows[2,b] for b in range(6)]
    total+=sum(n for _,n in group)
    stress.append(group)
    print(label,rate(sum(w for w,n in group),sum(n for w,n in group)))

# Pool counts, not percentages. Keep the individual batches in the public data
# so readers can distinguish a change in rules from a change in seeds.
def pool(first,second):
    return [list(map(sum,zip(a,b))) for a,b in zip(first,second)]

combined=[pool(a,b) for a,b in zip(matrix[0],matrix[1])]
matrix.append(combined)
samples.append(list(map(sum,zip(samples[0],samples[1]))))
report=io.StringIO()
writer=csv.writer(report,lineterminator='\n')
writer.writerow(['格数','路线','难度','船长','流派','出航','通关','通关率'])
def append_report(cap,mode,tide,group):
    for i,(w,n) in enumerate(group):
        writer.writerow([cap,mode,tide,ROLES[i//2],BRANCHES[i],n,w,rate(w,n)])
    w,n=map(sum,zip(*group))
    writer.writerow([cap,mode,tide,'全部','全部',n,w,rate(w,n)])
for i,tide in enumerate(TIDES):
    append_report(14,'混合',tide,[row[i] for row in combined])
for cap,mode,label in [(14,'全强敌主动配装','force14'),(14,'全强敌同派优先','elite14'),
                       (10,'全强敌主动配装','force10')]:
    group=pool(stress[routes.index(label)],stress[routes.index('hold-'+label)])
    stress.append(group)
    append_report(cap,mode,'黑潮',group)
report_path=trial/'v049-combined.csv'
if args.update:
    pending[report_path]=report.getvalue().encode('utf8')
else:
    assert report_path.read_text(encoding='utf8')==report.getvalue()

def search_table():
    # Same 200 seeds in each column, including the 1200-visit run at 20 cells.
    with (trial/'v049-long-chains.csv').open(encoding='utf8') as stream:
        rows=list(csv.DictReader(stream))
    result=[]
    assert len(rows)==8
    for i,row in enumerate(rows):
        cap=(10,12,14,20)[i%4]
        visits=120 if i<4 else 1200 if cap==20 else 480
        assert [int(row[key]) for key in ('格数上限','每起点搜索次数','出航')]==[cap,visits,1200]
        wins=[int(row[name]) for name in BRANCHES]
        assert all(0<=w<=200 for w in wins) and sum(wins)==int(row['通关'])
        assert row['通关率']==f'{sum(wins)/1200:.2%}'
        result.append([cap,visits,sum(wins),*wins])
    return result

doc=root/'docs'/'captains.html'
source=doc.read_text(encoding='utf8')
battles=[[curves[key+str(cap)] for key in ('prior-force','force','hold-force')] for cap in [14,10]]
data=[matrix,stress,battles,samples,[combined_foes(i) for i in [14,10]],search_table()]
pattern=r'const deepTrials=(\[.*?\]);'
if args.update:
    value=json.dumps(data,separators=(',',':'))
    source,count=re.subn(pattern,'const deepTrials='+value+';',source)
    assert count==1
    for path,content in pending.items():
        path.write_bytes(content)
    doc.write_text(source,encoding='utf8')
assert json.loads(re.search(pattern,source)[1])==data
print('PASS',total,'simulations, inventory totals, stage progression, elite routes and manual')
