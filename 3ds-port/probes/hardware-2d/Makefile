.DEFAULT_GOAL := all
DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
OUT ?= $(abspath ../../../3ds-work/probes/hardware-2d)
PRODUCTION_SHADER ?= ../../../games/SLES-52541_v2.01/engine/render/3ds/vshader.v.pica
CC := $(DEVKITARM)/bin/arm-none-eabi-gcc
TOOLS := $(DEVKITPRO)/tools/bin
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -mword-relocations
CFLAGS := -O2 -Wall -std=gnu11 $(ARCH) -fno-fast-math -frounding-math -ffp-contract=off -I$(DEVKITPRO)/libctru/include -I$(OUT)
CFLAGS += $(EXTRA_CFLAGS)
ifeq ($(PROBE_REAL_SHADER),1)
# Stages 3-6 run the game's vertex shader (PRODUCTION_SHADER) with objmode / litmode / litmode+skinmode switched on.
CFLAGS += -DPROBE_REAL_SHADER
PROBE_SHADER_SPLIT := 1
endif
ifeq ($(PROBE_SHADER_SPLIT),1)
CFLAGS += -DPROBE_SHADER_SPLIT
SPLIT_OBJECTS := $(OUT)/layout_vector.o $(OUT)/layout_partial.o $(OUT)/math_ordinary.o
$(OUT)/main.o: $(OUT)/layout_vector.s $(OUT)/layout_partial.s $(OUT)/math_ordinary.s
$(OUT)/layout_vector.shbin: layout-vector.v.pica | $(OUT)
	$(TOOLS)/picasso -o $@ $<
ifeq ($(PROBE_MATH_VECTOR),1)
# Stages 4/5 become the fog math with whole-vector output writes (same object names, so main.c is unchanged).
CFLAGS += -DPROBE_MATH_VECTOR
STAGE4_SHADER := math-vector.v.pica
STAGE5_SHADER := math-vector-pos.v.pica
else
STAGE4_SHADER := layout-partial.v.pica
STAGE5_SHADER := math-ordinary.v.pica
endif
$(OUT)/layout_partial.shbin: $(STAGE4_SHADER) | $(OUT)
	$(TOOLS)/picasso -o $@ $<
$(OUT)/math_ordinary.shbin: $(STAGE5_SHADER) | $(OUT)
	$(TOOLS)/picasso -o $@ $<
$(OUT)/%.s: $(OUT)/%.shbin
	$(TOOLS)/bin2s -a 4 -H $(OUT)/$*_shbin.h $< > $@
$(OUT)/%.o: $(OUT)/%.s
	$(CC) $(ARCH) -c $< -o $@
endif
.PHONY: all
all: $(OUT)/hardware-2d.3dsx
$(OUT):
	mkdir -p $@
$(OUT)/vshader.shbin: simple.v.pica | $(OUT)
	$(TOOLS)/picasso -o $@ $<
$(OUT)/vshader.s: $(OUT)/vshader.shbin
	$(TOOLS)/bin2s -a 4 -H $(OUT)/vshader_shbin.h $< > $@
$(OUT)/production.shbin: $(PRODUCTION_SHADER) | $(OUT)
	$(TOOLS)/picasso -o $@ $<
$(OUT)/production.s: $(OUT)/production.shbin
	$(TOOLS)/bin2s -a 4 -H $(OUT)/production_shbin.h $< > $@
$(OUT)/production.o: $(OUT)/production.s
	$(CC) $(ARCH) -c $< -o $@
$(OUT)/vshader.o: $(OUT)/vshader.s
	$(CC) $(ARCH) -c $< -o $@
$(OUT)/main.o: main.c $(OUT)/vshader.s $(OUT)/production.s
	$(CC) $(CFLAGS) -c $< -o $@
$(OUT)/hardware-2d.elf: $(OUT)/main.o $(OUT)/vshader.o $(OUT)/production.o $(SPLIT_OBJECTS)
	$(CC) -specs=3dsx.specs $(ARCH) -Wl,--gc-sections $^ -L$(DEVKITPRO)/libctru/lib -lcitro3d -lctru -lm -o $@
$(OUT)/hardware-2d.3dsx: $(OUT)/hardware-2d.elf
	$(TOOLS)/3dsxtool $< $@
