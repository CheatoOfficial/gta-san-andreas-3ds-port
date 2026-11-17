DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
OUT ?= $(abspath ../../../3ds-work/probes/hardware-2d)
CC := $(DEVKITARM)/bin/arm-none-eabi-gcc
TOOLS := $(DEVKITPRO)/tools/bin
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -mword-relocations
CFLAGS := -O2 -Wall -std=gnu11 $(ARCH) -fno-fast-math -frounding-math -ffp-contract=off -I$(DEVKITPRO)/libctru/include -I$(OUT)
.PHONY: all
all: $(OUT)/hardware-2d.3dsx
$(OUT):
	mkdir -p $@
$(OUT)/vshader.shbin: simple.v.pica | $(OUT)
	$(TOOLS)/picasso -o $@ $<
$(OUT)/vshader.s: $(OUT)/vshader.shbin
	$(TOOLS)/bin2s -a 4 -H $(OUT)/vshader_shbin.h $< > $@
$(OUT)/production.shbin: ../../../games/SLES-52541_v2.01/engine/render/3ds/vshader.v.pica | $(OUT)
	$(TOOLS)/picasso -o $@ $<
$(OUT)/production.s: $(OUT)/production.shbin
	$(TOOLS)/bin2s -a 4 -H $(OUT)/production_shbin.h $< > $@
$(OUT)/production.o: $(OUT)/production.s
	$(CC) $(ARCH) -c $< -o $@
$(OUT)/vshader.o: $(OUT)/vshader.s
	$(CC) $(ARCH) -c $< -o $@
$(OUT)/main.o: main.c $(OUT)/vshader.s $(OUT)/production.s
	$(CC) $(CFLAGS) -c $< -o $@
$(OUT)/hardware-2d.elf: $(OUT)/main.o $(OUT)/vshader.o $(OUT)/production.o
	$(CC) -specs=3dsx.specs $(ARCH) -Wl,--gc-sections $^ -L$(DEVKITPRO)/libctru/lib -lcitro3d -lctru -lm -o $@
$(OUT)/hardware-2d.3dsx: $(OUT)/hardware-2d.elf
	$(TOOLS)/3dsxtool $< $@
