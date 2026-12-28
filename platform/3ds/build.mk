# Include from the root Makefile. The external tools can also be supplied via PATH.
DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
CTRULIB ?= $(DEVKITPRO)/libctru
ARM := $(DEVKITARM)/bin/arm-none-eabi-g++
CTR_BIN := $(DEVKITPRO)/tools/bin
CTR_FLAGS := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CTR_CPP := $(CTR_FLAGS) -std=gnu++17 -O3 -ffunction-sections -fdata-sections \
  -fno-exceptions -fno-rtti -Wall -Wextra -Werror -D__3DS__ -Isrc -Ibuild -isystem $(CTRULIB)/include
CTR_OBJECTS := $(patsubst src/%.cpp,build/3ds/%.o,$(GAME)) build/3ds/main.o build/3ds/files.o
BANNERTOOL ?= bannertool
# Use the local build if available. See tools/prepare_makerom.py for version handling.
MAKEROM ?= $(or $(wildcard build/makerom-0.19.0/bin/makerom),makerom)
LICENSES := $(shell find licenses -name '*.txt')

.PHONY: 3ds 3dsx cia sd-zip
3ds: 3dsx cia sd-zip
3dsx: $(OUT)/MistHarbor.3dsx
cia: $(OUT)/MistHarbor.cia
sd-zip: $(OUT)/MistHarbor-3DS.zip

build/3ds:
	mkdir -p $@

build/3ds/%.o: src/%.cpp platform/3ds/build.mk | build/3ds
	$(ARM) $(CTR_CPP) -MMD -MP -c $< -o $@

build/3ds/%.o: platform/3ds/%.cpp platform/3ds/build.mk | build/3ds
	$(ARM) $(CTR_CPP) -MMD -MP -c $< -o $@

build/3ds/art.o: build/art.inc
build/3ds/sound.o: build/sound.inc
-include $(CTR_OBJECTS:.o=.d)

build/3ds/game.elf: $(CTR_OBJECTS)
	$(ARM) $(CTR_FLAGS) -specs=3dsx.specs -Wl,-Map,build/3ds/game.map $^ -L$(CTRULIB)/lib -lctru -lm -o $@
	$(DEVKITARM)/bin/arm-none-eabi-size $@

build/3ds/game.smdh: build/frames/icon48.png | build/3ds
	$(CTR_BIN)/smdhtool --create "Mist Harbor" "Mist Harbor   /   雾港猎团" "Mist Harbor" $< $@

build/3ds/banner.bnr: build/frames/banner.png | build/3ds
	python3 -c "import wave; w=wave.open('build/3ds/silence.wav','wb'); w.setparams((1,2,16000,0,'NONE','')); w.writeframes(bytes(3200)); w.close()"
	$(BANNERTOOL) makebanner -i $< -a build/3ds/silence.wav -o $@

$(OUT)/MistHarbor.3dsx: build/3ds/game.elf build/3ds/game.smdh $(LICENSES)
	mkdir -p "$(@D)"
	$(CTR_BIN)/3dsxtool $< $@ --smdh=build/3ds/game.smdh --romfs=licenses

$(OUT)/MistHarbor-3DS.zip: $(OUT)/MistHarbor.3dsx
	python3 -c 'import sys,zipfile; z=zipfile.ZipFile(sys.argv[2],"w",zipfile.ZIP_DEFLATED); z.write(sys.argv[1],"3ds/MistHarbor/MistHarbor.3dsx"); z.close()' "$<" "$@"

$(OUT)/MistHarbor.cia: build/3ds/game.elf build/3ds/game.smdh build/3ds/banner.bnr platform/3ds/harbor.rsf $(LICENSES) $(wildcard $(MAKEROM))
	mkdir -p "$(@D)"
	$(MAKEROM) -f cia -o $@ -target t -desc app:4 -rsf platform/3ds/harbor.rsf -ver 89 \
	    -elf $< -icon build/3ds/game.smdh -banner build/3ds/banner.bnr -exefslogo
