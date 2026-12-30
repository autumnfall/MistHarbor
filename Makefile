CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Werror
SANITIZE := -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
CORE := src/catalog.cpp src/progression.cpp src/voyage.cpp src/chain.cpp src/hint.cpp src/save.cpp src/logbook.cpp src/commissions.cpp
APP := $(CORE) src/app.cpp src/layout.cpp
VIEW := src/canvas.cpp src/render.cpp src/effects.cpp src/menus.cpp src/buttons.cpp src/battle.cpp src/ports.cpp
GAME := $(APP) $(VIEW) src/art.cpp src/sound.cpp
GAMEDEPS := $(wildcard src/*.hpp) src/glyphs.inc build/art.inc build/sound.inc
ART_NODE ?= node
OUT ?= exports
NDK ?= $(CURDIR)/build/sdk/android-ndk-r28c
LLVM := $(NDK)/toolchains/llvm/prebuilt/linux-x86_64
WASM_CXX ?= $(if $(wildcard $(LLVM)/bin/clang++),$(LLVM)/bin/clang++,clang++)
WASM_FLAGS := --target=wasm32 -std=c++17 -O3 -ffreestanding -nostdlib -fno-exceptions -fno-rtti -Wall -Wextra -Werror
ABIS := arm64-v8a armeabi-v7a x86_64
ANDROID_LIBS := $(foreach abi,$(ABIS),build/android/lib/$(abi)/libmistharbor.so)
arch_arm64-v8a := aarch64-linux-android24
arch_armeabi-v7a := armv7a-linux-androideabi24
arch_x86_64 := x86_64-linux-android24
HEADERS := src/harbor.hpp src/sound.hpp
TEST := build/rules_test

.PHONY: check check-layout black-check economy-check waves-check plans-check sanitize sanitize-view frames web discussion android-libs balance balance-check tactics-check
check: $(TEST) build/arts_test build/commissions_test build/heirlooms_test build/anchors_test build/trials_test build/navigation_test build/links_test build/mana_test build/expansion_test build/deep_test build/rivals_test build/app_test build/file_test
	./$(TEST)
	./build/mana_test
	./build/links_test
	./build/navigation_test
	./build/trials_test
	./build/anchors_test
	./build/heirlooms_test
	./build/commissions_test
	./build/arts_test
	./build/expansion_test
	./build/deep_test
	./build/rivals_test
	python3 tools/examples.py
	python3 -B tools/mana_handbook.py
	python3 -B tools/handbook_055.py
	python3 -B tools/handbook_055.py --edition 056
	python3 -B tools/handbook_057.py
	python3 -B tools/handbook_058.py
	python3 -B tools/handbook_059.py
	python3 -B tools/handbook_060.py
	./build/app_test
	./build/file_test
	./build/file_test --contract >build/contract.sav
	./build/file_test --signed >build/signed.sav
	./build/file_test --end >build/web-end.sav
	./build/file_test --voyages >build/voyages.csv
	./build/file_test --csv tests/fixtures/v8-logbook.bin >build/legacy-voyages.csv
	./build/file_test --csv tests/fixtures/v9-logbook.bin >build/anchor-voyages.csv
	./build/file_test --csv tests/fixtures/v10-logbook.bin >build/folio-voyages.csv
	./build/file_test --csv tests/fixtures/v11-logbook.bin >build/task-voyages.csv
	./build/file_test --csv tests/fixtures/v12-logbook.bin >build/convoy-voyages.csv
	./build/file_test --eclipse >build/raid.sav
	./build/file_test --csv build/raid.sav >build/raid.csv
	for mode in career mission mission-shot midcast midcast-shot lighthouse free flag cash debit commission powder ambush held spent folio bound claim anchored secured journal refitted logbook academy trained art-school art-open art-original boarding landed newdeck olddeck seek sought mana cast bank net jump shelf refresh deep folded alert flank pursuit gate slam parry rising rising-hit high-resume; do ./build/file_test --$$mode >build/$$mode.sav || exit 1; done
	./build/file_test --csv build/claim.sav >build/claim.csv

build/expansion_test build/app_test build/file_test build/readability build/screens: tests/contracts.hpp
build/file_test build/deep_test build/readability build/screens build/trials_test: tests/gate_fixture.hpp
build/file_test build/screens: tests/links_fixture.hpp tests/folio_fixture.hpp
build/file_test build/readability build/screens build/arts_test: tests/task_fixture.hpp
build/commissions_test build/file_test build/screens: tests/career_fixture.hpp

build:
	mkdir -p $@

build/sound.inc: tools/sound.py $(wildcard assets/sound/*.wav) | build
	python3 tools/sound.py

build/sound.wasm.o: src/sound.cpp src/sound.hpp build/sound.inc
	$(WASM_CXX) $(WASM_FLAGS) -Ibuild -c $< -o $@

build/art.inc: tools/art.cjs $(wildcard assets/*.png) | build
	$(ART_NODE) tools/art.cjs

build/art.o: src/art.cpp src/art.hpp build/art.inc
	$(CXX) $(CXXFLAGS) -Ibuild -c $< -o $@

build/screens: $(APP) $(VIEW) $(GAMEDEPS) tests/screens.cpp Makefile build/art.o
	$(CXX) $(CXXFLAGS) -Isrc $(APP) $(VIEW) tests/screens.cpp build/art.o -o $@

.PHONY: preview
preview: build/record tools/record.cjs
	./build/record build/round-demo.rgba
	$(ART_NODE) tools/record.cjs build/round-demo.rgba docs/round-demo.webp

build/record: $(APP) $(VIEW) $(GAMEDEPS) tools/record.cpp build/art.o Makefile
	$(CXX) $(CXXFLAGS) -Isrc $(APP) $(VIEW) tools/record.cpp build/art.o -o $@

check-layout: build/readability
	./build/readability

build/readability: $(APP) $(VIEW) $(GAMEDEPS) tests/readability.cpp Makefile build/art.o
	$(CXX) $(CXXFLAGS) -DMH_CHECK_TEXT -Isrc $(APP) $(VIEW) tests/readability.cpp build/art.o -o $@

frames: build/frames/icon48.png build/frames/banner.png

build/frames/icon.png build/frames/icon48.png build/frames/banner.png &: build/screens tools/frames.cjs
	mkdir -p build/frames
	./build/screens
	$(ART_NODE) tools/frames.cjs

build/art.wasm.o: src/art.cpp src/art.hpp build/art.inc
	$(WASM_CXX) $(WASM_FLAGS) -Ibuild -c $< -o $@

build/game.wasm: $(APP) $(VIEW) $(GAMEDEPS) Makefile platform/web/entry.cpp platform/web/runtime.cpp build/art.wasm.o build/sound.wasm.o
	$(WASM_CXX) $(WASM_FLAGS) -Isrc $(APP) $(VIEW) platform/web/entry.cpp platform/web/runtime.cpp build/art.wasm.o build/sound.wasm.o \
	   -Wl,--no-entry,--export-memory,--export=__wasm_call_ctors,--strip-all,-z,stack-size=131072 -o $@

build/records.wasm: $(CORE) $(HEADERS) Makefile platform/web/records.cpp platform/web/runtime.cpp | build
	$(WASM_CXX) $(WASM_FLAGS) -Isrc $(CORE) platform/web/records.cpp platform/web/runtime.cpp \
	   -Wl,--no-entry,--export-memory,--export=__wasm_call_ctors,--strip-all,-z,stack-size=65536 -o $@

build/log-example: $(CORE) $(HEADERS) tools/example_log.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(CORE) tools/example_log.cpp -o $@

build/example.csv: build/log-example
	./build/log-example >$@.tmp && mv $@.tmp $@

build/arts.tsv: build/log-example
	./build/log-example --arts >$@.tmp && mv $@.tmp $@

build/tasks.tsv: build/log-example
	./build/log-example --missions >$@.tmp && mv $@.tmp $@

build/night.tsv: build/log-example
	./build/log-example --night >$@.tmp && mv $@.tmp $@

build/folio.tsv: build/log-example
	./build/log-example --relics >$@.tmp && mv $@.tmp $@

.PHONY: logbook
logbook: $(OUT)/MistHarbor-Logbook.html

$(OUT)/MistHarbor-Logbook.html: build/records.wasm build/example.csv build/folio.tsv build/tasks.tsv build/arts.tsv build/night.tsv platform/web/records.html platform/web/records.js tools/logbook.cjs assets/harbor.png platform/web/icon.png src/app.hpp
	$(ART_NODE) tools/logbook.cjs "$@"

web: $(OUT)/MistHarbor.html logbook

discussion: $(OUT)/MistHarbor-Design.html

$(OUT)/MistHarbor-Design.html: docs/captains.html tools/discussion.cjs assets/harbor.png assets/waters.png assets/captains.png assets/tokens.png assets/rivals.png
	$(ART_NODE) tools/discussion.cjs "$@"

$(OUT)/MistHarbor.html: build/game.wasm platform/web/index.html platform/web/icon.png tools/bundle.py $(shell find licenses/font -name '*.txt')
	python3 tools/bundle.py "$@"

android-libs: $(ANDROID_LIBS)

build/android/lib/%/libmistharbor.so: $(GAME) $(GAMEDEPS) Makefile platform/android/native.cpp
	mkdir -p $(@D)
	$(LLVM)/bin/clang++ --target=$(arch_$*) -O3 -std=c++17 -fPIC -shared -nostdlib++ \
	    -fvisibility=hidden -fno-rtti -fno-exceptions -Wall -Wextra -Werror -Ibuild -Isrc \
	    -Wl,-soname,libmistharbor.so,-z,max-page-size=16384,--no-undefined,-s \
	    $(GAME) platform/android/native.cpp -ljnigraphics -o $@

$(TEST): $(CORE) $(HEADERS) tests/rules.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(CORE) tests/rules.cpp -o $@

build/expansion_test: $(CORE) $(HEADERS) tests/expansion.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(CORE) tests/expansion.cpp -o $@

build/arts_test: $(APP) $(HEADERS) src/app.hpp tests/arts.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(APP) tests/arts.cpp -o $@

build/commissions_test: $(APP) $(HEADERS) src/app.hpp tests/commissions.cpp tests/task_fixture.hpp tests/folio_fixture.hpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(APP) tests/commissions.cpp -o $@

build/heirlooms_test: $(APP) $(HEADERS) src/app.hpp tests/heirlooms.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(APP) tests/heirlooms.cpp -o $@

build/anchors_test: $(APP) $(HEADERS) src/app.hpp tests/anchors.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(APP) tests/anchors.cpp -o $@

build/trials_test: $(APP) $(HEADERS) src/app.hpp tests/trials.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(APP) tests/trials.cpp -o $@

build/navigation_test: $(APP) $(HEADERS) src/app.hpp tests/navigation.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(APP) tests/navigation.cpp -o $@

build/links_test: $(APP) $(HEADERS) src/app.hpp tests/links.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(APP) tests/links.cpp -o $@

build/mana_test: $(APP) $(HEADERS) src/app.hpp tests/mana.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(APP) tests/mana.cpp -o $@

build/deep_test: $(APP) $(HEADERS) src/app.hpp tests/deep.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(APP) tests/deep.cpp -o $@

build/rivals_test: $(CORE) $(HEADERS) tests/rivals.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(CORE) tests/rivals.cpp -o $@

build/app_test: $(APP) $(HEADERS) src/app.hpp tests/app.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(APP) tests/app.cpp -o $@

build/file_test: $(APP) $(HEADERS) src/app.hpp platform/3ds/files.cpp platform/3ds/files.hpp tests/files.cpp tests/folio_fixture.hpp tests/task_fixture.hpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc -Iplatform/3ds $(APP) platform/3ds/files.cpp tests/files.cpp -o $@

balance: build/balance
	./build/balance

plans-check: build/plans-7.csv build/plans-10.csv
	python3 tests/plans.py

build/plans-%.csv: build/balance
	./build/balance 100 $* 1 >$@.tmp && mv $@.tmp $@

.PHONY: responses-check
responses-check: build/responses-7.csv build/responses-10.csv
	python3 tests/responses.py

build/responses-%.csv: build/economy
	./build/economy 100 $* --responses >$@.tmp && mv $@.tmp $@

.PHONY: contracts-check
contracts-check: build/contracts-7.csv build/contracts-10.csv
	python3 -B tests/contracts.py

build/contracts-%.csv: build/economy
	./build/economy 150 $* --contracts >$@.tmp && mv $@.tmp $@

black-check: build/black-10.csv build/black-7.csv
	python3 -B tests/black.py

build/black-%.csv: build/economy
	./build/economy 180 $* 4 1 >$@.tmp && mv $@.tmp $@

waves-check: build/waves-7.csv build/waves-10.csv
	python3 tests/waves.py

build/waves-%.csv: build/economy
	./build/economy 150 $* -1 1 >$@.tmp && mv $@.tmp $@

economy-check: build/shops.csv
	python3 tests/economy.py

build/shops.csv: build/economy
	./build/economy 150 10 >$@.tmp && mv $@.tmp $@

build/economy: $(CORE) $(HEADERS) tools/economy.cpp tools/station_trace.hpp tools/career.hpp Makefile | build
	$(CXX) $(CXXFLAGS) -O3 -Isrc $(CORE) tools/economy.cpp -o $@

build/long-study: $(CORE) $(HEADERS) tools/economy.cpp tools/station_trace.hpp tools/career.hpp Makefile | build
	$(CXX) $(CXXFLAGS) -O3 -DMH_SEARCH_STUDY -Isrc $(CORE) tools/economy.cpp -o $@

.PHONY: practice practice-check
practice-check: practice
	$(ART_NODE) tests/practice.cjs "$(OUT)/MistHarbor-Practice.html"

practice: $(OUT)/MistHarbor-Practice.html

build/practice-starts: $(CORE) $(HEADERS) tools/economy.cpp tools/station_trace.hpp tools/career.hpp tools/practice.hpp Makefile | build
	$(CXX) $(CXXFLAGS) -O3 -DMH_SEARCH_STUDY -DMH_TRIAL_STARTS -Isrc $(CORE) tools/economy.cpp -o $@

build/practice.json: build/practice-starts build/long-study tools/practice.py tools/deep_rates.py
	python3 -B tools/practice.py "$@"

$(OUT)/MistHarbor-Practice.html: build/practice.json $(OUT)/MistHarbor.html platform/web/practice.html $(OUT)/MistHarbor-Design.html tools/practice.py src/app.hpp
	python3 -B tools/practice.py "$@" --game "$(OUT)/MistHarbor.html"

.PHONY: long-check
long-check: build/long-study build/economy
	python3 -B tools/long_chains.py

tactics-check: build/tactics.csv
	python3 tests/tactics.py

build/tactics.csv: build/tactics
	./build/tactics 100 >$@.tmp && mv $@.tmp $@

build/tactics: $(CORE) $(HEADERS) tools/tactics.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -O3 -Isrc $(CORE) tools/tactics.cpp -o $@

balance-check: build/v3-7.csv build/v3-10.csv
	python3 tests/balance.py
	python3 tools/compare.py

build/v3-%.csv: build/balance
	./build/balance 300 $* >$@.tmp && mv $@.tmp $@

build/balance: $(CORE) $(HEADERS) tools/balance.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -Isrc $(CORE) tools/balance.cpp -o $@

sanitize: | build
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc $(CORE) tests/rules.cpp -o build/rules_sanitized
	./build/rules_sanitized
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc $(APP) tests/mana.cpp -o build/mana_sanitized
	./build/mana_sanitized
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc $(APP) tests/links.cpp -o build/links_sanitized
	./build/links_sanitized
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc $(APP) tests/navigation.cpp -o build/navigation_sanitized
	./build/navigation_sanitized
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc $(APP) tests/trials.cpp -o build/trials_sanitized
	./build/trials_sanitized
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc $(APP) tests/anchors.cpp -o build/anchors_sanitized
	./build/anchors_sanitized
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc $(APP) tests/heirlooms.cpp -o build/heirlooms_sanitized
	./build/heirlooms_sanitized
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc $(APP) tests/commissions.cpp -o build/tasks_sanitized
	./build/tasks_sanitized
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc $(APP) tests/arts.cpp -o build/arts_sanitized
	./build/arts_sanitized
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc $(CORE) tests/expansion.cpp -o build/expansion_sanitized
	./build/expansion_sanitized
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc $(APP) tests/deep.cpp -o build/deep_sanitized
	./build/deep_sanitized
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc $(CORE) tests/rivals.cpp -o build/rivals_sanitized
	./build/rivals_sanitized
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc $(APP) tests/app.cpp -o build/app_sanitized
	./build/app_sanitized
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc -Iplatform/3ds $(APP) platform/3ds/files.cpp tests/files.cpp -o build/files_sanitized
	./build/files_sanitized

sanitize-view: build/art.o
	$(CXX) $(CXXFLAGS) $(SANITIZE) -Isrc $(APP) $(VIEW) tests/screens.cpp build/art.o -o build/screens_sanitized
	mkdir -p build/frames
	./build/screens_sanitized

include platform/3ds/build.mk
