# ============================================================================
# File      : Makefile
# Usage     : Builds the ChickenOS kernel ELF and bootable ISO, and runs QEMU.
# Copyright : Copyright (c) 2026 ChickenOS Project. All rights reserved.
# ============================================================================

# Toolchain. Override on the command line, e.g. make CC=gcc CXX=g++ LD=ld
ifeq ($(origin CC),default)
CC := x86_64-elf-gcc
endif
ifeq ($(origin CXX),default)
CXX := x86_64-elf-g++
endif
ifeq ($(origin AS),default)
AS := nasm
endif
ifeq ($(origin LD),default)
LD := x86_64-elf-ld
endif
QEMU          ?= qemu-system-x86_64
GRUB_MKRESCUE ?= grub-mkrescue

BUILD  := build
KERNEL := $(BUILD)/chickenos.elf
ISO    := $(BUILD)/chickenos.iso
ISODIR := $(BUILD)/isodir

# Flags shared by C and C++. The extras after -Iinclude keep a hosted GCC
# (PIE by default) safe for bare metal, and stop GCC from turning our own
# memset/memcpy loops into recursive calls.
COMMON := -ffreestanding -fno-stack-protector -nostdlib -mno-red-zone \
          -mno-sse -mno-sse2 -mno-mmx -Wall -Wextra -Iinclude \
          -fno-pie -fno-pic -fcf-protection=none -O2 -g -MMD -MP \
          -fno-asynchronous-unwind-tables -fno-tree-loop-distribute-patterns
CFLAGS   := -std=c11 $(COMMON)
CXXFLAGS := -std=c++20 $(COMMON) -fno-exceptions -fno-rtti -fno-use-cxa-atexit \
            -fno-threadsafe-statics
ASFLAGS  := -f elf64
LDFLAGS  := -nostdlib -static -z max-page-size=0x1000 -z noexecstack \
            -T linker/kernel.ld

C_SRCS   := $(shell find src -name '*.c')
CXX_SRCS := $(shell find src -name '*.cpp')
ASM_SRCS := $(shell find src -name '*.asm')

# Objects mirror src/ under build/ and keep the source suffix to avoid clashes.
OBJS := $(patsubst src/%,$(BUILD)/%.o,$(C_SRCS) $(CXX_SRCS) $(ASM_SRCS))
DEPS := $(OBJS:.o=.d)

QEMU_FLAGS := -cdrom $(ISO) -serial stdio -m 256M

.PHONY: all iso run run-debug clean help

all: $(KERNEL)

$(BUILD)/%.c.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.cpp.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD)/%.asm.o: src/%.asm
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) $< -o $@

$(KERNEL): $(OBJS) linker/kernel.ld
	$(LD) $(LDFLAGS) $(OBJS) -o $@

iso: $(ISO)

$(ISO): $(KERNEL) iso/boot/grub/grub.cfg
	@mkdir -p $(ISODIR)/boot/grub
	cp $(KERNEL) $(ISODIR)/boot/chickenos.elf
	cp iso/boot/grub/grub.cfg $(ISODIR)/boot/grub/grub.cfg
	$(GRUB_MKRESCUE) -o $@ $(ISODIR)

run: $(ISO)
	$(QEMU) $(QEMU_FLAGS)

# Waits for GDB on :1234. Then: gdb build/chickenos.elf -ex "target remote :1234"
run-debug: $(ISO)
	$(QEMU) $(QEMU_FLAGS) -s -S -no-reboot -no-shutdown

clean:
	rm -rf $(BUILD)

help:
	@echo "all        Build the kernel ELF"
	@echo "iso        Build the bootable ISO"
	@echo "run        Boot the ISO in QEMU"
	@echo "run-debug  Boot paused, waiting for GDB on port 1234"
	@echo "clean      Remove build/"
	@echo "help       Show this list"

-include $(DEPS)
