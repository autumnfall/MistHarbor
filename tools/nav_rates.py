#!/usr/bin/env python3
"""Replay audit for 0.5.4. Pair the same policy, captain, branch and seed before comparing choices."""
import argparse
import csv
from collections import Counter, defaultdict
from itertools import product
from pathlib import Path
from statistics import stdev
from math import sqrt
from mana_rates import names, cols

provisions = ['无', '预支薪金', '蓄能瓶', '应急浮舱']
topics = ['远射', '索降', '双响', '棘盾', '冲角', '救生艇', '黑旗', '金帆', '佯攻']
styles = ['old','0','1','2','3']
arms = list(product(styles, range(1,4)))
seeds = [41001,52001]
routes = [3,3,4,1,1]
counts = [80,80,80,160,160]
def ratio(a,b):
    return round(100*a/b,2) if b else ''
def load(root, first, style, supply, group):
    directory = root/f'{first}-{style}-{supply}'
    variant = 4 if group<3 else group+2
    policies = list(range(routes[group])) if group<3 else [group+1]
    results = {}
    for path in sorted(directory.glob(f'runs-{group}-*.csv')):
        with path.open(encoding='utf-8') as fh:
            for raw in csv.DictReader(fh):
                r = {k:int(v) for k,v in raw.items()}
                b = 2*r['captain']+r['mode']
                key = (b,r['policy'],r['seed'])
                assert key not in results and 0<=b<6 and r['policy'] in policies
                assert r['variant']==variant and r['tide']==min(2,group)
                assert first<=r['seed']<first+counts[group]
                assert r['supply']==supply and r['course']==(0 if style=='old' else int(style))
                assert 3<=r['longest']<=14 and not r['over14']
                assert 1<=r['last']<=30 and bool(r['win'])==(r['hp']>0)
                assert r['win'] in (0,1) and (not r['win'] or (r['last']==30 and r.get('elites',15)==15))
                assert 0<r['battles']<=r['turns'] and r['castBattles']<=r['battles']
                assert 0<=r['flasks']<=6 and 0<=r['absorbed']<=27
                assert 0<=r['floats']<=r['absorbed'] and r['broken']<=r['surges']
                assert r['practiced']<=r['battles'] and (r['course'] or not r['practiced'])
                if supply!=2 or style=='old':assert not r['flasks']
                if supply!=3 or style=='old':assert not r['absorbed']
                if style=='old' or group==0:assert not r['surges']
                if style!='old' and group>=3 and r['win'] and supply==2:assert r['flasks']==6
                results[key]=tuple(r[k] for k in fields)
    assert len(results)==6*counts[group]*routes[group],(directory,group,len(results))
    return results

fields='win last hp gold turns battles castBattles flasks absorbed practiced surges broken bought markets'.split()
def totals(rows):
    s=Counter()
    for values in rows:
        s.update(dict(zip(fields,values)))
        s['n']+=1
        win,last,hp,gold=values[:4]
        for d in [10,20,29]:
            s[d]+=last>d
        s['winhp']+=hp*win
        s['wingold']+=gold*win
    return s

def name(style,b):
    if style=='old':return '旧补给'
    if style=='0':return '未装备'
    if b==6:return '第'+style+'项'
    return topics[b//2*3+int(style)-1]

def summary(s):
    n,w=s['n'],s['win']
    def avg(k,den=n):
        return round(s[k]/den,3) if den else ''
    return [n,w,ratio(w,n),s[10],s[20],s[29],s['turns'],s['battles'],s['castBattles'],
            s['flasks'],s['absorbed'],s['practiced'],s['surges'],s['broken'],avg('winhp',w),
            avg('wingold',w),avg('bought'),avg('markets')]

def differences(a,b):
    # The six branches and different policies that start with one shared
    # route seed are correlated. Use each seed as a cluster for the SE.
    gains=losses=0
    delta=Counter()
    for k in a:
        shift=b[k][0]-a[k][0]
        gains+=shift>0
        losses+=shift<0
        delta[k[-1]]+=shift
    n=len(a)
    mean=100*(gains-losses)/n
    width=1.96*stdev(delta.values())*sqrt(len(delta))*100/n
    return [n,gains,losses,round(mean,2),round(mean-width,2),round(mean+width,2)]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder',type=Path)
    parser.add_argument('--first',nargs='+',type=int,default=seeds)
    args=parser.parse_args()
    folder=args.folder
    aggregate=[]; paired=[]; curves=[]; mixed=[]
    trials=0
    for group,label in enumerate(cols):
        alldata={arm:{} for arm in arms}
        for first in args.first:
            for style,supply in arms:
                rows=load(folder,first,style,supply,group)
                dest=alldata[style,supply]
                assert not set(rows).intersection(dest)
                dest.update(rows)
                trials+=len(rows)
        reference=alldata['0',1]
        for (style,supply),rows in alldata.items():
            assert rows.keys()==reference.keys()
            for b,branch in enumerate(names+['合计']):
                choice=provisions[supply] if supply==1 or style!='old' else ['','','备用甲板','修理套件'][supply]
                case=[label,branch,'0.5.3' if style=='old' else '0.5.4',name(style,b),choice]
                sample={k:v for k,v in rows.items() if b==6 or k[0]==b}
                aggregate.append(case+summary(totals(sample.values())))
                matches=[]
                if supply!=1:matches.append(('对比金币',alldata[style,1]))
                if style!='old':
                    if style=='0':matches.append(('对比同栏旧补给',alldata['old',supply]))
                    else:matches.append(('对比未装备',alldata['0',supply]))
                for desc,base in matches:paired.append(case+[desc]+differences(base if b==6 else {k:base[k] for k in sample},sample))
        for stage,options in [('旧版',['old']),('无战术',['0']),('装备战术',['1','2','3'])]:
            for b,branch in enumerate(names+['合计']):
                records=[v for style in options for supply in (1,2,3)
                         for k,v in alldata[style,supply].items() if b==6 or k[0]==b]
                s=totals(records)
                mixed.append([label,branch,stage]+summary(s))
                dead=Counter(row[1] for row in records if not row[0])
                live=len(records)
                for day in range(1,31):
                    curves.append([label,branch,stage,day,live,dead[day],live-dead[day],ratio(dead[day],live)])
                    live-=dead[day]
                assert live==s['win']
                if b==6:print(label,stage,s['n'],ratio(live,s['n']))
    assert trials==len(args.first)*len(arms)*6*sum(a*b for a,b in zip(counts,routes))
    print(trials,'matched observations. Repeated routes across arms are not independent runs.')
    general='难度,流派,'
    details=general+'版本,战术,补给,'
    report='出航,通关,通关率%,过第一关,过第二关,到终战,总回合,总战斗,施法战斗,蓄能瓶次数,浮舱实挡,战术触发,涌潮,主动退潮,通关均血,通关均金,每局港口购买,每局商船购买'
    def write(file,head,data):
        with (folder/(file+'.csv')).open('w',newline='',encoding='utf-8') as h:
            writer=csv.writer(h,lineterminator='\n')
            writer.writerow(head.split(','))
            writer.writerows(data)
    write('arms',details+report,aggregate)
    write('paired',details+'参照,配对,败转胜,胜转败,差异百分点,按种子聚类95%下限,按种子聚类95%上限',paired)
    write('stages',general+'装备状态,站点,抵达,沉没,通过,到站沉没率%',curves)
    write('summary',general+'装备状态,'+report,mixed)
if __name__=='__main__':main()
