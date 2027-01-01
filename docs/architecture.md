<!--
File      : docs/architecture.md
Usage     : Describes the boot flow, memory layout and extension points.
Copyright : Copyright (c) 2026 Muhammad Nouraei.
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
4. The memory map is sanitized, then the console and PMM follow. The kernel then
   loads its own page tables, sets up the early allocator, reclaims the loader's
   memory, sets up the heap, PIC, PIT and keyboard, runs `sti` and starts the
   shell.

The kernel requests base revision 4, although upstream lists revisions 0-5 as
deprecated. Revision 5 and later hand over with the local APIC's LINT0 masked,
so the legacy PIC delivers nothing. Disabling the APIC through `IA32_APIC_BASE`
was tried and does not help in QEMU. Moving to revision 6 therefore needs the
APIC registers mapped and LINT0 set to ExtINT.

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

`kernel_map.cpp` plans these mappings from the sanitized memory map and the
linker symbols; it is pure and host-tested. `kernel_address_space.cpp` builds the
tables from PMM frames, and `paging_switch.cpp` sets `EFER.NXE` and `CR0.WP` and
loads `CR3`. All pages are 4 KiB. If the tables cannot be built, the kernel
panics while the loader's tables are still loaded.

| Virtual range | Contents | Access |
| :--- | :--- | :--- |
| `0xFFFFFFFF80000000` upward | Limine requests | RW, NX |
| | `.text` | RX |
| | `.rodata`, `.init_array` | R, NX |
| | `.data`, `.bss` | RW, NX |
| | The page below the kernel stack | Not mapped |
| HHDM offset + physical | Usable, loader reclaimable, kernel and modules, reserved (mapped), ACPI reclaimable and NVS | RW, NX |
| HHDM view of text and rodata | The same frames as above | R, NX |
| HHDM view of the framebuffer | Write-combining, PAT entry 5 | RW, NX |

Nothing else is mapped: not address 0, not the lower half, not reserved or bad
memory, and not device registers. A driver that needs MMIO, such as the APIC,
has to map it first. The offset is the one Limine chose, so `phys_to_virt()` and
the framebuffer pointer did not change.

After the switch nothing reads loader memory: responses are copied into
`BootInfo` and the memory map first, and the stack, GDT, IDT and TSS are the
kernel's own. The loader's page tables, stack and responses are then freed.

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

## Reclaiming loader memory

Once our tables are loaded and every response has been copied, `kernel_main`
nulls the response pointers and hands *bootloader reclaimable* memory to the PMM.

| What the loader left there | Why it is safe to free |
| :--- | :--- |
| Stack | `entry.asm` moves to the kernel stack before calling anything |
| Page tables | `CR3` holds our own, built from usable frames |
| GDT | Replaced; every segment register was reloaded |
| Responses, memory map, strings | Copied into `BootInfo` and the memory map |
| Framebuffer description | Copied; the pixels are in a framebuffer region |

`bootloader_reclaim.cpp` still reads `CR3`, the GDT and IDT bases, `RSP`, the
kernel stack and the RSDP. A region holding any of them is kept and logged; if one
cannot be located, nothing is freed. `reclaim.cpp` makes the choice and is pure
and host-tested.

Reclaimed pages are retyped **Usable** in the memory map, so `info`, `memmap` and
the PMM agree. Memory below 1 MiB stays *bootloader reclaimable* and is never
allocated. Running it again frees nothing. The banner is printed earlier, so it
adds the reclaimable amount in advance.

## Kernel heap

`kmalloc()`, `kmalloc_aligned()` and `kfree()` allocate from a 1 GiB window at
`0xFFFFC00000000000` (PML4 slot 384). **Never call them from an interrupt or
exception handler**: there is no lock until v0.3.0.

| File | Part |
| :--- | :--- |
| `heap_core.cpp` | The allocator: pure, returns error codes |
| `heap_index.cpp` | Block-start bitmap and free size per page: pure |
| `heap_lookup.cpp` | Finds blocks through the index (normal build) |
| `heap_walk.cpp` | Finds blocks by walking them (`HEAP_PARANOID`) |
| `heap_window.cpp` | Maps one PMM frame per page, RW and NX: pure over callbacks |
| `heap.cpp` | Connects both and turns errors into panics |

The window is empty at boot, grows by at least 64 KiB (or the exact need) and
never shrinks. A growth step that fails is undone, page tables included. The
slot 384 entry and its PDPT are made at init and never freed, so later address
spaces can share them. The pages either side of the window are never mapped.

Blocks sit back to back, in multiples of 16 bytes and at least 48:

```
[ size | requested | state | check ]   32-byte header
[ payload                          ]
[ tail canary                      ]   the rest of the block, 8 bytes or more
```

`check` hashes the block's address with the other fields. Allocation is first
fit, and every header is validated before it is used. An aligned payload has the
space in front split off as a free block of its own, so every pointer has its header 32
bytes below. Free neighbours are always merged, and freed memory is filled with
`0xDD`.

| Misuse | Result |
| :--- | :--- |
| Pointer outside the window | `kfree: pointer outside the heap` |
| Not the payload of a block | `kfree: not a heap allocation` |
| Block already free | `kfree: double free` |
| Damaged header or index, when read | `heap: corrupted block header` |
| Write past the requested size | `kfree: buffer overrun` |
| Zero size, bad alignment, no memory | `nullptr` |

A header is damaged if its check does not match, or if its size is not a whole
block that ends at the mapped end or leaves room for another block there. A used
block whose size is wrong but plausible fails its canary first and is reported as
an overrun. A header that has been merged away is stale data: damaging it only
turns "double free" into "not a heap allocation".

Not detected: a second free after the address has been handed out again, and
writes to freed memory. A pointer to a free block's payload reports a double
free even if that block was never handed out.

### The index

Above the block area, behind an unmapped guard page, are a bitmap with one bit
per 16 bytes (set where a block starts) and, for each 4 KiB page of blocks, the
size of the largest free block starting in it. Two small summary levels in the
`Heap` object make finding the first page that can fit a request cheap. Index
pages are mapped in the same growth step as the blocks they cover, and the step
is undone as a whole if any page cannot be had. For a 1 GiB window the index
takes 9 MiB of address space; a heap of 64 KiB needs two pages of it.

The index only says where to look. A call validates each header it uses, and the
header must end exactly where the index has the next start, or the heap panics.
`free()` validates both neighbours before merging. `heap_check()` compares the
whole index with a walk of the blocks.

What that gives up: a call no longer reads the blocks it does not use, so damage
elsewhere is reported when those blocks are next read, or by `heap_check()`. A
page size that is too *low* is not noticed by `allocate()` either; it would pass
over that page until `heap_check()`.

`make iso HEAP_PARANOID=1` (after `make clean`) builds a heap with no index that
walks every block from the start on each call, as before v0.2.7.2.

### Testing it

`make test` has the fixed cases, run for both kinds of heap, and then gives both
the same seeded requests and compares every address and error. `make fuzz` builds
the core, the window and the page tables with ASan and UBSan, in both modes, and
runs:

- every bit of every header field flipped, and forged headers with a correct
  check but impossible fields;
- every bit of the index flipped;
- a growth failure at every page, and through page tables at every frame,
  including growth that needs a second page table;
- seeded random allocate, free and misuse operations, each followed by a check
  of the whole heap against a reference model. Unmapped pages are poisoned, so
  reading one fails the run.

A failure prints its seed, operation number and the command that repeats it.
`FUZZ_SEED`, `FUZZ_SEEDS` and `FUZZ_OPS` size a run.

## Page tables

`page_table.cpp` edits 4-level tables through three callbacks (allocate, free,
reach), so it runs on the host. `paging.cpp` supplies callbacks backed by the PMM
and HHDM. They build the kernel's tables, and `selftest` exercises a temporary
PML4 that is never loaded.

- Intermediate entries gain write and user rights as mappings need them, and
  never get no-execute: the leaf entry does the restricting.
- 2 MiB and 1 GiB entries are read by `translate()` but never split or changed.
- `unmap_page()` and `update_flags()` call `invlpg` through the `flush` callback.
- `PAGE_PAT` asks for the PAT bit of a 4 KiB page. It is not `PAGE_HUGE`, although
  the entry keeps PAT in that bit. `translate()` does not report it for large pages.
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

## Kernel stack guard

`entry.asm` reserves one page-aligned 4 KiB page below the 16 KiB kernel stack,
and the plan leaves it out of the image mapping. It only guards the stack once
our own tables are loaded; under the loader's tables it is ordinary memory.

An overflow raises `#PF`, the CPU cannot push that frame on the same stack, and
`#DF` runs on IST1. If `CR2` is in the guard, Chicken Panic says *kernel stack
overflow* (`is_stack_overflow()`, host-tested). The build rejects C and C++
frames over 2048 bytes (`-Wframe-larger-than`, fatal with `WERROR=1`), so one
frame cannot step over the guard.

## Known limits in v0.2.7.2

- The IST stacks have no guard pages. IST1 sits directly above the kernel stack,
  so overflowing it corrupts that stack silently.
- The kernel stack is unguarded until our own page tables are loaded.
- The guard's frame stays writable through the HHDM.
- `delete` does not reclaim memory; `operator new` does not use the heap yet.
- The heap is not locked and never shrinks. Aligned requests may try many pages
  before one fits, and finding the block in front of a very large one scans a bit
  per 16 bytes of it. `heap_check()` is O(n) in the blocks.
- Only the structures listed under reclaiming are checked. A new user of loader
  memory, such as a parked CPU or a boot module, must be added there.
- If the loader reported more than 256 regions, the extra ones are ignored before
  sanitizing, so an overlap with one of them would go unnoticed.
- One CPU core; legacy PIC, PIT and PS/2 only.
- Scrolling reads back from the framebuffer, which can be slow on real hardware
  until double buffering arrives.
- Backtraces can skip the caller of a frameless leaf function.

## Rest of v0.2

1. `operator new` on top of the kernel heap (v0.2.8).
2. Map the local APIC, then move to Limine base revision 6.

Later: multitasking, ring 3 and IPC (v0.3); PCI, AHCI and FAT32 (v0.4);
networking (v0.5); graphics, mouse and desktop (v0.6); audio and daily apps
(v0.7); then the v1.0.0 release. `BootInfo::rsdp_address` is saved for ACPI.
