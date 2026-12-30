<!--
File      : docs/architecture.md
Usage     : Describes the boot flow, memory layout and extension points.
Copyright : Copyright (c) 2026 ChickenOS Project. All rights reserved.
-->

# ChickenOS architecture

## Boot flow

1. GRUB loads the ELF at 1 MiB and enters `_start` in 32-bit protected mode.
2. `boot.asm` saves the Multiboot2 registers, checks for Long Mode, identity
   maps 0-4 GiB with 2 MiB pages and enables paging.
3. `long_mode.asm` sets up the 16 KiB stack, runs C++ constructors and calls
   `kernel_main`.
4. `kernel_main` brings up serial, the Multiboot2 parser, framebuffer, memory,
   GDT, IDT, PIC, PIT and keyboard, then executes `sti` and starts the shell.

## Memory layout

| Range | Contents |
| :--- | :--- |
| `0x100000` - `__kernel_end` | Kernel image, stack and boot page tables |
| above kernel and boot info | Early bump allocator |
| 0 - 4 GiB | Identity mapped (includes the framebuffer) |

## Interrupts

Vectors 0-31 are CPU exceptions and end in Chicken Panic. IRQ 0-15 are remapped
to vectors 32-47. Every stub builds the same `InterruptFrame`.

## Known limits in v0.1

- No guard page under the stack and no separate double-fault stack (needs a TSS).
- `delete` does not reclaim memory.
- One CPU core; legacy PIC, PIT and PS/2 only.

## Where later versions plug in

| Version | Extension point |
| :--- | :--- |
| v0.2 | `memory/`: feed `memory_map` into a frame allocator, then replace `operator new` |
| v0.3 | `drivers/`: mouse on IRQ12; `Framebuffer`: add a back buffer |
| v0.4 | New `gui/` folder built on `Framebuffer` primitives |
| v0.5 | New storage and filesystem folders; a TSS in `gdt.cpp` for ring 3 |
