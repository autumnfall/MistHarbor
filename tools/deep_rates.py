#!/usr/bin/env python3
"""Paired same-branch trial using real menus. Never inject a new item."""
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from hashlib import sha256
import csv
import argparse
import io
import subprocess

TIDES = ['平潮','涨潮','黑潮']
ROLES = ['炮手','铁卫','私掠者']
BRANCHES = ['重炮压制','破蟹连射','盾壁反击','盾炮轮转','赏金火力','财富积累']
CARDS = ['校炮手','守舷手','封舱手','轮机长','逆潮舵','熔金炮','急修沙漏','折叠海图']
ROUTES={'mix':4,'elite':5,'equipped':6,'two':7,'three':8,'four':9}
LIMITS={'two':2,'three':3,'four':4,'elite':5,'equipped':5}
ELITES={9:'沉舰鲸',13:'铁拳虾',14:'幽帆号'}
CURVE_HEADER=['格数','难度','流派','海域','本海第几场强敌','进入','胜利','沉没','本场沉没率']
def run(key):
    t,c,b,s = key
    n = args.seeds or (180 if t==2 else 150)
    dest = out / f'{args.route}-{args.length}-{t}-{c}-{b}-{s}.csv'
    if not args.read:
        cmd = [str(exe),str(n),str(args.length),'--pool',str(t),str(c),str(s),str(b),str(ROUTES[args.route])]
        if args.visits:
            cmd.append(str(args.visits))
        data = subprocess.check_output(cmd)
        dest.write_bytes(data)
    data = dest.read_bytes().decode()
    rows = [{k:int(v) for k,v in r.items()} for r in csv.DictReader(io.StringIO(data))]
    assert len(rows)==n*(1 if args.route!='mix' else 4 if t==2 else 3)
    assert len(set((r['seed'],r['policy']) for r in rows))==len(rows)
    for r in rows:
        assert (r['tide'],r['captain'],r['mode'],r['variant'])==(t,c,b,ROUTES[args.route])
        assert s<=r['seed']<s+n
        assert r['policy'] in (range(4 if t==2 else 3) if args.route=='mix' else [ROUTES[args.route]-1])
        if 'longest' in r:
            assert 3<=r['longest']<=args.length and r['turns']>=r['over10']>=r['over14']>=0
            assert (r['longest']>10)==bool(r['over10']) and (r['longest']>14)==bool(r['over14'])
        assert r['allowed'].bit_count()==3 and r['allowed']&15 and r['allowed']&240
        assert not r['shown']&~r['allowed'] and not r['got']&~r['shown'] and not r['used']&~r['got']
        assert r['last']>=21 or not r['shown']
        if args.route!='mix':
            limit=LIMITS[args.route]
            assert 1<=r['elites']<=3*limit and (not r['win'] or r['elites']==3*limit)
            assert r['eliteDeath']==(not r['win'] and r['node']==5)
            assert r['elites']==(r['last']-1)//10*limit+r['previous']+(r['node']==5)
    return rows

def rate(n,d):
    return f'{100*n/d:.1f}%' if d else '—'

def risk_curve(rows,limit,length,tide,branch):
    """Every forced policy visits each elite at most once, in order.
    Derive conditional risk from the battles actually entered. Sailing past
    an optional fight or sinking earlier must not dilute the denominator.
    """
    result=[]
    encounters=losses=0
    ceiling=len(rows)
    for sea in range(1,4):
        for rank in range(1,limit+2):
            if rank<=limit:
                index=(sea-1)*limit+rank
                entered=sum(r['elites']>=index for r in rows)
                sunk=sum(r['elites']==index and r['eliteDeath'] for r in rows)
                encounters+=entered
                losses+=sunk
                label=rank
            else:
                entered=sum(r['last']>=10*sea for r in rows)
                sunk=sum(r['last']==10*sea and not r['win'] for r in rows)
                label='首领'
            assert 0<=sunk<=entered<=ceiling
            ceiling=entered-sunk
            result.append([length,tide,branch,sea,label,entered,ceiling,sunk,rate(sunk,entered)])
    assert ceiling==sum(r['win'] for r in rows)
    assert encounters==sum(r['elites'] for r in rows)
    assert losses==sum(r['eliteDeath'] for r in rows)
    return result

def foe_curve(rows,limit,cap,tide):
    """Split the last sea by actual opponent, including ships lost on entry."""
    result=[]
    for ordinal in range(1,limit+1):
        seen=2*limit+ordinal
        field=f'third{ordinal}'
        assert all((r[field] in ELITES) if r['elites']>=seen else r[field]==0 for r in rows)
        for foe,name in ELITES.items():
            group=[r for r in rows if r[field]==foe]
            sunk=sum(r['elites']==seen and r['eliteDeath'] for r in group)
            result.append([cap,tide,ordinal,name,len(group),sunk,rate(sunk,len(group))])
    return result

def save(name, rows):
    with (out/name).open('w',encoding='utf8',newline='') as f:
        csv.writer(f,lineterminator='\n').writerows(rows)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('out',type=Path)
    p.add_argument('--pilot',type=Path,default=Path('build/economy'))
    p.add_argument('--read',action='store_true')
    p.add_argument('--route',choices=ROUTES,default='mix',help='mix, force 15 elites, or equip deliberately with the first 2/3/4/5 elites in each sea')
    p.add_argument('--length',type=int,default=10)
    p.add_argument('--visits',type=int,default=0,help='use build/long-study with this many visits per starting cell')
    p.add_argument('--jobs',type=int,default=9)
    p.add_argument('--tides',nargs='+',type=int,default=[2,1,0])
    p.add_argument('--captains',nargs='+',type=int,default=[0,1,2])
    p.add_argument('--starts',nargs='+',type=int,default=[1,5001])
    p.add_argument('--seeds',type=int,default=0)
    args=p.parse_args()
    if not 0<=args.visits<=1200 or not 3<=args.length<=(20 if args.visits else 10):
        p.error('visits must be between 0 and 1200. Lengths above 10 need --visits.')
    if args.jobs<1 or not 0<=args.seeds<=5000 or not all(1<=s<=100000 for s in args.starts):
        p.error('invalid job count, seed count or start')
    if any(len(keys)!=len(set(keys)) or not set(keys)<=set(range(3)) for keys in (args.captains,args.tides)):
        p.error('captains and tides must be unique values between 0 and 2')
    if args.visits and args.pilot==Path('build/economy'):
        args.pilot=Path('build/long-study')
    if len(set(args.starts))!=len(args.starts) or any(a+(args.seeds or (180 if 2 in args.tides else 150))>b for a,b in zip(sorted(args.starts),sorted(args.starts)[1:])):
        p.error('seed batches must not overlap')
    out=args.out
    out.mkdir(exist_ok=True,parents=True)
    exe=args.pilot.resolve()
    if not args.read:
        print('pilot',sha256(exe.read_bytes()).hexdigest(),flush=True)
    summary=[['格数','难度','船长','流派','出航','过第一关','过第二关','到达终战','通关','通关率','同派三件','通关局见新品数','通关局拿新品数','通关局末关物品页','通关局全旧页','全旧率']]
    collection=[['格数','难度','新品','抵达末关','预留','展示','获得','触发局数','获得后触发率']]
    if args.route!='mix':
        summary[0].extend(['遇强敌','无伤战','强敌无伤率','每战伤害','每战回合','强敌战败','倒在前二强敌','倒在后三强敌','首领战败','通关剩余船体'])
    curve=[CURVE_HEADER]
    foes=[['格数','难度','末海第几场强敌','对手','进入','沉没','本场沉没率']]
    reach=[['格数','难度','流派','出航','达到上限局数','计回合笔数','超过十格笔数','进入巨钳','巨钳沉没','巨钳沉没率']]
    total=0
    for t in args.tides:
        keys=list(product([t],args.captains,[0,1],args.starts))
        with ThreadPoolExecutor(args.jobs) as pool:
            rows=sum(pool.map(run,keys),[])
        total+=len(rows)
        if args.route!='mix':
            curve.extend(risk_curve(rows,LIMITS[args.route],args.length,TIDES[t],'全部'))
            if 'third1' in rows[0]:
                foes.extend(foe_curve(rows,LIMITS[args.route],args.length,TIDES[t]))
        for c,b in product(args.captains,[0,1]):
            group=[r for r in rows if r['captain']==c and r['mode']==b]
            wins=[r for r in group if r['win']]
            menus=sum(r['lateMenus'] for r in wins)
            old=sum(r['lateOld'] for r in wins)
            line=[args.length,TIDES[t],ROLES[c],BRANCHES[2*c+b],len(group),
                  *[sum(r['last']>d for r in group) for d in [10,20,29]],len(wins),
                  rate(len(wins),len(group)),sum(bool(r['third']) for r in group),
                  *[f'{sum(r[k].bit_count() for r in wins)/max(1,len(wins)):.2f}' for k in ['shown','got']],
                  menus,old,rate(old,menus)]
            if args.route!='mix':
                curve.extend(risk_curve(group,LIMITS[args.route],args.length,TIDES[t],BRANCHES[2*c+b]))
                def totalof(field):
                    return sum(r[field] for r in group)
                n=totalof('elites')
                fallen=totalof('eliteDeath')
                early=sum(r['eliteDeath'] and r['previous']<2 for r in group)
                line.extend([n,totalof('clean'),rate(totalof('clean'),n),
                    f"{totalof('eliteWounds')/n:.2f}",f"{totalof('eliteTurns')/n:.2f}",
                    fallen,early,fallen-early,sum(not r['win'] and r['node'] in (6,7) for r in group),
                    f"{sum(r['hp'] for r in wins)/max(1,len(wins)):.2f}"])
            gate=sum(r['last']>=20 for r in group)
            drowned=sum(r['last']==20 and not r['win'] for r in group)
            assert gate-drowned==line[6]
            paths=all('longest' in r for r in group)
            reach.append([args.length,TIDES[t],BRANCHES[2*c+b],len(group),
                          sum(r['longest']==args.length for r in group) if paths else '—',
                          sum(r['turns'] for r in group),sum(r['over10'] for r in group) if paths else '—',
                          gate,drowned,rate(drowned,gate)])
            summary.append(line)
            print(*line,flush=True)
        reached=[r for r in rows if r['last']>=21]
        for i,card in enumerate(CARDS):
            counts=[sum(bool(r[k]&(1<<i)) for r in reached) for k in ['allowed','shown','got','used']]
            collection.append([args.length,TIDES[t],card,len(reached),*counts,rate(counts[3],counts[2])])
        save('branches.csv',summary)
        save('items.csv',collection)
        save('reach.csv',reach)
        if args.route!='mix':
            save('curve.csv',curve)
            if len(foes)>1:save('foes.csv',foes)
    print('PASS',total,'voyages')
