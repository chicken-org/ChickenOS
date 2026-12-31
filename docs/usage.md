<!--
File      : docs/usage.md
Usage     : Shell commands, keys, the clock and reading a panic.
Copyright : Copyright (c) 2026 ChickenOS Project.
SPDX-License-Identifier: Apache-2.0
-->

# Using ChickenOS

## Shell commands

The prompt is `coop> `. `help` lists everything, `help <command>` describes one.

| Group | Commands |
| :--- | :--- |
| System | `info`, `memmap`, `pmm`, `dmesg`, `uptime`, `date`, `selftest` |
| Console | `help [command]`, `clear`, `history`, `echo <text>`, `colors`, `keytest` |
| Fun | `cluck` |
| Power | `reboot`, `halt`, `panic` |

## Keys

| Keys | Action |
| :--- | :--- |
| `PgUp` / `PgDn` | Scroll a page |
| `Shift+Up` / `Shift+Down` | Scroll a line |
| `Shift+Home` / `Shift+End` | Oldest text / live bottom |
| `Up` / `Down` | Command history (your unsent line is kept) |
| `Left` `Right` `Home` `End` `Backspace` `Delete` | Edit the line |
| `Ctrl+Left` / `Ctrl+Right` | Jump by word |
| `Ctrl+A` / `Ctrl+E` | Start / end of line |
| `Ctrl+U` / `Ctrl+K` | Delete to start / end of line |
| `Ctrl+W` | Delete the previous word |
| `Tab` | Complete a command name |
| `Ctrl+L` | Fresh screen, scrollback kept (`clear` erases it) |
| `Ctrl+C` | Discard the line |

The numeric keypad types digits; `Num Lock` or `Shift` turns it into navigation
keys. The keyboard's Num Lock light is not updated.

The scrollback holds 512 lines. The status bar shows uptime and, while you are
scrolled up, `[SCROLL -N]`. The clock pauses while a command is running.

## Clock

`date` reads the CMOS clock and assumes it holds UTC. A PC or VM that keeps local
time will show local time under the UTC label. Without a readable clock it falls
back to the Limine boot time plus PIT uptime.

## Reading a panic

A double fault with `Cause: kernel stack overflow` means the stack ran into its
guard page, usually through deep recursion. The trace may show only `RIP`.

For a page fault, `Cause:` says what was attempted and `CR2` says where. Address 0,
writes to code or constants, and execution from data all fault.

The `Stack:` line names the stack the panic handler is running on: `kernel`,
`IST1 (#DF)` or `IST2 (#NMI)`. A double fault or NMI switches to its own stack,
while the trace below still follows the interrupted code through `RBP`.

Turn the trace addresses into source lines:

```bash
addr2line -Cfipe build/chickenos.elf 0xFFFFFFFF80004469
```

GCC gives no stack frame to a leaf function that needs no stack, even with
`-fno-omit-frame-pointer`. For a fault inside one, `RIP` is still correct but the
trace skips that function's immediate caller.
