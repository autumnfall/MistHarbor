#!/usr/bin/env python3
"""Prepare an isolated GitHub Pages working tree. Never push or read local saves."""
import argparse
from hashlib import sha256
from pathlib import Path
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('release',type=Path,help='verified export folder, e.g. exports/0.5.9')
parser.add_argument('output',type=Path,nargs='?',default=Path('exports/pages'))
args = parser.parse_args()
out = args.output.resolve()
game = args.release / 'MistHarbor.html'
manual = args.release / 'MistHarbor-Design.html'
logbook = args.release / 'MistHarbor-Logbook.html'
release = re.search(r'Release\[\]="([0-9.]+)"',Path('src/app.hpp').read_text(encoding='utf8'))[1]
names = {'.nojekyll','index.html','MistHarbor-Design.html','MistHarbor-Logbook.html','README.md'}
out.mkdir(parents=True,exist_ok=True)
if out == args.release.resolve() or any(p.name not in names | {'.git'} or p.is_symlink() for p in out.iterdir()):
    raise SystemExit('Use a dedicated empty site directory or a clean Pages checkout.')
guide = manual.read_text(encoding='utf8')
if release not in guide or guide.count('href="MistHarbor.html"')!=1:
    raise SystemExit('Build the matching handbook first.')
report = logbook.read_bytes()
if b'__ENGINE__' in report or b'__DEMO__' in report or release.encode() not in report or b'localStorage' in report or 'href="MistHarbor-Logbook.html"' not in guide:
    raise SystemExit('Build the matching standalone logbook.')
index = game.read_bytes()
if b'__WASM__' in index or b'__ICON__' in index or b'WebAssembly.instantiate' not in index:
    raise SystemExit('Use a bundled HTML game.')
(out/'index.html').write_bytes(index)
(out/logbook.name).write_bytes(report)
(out/manual.name).write_text(guide.replace('href="MistHarbor.html"','href="index.html"'),encoding='utf8')
(out/'.nojekyll').write_bytes(b'')
(out/'README.md').write_text(f"""# 雾港猎团 · Mist Harbor

[开始游戏](https://autumnfall.github.io/MistHarbor/)　·　[双屏模式](https://autumnfall.github.io/MistHarbor/#dual)　·　[船长与航程手册](https://autumnfall.github.io/MistHarbor/MistHarbor-Design.html)　·　[航程复盘](https://autumnfall.github.io/MistHarbor/MistHarbor-Logbook.html)

网页版 **{release}**。左右斜向都能连。拖过至少三枚相邻的同色图块，松手出招。用足够的炮火击破甲板蟹后，还可以换一种颜色再连一段。

- 黄色金币格每枚回复 1 点法力。划线前点「技能」或按 L 预备，当笔达到 3、6、9 点就能放出对应档位的主动技能。默认攒蓝，战后清空。
- 普通战胜得 5 金，护航得 8 金，两次进港各领 10 金。钱包还可通过补给、事件或战利品补充。
- [九件装备的联动](MistHarbor-Design.html#links53) 在新航程生效。跳帮手每战一次，普通蟹连 3 金、硬壳蟹连 4 金，松手后点相邻的蟹。消耗本笔回蓝，钱包不扣钱。
- [战术研习](MistHarbor-Design.html#academy54) 为每位船长开放三项战术。按条件赢下战斗集印，花灯火学会后可免费切换。预支薪金、蓄能瓶和应急浮舱各有用途。
- 三位船长，六个专属流派。航程包含三十站，中途可以靠港休整。
- 携带专属遗物击败两位不同的首领，在补给站花 30 灯火解锁[出港预领](MistHarbor-Design.html#folio57)。预领占用补给位，首领战开局多 3 蓝。首胜可拿 3 金，或为每场首领战选择首段炮 +6 伤、第二回合 +4 盾。
- 一级灯塔开放[每海委托](MistHarbor-Design.html#orders58)。首站按 L 免费接取，达标后再战胜首领多得 3 灯火。每名船长单独集印，同项一印可升旗，三印得称号。战旗每海花 18 灯火，先看代价再确认。
- 可以按流派查看[不同补给、战备和战旗的通关率](MistHarbor-Design.html#rates59)，也可以比较[不同委托策略对解锁进度的影响](MistHarbor-Design.html#growth59)。数据来自离线模拟。
- 在甲板演练里选对手，进入演练配置，能免费试用第三海域的船员和遗物。
- 涨潮和黑潮的第一海域从第三场强敌开始加压。每多赢一场，锚背龟第二击额外增加 4 或 5 点攻击，三修或四盾可以解锚。航道已计入成长，靠港后重计。持有海险契约时，商船和补给港会显示留足 10 金后还能花多少钱。
- 黑潮需通关涨潮开启。每片海域击败前两名强敌能削弱首领。涨潮和黑潮的第二海域从第三胜起，每胜一名强敌，巨钳多 12 生命、每击多 2 点攻击。它的第二击可用三盾反弹 16 点。
- 平潮、涨潮和黑潮第二、三关首领每轮三击的第一击带涌潮。连 3 金或施法可提前化解。黑潮第三海域胜过两名强敌后，每多胜一名，夜潮之主每击增加 1 点。
- 涨潮和黑潮的终王每轮第二击有[夜袭](MistHarbor-Design.html#night57)。第三海打赢 0～2、3、4、5 场强敌时，夜袭需要留 6、5、4、3 蓝。涨潮不扣蓝，黑潮成功击退时依次扣 3、2、1、0 蓝。
- 涨潮和黑潮每片海域打赢第五场强敌，首领每击额外加 4。黑潮第三海域首场强敌起就有生命和攻击加成。后三场有增援甲。炮弹同笔连 3 盾或 4 金即可绕过，铁索浮桥还能用 3 修绕甲。

- [分海域对照](MistHarbor-Design.html#map57) 可以分别设定每片海域要打几场强敌，查看黑潮模拟的通关和沉没分布。页面不会改变游戏进度。
- 首次通关后可在补给页开启[远航试炼](MistHarbor-Design.html#trials55)。双蟹、逆风、缺粮可自由组合，每项每胜一位首领多得 2 灯火，通关后开放补给改装。

## 操作与存档

鼠标和触屏都能直接拖动。方向键移动，Enter 确认，Esc 返回或撤回。战斗时按 X 查看提示，Y 洗牌，P 暂停，Tab 切换双屏。声音默认关闭。

旧版在途航程保留原装备和补给效果，下一次出港启用新规则。建议升级前先导出存档，旧版无法读取新航程。进度保存在当前浏览器。更换设备、浏览器或从离线版切换到这里，请先在游戏内的「存档管理」导出副本，再在新设备上导入。网页不会上传存档。

进勋章页按 L 看三位船长的累计战绩。旧档无法分组的航次会单列。「存档管理 → 航程战报」保留新航程最近 16 局结算和当前一局。新航程还会记录三个首领战的入场船体和夜袭应对。战报里按 Y 查看连线和防守，按 L 看三海委托与支出影响，按 X 或点「导出表格」下载 CSV。可以在 [航程复盘](MistHarbor-Logbook.html) 中读取多份本机战报或 .sav 副本，无需上传。

下载仓库里的 `index.html` 即可离线游玩，`MistHarbor-Design.html` 是单独的互动手册。字体授权说明已随游戏嵌入。
""",encoding='utf8')
print('Ready', release, len(index), 'bytes, SHA-256', sha256(index).hexdigest())
