# 构建与验证

从项目根目录运行。规则回归可在 Ubuntu 24.04 上使用 GNU Make 4.3 以上、支持 C++17 的 g++ 和 Python 3.10 以上执行。

```sh
make -j4 check
```

测试以合成棋盘及旧版本的合成存档为输入。使用 `make sanitize` 进行 AddressSanitizer 和 UndefinedBehaviorSanitizer 检查。素材编译还需要 Node.js 与可由 Node 加载的 sharp。默认使用 `node`，如在 WSL 下借用 Windows 的 Node，可设置 `ART_NODE=node.exe`。

## 图形和网页

```sh
make check-layout
make sanitize-view
make -j3 frames web discussion
python3 tests/exports.py exports --web-only
```

浏览器目标需要可输出 wasm32 的 Clang 与 wasm-ld。可通过 `WASM_CXX` 指定编译器。生成的单文件游戏、离线复盘器和手册位于 `exports/`。可使用 Playwright 的 Chromium 或设置 `CHROME` 指向本机浏览器。以下脚本使用独立的测试环境并保持静音。

```sh
node tests/web.cjs exports/MistHarbor.html
node tests/transfer.cjs exports/MistHarbor.html
node tests/logbook.cjs exports/MistHarbor.html
node tests/records.cjs exports/MistHarbor-Logbook.html
node tests/proposal.cjs exports/MistHarbor-Design.html
python3 tools/pages.py exports build/site
node tests/pages.cjs build/site
```

最后两步在本机测试站点目录。游戏和复盘器不会自动上传存档。

## Android

在 WSL 下将 Android NDK r28c 的 Linux 版本放在 `build/sdk/android-ndk-r28c` 或设置 `NDK`。Windows 打包脚本使用 JDK 17、Android SDK Platform 36、Build Tools 36.1.0。设置 `JAVA_HOME` 与 `ANDROID_HOME` 后从 PowerShell 执行。

```powershell
& .\platform\android\build.ps1 -Distro 'Ubuntu-24.04' -OutputDir 'exports'
```

脚本会在本地 `.signing/` 中创建或复用开发签名。自己生成的签名不能用于覆盖另一签名的安装。升级前应在游戏内导出存档。

## Nintendo 3DS

安装 devkitARM、libctru、3dsxtool 和 smdhtool，并将 `DEVKITPRO` 指向 devkitPro 根目录。制作 CIA 还需要 bannertool 和 makerom。可以用 `python3 tools/prepare_makerom.py 路径` 处理 Project_CTR 的 makerom-v0.19.0 源码归档。该脚本校验输入并在本地构建。

```sh
make 3dsx
# 配置上述 CIA 工具后，可验证全部 3DS 输出
make 3ds
python3 -B tests/exports.py exports --3ds-only
```

运行 `bash tests/3ds.sh exports` 还需先运行 `make check`，准备 ctrtool、`$THREEDS_SDK/libretro.h` 和 `$THREEDS_SDK/libretro/azahar_libretro.so`。脚本使用隔离的模拟 SD 卡，检查 3DSX 和 CIA 的旧档读取、进阶试用、解锁、重启与通关。

## 复现 0.6.0 主动进阶

`make check` 会校验九项主动的档位说明、各组通关数、配对胜负变化和置信区间，并检查手册及报告与汇总表一致。完整长测单独执行。以下命令在项目根目录运行，原始航程写入 `build/`，只使用模拟账号。

```sh
make build/long-study
python3 -B tools/arts_060.py build/arts060 --jobs 8 --compare
python3 -B tools/arts_060.py build/arts060 --read --compare
```

- 用 `--only arts` 只跑主测试，`--only deep expert rotate` 单跑复验。中断时用同一可执行文件加 `--resume` 继续。重新编译后如二进制已变，请使用新的目录。
- 三个技能共享海图编号、路线上限及各流派的构筑。选奖励和购买会优先考虑本流派，但每局能获得的具体遗物取决于实际供应和战况。每笔搜索最多走 14 格，主测试每个起点的访问预算为 120。
- 更新参数后，将核准的四个 `v060-*.csv` 汇总放入 `docs/trials/`。运行 `make build/arts_test`、`python3 -B tools/handbook_060.py --update`、`make check`。不要发布内部逐局明细或个人存档。

## 数值复现

```sh
make build/long-study
python3 -B tools/verify_059.py build/recheck-059 --jobs 4 --compare
python3 -B tools/verify_059.py build/recheck-059 --read --compare
python3 -B tools/handbook_059.py
```

第一次运行请使用新的工作目录。加 `--only routes` 可以只跑六派 14 格对照。使用 `--read` 时从已有逐局输出重新汇总。默认核对 251,424 行战斗对照和 54,432 次连续成长出航，其中 15,552 行战斗对照会同时用于两张表。数据来自特定策略的离线模拟。
