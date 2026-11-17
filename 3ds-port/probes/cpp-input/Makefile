DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
OUT ?= $(abspath ../../../3ds-work/probes/cpp-input)
CC := $(DEVKITARM)/bin/arm-none-eabi-gcc
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -mword-relocations
CFLAGS := -O2 -Wall -std=gnu11 $(ARCH) -I$(DEVKITPRO)/libctru/include -I../../../hle/3ds
.PHONY: all
all: $(OUT)/cpp-input.3dsx
$(OUT):
	mkdir -p $@
$(OUT)/cpp-input.elf: main.c ../../../hle/3ds/hle_3ds_cpp.c ../../../hle/3ds/hle_3ds_cpp.h ../../../hle/3ds/hle_3ds_cpp_protocol.h | $(OUT)
	$(CC) $(CFLAGS) -specs=3dsx.specs main.c ../../../hle/3ds/hle_3ds_cpp.c -L$(DEVKITPRO)/libctru/lib -lctru -lm -o $@
$(OUT)/cpp-input.3dsx: $(OUT)/cpp-input.elf
	$(DEVKITPRO)/tools/bin/3dsxtool $< $@
