"""Audit the paired skill trials and rebuild the static handbook from the engine."""
import argparse
import csv
import json
from itertools import product
from math import sqrt
from pathlib import Path
import re
import subprocess

from arts_060 import FIRST, LIMIT, SERIES, SKILLS, HEROES, ROUTES, TIDES, names, require

ROOT = Path(__file__).resolve().parents[1]
TEXT = {'tide', 'route', 'name', 'captain', 'skill', 'policy'}
POINTS = {'pct', 'diff', 'low95', 'high95'}
FIELDS = ('runs', 'wins', 'pct', 'diff', 'low95', 'high95', 'gained', 'lost', 'casts', 'procs',
          'artCut', 'artDamage', 'artMana', 'relief', 'wardUsed', 'raidSaves', 'low', 'mid', 'high',
          'gate1', 'gate2', 'gate3', 'survived1', 'survived2', 'survived3')


def abilities(exe):
    lines = subprocess.check_output([exe, '--manual']).decode().splitlines()
    cost, gold, block = map(int, lines[0].split('\t'))
    require(len(lines) == 10, 'three spells per captain')
    spells = []
    for i, line in enumerate(lines[1:]):
        name, hint, *rest = line.split('\t')
        require(len(rest) == 12 and name == SKILLS[i // 3][i % 3], name)
        tiers = [list(map(int, rest[j:j + 3])) for j in (3, 6, 9)]
        # A text edit should never leave a stale refund or trigger in the UI.
        for rank, (power, bonus, pierce) in enumerate(tiers):
            text = rest[rank]
            nums = list(map(int, re.findall(r'\d+', text)))
            expected = [power]
            if pierce:
                expected.append(pierce)
            if i in (3, 4) and bonus:
                expected.append(block)
            if i == 8:
                expected.append(gold)
            if bonus:
                expected.append(bonus)
            if i == 3 and rank == 2:
                expected.append(6)
            require(nums == expected, (name, text, expected))
        spells.append(dict(name=name, hint=hint, tiers=rest[:3], values=tiers))
    return dict(cost=cost, gold=gold, block=block, spells=spells)


def parse(row):
    return {k: v if k in TEXT else float(v) if k in POINTS else int(v)
            for k, v in row.items()}


def audit(row, baseline, rival, suite, key):
    tide, route, branch, form = key
    n, depth, tides, policy = SERIES[suite]
    note = (suite, key)
    require(tide in tides and route in ROUTES and row['name'] == names[branch] and
            row['skill'] == SKILLS[branch // 2][form] and row['captain'] == HEROES[branch // 2], note)
    require((row['runs'], row['policy'], row['depth'], row['cap'], row['first']) ==
            (n, policy, depth, LIMIT, FIRST), note)
    require(all(v >= 0 for k, v in row.items() if k not in TEXT | POINTS), note)
    w, ref = row['wins'], baseline['wins']
    plus, minus = row['gained'], row['lost']
    require(ref == row['baseWins'] and w == ref + plus - minus and plus <= n - ref
            and minus <= ref and (form or not (plus or minus)), note)
    # Reconstruct the variance of the paired {-1, 0, 1} win differences.
    delta = (plus - minus) / n
    radius = 196 * sqrt((plus + minus - n * delta**2) / (n * (n - 1)))
    for label, value in [('pct', 100*w/n), ('diff', 100*delta),
                         ('low95', 100*delta-radius), ('high95', 100*delta+radius)]:
        require(abs(row[label] - value) <= .00500001, (note, label, value))
    require(row['casts'] == row['low'] + row['mid'] + row['high'] and
            row['procs'] <= row['casts'] <= row['turns'] and
            0 < row['castBattles'] <= min(row['battles'], row['casts']) and
            3*row['turns'] <= row['cells'] <= LIMIT*row['turns'] and row['longest'] == LIMIT, note)
    require(row['wardUsed'] <= row['relief'] and row['raidSaves'] <= row['repelled'] <= row['raids']
            and (tide or not row['raids']), note)
    metric = (None, 'artCut', 'artMana', None, 'artDamage', 'relief', None,
              'artDamage', 'artMana')[branch // 2 * 3 + form]
    require(bool(row['procs']) == bool(metric), note)
    for k in ('artCut', 'artDamage', 'artMana', 'relief'):
        require(bool(row[k]) == (k == metric), (note, k))
    if suite == 'arts':
        prior = successes = 0
        for end in sorted({s[0] for name, s in SERIES.items() if name != 'arts'}):
            first = row['first' + str(end) + 'Wins']
            require(0 <= first - successes <= end - prior and 0 <= w - first <= n - end, note)
            prior, successes = end, first
    other = rival['wins']
    require(w - other == row['beatOther'] - row['lostOther'] and
            row['beatOther'] == rival['lostOther'] <= min(w, n - other) and
            row['lostOther'] == rival['beatOther'] <= min(other, n - w), note)
    survivors = n
    for sea in '123':
        entered, reached, passed, lost = (row[k + sea] for k in ('entered', 'gate', 'survived', 'lostAtGate'))
        require(survivors == entered >= reached >= passed >= w and reached - passed == lost, note)
        survivors = passed
    require(w == survivors, note)
    both = row['bothAtFinal']
    require(row['gate3'] + baseline['gate3'] - n <= both <= min(row['gate3'], baseline['gate3']), note)
    for entry, successes, start in ((row, 'winsBothAtFinal', 'hullBothAtFinal'),
                                   (baseline, 'baseWinsBothAtFinal', 'baseHullBothAtFinal')):
        require(entry['wins'] - (entry['gate3'] - both) <= row[successes] <= min(entry['wins'], both)
                and both <= row[start] <= 255 * both, note)
    if not form:
        require(both == row['gate3'] and row['hullBothAtFinal'] == row['baseHullBothAtFinal'] and
                row['beatOther'] == row['lostOther'] == 0, note)


def assemble(folder):
    data = {}
    for suite, (_, _, tides, _) in SERIES.items():
        path = folder / f'v060-{suite}.csv'
        entries = {}
        with path.open(encoding='utf-8-sig', newline='') as f:
            for r in map(parse, csv.DictReader(f)):
                key = TIDES.index(r['tide']), r['route'], r['branch'], r['form']
                require(key not in entries, (suite, key))
                entries[key] = r
        require(set(entries) == set(product(tides, ROUTES, range(6), range(3))), path)
        for key, r in entries.items():
            rival = entries[key[:3] + (3 - key[3],)] if key[3] else r
            audit(r, entries[key[:3] + (0,)], rival, suite, key)
        data[suite] = entries
    return data


def database(catalog, data):
    results = {}
    for suite, rows in data.items():
        for (tide, route, branch, form), row in rows.items():
            label = f'{suite}-{tide}-{route}'
            flat = results.setdefault(label, [None] * 18)
            flat[branch * 3 + form] = {k: row[k] for k in FIELDS}
    return dict(**catalog, branches=names, data=results)


def update(file, content, write):
    if file.is_file() and file.read_text(encoding='utf8') == content:
        return
    if not write:
        raise SystemExit(f'{file.name} needs review. Run python3 -B tools/handbook_060.py --update.')
    file.write_text(content, encoding='utf8')


def report(catalog, data):
    base = data['arts']
    count = SERIES['arts'][0]

    def signed(value):
        return f'{value:+.1f}' if abs(value) >= .05 else '0.0'

    def change(row):
        return (f"{signed(row['diff'])} 〔{signed(row['low95'])} 至 {signed(row['high95'])}〕"
                f" · {row['gained']} / {row['lost']}")

    doc = [
        '# 雾港猎团 0.6.0 · 主动进阶实测',
        '',
        f'固定流派，每个组合用同一批 {count:,} 张海图，从出港开始分别装备初始和两种进阶主动。'
        f'共 {len(base)*count:,} 局主测试。每笔最多 {LIMIT} 格，允许短连。所有记录来自规则模拟，不含玩家存档。',
        '',
        '## 六派常用搭配',
        '',
        '按技能触发条件预先搭配。看某流派换另一招的表现，请看下方的完整对照。',
        '',
        '| 流派 | 主动 | 全强敌 · 平潮 | 涨潮 | 黑潮 | 532 · 平潮 | 涨潮 | 黑潮 |',
        '|---|---|---:|---:|---:|---:|---:|---:|'
    ]
    for b, name in enumerate(names):
        form = 1 + b % 2
        vals = [f"{100*base[t, route, b, form]['wins']/count:.1f}%" for route in ROUTES for t in range(3)]
        doc.append('| ' + ' | '.join([name, SKILLS[b//2][form], *vals]) + ' |')

    def spread(route, tide=2):
        return [base[tide, route, b, b%2+1] for b in range(6)]

    def average(route, tide):
        return sum(row['wins'] for row in spread(route, tide)) * 100 / (6*count)

    hard = spread('555')
    ordered = sorted(hard, key=lambda r: r['wins'])
    weak, strong = ordered[0], ordered[-1]
    oldgap = 100 * (strong['baseWins']-weak['baseWins']) / count
    gap = 100 * (strong['wins']-weak['wins']) / count
    def peak(route):
        diff = max(abs(base[2, route, b, 1]['wins']-base[2, route, b, 2]['wins']) for b in range(6))
        return 100*diff/count

    def length(route):
        rows = spread(route)
        return sum(row['cells'] for row in rows) / sum(row['turns'] for row in rows)
    doc.extend(['', '### 怎么看这批结果', '',
                f"- 六派等权平均，涨潮全强敌 {average('555', 1):.1f}%，532 为 {average('532', 1):.1f}%。"
                f"黑潮分别为 {average('555', 2):.1f}% 和 {average('532', 2):.1f}%。",
                f"- 黑潮下，常用搭配全强敌平均每笔 {length('555'):.2f} 格，532 平均 {length('532'):.2f} 格。"
                "搜索会在收益更高时选短连，所有组都打出过 14 格。",
                f"- 黑潮同一流派的两项进阶，通关率差距全强敌最多 {peak('555'):.1f} 个百分点，"
                f"532 最多 {peak('532'):.1f} 个百分点。全强敌时，"
                f"首表的{strong['name']}与{weak['name']}相差 {gap:.1f} 个百分点。"
                f"这两派换回各自的初始主动，仍相差 {oldgap:.1f} 个百分点。"
                "船长被动、预领、战术和后续购买都会影响流派间的差距。"])
    if all(row['wins'] == count for (t, _, _, _), row in base.items() if t == 0):
        doc.append('- 平潮的所有组合都通关了。满建设和这套出手策略让胜率达到上限，无法据此比较平潮技能强弱。')
    doc.extend(['', '## 逐流派对照', '',
                '每格给出通关率和通关局数。全强敌每海挑战 5 次强敌。532 按三海依次挑战 5、3、2 次。'
                '两条路线都包含三场首领战。', ''])
    for route, title in zip(ROUTES, ('全强敌', '532 路线')):
        doc.extend([f'### {title}', '', '| 流派 | 主动 | 平潮 | 涨潮 | 黑潮 |',
                    '|---|---|---:|---:|---:|'])
        for b, form in product(range(6), range(3)):
            vals = [f"{row['pct']:.2f}%（{row['wins']}）" for row in
                    (base[t, route, b, form] for t in range(3))]
            doc.append('| ' + ' | '.join([names[b], SKILLS[b//2][form], *vals]) + ' |')
        doc.append('')
    doc.extend(['## 黑潮 · 换技能的收益与代价', '',
                '与同流派、同路线的初始主动比较。先列胜率变化（百分点）和配对差值的约 95% 区间，'
                '再列转胜 / 转败的海图数。区间跨过零时，样本不足以判断增减方向。多组对照未作多重比较校正。',
                '', '| 流派 | 主动 | 全强敌 | 532 |', '|---|---|---:|---:|'])
    for b, form in product(range(6), (1, 2)):
        vals = [change(base[2, route, b, form]) for route in ROUTES]
        doc.append('| ' + ' | '.join([names[b], SKILLS[b//2][form], *vals]) + ' |')
    doc.extend(['', '## 黑潮 · 同一流派的两项进阶', '',
                '下表以第一招减第二招，单位为百分点。正值表示第一招通关率较高。'
                '括号内是按海图配对的约 95% 区间，区间越宽，估计越不确定。',
                '', '| 流派 | 第一招 | 第二招 | 全强敌 | 532 |', '|---|---|---|---:|---:|'])
    for b, name in enumerate(names):
        vals = []
        for route in ROUTES:
            row = base[2, route, b, 1]
            n, plus, minus = row['runs'], row['beatOther'], row['lostOther']
            gap = 100 * (plus - minus) / n
            radius = 196 * sqrt((plus + minus - (plus - minus)**2/n) / (n * (n - 1)))
            vals.append(f'{signed(gap)}（{signed(gap-radius)} 至 {signed(gap+radius)}）')
        doc.append('| ' + ' | '.join([name, *SKILLS[b//2][1:], *vals]) + ' |')
    doc.extend(['', '## 黑潮 · 施法后有多少次拿到了额外效果', '',
                '表中按各派两种进阶分别统计，分母是实际施法次数。只预览、取消或急修都不计入。'
                '压制与夹击按实际减攻或追加伤害算，引火与回流按触发返蓝算，震甲按实际反击算。'
                '轮班计算成功安排下笔盾的次数，不要求它最后挡下伤害。触发频率无法单独衡量技能强度。',
                '', '| 流派 | 主动 | 全强敌 · 触发 / 施法 | 532 · 触发 / 施法 |', '|---|---|---:|---:|'])
    for b, form in product(range(6), (1, 2)):
        vals = []
        for route in ROUTES:
            row = base[2, route, b, form]
            hits, casts = row['procs'], row['casts']
            vals.append(f'{hits:,} / {casts:,}（{100*hits/casts:.1f}%）')
        doc.append('| ' + ' | '.join([names[b], SKILLS[b//2][form], *vals]) + ' |')
    doc.extend(['', '## 黑潮 · 有多少船见到了终王', '',
                '全强敌跑完第三海需要打五场强敌，终王夜袭留 3 蓝可解，不扣法力。'
                '532 在第三海只打两场强敌，终王夜袭须留 6 蓝，成功会扣 3 蓝。'
                '下面按首表的六种搭配拆开看终战。',
                '',
                '“同时抵达”只保留初始主动与该进阶都抵达终王的海图。'
                '同一张海图的两次航程也可能带着不同的遗物和法力入场，不能把差距全部归给最后一场的技能。',
                '',
                '| 流派 | 路线 | 进阶抵达 / 全部 | 同时抵达 | 平均入场船体（初始 → 进阶） | 同批海图通关局数（初始 → 进阶） |',
                '|---|---|---:|---:|---:|---:|'])
    for b, name in enumerate(names):
        for route in ROUTES:
            row = base[2, route, b, b%2+1]
            both = row['bothAtFinal']
            entry = f"{row['baseHullBothAtFinal']/both:.1f} → {row['hullBothAtFinal']/both:.1f}" if both else '—'
            cleared = f"{row['baseWinsBothAtFinal']} → {row['winsBothAtFinal']}"
            doc.append(f"| {name} | {route} | {row['gate3']} / {count} | {both} | {entry} | {cleared} |")
    doc.extend(['', '## 解锁与效果', '',
                f"从「研习」进入「进阶」，免费试用同一棋盘。对应船长室达到 2 级后，每招花 {catalog['cost']} 灯火永久学会。"
                '可免费切换，已出港的航程沿用原技能。战术和主动可同时生效。',
                '', '| 船长 | 主动 | 3 蓝 | 6 蓝 | 9 蓝 |', '|---|---|---|---|---|'])
    for i, s in enumerate(catalog['spells']):
        doc.append('| ' + ' | '.join([HEROES[i//3], s['name'], *s['tiers']]) + ' |')
    doc.extend(['',
        '- 压制齐射只削弱主敌剩余攻击。引火连射需破蟹后真正续连，单笔返蓝一次。两招的追加伤害都不能用来破蟹。',
        "- 震甲反击按实际格挡判断。轮班布防的第二份盾只在战斗继续时到达，免费急修不会耗掉它，蓄压舱不能再次保留它。",
        f"- 夹击令只翻倍实际夺攻造成的伤害。回流令看出手前的钱包余额，至少 {catalog['gold']} 金即可，不扣金。返蓝先于夜袭判定，珍珠在格挡后才生效。",
        '', '## 条件与复验', '',
        f'主测试使用编号 {FIRST}～{FIRST+count-1} 的留出海图，搜索预算为每个起点 120。'
        '港口满建设，关闭试炼、委托与战旗。每派三种主动共用同一开局、战术、购物策略和强化方向。'
        '出手改变战斗后，后续局面、随机数消耗和购买决策可以不同。',
        '', '| 流派 | 战术 | 预领遗物 | 首胜 | 港口强化 |', '|---|---|---|---|---|',
        '| 重炮压制 | 双响 | 压制炮栓 | 3 金 | 炮击 |',
        '| 破蟹连射 | 双响 | 贯穿弹头 | 首领战第二回合 +4 盾 | 炮击 |',
        '| 盾壁反击 | 救生艇 | 铁索浮桥 | 首领战第二回合 +4 盾 | 护盾 |',
        '| 盾炮轮转 | 救生艇 | 蓄压舱 | 3 金 | 护盾 |',
        '| 赏金火力 | 金帆 | 悬赏令 | 3 金 | 护盾 |',
        '| 财富积累 | 金帆 | 海险契约 | 3 金 | 护盾 |',
        '', '### 检查搜索强度和开局依赖', '',
        '下列复验取同一批海图的前若干张。复验中的三种主动仍在同一组内配对。'
        '复验不并入主测试，也不能把不同规模的样本直接相减来推算搜索带来的收益。',
        '', '| 汇总文件 | 每组海图 | 每起点预算 | 海况 | 开局 | 航程数 |',
        '|---|---:|---:|---|---|---:|'])
    for suite, (n, depth, tides, mode) in SERIES.items():
        label = '固定' if mode == 'fixed' else '轮换补给与战术，无预领'
        seas = '三档' if len(tides) == 3 else '黑潮'
        doc.append(f'| [{suite}](trials/v060-{suite}.csv) | {n:,} | {depth} | {seas} | {label} | {n*len(data[suite]):,} |')
    doc.extend(['', '### 黑潮 · 用相同的海图比较搜索和开局', '',
                '仍按第一张表的六种搭配。每格为同一批海图上的 **常规搜索 → 复验**，'
                '单笔上限都为 14 格。360 和 960 只增加搜索预算，轮换组只改开局和相应的购买策略。'
                '各组的常规值会随配对样本量变化。', ''])
    for route in ROUTES:
        extra = [s for s in SERIES if s != 'arts']
        doc.extend(['#### ' + ('全强敌' if route == '555' else '532 路线'), '',
                    '| 流派 | 360 · 324 张 | 960 · 216 张 | 轮换 · 324 张 |',
                    '|---|---:|---:|---:|'])
        for b in [*range(6), None]:
            cells = []
            for suite in extra:
                n = SERIES[suite][0]
                keys = [(2, route, i, 1+i%2) for i in range(6) if b is None or b == i]
                paired = sum(base[key][f'first{n}Wins'] for key in keys)
                test = sum(data[suite][key]['wins'] for key in keys)
                total = n * len(keys)
                cells.append(f'{100*paired/total:.1f}% → {100*test/total:.1f}%')
            doc.append('| ' + ' | '.join([names[b] if b is not None else '**六派平均**', *cells]) + ' |')
        doc.append('')
    doc.extend(['汇总还保留各海到达与通关数、各档施法、条件触发、返蓝、轮班来盾与击退夜袭等计数。'
                '配对区间按每张海图的胜负差（−1、0、1）计算。模拟器只根据当前可见局面决策，'
                '无法代表真人的选路、操作失误或学习过程。完整命令见[构建指南](build.md)。', ''])
    return '\n'.join(doc)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--update', action='store_true')
    args = p.parse_args()
    catalog = abilities(ROOT/'build/arts_test')
    data = assemble(ROOT/'docs/trials')
    manual = ROOT/'docs/captains.html'
    block = json.dumps(database(catalog, data), ensure_ascii=False, separators=(',', ':'))
    content, count = re.subn(r'(?m)^const study60=.*;$', lambda _: 'const study60=' + block + ';',
                             manual.read_text(encoding='utf8'))
    require(count == 1, 'missing 0.6.0 study block')
    update(manual, content, args.update)
    update(ROOT/'docs/skills-060.md', report(catalog, data), args.update)
    total = sum(r['runs'] for rows in data.values() for r in rows.values())
    print('PASS all nine spell descriptions and tier values,', sum(map(len, data.values())),
          'paired trial rows,', total, 'voyages, skill handbook and report')


if __name__ == '__main__':
    main()
