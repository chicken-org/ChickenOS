<!--
File      : docs/ROADMAP.md
Usage     : Step-by-step tiny-milestone checklist from v0.1.1.3 to ChickenOS v1.0.0.
Copyright : Copyright (c) 2026 Muhammad Nouraei.
SPDX-License-Identifier: Apache-2.0
-->

# ChickenOS Milestone Roadmap — `v0.1.1.3` → `v1.0.0`

**Rule:** One checkbox = one small, clean, testable step.
Every step ends with:
- `make test` green (ASan + UBSan)
- `make iso CC=gcc CXX=g++ LD=ld WERROR=1` zero warnings
- Boot-checked in QEMU (and VirtualBox at phase ends)
- One simple, human Git commit (tag at phase ends)

**Scope rule for `v1.0.0`:** One clean, solid implementation per layer (single-core, PS/2, AHCI, FAT32, `e1000`, AC97/WAV, Limine). Big extras wait happily in `v1.1+`!

---

## Phase 0 — Finish the Base (`v0.1`)
- [x] **`v0.1.1.3`** — Spleen 8×16 font (BSD-2-Clause), CPU feature flags (`PAE`, `NX`, `APIC`, `x2APIC`), `KEY_ESC` + `keytest`, `Ctrl+A/E/U/K/W`, `help <cmd>`, scrollbar thumb, CMOS RTC `date`, `selftest`, `WERROR=1`, human commit messages
- [ ] **`v0.1.2`** — Smoke-test everything on QEMU BIOS, QEMU UEFI, and VirtualBox (BIOS + UEFI); fix any tiny issue found; tag `v0.1.2`

---

## Phase 1 — Memory, Protection & APIC (`v0.2`)
- [x] **`v0.2.0`** — 64-bit TSS descriptor + `ltr` + dedicated `IST1` (`#DF`) and `IST2` (`#NMI`) stacks
- [x] **`v0.2.1`** — Memory map sanitizer (pure logic + host tests: sort, merge, reserved-wins overlap handling, 4 KiB align)
- [x] **`v0.2.2`** — Physical Memory Manager (PMM): bitmap frame allocator (`alloc_frame`, `free_frame`, `alloc_contiguous` for DMA) + host tests
- [x] **`v0.2.3`** — 4-level page-table helpers (`map_page`, `unmap_page`, `P`/`RW`/`NX`/`USER`/`UC`/`WC` flags, `invlpg`) + host tests
- [x] **`v0.2.4`** — Build our own kernel PML4 (using `EXECUTABLE_ADDRESS_REQUEST`) & switch `CR3`: enforce W^X, enable `CR0.WP` + `EFER.NXE`, **unmap `0x0`**
- [x] **`v0.2.5`** — Unmapped 4 KiB **guard page** beneath the kernel stack (verify overflow triggers `#DF` on `IST1`!)
- [x] **`v0.2.6`** — Safely reclaim Limine `BootloaderReclaimable` frames into the PMM
- [x] **`v0.2.7`** — Kernel Heap v1 (`kmalloc`, `kfree`, splitting, coalescing, aligned alloc, magic canaries, double-free panic) + host stress tests
- [x] **`v0.2.7.1`** — Break the heap: seeded fuzzer (`make fuzz`) with a reference model, growth-failure and header-corruption sweeps, fix what they find
- [x] **`v0.2.7.2`** — Faster heap: a side index of block starts and free sizes, `HEAP_PARANOID=1` to walk everything as before, `make bench`
- [ ] **`v0.2.8`** — Wire `operator new`/`delete` (incl. aligned overloads) to Kernel Heap + `mem`, `heap`, `fault null`, `fault rodata` commands
- [ ] **`v0.2.9`** — ACPI table parser (pure checksums + host tests: `RSDP` → `XSDT`/`RSDT` → `MADT`, `FADT`, `HPET`)
- [ ] **`v0.2.10`** — Local APIC + IOAPIC setup (uncached MMIO mapping, route PIT & PS/2 IRQs, disable 8259 PIC, upgrade to **`LIMINE_BASE_REVISION(6)`**)
- [ ] **`v0.2.11`** — High-precision timer calibration (HPET / APIC timer) + embedded symbol table so panic backtraces print real function names

*Checkpoint: tag **`v0.2.11`** — verify null deref, `.rodata` write, stack overflow, and Limine rev 6 in QEMU & VirtualBox.*

---

## Phase 2 — Multitasking, Ring 3 & IPC (`v0.3`)
- [ ] **`v0.3.0`** — Kernel sync primitives (`Spinlock` with IRQ save/restore, `Mutex`, wait queue)
- [ ] **`v0.3.1`** — Thread Control Block (TCB), per-thread kernel stack with guard page, `context_switch.asm` (2 kernel threads yielding)
- [ ] **`v0.3.2`** — Preemptive scheduler (APIC timer, ready queue, idle thread, `sleep_ms`, thread exit/reap, `ps` command)
- [ ] **`v0.3.3`** — Per-process `AddressSpace` (share kernel upper half, isolate user lower half) + update TSS `RSP0` on switch
- [ ] **`v0.3.4`** — Ring 3 GDT segments (`DPL=3`) + `SYSCALL`/`SYSRET` MSR setup + ASM entry trampoline
- [ ] **`v0.3.5`** — Safe user-pointer copy (`copy_from_user`, `copy_to_user`) + first syscalls (`exit`, `log`, `yield`, `uptime`, `pid`)
- [ ] **`v0.3.6`** — Boot RAM disk (initrd) loaded as a Limine module (simple tar/cpio parser + host tests)
- [ ] **`v0.3.7`** — ELF64 loader (strict validation, W^X user segments, user stack, jump to Ring 3) — run `hello.elf`!
- [ ] **`v0.3.8`** — Ring 3 fault containment (crashing app dies cleanly with message; kernel stays healthy)
- [ ] **`v0.3.9`** — Simple IPC message channels (`create`, `send`, `recv`) + shared memory (`shm_create`, `shm_map`) — 2 Ring 3 apps talking!
- [ ] **`v0.3.10`** — Minimal user-space runtime (`crt0`, tiny `libc`, user `malloc`/`free`, syscall & IPC wrappers) built automatically into initrd

*Checkpoint: tag **`v0.3.10`** — Ring 3 apps run, talk via IPC, and crash safely without hurting the kernel.*

---

## Phase 3 — PCI, Disk & FAT32 Filesystem (`v0.4`)
- [ ] **`v0.4.0`** — PCI bus scanner (config space, BAR decoding, bus mastering, `lspci` command)
- [ ] **`v0.4.1`** — Block device interface + MBR & GPT partition table parser (pure logic + host tests)
- [ ] **`v0.4.2`** — AHCI (SATA) controller init, MMIO map, port reset & `IDENTIFY` (print disk model & size)
- [ ] **`v0.4.3`** — AHCI DMA sector read & write (bounded timeouts, verify round-trip on a QEMU scratch disk)
- [ ] **`v0.4.4`** — Small LRU block cache (pure logic + host tests)
- [ ] **`v0.4.5`** — VFS layer (mount table, path cleanup, `open`/`read`/`write`/`seek`/`close`/`stat`/`readdir`, `/dev`, `/tmp` RAMFS)
- [ ] **`v0.4.6`** — FAT32 **read-only** (BPB checks, FAT chains, short + Long File Names, host tests on sample image)
- [ ] **`v0.4.7`** — FAT32 **write** (allocate/free clusters, create/extend/truncate/delete files, `mkdir`, safe flushes, fuzz tests)
- [ ] **`v0.4.8`** — File syscalls for Ring 3 + shell commands (`ls`, `cat`, `write`, `mkdir`, `rm`, `cp`, `mv`, `df`) + reboot persistence test

*Checkpoint: tag **`v0.4.8`** — files saved in ChickenOS open cleanly on Windows/Linux and survive reboot.*

---

## Phase 4 — Networking Basement / Real Internet (`v0.5`)
- [ ] **`v0.5.0`** — Packet buffer pool (bounds/refcount + host tests) + NIC interface + `-netdev user -device e1000` in `Makefile`
- [ ] **`v0.5.1`** — Intel `e1000` (`82540EM`) init (PCI lookup, MMIO map, MAC read, link detection, `netinfo`)
- [ ] **`v0.5.2`** — Intel `e1000` RX/TX DMA descriptor rings + IRQ handling
- [ ] **`v0.5.3`** — Ethernet framing + **ARP** table & request/reply (host tests + `arp` command)
- [ ] **`v0.5.4`** — **IPv4** header codec, checksums & gateway routing (host fuzz tests)
- [ ] **`v0.5.5`** — **ICMP** echo request/reply + **`ping`** command (`ping 10.0.2.2`)
- [ ] **`v0.5.6`** — **UDP** codec + port demux + host tests
- [ ] **`v0.5.7`** — **DHCP** client (auto IP, mask, gateway, DNS; `dhcp` command)
- [ ] **`v0.5.8`** — **DNS** resolver (queries, compression-pointer parsing, cache; `dns example.com`)
- [ ] **`v0.5.9`** — **NTP** client (real internet UTC clock sync; `ntp` command)
- [ ] **`v0.5.10`** — **TCP** part 1: pure state machine + checksums + 3-way handshake + `FIN`/`RST` (host tests)
- [ ] **`v0.5.11`** — **TCP** part 2: stream buffers, retransmit timer, timeouts (packet-loss host tests)
- [ ] **`v0.5.12`** — Socket syscalls for Ring 3 + plain **HTTP/1.1 GET** client (`fetch http://example.com`)

*Checkpoint: tag **`v0.5.12`** — DHCP + DNS + NTP + real web HTTP downloads work on QEMU & VirtualBox!*

---

## Phase 5 — Smooth Graphics, Mouse & GUI Desktop (`v0.6`)
- [ ] **`v0.6.0`** — Double-buffered framebuffer (RAM backbuffer, dirty-rect tracking, fast 64-bit flush, write-combining VRAM)
- [ ] **`v0.6.1`** — 2D drawing primitives (alpha blend, rounded rects, circles, gradients, shadows, clipping) + host pixel tests
- [ ] **`v0.6.2`** — **BMP** decoder + host tests
- [ ] **`v0.6.3`** — **PNG** decoder (minimal clean inflate/CRC/filter) + host fuzz tests
- [ ] **`v0.6.4`** — Shared 8042 PS/2 router (`IRQ1` + `IRQ12`) + **PS/2 mouse driver** (wheel, bounds, speed)
- [ ] **`v0.6.5`** — Unified input queue (keyboard + mouse + wheel) + smooth cursor sprite with save-under redraw
- [ ] **`v0.6.6`** — Switchable keyboard layouts (US + **German `DE`**, AltGr / dead keys) + host tests
- [ ] **`v0.6.7`** — Extra crisp bitmap font sizes (small/normal/large UI text from clean open-license fonts)
- [ ] **`v0.6.8`** — **Display Server / Compositor** (Ring 3 over IPC + shared memory: window buffers, z-order, focus, damage)
- [ ] **`v0.6.9`** — Window frame & interactions (titlebar, close/min/max, drag, resize, wallpaper, drop shadows)
- [ ] **`v0.6.10`** — Minimal **UI Toolkit** (label, button, text input w/ selection, checkbox, slider, scrollbar, list view, dialog, clipboard)
- [ ] **`v0.6.11`** — **Desktop Shell** (panel/taskbar, live clock, net/volume icons, app launcher, `Alt+Tab`, Dark & Light themes)

*Checkpoint: tag **`v0.6.11`** — smooth, flicker-free desktop running completely in Ring 3!*

---

## Phase 6 — Audio & Core Daily Apps (`v0.7`)
- [ ] **`v0.7.0`** — **AC97** audio driver (PCI lookup, DMA buffers, sample rate, volume, test tone)
- [ ] **`v0.7.1`** — Software PCM audio mixer + **WAV** parser (pure logic + host tests)
- [ ] **`v0.7.2`** — Audio service / syscalls for Ring 3 playback & master volume
- [ ] **`v0.7.3`** — **Terminal App** (GUI terminal, Spleen font, scrollback, copy/paste, shell)
- [ ] **`v0.7.4`** — **File Manager App** (browse FAT32, icons, copy/move/rename/delete, confirmations)
- [ ] **`v0.7.5`** — **Text / Code Editor App** (open/save, line numbers, basic C/C++/ASM/MD highlighting, undo/redo, find)
- [ ] **`v0.7.6`** — **Calculator App** (standard + hex/dec/bin programmer mode)
- [ ] **`v0.7.7`** — **Settings App** (Theme, Wallpaper, Keyboard US/DE, Mouse speed, Time/NTP, Network, Volume, About)
- [ ] **`v0.7.8`** — **Audio Player App** (`.wav` browser, play/pause/seek, playlist, volume, live bar visualizer)
- [ ] **`v0.7.9`** — **Network Tool App** (link/IP/DNS status, live `ping`, HTTP file downloader to disk)

*Checkpoint: tag **`v0.7.9`** — every core daily app works end-to-end inside the GUI!*

---

## Phase 7 — Final Polish & Release (`v0.8` → `v0.9` → `v1.0.0`)
- [ ] **`v0.8.0`** — Image Viewer mini-app (PNG/BMP) + default wallpapers, icons & clean boot splash
- [ ] **`v0.8.1`** — System Monitor app (CPU, RAM, process list, disk/net counters, kill hung app)
- [ ] **`v0.8.2`** — Clean ACPI shutdown / reboot (with PS/2 fallback) + persistent config saved on FAT32
- [ ] **`v0.8.3`** — Simple **Disk Installer** (format FAT32, install Limine + kernel + apps + config onto a bootable disk)
- [ ] **`v0.9.0`** — **RC1 Bug Bash & Audits**: leak checks (frames, heap, FDs, IPC, windows) + parser fuzzing pass
- [ ] **`v0.9.1`** — **Cross-Hypervisor QA**: test every app on QEMU BIOS/UEFI + VirtualBox BIOS/UEFI; fix every glitch found
- [ ] **`v0.9.2`** — Final polish (spacing, shortcuts, error text, clean `README.md`, user & architecture docs)
- [ ] **`v1.0.0`** — **ChickenOS 1 (First Clean Stable Release!)** — tag, publish bootable ISO & disk image

---

## Parking Lot (Post-`v1.0.0` Updates!)
- **`v1.1`** — HTTPS (TLS 1.3), Package Manager, Chat/IRC app
- **`v1.2`** — Custom Scripting Language + Code Editor upgrades
- **`v1.3`** — USB (`xHCI`: keyboard, mouse, flash drives) + Intel HDA + MP3/FLAC
- **`v1.4`** — Multi-core SMP + NVMe + RTL8168/`e1000e` + Custom Native Filesystem
- **`v2.0.0`** — Custom UEFI Bootloader (behind `BootInfo`) + Lightweight Web Browser