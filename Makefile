# ============================================================================
# File      : Makefile
# Usage     : Builds the kernel and hybrid Limine ISO, runs QEMU and host tests.
# Copyright : Copyright (c) 2026 Muhammad Nouraei.
# SPDX-License-Identifier: Apache-2.0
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
QEMU    ?= qemu-system-x86_64
HOSTCC  ?= gcc
HOSTCXX ?= g++
# Combined UEFI firmware image, as shipped by the Ubuntu "ovmf" package.
OVMF    ?= $(firstword $(wildcard /usr/share/ovmf/OVMF.fd /usr/share/qemu/OVMF.fd /usr/share/OVMF/OVMF.fd))

BUILD   := build
KERNEL  := $(BUILD)/chickenos.elf
ISO     := $(BUILD)/chickenos.iso
ISODIR  := $(BUILD)/isodir

# Limine binary release, pinned for reproducible builds.
LIMINE_URL ?= https://github.com/Limine-Bootloader/Limine/releases/download/v12.12.0/limine-binary.tar.gz
LIMINE_DIR ?= $(BUILD)/limine

COMMON := -ffreestanding -fno-stack-protector -nostdlib -mno-red-zone \
          -mno-sse -mno-sse2 -mno-mmx -mno-80387 -mcmodel=kernel \
          -fno-pie -fno-pic -fcf-protection=none -fno-omit-frame-pointer \
          -fno-optimize-sibling-calls -fno-asynchronous-unwind-tables \
          -fno-tree-loop-distribute-patterns -Wall -Wextra -Wshadow -Wundef \
          -Wframe-larger-than=2048 -O2 -g -MMD -MP \
          -Iinclude -isystem third_party/limine
# make WERROR=1 fails the build on any warning. Run make clean when changing it.
ifeq ($(WERROR),1)
COMMON += -Werror
endif
# make HEAP_PARANOID=1 builds a heap that walks every block on each call. Run
# make clean when changing it. Host tests and the fuzzer always run both kinds.
ifeq ($(HEAP_PARANOID),1)
HEAP_MODE := -DHEAP_PARANOID
endif
COMMON += $(HEAP_MODE)
CFLAGS   := -std=c11 $(COMMON)
CXXFLAGS := -std=c++20 $(COMMON) -fno-exceptions -fno-rtti -fno-use-cxa-atexit \
            -fno-threadsafe-statics
ASFLAGS  := -f elf64
LDFLAGS  := -nostdlib -static -z max-page-size=0x1000 -z noexecstack \
            -T linker/kernel.ld

C_SRCS   := $(sort $(shell find src -name '*.c'))
CXX_SRCS := $(sort $(shell find src -name '*.cpp'))
ASM_SRCS := $(sort $(shell find src -name '*.asm'))

# Objects mirror src/ under build/ and keep the source suffix to avoid clashes.
OBJS := $(patsubst src/%,$(BUILD)/%.o,$(C_SRCS) $(CXX_SRCS) $(ASM_SRCS))
DEPS := $(OBJS:.o=.d)

QEMU_FLAGS := -cdrom $(ISO) -serial stdio -m 256M

# The heap core: both lookups are listed, and one of them compiles to nothing.
HEAP_SRCS := src/memory/heap_core.cpp src/memory/heap_index.cpp \
             src/memory/heap_lookup.cpp src/memory/heap_walk.cpp

# Host tests. Kernel libc names are renamed so they do not collide with the
# host C library or the sanitizer interceptors.
TEST_BIN   := $(BUILD)/tests/run_tests
TEST_FLAGS := -g -O1 -Wall -Wextra -Wshadow -Wundef -Werror -Iinclude -fno-builtin \
              -fsanitize=address,undefined -fno-sanitize-recover=all $(HEAP_MODE) \
              $(foreach f,memcpy memset memmove memcmp strlen strcmp strncmp,-D$(f)=ck_$(f))
TEST_C_SRCS   := src/lib/memory.c src/lib/string.c src/lib/format.c \
                 src/drivers/keymap.c src/drivers/scancode.c \
                 src/lib/human.c src/lib/calendar.c src/drivers/rtc_decode.c
TEST_CXX_SRCS := src/memory/memory_map.cpp src/memory/sanitizer.cpp \
                 src/memory/frame_allocator.cpp src/memory/pmm.cpp src/memory/page_table.cpp src/memory/early_allocator.cpp \
                 src/memory/kernel_map.cpp src/memory/reclaim.cpp $(HEAP_SRCS) \
                 src/memory/heap_window.cpp src/kernel/page_fault.cpp \
                 src/memory/hhdm.cpp src/graphics/framebuffer_validate.cpp \
                 src/kernel/log_buffer.cpp src/kernel/backtrace.cpp \
                 src/graphics/scrollback.cpp src/shell/line_buffer.cpp \
                 src/shell/history.cpp src/shell/completion.cpp \
                 src/graphics/font.cpp \
                 src/arch/x86_64/cpuid.cpp src/kernel/log_tags.cpp \
                 src/graphics/scrollbar.cpp \
                 src/arch/x86_64/tss_layout.cpp src/kernel/stack_region.cpp \
                 $(filter-out tests/fuzz_% tests/heap_trace.cpp,$(sort $(wildcard tests/*.cpp)))
TEST_OBJS := $(patsubst %,$(BUILD)/tests/%.o,$(TEST_C_SRCS) $(TEST_CXX_SRCS))

# Heap fuzzer. It uses the host's memset, so it is a program of its own.
# Defaults give a short run; a long one: make fuzz FUZZ_SEEDS=8 FUZZ_OPS=1500000
FUZZ_BIN   := $(BUILD)/tests/fuzz_heap
FUZZ_SRCS  := tests/fuzz_heap.cpp tests/fuzz_heap_sweeps.cpp \
              $(HEAP_SRCS) src/memory/heap_window.cpp src/memory/page_table.cpp
FUZZ_FLAGS := -std=c++20 -g -O2 -Wall -Wextra -Wshadow -Wundef -Werror -Iinclude \
              -fno-builtin -fsanitize=address,undefined -fno-sanitize-recover=all $(HEAP_MODE)
FUZZ_SEED  ?= 1
FUZZ_SEEDS ?= 4
FUZZ_OPS   ?= 50000

# Heap benchmark: the core as the kernel optimises it, without sanitizers.
BENCH_BIN   := $(BUILD)/bench/heap_bench
BENCH_SRCS  := bench/heap_bench.cpp $(HEAP_SRCS)
BENCH_FLAGS := -std=c++20 -O2 -Wall -Wextra -Wshadow -Wundef -Werror -Iinclude \
               -DCHICKEN_HEAP_COUNT $(HEAP_MODE)

# The same requests to both kinds of heap; the answers must be identical.
TRACE_BIN  := $(BUILD)/tests/heap_trace

# The second kind of every host program is built beside the first.
PARANOID   := BUILD=$(BUILD)/paranoid HEAP_PARANOID=1
INDEXED    := BUILD=$(BUILD) HEAP_PARANOID=0

.PHONY: all font iso run run-uefi run-debug test test-one fuzz fuzz-one \
        heap-diff bench clean help

all: $(KERNEL)

# Regenerate the glyph table from the vendored BDF.
font:
	python3 scripts/bdf2font.py third_party/spleen/spleen-8x16.bdf src/graphics/font.cpp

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

# Download the release once and build its host installer tool.
$(LIMINE_DIR)/limine:
	@mkdir -p $(LIMINE_DIR)
	curl -fL --retry 3 -o $(LIMINE_DIR)/limine-binary.tar.gz $(LIMINE_URL)
	tar -xzf $(LIMINE_DIR)/limine-binary.tar.gz -C $(LIMINE_DIR) --strip-components=1
	$(MAKE) -C $(LIMINE_DIR) CC="$(HOSTCC)"

iso: $(ISO)

$(ISO): $(KERNEL) boot/limine.conf third_party/spleen/LICENSE LICENSE NOTICE \
        $(LIMINE_DIR)/limine
	rm -rf $(ISODIR)
	@mkdir -p $(ISODIR)/boot/limine $(ISODIR)/EFI/BOOT
	cp $(KERNEL) $(ISODIR)/boot/chickenos.elf
	cp third_party/spleen/LICENSE $(ISODIR)/boot/SPLEEN-LICENSE
	cp LICENSE NOTICE $(ISODIR)/boot/
	cp $(LIMINE_DIR)/LICENSE $(ISODIR)/boot/LIMINE-LICENSE
	cp $(LIMINE_DIR)/3RDPARTY.md $(ISODIR)/boot/LIMINE-3RDPARTY.md
	cp boot/limine.conf $(LIMINE_DIR)/limine-bios.sys \
	   $(LIMINE_DIR)/limine-bios-cd.bin $(LIMINE_DIR)/limine-uefi-cd.bin \
	   $(ISODIR)/boot/limine/
	cp $(LIMINE_DIR)/BOOTX64.EFI $(LIMINE_DIR)/BOOTIA32.EFI $(ISODIR)/EFI/BOOT/
	xorriso -as mkisofs -R -r -J -b boot/limine/limine-bios-cd.bin \
	    -no-emul-boot -boot-load-size 4 -boot-info-table -hfsplus \
	    -apm-block-size 2048 --efi-boot boot/limine/limine-uefi-cd.bin \
	    -efi-boot-part --efi-boot-image --protective-msdos-label \
	    $(ISODIR) -o $@
	$(LIMINE_DIR)/limine bios-install $@

run: $(ISO)
	$(QEMU) $(QEMU_FLAGS)

run-uefi: $(ISO)
	@test -n "$(OVMF)" || { echo "OVMF not found: install ovmf or pass OVMF=/path/OVMF.fd"; exit 1; }
	$(QEMU) -bios $(OVMF) $(QEMU_FLAGS)

# Waits for GDB on :1234. Then: gdb build/chickenos.elf -ex "target remote :1234"
run-debug: $(ISO)
	$(QEMU) $(QEMU_FLAGS) -s -S -no-reboot -no-shutdown

$(BUILD)/tests/%.c.o: %.c
	@mkdir -p $(dir $@)
	$(HOSTCC) -std=c11 $(TEST_FLAGS) -MMD -MP -c $< -o $@

$(BUILD)/tests/%.cpp.o: %.cpp
	@mkdir -p $(dir $@)
	$(HOSTCXX) -std=c++20 $(TEST_FLAGS) -MMD -MP -c $< -o $@

$(TEST_BIN): $(TEST_OBJS)
	$(HOSTCXX) $(TEST_FLAGS) $^ -o $@

test:
	+$(MAKE) --no-print-directory test-one $(INDEXED)
	+$(MAKE) --no-print-directory test-one $(PARANOID)
	+$(MAKE) --no-print-directory heap-diff

test-one: $(TEST_BIN)
	$(TEST_BIN)

$(TRACE_BIN): tests/heap_trace.cpp $(HEAP_SRCS) $(wildcard include/chicken/memory/*.h src/memory/*.h)
	@mkdir -p $(dir $@)
	$(HOSTCXX) $(FUZZ_FLAGS) tests/heap_trace.cpp $(HEAP_SRCS) -o $@

heap-diff:
	+$(MAKE) --no-print-directory $(BUILD)/tests/heap_trace $(INDEXED)
	+$(MAKE) --no-print-directory $(BUILD)/paranoid/tests/heap_trace $(PARANOID)
	$(BUILD)/tests/heap_trace > $(BUILD)/tests/heap_trace.txt
	$(BUILD)/paranoid/tests/heap_trace > $(BUILD)/paranoid/tests/heap_trace.txt
	cmp $(BUILD)/tests/heap_trace.txt $(BUILD)/paranoid/tests/heap_trace.txt
	@echo "heap: $$(wc -l < $(BUILD)/tests/heap_trace.txt) answers identical in both modes"

$(FUZZ_BIN): $(FUZZ_SRCS) tests/fuzz_heap.h $(wildcard include/chicken/memory/*.h src/memory/*.h)
	@mkdir -p $(dir $@)
	$(HOSTCXX) $(FUZZ_FLAGS) $(FUZZ_SRCS) -o $@

fuzz:
	+$(MAKE) --no-print-directory fuzz-one $(INDEXED)
	+$(MAKE) --no-print-directory fuzz-one $(PARANOID)

fuzz-one: $(FUZZ_BIN)
	$(FUZZ_BIN) $(FUZZ_SEED) $(FUZZ_SEEDS) $(FUZZ_OPS)

$(BENCH_BIN): $(BENCH_SRCS) $(wildcard include/chicken/memory/*.h src/memory/*.h)
	@mkdir -p $(dir $@)
	$(HOSTCXX) $(BENCH_FLAGS) $(BENCH_SRCS) -o $@

bench: $(BENCH_BIN)
	$(BENCH_BIN)

clean:
	rm -rf $(BUILD)

help:
	@echo "all        Build the kernel ELF"
	@echo "iso        Build the BIOS+UEFI hybrid ISO (downloads Limine once)"
	@echo "run        Boot in QEMU with BIOS"
	@echo "run-uefi   Boot in QEMU with UEFI (OVMF=path to override)"
	@echo "run-debug  Boot paused, waiting for GDB on port 1234"
	@echo "test       Run host unit tests, both heap modes, with ASan and UBSan"
	@echo "fuzz       Fuzz the heap (FUZZ_SEED, FUZZ_SEEDS, FUZZ_OPS)"
	@echo "bench      Time the heap on the host (-O2, fixed seeds)"
	@echo "clean      Remove build/"
	@echo "help       Show this list"

-include $(DEPS) $(TEST_OBJS:.o=.d)
