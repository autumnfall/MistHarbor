#!/usr/bin/env python3
"""Check the v8/v9 audit columns and aggregate paired campaigns.
No local player material is read. Input comes from verify_055.sh or verify_056.sh.
"""
import argparse,csv
from collections import Counter,defaultdict
from itertools import product
from math import sqrt
from pathlib import Path
from statistics import stdev
from typing import NamedTuple
from mana_rates import names

tides=['平潮','涨潮','黑潮']
trials=['双蟹','逆风','缺粮']
packs=['轮换','预支薪金','蓄能瓶','应急浮舱','悬赏状','蓄电池','备件箱']
def trial(mask):
    return '+'.join(t for i,t in enumerate(trials) if mask>>i&1) or '未开启'
def rate(num,n):
    return round(100*num/n,2) if n else ''
class Sample(NamedTuple):
    seed:int
    build:int
    policy:int
    won:int
    last:int
    damage:int
    boss:int
    flawless:int
    fights:int
    cost:int
    benefit:int
    longest:int
    surges:int
    broken:int
    learned:int
    gear:int
    turns:int
    slain:int

def get(folder,label,first,count,cap,tide,limit,level=2,course=-1,orders=0,pack=0,edition='055'):
    policies=[{2:6,3:7,4:8,5:4 if label=='plain' else 5}[limit]] if limit else range(3+int(tide==2))
    variant=policies[0]+1 if limit else 4
    supply=(pack-1)%3+1 if pack else 0
    out={}
    for b in range(6):
        for j in range(0,count,30):
            num=min(30,count-j)
            fields=(tide,limit,cap,level,b,first+j,num)
            p=folder/label/('-'.join(map(str,fields))+'.csv')
            with p.open(encoding='utf8') as f:
                for raw in csv.DictReader(f):
                    r={k:int(v) for k,v in raw.items()}
                    seed=r['seed']
                    assert first+j<=seed<first+j+num and r['policy'] in policies
                    key=(seed,b,r['policy'] if not limit else 0)
                    assert key not in out
                    assert (r['tide'],r['captain'],r['mode'],r['variant'])==(tide,b//2,b%2,variant)
                    assert r['orders']==orders and r['refit']==int(pack>3)
                    assert r['course']==(1+seed//3%3 if course==-1 else course)
                    assert r['supply']==(supply or (1+seed%3 if level else 0))
                    won,last=r['win'],r['last']
                    assert won in (0,1) and bool(r['hp'])==bool(won) and (not won or last==30)
                    assert 3<=r['longest']<=cap and 1<=last<=30 and (cap>14 or not r['over14'])
                    assert 0<=r['perfect']<=r['wonBattles']==r['battles']-1+won
                    assert not limit or not won or r['elites']==limit*3
                    assert ('edition' in r)==(edition=='056')
                    if edition=='056':
                        assert r['edition']==56 and r['longest']<=r['cells']<=r['turns']*cap
                        assert r['cells']>=3*r['turns'] and r['slain']<=r['cells']
                        assert r['secured']<=r['anchors']<=r['turns']
                        assert r['calmed']<=r['swells']<=r['surges']
                        assert not r['anchors'] or tide and last>=10 and limit!=2
                        assert r['blocked']+r['buoy']<=r['lastHit']
                    assert r['broken']<=r['surges'] and r['practiced']<=r['battles']
                    assert course or not r['practiced']
                    if not level:assert not r['benefit']
                    if not r['refit']:
                        if r['supply']==1:assert r['benefit']==5
                        if r['supply']==2:assert r['benefit']==3*r['flasks']<=18
                        if r['supply']==3:assert r['benefit']==r['absorbed']<=45
                    elif pack==4:assert r['benefit'] in (0,2,4,7)
                    elif pack==5:assert r['benefit']==r['battles']
                    else:assert pack==6 and r['benefit']<=4*r['battles']
                    loss=boss=0
                    for i in range(1,4):
                        a,z=r['loss'+str(i)],r['boss'+str(i)]
                        assert 0<=z<=a and (last>(i-1)*10 or not a) and (last>=i*10 or not z)
                        loss+=a;boss+=z
                    out[key]=Sample(seed,b,r['policy'],won,last,loss,boss,r['perfect'],r['wonBattles'],
                        r['paid'],r['benefit'],r['longest'],r.get('swells',r['surges']),r.get('calmed',r['broken']),r['practiced'],
                        r['gear'],r['turns'],r['slain'])
    assert len(out)==6*count*len(policies)
    return out

def summarize(rows):
    n=len(rows)
    def total(k):return sum(getattr(r,k) for r in rows)
    def mean(k):return round(total(k)/n,2)
    def risk(d):
        at=sum(r.last>=d for r in rows)
        sunk=sum(r.last==d and not r.won for r in rows)
        return rate(sunk,at)
    w=total('won')
    return [n,w,rate(w,n),*[risk(d) for d in (10,20,29,30)],mean('damage'),mean('boss'),
            rate(total('flawless'),total('fights')),mean('cost'),mean('benefit'),
            mean('longest'),mean('gear'),mean('turns'),mean('slain'),rate(total('broken'),total('surges')),
            mean('learned')]

def paired(group,reference,test):
    assert reference.keys()==test.keys()
    n=len(reference)
    clusters=Counter()
    gain=loss=0
    for key,r in reference.items():
        d=test[key].won-r.won
        clusters[r.seed]+=d
        gain+=d>0;loss+=d<0
    # Same route seed across all classes is one cluster, even if no run changed.
    change=100*(gain-loss)/n
    width=100*1.96*stdev(clusters.values())*sqrt(len(clusters))/n
    return [*group,n,len(clusters),gain,loss,round(change,2),round(change-width,2),round(change+width,2)]

def save(folder,file,columns,data,edition):
    with (folder/f'v{edition}-{file}.csv').open('w',encoding='utf8',newline='') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow(columns.split(','))
        for row in data:
            assert len(row)==len(columns.split(',')),(file,row)
            w.writerow(row)
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder',type=Path)
    parser.add_argument('--edition',choices=['055','056'],default='055')
    args=parser.parse_args()
    folder,edition=args.folder,args.edition
    cohorts={}
    curves=[]; totals=defaultdict(list); comparisons=[]
    def group(label,tide,limit,cap,first,n,kind='routes',**kwargs):
        key=(label,tide,limit,cap)
        assert key not in cohorts
        block=get(folder,label,first,n,cap,tide,limit,edition=edition,**kwargs)
        cohorts[key]=block
        desc={'main':'主动配装' if limit else '混合','long':'主动配装','plain':'只追同派',
            'study':'未带战术','new':'零建设'}.get(label,'主动配装')
        for b,name in enumerate(names+['合计']):
            rows=[r for r in block.values() if b==6 or r.build==b]
            ident=[tides[tide],limit,cap,desc,trial(kwargs.get('orders',0)),packs[kwargs.get('pack',0)] if label!='new' else '无',name]
            totals[kind].append(ident+summarize(rows))
            if label=='main' and b==6 and limit:
                at=len(rows)
                deaths=Counter(r.last for r in rows if not r.won)
                for day in range(1,31):
                    curves.append([tides[tide],limit,day,at,deaths[day],rate(deaths[day],at)])
                    at-=deaths[day]
                assert at==sum(r.won for r in rows)
    for tide,limit in product(range(3),(0,2,3,4,5)):
        group('main',tide,limit,14,81601,270)
    for tide,limit in product((1,2),(2,3,4,5)):
        group('long',tide,limit,20,81601,180)
    for tide in range(3):
        group('plain',tide,5,14,81601,270)
    for tide,limit in product((1,2),(3,5)):
        group('study',tide,limit,14,81601,270,course=0)
    for cap in (7,10,14):
        group('new',0,0,cap,84901,90,level=0,course=0)
    for tide,mask in product(range(3),(0,1,2,4,3,5,6,7)):
        group('order-'+str(mask),tide,3,14,82701,270,'orders',orders=mask)
    for limit,pack in product((3,5),range(1,7)):
        group('pack-'+str(pack),2,limit,14,83801,270,'packs',pack=pack)
    def compare(a,b,tide,limit,source,target,later=None):
        left=cohorts[a,tide,limit,14]
        right=cohorts[b,tide,later or limit,14]
        comparisons.append(paired([tides[tide],limit,source,target],left,right))
    for tide in range(3):
        for limit in (2,3,4):compare('main','main',tide,limit,f'{limit} 强敌',f'{limit+1} 强敌',limit+1)
        compare('plain','main',tide,5,'只追同派','主动配装')
        if tide:
            for limit in (3,5):compare('study','main',tide,limit,'未带战术','轮换战术')
        for mask in range(1,8):
            compare('order-0','order-'+str(mask),tide,3,trial(0),trial(mask))
    for limit in (3,5):
        for left,right in [(1,2),(1,3),(1,4),(2,5),(3,6),(1,5),(1,6)]:
            compare('pack-'+str(left),'pack-'+str(right),2,limit,packs[left],packs[right])
    cols='海况,每海强敌数0为混合,单笔上限,路线,试炼,补给,流派,局数,通关,通关率%,首领一沉没率%,首领二沉没率%,第29站沉没率%,终王沉没率%,平均战损,平均首领战损,无伤占胜利战斗%,平均支出,平均补给值,平均最长线,平均装备,平均回合,平均破蟹,退潮率%,平均触发战术战数'
    for key,rows in totals.items():
        # Don't combine health, mana and coins into a single unit.
        for r in rows:
            if r[5]=='轮换' or r[5]=='无':r[18]=''
        save(folder,key,cols,rows,edition)
    save(folder,'attrition','海况,每海强敌数,站点,到达,沉没,到达者沉没率%',curves,edition)
    save(folder,'comparisons','海况,基准每海强敌数,基准,对照,配对局数,种子数,转胜,转败,净变化百分点,95%区间下限,95%区间上限',comparisons,edition)
    n=sum(map(len,cohorts.values()))
    assert n==118800,n
    print(f'PASS {n:,} v{edition} simulations, {len(cohorts)} settings, {len(curves)} stations and {len(comparisons)} paired comparisons')
if __name__=='__main__':main()
