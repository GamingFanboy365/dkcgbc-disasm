# Donkey Kong Country (GBC) as a Game Boy Advance program. See README.md.
#   make            builds dkcgbc.gba from ../baserom.gbc
#   make WIDE=0     the same, with the levels in the original 160x144 picture
ROM ?= ../baserom.gbc
PREFIX ?= arm-none-eabi-
CC = $(PREFIX)gcc
WIDE ?= 1
BUILD ?= $(if $(filter 0,$(WIDE)),build160,build)
OUT ?= dkcgbc.gba
CFLAGS = -mcpu=arm7tdmi -mthumb-interwork -marm -O2 -ffreestanding -fno-strict-aliasing -Wall -Wno-array-bounds $(if $(filter 0,$(WIDE)),,-DWIDE) -I$(BUILD)/gen $(DEFS)

GEN = $(BUILD)/gen/tables.s
BANKS = 00 04 05 07 08 09 0a 0d 0f 50 51 52 55 f0 f1 f2 f5 fe
OBJS = $(BUILD)/core.o $(BUILD)/gb.o $(BUILD)/video.o $(BUILD)/interp.o $(BUILD)/hooks.o \
	$(if $(filter 0,$(WIDE)),,$(BUILD)/wide.o) $(BUILD)/tables.o $(BUILD)/ram.o $(BANKS:%=$(BUILD)/bank_%.o)

$(OUT): $(BUILD)/dkcgbc.elf tools/header.py
	$(PREFIX)objcopy -O binary $< $@
	python3 tools/header.py $@

$(BUILD)/dkcgbc.elf: $(OBJS) link.ld
	$(CC) -nostdlib -T link.ld -Wl,-Map,$(BUILD)/dkcgbc.map -Wl,--no-warn-rwx-segments -o $@ $(OBJS) -lgcc

$(GEN): tools/recomp.py $(wildcard ../tools/*.py) $(ROM)
	python3 tools/recomp.py $(ROM) $(BUILD)/gen $(if $(filter 0,$(WIDE)),,wide)

$(BANKS:%=$(BUILD)/gen/bank_%.s): $(GEN) ;
$(BUILD)/bank_%.o: $(BUILD)/gen/bank_%.s
	$(PREFIX)as -mcpu=arm7tdmi -mthumb-interwork $< -o $@
$(BUILD)/gen/ram.s: $(GEN) ;
$(BUILD)/ram.o: $(BUILD)/gen/ram.s
	$(PREFIX)as -mcpu=arm7tdmi -mthumb-interwork $< -o $@
$(BUILD)/tables.o: $(GEN)
	$(PREFIX)as -mcpu=arm7tdmi -mthumb-interwork $< -o $@
$(BUILD)/core.o: src/core.s $(ROM) | $(BUILD)
	sed 's|ROMFILE|"$(ROM)"|' $< | $(PREFIX)as -mcpu=arm7tdmi -mthumb-interwork $(ASDEFS) -o $@ -
$(BUILD)/%.o: src/%.c src/gb.h $(GEN)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD):
	mkdir -p $@
clean:
	rm -rf $(BUILD) $(OUT)
.PHONY: clean
