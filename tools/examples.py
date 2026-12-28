"""Sync or verify the interactive first-turn examples against the compiled rules."""
import json
from pathlib import Path
import re
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
manual = root / 'docs/captains.html'
source = manual.read_text(encoding='utf-8')
data = json.loads(subprocess.check_output([root/'build/rivals_test', '--manual']))
assert len(data) == 4*3*3
for row in data:
    sea, claw, crab_hp, life, guard, *forecasts = row
    assert len(forecasts) == 8
    for step, forecast in enumerate(forecasts):
        hit, counter, deflected, blocked, hurt, incoming, charge, armor, opened = forecast
        assert incoming == sea + (claw if step < 4 else 0) - deflected
        assert incoming == blocked + hurt and armor <= guard
        assert life > hit + counter and not (armor and opened)
        assert min(forecast) >= 0

pairs = json.loads(subprocess.check_output([root/'build/rivals_test', '--pair']))
assert len(pairs) == 5*3*3
for i, row in enumerate(pairs):
    money, base, *starts = row
    eel = i < 9
    assert len(starts) == 4 and money == (3 if eel else i//9-1)
    for j, start in enumerate(starts):
        wave, block, hp, stolen, gold, damage, attack, claws, dive, *ends = start
        assert wave == base - 4*(eel and j > 0)
        assert hp == 32 - wave + block and claws == 3
        assert dive == 2*stolen and len(ends) == 4
        for last, guard, heal, hull, retrieved, coins, cut, hit, counter in ends:
            assert last == attack + claws - cut
            assert cut == (dive if hit else 0)
            assert retrieved == (stolen if hit + counter else 0)
            assert hull == max(0, hp + heal + guard - last) and coins >= gold + retrieved
sea = json.loads(subprocess.check_output([root/'build/trials_test', '--anchor']))
assert len(sea)==3
for tide,group in enumerate(sea):
    assert len(group)==3
    for area,bosses in enumerate(group):
        assert len(bosses)==6
        for i,(hp,hit,flood,bonus,growth,frenzy,cut,wave,ghost,anchor) in enumerate(bosses):
            assert hp>0 and len(hit)==3 and min(hit)>0
            assert flood==([3,8,10][tide] if area else 0)
            assert growth[0]==0 and sorted(growth)==growth
            assert len(wave)==len(ghost)==3 and wave[2]==ghost[2]
            assert anchor==([0,3,5][tide]*max(0,i-2) if not area else 0)
            assert [a-bonus-anchor*(j==1) for j,a in enumerate(hit)]==bosses[2][1]
night = json.loads(subprocess.check_output([root/'build/trials_test', '--manual']))
assert len(night)==3
for tide,group in enumerate(night):
    assert len(group)==3
    for area,bosses in enumerate(group):
        assert len(bosses)==6
        for i,(hp,hit,flood,bonus,growth,frenzy,cut,wave,ghost,anchor,raid) in enumerate(bosses):
            reference=sea[tide][area][i]
            assert hp>0 and [flood,growth,frenzy,cut,wave,ghost]==[reference[k] for k in (2,4,5,6,7,8)]
            assert anchor==([0,4,5][tide]*max(0,i-2) if not area else 0)
            assert raid==(5+min(3,5-i)*[0,5,7][tide] if area==2 and tide else 0)
            assert [a-bonus-(anchor+raid)*(j==1) for j,a in enumerate(hit)]==[
                a-bosses[2][-1]*(j==1) for j,a in enumerate(bosses[2][1])]
            if not tide:assert bosses[i][:-1]==reference
demo = json.loads(subprocess.check_output([root/'build/trials_test', '--raid']))
assert len(demo)==32
for ix,(tide,n,bank,hp,damage,crab,bonus,*sides) in enumerate(demo):
    assert [tide,n,bank]==[ix//16+1,2+ix//4%4,(ix%4)*3]
    assert len(sides)==2 and 0<hp<=47 and crab==3
    assert damage==night[tide][2][n][1][1] and bonus==night[tide][2][n][-1]
    for cast,(cost,left,cut,incoming,blocked,hurt,bell,after,counter) in enumerate(sides):
        assert cost==cast*min(9,bank+3) and left==min(9,bank+3-cost)
        assert cut==(bonus if left>=3 else 0)
        assert incoming==damage+crab-cut==blocked+hurt and blocked==4+[0,5,9,12][cost//3]
        assert bell==(hurt>=hp) and after==(10 if bell else hp-hurt)
        assert counter==[0,0,2,4][cost//3]
convoy = json.loads(subprocess.check_output([root/'build/trials_test', '--convoy']))
assert len(convoy)==80
for ix,(tide,n,bank,hp,damage,crab,bonus,hold,spell,terms) in enumerate(convoy):
    assert [tide,n,bank]==[ix//40+1,2+ix//10%4,ix%10]
    deficit=5-n
    assert terms==[3+deficit,deficit if tide==2 else 0,tide*deficit]
    assert 0<hp<=47 and crab==3 and damage==night[tide][2][n][1][1] and bonus==night[tide][2][n][-1]
    for cast,(cost,left,cut,incoming,blocked,hurt,bell,after,counter) in enumerate((hold,spell)):
        reserve=min(9,bank+3-cost)
        assert cost==cast*min(9,3*(1+bank//3))
        assert cut==(bonus if reserve>=terms[0] else 0)
        assert left==reserve-terms[1]*bool(cut)
        assert incoming==damage+crab-cut==blocked+hurt and blocked==4+[0,5,9,12][cost//3]
        assert bell==(hurt>=hp) and after==(10 if bell else hp-hurt)
        assert counter==[0,0,2,4][cost//3]
convoy_pattern = r'const ambush59=(\[.*?\]);'
demo_pattern = r'const ambush57=(\[.*?\]);'
night_pattern = r'const seaRules57=(\[.*?\]);'
sea_pattern = r'const seaRules56=(\[.*?\]);'
pair_pattern = r'const pairedExamples=(\[.*?\]);'
pattern = r'const samples=(\[.*?\]);'
if sys.argv[1:] == ['--update']:
    payload = json.dumps(data, separators=(',', ':'))
    source, n = re.subn(pattern, 'const samples='+payload+';', source)
    assert n == 1
    payload = json.dumps(pairs, separators=(',', ':'))
    source, n = re.subn(pair_pattern, 'const pairedExamples='+payload+';', source)
    assert n == 1
    source,n = re.subn(sea_pattern,'const seaRules56='+json.dumps(sea,separators=(',', ':'))+';',source)
    assert n==1
    source,n = re.subn(night_pattern,'const seaRules57='+json.dumps(night,separators=(',', ':'))+';',source)
    assert n==1
    source,n = re.subn(demo_pattern,'const ambush57='+json.dumps(demo,separators=(',', ':'))+';',source)
    assert n==1
    source,n = re.subn(convoy_pattern,'const ambush59='+json.dumps(convoy,separators=(',', ':'))+';',source)
    assert n==1
    manual.write_text(source, encoding='utf-8')
assert json.loads(re.search(pattern, source)[1]) == data, 'run python3 tools/examples.py --update after reviewing changes'
assert json.loads(re.search(pair_pattern, source)[1]) == pairs, 'two-turn handbook data drifted'
assert json.loads(re.search(sea_pattern,source)[1])==sea, 'boss handbook data drifted'
assert json.loads(re.search(night_pattern,source)[1])==night, 'night raid data drifted'
assert json.loads(re.search(demo_pattern,source)[1])==demo, 'mana and raid examples are stale'
assert json.loads(re.search(convoy_pattern,source)[1])==convoy, 'convoy examples are stale'
print('PASS 160 v12 guarded and cast choices with the exact reserve, price and armor')
print('PASS 64 held and cast outcomes for the same three coins against the final boss')
print('PASS 108 guardian states, raid, anchor and reinforcement ledgers match v9 and v10')
print('PASS 288 first moves and 720 two-turn examples match current mana rules')
