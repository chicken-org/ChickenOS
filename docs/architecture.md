<!--
File      : docs/architecture.md
Usage     : Describes the boot flow, memory layout and extension points.
Copyright : Copyright (c) 2026 ChickenOS Project.
SPDX-License-Identifier: Apache-2.0
-->

# ChickenOS architecture

## Boot flow

1. Limine (BIOS or UEFI) loads the ELF into the higher half and enters `_start`
   in 64-bit mode with paging on and interrupts off.
2. `entry.asm` switches to the kernel's 16 KiB stack, zeroes `rbp`, runs C++
   constructors and calls `kernel_main`.
3. `kernel_main` brings up serial, GDT, TSS and IDT, then `limine_boot.cpp` turns the
   loader's responses into `BootInfo` (no other file sees Limine types).
4. The memory map is sanitized, then the console, PMM, early allocator, PIC, PIT
   and keyboard follow; then `sti` and the shell.

The kernel requests base revision 4, although upstream lists revisions 0-5 as
deprecated. Revision 5 and later hand over with the local APIC's LINT0 masked,
so the legacy PIC delivers nothing. Disabling the APIC through `IA32_APIC_BASE`
was tried and does not help in QEMU. Moving to revision 6 therefore belongs with
page table support: map the APIC registers and set LINT0 to ExtINT.

## Console and input

`scrollback.cpp` holds the text as cells and knows nothing about pixels;
`console.cpp` draws it. `scancode.c` turns bytes into `KeyEvent`s without port
I/O. Both are covered by host tests. The status bar is drawn only from the
shell's wait loop, never from an interrupt.

Glyphs are native 8x16 bitmaps. Shared pure helpers live in `src/lib/`: bounded
strings, uptime and size formatting, and the Unix-time to UTC conversion used for
the boot date. Only drivers and `arch/` touch hardware; `shell/` calls them.

## Machine identity

`arch/x86_64/cpuid.cpp` decodes CPUID (the instruction itself is in
`cpuid_native.cpp`), and `limine_boot.cpp` adds the firmware type, boot time and
ACPI RSDP. All of it lands in `BootInfo` for the banner and `info`.

## Diagnostics

`drivers/rtc.c` takes matching snapshots of the CMOS clock and
`drivers/rtc_decode.c` validates them. `selftest` asks each driver for its state
instead of touching ports. The scrollbar geometry is in `graphics/scrollbar.cpp`;
the console reserves a 4 pixel right margin for it.

## Address space

| Range | Contents |
| :--- | :--- |
| `0xFFFFFFFF80000000` upward | Kernel image: requests (RW), text (RX), rodata (R), data (RW) |
| HHDM offset + physical | Direct map of RAM; use `phys_to_virt()` |
| Framebuffer pointer | Mapped by Limine; used as given |

The page tables, the memory map responses and other loader data live in
*bootloader reclaimable* memory. v0.2 must build its own page tables before
reusing any of it.

## Memory map

`limine_boot.cpp` copies the loader's entries into a fixed table and
`kernel_main` runs `memory_map_sanitize()` before anything reads it.
`sanitizer.cpp` works on page frame numbers, so nothing can wrap:

- Usable and bootloader-reclaimable ranges shrink to whole 4 KiB pages. All
  other types grow to cover every page they touch.
- Where claims overlap, the first type in this list wins: bad memory, reserved,
  ACPI NVS, reserved (mapped), framebuffer, executable and modules, ACPI
  reclaimable, bootloader reclaimable, usable.
- Touching regions of one type are merged. The result is sorted and disjoint.

The table holds 256 regions. Splits that do not fit are left out of the map (so
never allocated) and counted as dropped.

## Physical memory

`frame_allocator.cpp` keeps one bit per 4 KiB frame (1 = used) and is pure, so it
is host-tested. `pmm.cpp` places the bitmap and reaches it through the HHDM.

- The bitmap covers frames up to the highest usable or bootloader-reclaimable
  page, so high MMIO holes cost nothing and reclaiming needs no resize.
- Every bit starts as used; only usable frames are then freed.
- Frames below 1 MiB and the bitmap itself can never be freed.
- The early allocator takes a 1 MiB run from the PMM, so they cannot overlap.

The bitmap records used or free, not who owns a frame: freeing someone else's
frame, or a reserved one above 1 MiB, is not detected. There is no locking yet.

## Page tables

`page_table.cpp` edits 4-level tables through three callbacks (allocate, free,
reach), so it runs on the host. `paging.cpp` supplies callbacks backed by the PMM
and HHDM. Nothing loads `CR3` yet; only `selftest` uses it, on a temporary PML4.

- Intermediate entries gain write and user rights as mappings need them, and
  never get no-execute: the leaf entry does the restricting.
- 2 MiB and 1 GiB entries are read by `translate()` but never split or changed.
- A failed `map_page()` or `map_range()` frees the tables it created.
- Unmapping frees tables that become empty, but never the PML4.
- The helpers do not flush the TLB. A live address space needs `invlpg`,
  also before a freed table frame is reused.

## Interrupts

Vectors 0-31 are CPU exceptions and end in Chicken Panic. IRQ 0-15 are remapped
to vectors 32-47. Every stub builds the same `InterruptFrame`.

## Task state segment

The GDT holds null, kernel code (`0x08`), kernel data (`0x10`) and a 16-byte TSS
descriptor (`0x18`). `tss_layout.cpp` encodes that descriptor and is host-tested;
`tss.cpp` owns the TSS and runs `ltr`, which marks the descriptor busy.

| Slot | Vector | Stack |
| :--- | :--- | :--- |
| IST1 | 8, `#DF` | 16 KiB, `ist_stacks.asm` |
| IST2 | 2, NMI | 16 KiB, `ist_stacks.asm` |

Every other vector runs on the current stack. `RSP0`-`RSP2` stay zero until there
is a ring 3. Chicken Panic only follows `RBP` inside one of the three known
stacks (`stack_region.cpp`).

## Known limits in v0.2.3

- No guard pages: an overflow of the kernel stack silently overwrites `.bss`
  instead of faulting, and the IST stacks are adjacent to each other.
- `delete` does not reclaim memory.
- If the loader reported more than 256 regions, the extra ones are ignored before
  sanitizing, so an overlap with one of them would go unnoticed.
- One CPU core; legacy PIC, PIT and PS/2 only.
- Scrolling reads back from the framebuffer, which can be slow on real hardware
  until double buffering arrives.
- Backtraces can skip the caller of a frameless leaf function.

## Rest of v0.2

1. Own page tables and `CR3` switch: W^X, `CR0.WP` and `EFER.NXE` (v0.2.4).
2. Stack guard pages (v0.2.5) and reclaiming loader memory (v0.2.6).
3. Kernel heap (v0.2.7), then `operator new` on top of it (v0.2.8).
4. Map the local APIC, then move to Limine base revision 6.

Later: multitasking, ring 3 and IPC (v0.3); PCI, AHCI and FAT32 (v0.4);
networking (v0.5); graphics, mouse and desktop (v0.6); audio and daily apps
(v0.7); then the v1.0.0 release. `BootInfo::rsdp_address` is saved for ACPI.
