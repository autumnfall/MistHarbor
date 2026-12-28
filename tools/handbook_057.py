"""Verify the published 0.5.7 summaries and embed local comparisons in the manual."""
import argparse
import csv
import json
from pathlib import Path
import re

from balance_057 import groups, BANDS, TIDES, SUPPLIES, PRIZES, pct
from mana_rates import names
from trial_rates import trial

# Disjoint evaluation sets. The number of seed maps applies to each branch.
STUDIES={'sea':(96201,270),'choices':(96741,270),'orders':(97101,135),
         'pilot':(97461,135),'navigation':(97731,90)}
ACCOUNTS=108
DOCS=Path(__file__).resolve().parents[1]/'docs'
COUNTS=['wins','n']+['sunk_'+i for i in BANDS]+['anchors','secured','swells','calmed','raids','repelled']
COUNTS+=['sea'+n+'_'+k for n in '123' for k in ('arrived','cleared','full')]


def load(path):
    with path.open(encoding='utf-8-sig') as source:
        rows=list(csv.DictReader(source))
        assert rows and all(None not in row and None not in row.values() for row in rows)
        return rows


def check_row(r,study,case,first,seeds,branch,baseline):
    assert (r['case'],r['route'],r['tide'],r['plan'])==(case.label,case.route,TIDES[case.tide],case.plan)
    assert (int(r['first']),int(r['seeds']),int(r['version']))==(first,seeds,case.variant)
    assert (int(r['branch']),r['name'])==(branch,names[branch] if branch>=0 else '六派合计')
    assert (int(r['visits']),int(r['cap']),int(r['orders']),int(r['slot']))==(120,case.length,case.orders,case.slot)
    assert r['prize']==(PRIZES[case.prize] if case.prize>=0 else '')
    if case.slot<0:
        assert r['supply']==(SUPPLIES[case.pack] if case.pack>=0 else '轮换')
    else:
        assert study=='choices' and r['supply'] and float(r['benefit'])==1
    n,w=int(r['n']),int(r['wins'])
    assert n==seeds*(6 if branch==-1 else 1) and 0<=w<=n and pct(w,n)==float(r['pct'])
    axis='route' if study=='navigation' else 'case'
    assert r['baseline']==baseline[axis] and n==int(baseline['n'])
    diff,lo,hi=[float(r[k]) for k in ('paired_pp','low_pp','high_pp')]
    assert lo<=diff<=hi and abs(diff-100*(w-int(baseline['wins']))/n)<=.005001
    assert abs((lo+hi)/2-diff)<.01001
    assert (lo,hi)==(0,0) or r[axis]!=r['baseline']
    deaths=[int(r['sunk_'+k]) for k in BANDS]
    assert min(deaths)>=0 and sum(deaths)+w==n
    previous=n
    gates=[]
    for i in range(3):
        prefix='sea'+str(i+1)+'_'
        arrive,passed=[int(r[prefix+k]) for k in ('arrived','cleared')]
        assert arrive==previous-deaths[2*i] and passed==arrive-deaths[2*i+1]
        previous=passed
        full,hp,limit=[r[prefix+k] for k in ('full','hull','limit')]
        if case.variant==57:
            assert 0<=int(full)<=arrive
            if arrive:assert 0<float(hp)<=float(limit)<=47
            else:assert not hp and not limit
        else:assert not full and not hp and not limit
        gates.append([arrive,passed,int(full) if full else None,float(hp) if hp else None,float(limit) if limit else None])
    assert previous==w
    for count,react in (('swells','calmed'),('anchors','secured'),('raids','repelled')):
        if case.variant==56 and count=='raids':assert not r[count] and not r[react]
        else:assert 0<=int(r[react])<=int(r[count])
    if not case.tide:assert int(r['raids'] or 0)==int(r['anchors'])==0
    assert 3<=float(r['cells_per_turn'])<=float(r['longest'])+.006<=case.length+.006
    data={'w':w,'n':n,'d':[diff,lo,hi]}
    if study in ('sea','navigation'):
        data.update(bands=deaths)
    if study=='sea':
        data.update(gates=gates,cells=float(r['cells_per_turn']),a=[int(r['secured']),int(r['anchors'])],
                    z=[int(r['calmed']),int(r['swells'])],r=[int(r['repelled']),int(r['raids'])] if case.variant==57 else None)
    if study=='choices':data['kit']=r['supply']
    return data


def study_data(rows,study,first,seeds):
    cases={}
    offset=0
    for group in groups(study):
        base=rows[offset:offset+7]
        for case in group:
            block=rows[offset:offset+7]
            assert len(block)==7
            key=f'{case.tide}-{case.route}-{case.label}'
            assert key not in cases
            cases[key]=[check_row(r,study,case,first,seeds,j-1,base[j]) for j,r in enumerate(block)]
            for k in COUNTS:
                if block[0][k]=='':assert all(r[k]=='' for r in block)
                else:assert int(block[0][k])==sum(int(r[k]) for r in block[1:])
            offset+=7
    assert len(rows)==offset
    if study=='choices':
        gear=set()
        for slot in range(3):
            control=[r['kit'] for r in cases['2-555-relic'+str(slot)+'p0'][1:]]
            for route in ('555','532'):
                for choice in range(3):
                    assert [r['kit'] for r in cases[f'2-{route}-relic{slot}p{choice}'][1:]]==control
            gear.update(control)
        assert len(gear)==18
    return cases


def growth_data(rows):
    profiles=[('057','fresh','tour'),('057','fresh','climb'),('057','veteran','climb'),('056','fresh','tour')]
    result=[]
    assert len(rows)==len(profiles)*36
    for j,profile in enumerate(profiles):
        series=[]
        previous={}
        for i,r in enumerate(rows[36*j:36*(j+1)],1):
            assert (r['版本'],r['起点'],r['节奏'])==profile and r['强敌路线']=='532'
            assert int(r['账号数'])==ACCOUNTS and int(r['航次'])==i
            for k in ['建设点满','研习点满','三改装','首次解锁及以后','全部解锁','集齐全印']:
                assert int(previous.get(k,0))<=int(r[k])<=ACCOUNTS
            for k in ['平均已绑定','平均印记数','平均累计结算','平均累计印记奖励','平均累计消费','平均累计重抽']:
                assert float(previous.get(k,0))<=float(r[k])
            assert int(r['预领出航'])<=int(previous.get('首次解锁及以后',0))
            assert int(r['全部解锁'])<=int(r['首次解锁及以后'])
            assert 0<=float(r['平均已绑定'])<=18 and 0<=float(r['平均印记数'])<=54
            assert int(r['余额达到300'])<=int(r['余额达到100'])<=ACCOUNTS
            assert abs(float(r['平均累计结算'])-sum(float(r[x]) for x in ('平均累计消费','平均累计重抽','平均余额')))<.021
            if j==3:assert not float(r['平均印记数']) and not int(r['首次解锁及以后'])
            if j==2:assert int(r['建设点满'])==ACCOUNTS
            series.append([float(r[k]) for k in ('余额中位数','建设点满','研习点满','三改装','首次解锁及以后',
                '全部解锁','集齐全印','平均已绑定','平均印记数','平均余额','预领出航','平均累计消费','余额达到300')])
            previous=r
        result.append(series)
    return result



def approaches(rows,main):
    found=set()
    for r in rows:
        key=r['group']
        if key not in main or r['sea'] not in '123':raise ValueError(key)
        index=int(r['sea'])-1
        assert (key,index) not in found
        found.add((key,index))
        row=main[key][0]
        expected=row['gates'][index]
        arrive,cleared,full,hull,limit=expected
        assert int(r['arrived'])==arrive and int(r['dead'])+cleared==arrive
        assert int(r['reach'])-arrive==row['bands'][2*index]
        if full is not None:
            assert int(r['full'])==full
            assert round(int(r['entry'])/arrive,2)==hull and round(int(r['capacity'])/arrive,2)==limit
        assert int(r['lost'])==sum(int(r[k+'Lost']) for k in ('elite','event','ordinary'))
        assert sum(int(r[k+'Died']) for k in ('elite','event','ordinary'))==row['bands'][2*index]
    assert len(found)==len(main)*3==90


def forks(rows,main):
    choices=('current','patch5','full','charge3','fullcharge','fixed','cap10','cap20')
    seen=set()
    result={}
    for r in rows:
        t,route,stop,j=[r[k] for k in ('tide','route','stop','branch')]
        variant=r['variant']
        b=int(j)+1
        assert t in ('1','2') and route in ('555','532') and stop in ('10','20','30')
        assert 0<=b<=6 and r['name']==('六派合计' if not b else names[b-1])
        assert (t,route,stop,b,variant) not in seen and variant in choices
        seen.add((t,route,stop,b,variant))
        gate=main[t+'-'+route+'-live'][b]['gates'][int(stop)//10-1]
        n,control,full,hp,limit=gate
        assert int(r['seeds'])==STUDIES['sea'][1]
        assert (int(r['encounters']),int(r['original']),int(r['full']))==(n,control,full)
        assert (float(r['entry']),float(r['capacity']))==(hp,limit)
        wins,better,worse=[int(r[k]) for k in ('wins','won_after_loss','lost_after_win')]
        assert 0<=int(r['full_wins'])<=min(full,wins)
        assert control+better-worse==wins and 0<=better<=n-control and 0<=worse<=control
        assert float(r['win_pct'])==pct(wins,n)
        delta,low,high=[float(r[k]) for k in ('paired_pp','lo_pp','hi_pp')]
        assert low<=delta<=high and abs(delta-100*(better-worse)/n)<.00501
        if variant=='current':assert (better,worse,low,high)==(0,0,0,0)
        key=t+'-'+route+'-'+stop+'-'+str(b)
        result.setdefault(key,[None]*len(choices))[choices.index(variant)]=dict(
            n=n,w=wins,good=better,bad=worse,d=[delta,low,high])
    assert len(seen)==2*2*3*7*len(choices)
    for key,group in result.items():
        if key.endswith('-0'):
            for i,cell in enumerate(group):
                for attr in ('n','w','good','bad'):
                    assert cell[attr]==sum(result[key[:-1]+str(b)][i][attr] for b in range(1,7))
    return result



def cash(rows,main):
    levels=['常规购买','保留 10 金','保留 14 金','仅保海险','海险 10 舰队 14','第 20 站起保留 10']
    result={}
    for r in rows:
        tide=TIDES.index(r['tide'])
        route=r['route']
        b=int(r['branch'])
        case=int(r['policy'])
        assert b in (4,5) and names[b]==r['name'] and tide in (1,2) and route in ('555','532')
        assert 0<=case<len(levels) and levels[case]==r['selection']
        n,w,win,loss=[int(r[k]) for k in ('n','wins','won_after_loss','lost_after_win')]
        assert (int(r['first']),n)==STUDIES['sea'] and n>=int(r['reach10'])>=int(r['reach20'])>=int(r['reach29'])>=w>=0
        base=main[f'{tide}-{route}-live'][b+1]
        assert n==base['n'] and base['w']+win-loss==w
        assert win<=n-base['w'] and loss<=base['w'] and pct(w,n)==float(r['rate'])
        diff=[float(r[k]) for k in ('diff','low','high')]
        assert diff[1]<=diff[0]<=diff[2] and abs(diff[0]-100*(win-loss)/n)<.00501
        if not case:assert win==loss==0
        key=f'{tide}-{route}-{b}'
        group=result.setdefault(key,[None]*len(levels))
        assert group[case] is None
        group[case]=dict(w=w,n=n,d=diff,good=win,bad=loss,gold=float(r['gold']),paid=float(r['paid']),gear=float(r['gear']))
    assert len(rows)==48
    return dict(modes=levels,table=result)


def source(path):
    result=dict(branch=['六派合计']+names,tide=TIDES,prize=PRIZES,trialNames=[trial(i) for i in range(8)])
    simulated=0
    seen=set()
    for study,(first,seeds) in STUDIES.items():
        keys=set(range(first,first+seeds))
        assert not keys.intersection(seen)
        seen.update(keys)
        rows=load(path/f'v057-{study}.csv')
        data=study_data(rows,study,first,seeds)
        assert study not in result
        result[study]=data
        simulated+=sum(v[0]['n'] for v in data.values())
    approaches(load(path/'v057-stations.csv'),result['sea'])
    result['replay']=forks(load(path/'v057-forks.csv'),result['sea'])
    result['wallet']=cash(load(path/'v057-wealth.csv'),result['sea'])
    simulated+=sum(x['n'] for v in result['wallet']['table'].values() for x in v[1:])
    result.update(accounts=ACCOUNTS,growth=growth_data(load(path/'v057-growth.csv')),
                  simulated=simulated,careers=ACCOUNTS*4*36)
    return result


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data',type=Path,default=DOCS/'trials')
    parser.add_argument('--book',type=Path,default=DOCS/'captains.html')
    parser.add_argument('--update',action='store_true')
    args=parser.parse_args()
    data=source(args.data)
    raw=args.book.read_text(encoding='utf8')
    config=json.dumps(data,ensure_ascii=False,separators=(',',':'),allow_nan=False)
    assert '<' not in config and '\\' not in config
    label='const study57='
    content,n=re.subn('^'+label+r'.*?;$',label+config+';',raw,flags=re.M)
    assert n==1
    if args.update:args.book.write_text(content,encoding='utf8')
    elif raw!=content:raise SystemExit('Run python3 tools/handbook_057.py --update with the verified summary files.')
    print('PASS {:,} paired voyages, {:,} continuing settlements, 18 relics and 64 routes in the 0.5.7 handbook'.format(
        data['simulated'],data['careers']))


if __name__=='__main__':
    main()
