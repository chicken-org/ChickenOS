<!--
File      : README.md
Usage     : What ChickenOS is and how to build and run it.
Copyright : Copyright (c) 2026 Muhammad Nouraei.
SPDX-License-Identifier: Apache-2.0
-->

```
   ___ _    _    _            ___  ___
  / __| |_ (_)__| |_____ _ _ / _ \/ __|
 | (__| ' \| / _| / / -_) ' \ (_) \__ \
  \___|_||_|_\__|_\_\___|_||_\___/|___/
```

ChickenOS v0.2.7.2 is an x86_64 hobby OS written in NASM, C11 and C++20 that boots with Limine.

## Build and run

On Ubuntu or WSL2:

```bash
sudo apt install -y build-essential nasm curl xorriso mtools qemu-system-x86 ovmf
make test
make fuzz
make bench
make iso      CC=gcc CXX=g++ LD=ld
make run      CC=gcc CXX=g++ LD=ld    # BIOS
make run-uefi CC=gcc CXX=g++ LD=ld    # UEFI
```

For VirtualBox, pick `Other/Unknown (64-bit)` and enable PAE/NX.

## Shell

The prompt is `coop> `. Type `help` for commands and shortcuts.
More in [docs/usage.md](docs/usage.md) and [docs/architecture.md](docs/architecture.md).

## Status

Working: BIOS and UEFI boot, console and shell, physical memory manager, our own page
tables with W^X, reclaiming of loader memory and a kernel heap.
Next: `operator new` on the heap in v0.2.8.
Later: multitasking, storage, networking and a desktop on the way to v1.0.0.

## Credits

Boots with [Limine](https://github.com/Limine-Bootloader/Limine) v12.12.0. Text is
[Spleen](https://github.com/fcambus/spleen) 8x16, BSD 2-Clause ([license](third_party/spleen/LICENSE)).
