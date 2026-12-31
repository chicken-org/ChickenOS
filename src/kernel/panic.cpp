/**
 * @file    src/kernel/panic.cpp
 * @brief   Full-screen crash report on screen and COM1.
 * @usage   Never returns.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/cpu.h>
#include <chicken/arch/x86_64/tss.h>
#include <chicken/drivers/serial.h>
#include <chicken/graphics/console.h>
#include <chicken/graphics/framebuffer.h>
#include <chicken/kernel/backtrace.h>
#include <chicken/kernel/page_fault.h>
#include <chicken/kernel/panic.h>
#include <chicken/kernel/stack_region.h>
#include <chicken/lib/format.h>

extern "C" char kernel_stack_guard[], kernel_stack_bottom[], kernel_stack_top[];
extern "C" char __text_start[], __text_end[];

namespace chicken::kernel {

namespace {

/* --- Internal Constants --- */

const char* const EXCEPTION_NAMES[32] = {
    "Divide Error (#DE)", "Debug (#DB)", "Non-Maskable Interrupt", "Breakpoint (#BP)",
    "Overflow (#OF)", "BOUND Range Exceeded (#BR)", "Invalid Opcode (#UD)",
    "Device Not Available (#NM)", "Double Fault (#DF)", "Coprocessor Segment Overrun",
    "Invalid TSS (#TS)", "Segment Not Present (#NP)", "Stack-Segment Fault (#SS)",
    "General Protection Fault (#GP)", "Page Fault (#PF)", "Reserved",
    "x87 Floating-Point (#MF)", "Alignment Check (#AC)", "Machine Check (#MC)",
    "SIMD Floating-Point (#XM)", "Virtualization (#VE)", "Control Protection (#CP)",
    "Reserved", "Reserved", "Reserved", "Reserved", "Reserved", "Reserved",
    "Hypervisor Injection (#HV)", "VMM Communication (#VC)", "Security (#SX)",
    "Reserved"};

constexpr size_t MAX_TRACE_DEPTH = 16;
constexpr size_t STACK_COUNT = 3;

constexpr uint64_t PAGE_FAULT_VECTOR = 14;

bool panicking = false;

/* --- Private Helpers --- */

void emit(const char* text) {
    serial_write(text);
    graphics::g_console.write(text);
}

void emit_hex(const char* label, uint64_t value) {
    char buffer[FORMAT_BUFFER_SIZE];
    format_uint(buffer, sizeof(buffer), value, 16, 16);
    emit(label);
    emit("0x");
    emit(buffer);
}

void begin_screen() {
    using namespace graphics;
    cpu_cli();
    if (panicking) {
        cpu_halt_forever(); // a fault inside the panic handler
    }
    panicking = true;

    g_console.set_colors(Color::Text, Color::Surface);
    g_console.clear(); // also drops any scrolled view: a panic is always visible
    if (g_framebuffer.ready()) {
        const int width = static_cast<int>(g_framebuffer.info().width);
        g_framebuffer.fill_rect(0, 0, width, STATUS_BAR_HEIGHT, theme::ERROR);
    }
    emit("\n  *** CHICKEN PANIC ***  The kernel cannot continue.\n\n");
}

[[noreturn]] void finish() {
    emit("\n\n  System halted. Please reset the machine.\n");
    // Drawn last, so that text cells cannot paint over the frame.
    auto& fb = graphics::g_framebuffer;
    if (fb.ready()) {
        fb.draw_rect(0, graphics::STATUS_BAR_HEIGHT, static_cast<int>(fb.info().width),
                     static_cast<int>(fb.info().height) - graphics::STATUS_BAR_HEIGHT,
                     graphics::theme::ERROR);
    }
    cpu_halt_forever();
}

void emit_registers(const arch::InterruptFrame& f) {
    const struct {
        const char* label;
        uint64_t value;
    } registers[] = {
        {"RAX=", f.rax}, {"RBX=", f.rbx}, {"RCX=", f.rcx}, {"RDX=", f.rdx},
        {"RSI=", f.rsi}, {"RDI=", f.rdi}, {"RBP=", f.rbp}, {"R8 =", f.r8},
        {"R9 =", f.r9},  {"R10=", f.r10}, {"R11=", f.r11}, {"R12=", f.r12},
        {"R13=", f.r13}, {"R14=", f.r14}, {"R15=", f.r15}, {"CS =", f.cs},
        {"SS =", f.ss}};
    int column = 0;
    for (const auto& reg : registers) {
        emit(column == 0 ? "\n  " : "   ");
        emit_hex(reg.label, reg.value);
        column = (column + 1) % 3;
    }
}

/** Look an address up among the kernel stack and the two IST stacks. */
StackRegion stack_holding(uint64_t address) {
    const arch::IstStack ist1 = arch::tss_ist_stack(arch::IST_DOUBLE_FAULT);
    const arch::IstStack ist2 = arch::tss_ist_stack(arch::IST_NMI);
    const StackRegion stacks[STACK_COUNT] = {
        {"kernel", reinterpret_cast<uint64_t>(kernel_stack_bottom),
         reinterpret_cast<uint64_t>(kernel_stack_top)},
        {"IST1 (#DF)", ist1.bottom, ist1.top},
        {"IST2 (#NMI)", ist2.bottom, ist2.top}};
    const StackRegion* found = find_stack(stacks, STACK_COUNT, address);
    return found != nullptr ? *found : StackRegion{"unknown", 0, 0};
}

/** Name the stack this handler is executing on right now. */
void emit_current_stack() {
    emit("\n  Stack: ");
    emit(stack_holding(reinterpret_cast<uint64_t>(__builtin_frame_address(0))).name);
}

void emit_backtrace(uint64_t rip, uint64_t frame_pointer) {
    // The interrupted code's frames can be on another stack than the handler:
    // after #DF we run on IST1 while RBP still points into the kernel stack.
    // An unknown pointer gives empty bounds, so nothing is dereferenced.
    const StackRegion stack = stack_holding(frame_pointer);
    const BacktraceBounds bounds{stack.low, stack.high,
                                 reinterpret_cast<uint64_t>(__text_start),
                                 reinterpret_cast<uint64_t>(__text_end)};
    uint64_t addresses[MAX_TRACE_DEPTH];
    const size_t count =
        backtrace_collect(frame_pointer, bounds, addresses, MAX_TRACE_DEPTH);

    emit("\n\n  Stack trace:");
    if (rip != 0) {
        emit_hex("\n    ", rip);
    }
    for (size_t i = 0; i < count; ++i) {
        emit_hex("\n    ", addresses[i]);
    }
}

} // namespace

/* --- Public API --- */

void panic_exception(const arch::InterruptFrame& frame) {
    begin_screen();
    char vector[FORMAT_BUFFER_SIZE];
    format_uint(vector, sizeof(vector), frame.vector, 10, 1);

    emit("  Exception ");
    emit(vector);
    emit(": ");
    emit(frame.vector < 32 ? EXCEPTION_NAMES[frame.vector] : "Unknown");
    const uint64_t cr2 = cpu_read_cr2();
    if (is_stack_overflow(frame.vector, cr2,
                          reinterpret_cast<uint64_t>(kernel_stack_guard))) {
        emit("\n  Cause: kernel stack overflow");
    }
    emit_hex("\n  Error code: ", frame.error_code);
    if (frame.vector == PAGE_FAULT_VECTOR) {
        emit("\n  Cause: ");
        emit(page_fault_cause(frame.error_code));
    }
    emit_hex("\n\n  RIP=", frame.rip);
    emit_hex("   RSP=", frame.rsp);
    emit_hex("\n  RFLAGS=", frame.rflags);
    emit_hex("   CR2=", cr2);
    emit_current_stack();
    emit("\n\n  General purpose registers:");
    emit_registers(frame);
    emit_backtrace(frame.rip, frame.rbp);
    finish();
}

void panic_message(const char* message) {
    begin_screen();
    emit("  ");
    emit(message);
    emit("\n");
    emit_current_stack();
    emit_backtrace(0, reinterpret_cast<uint64_t>(__builtin_frame_address(0)));
    finish();
}

} // namespace chicken::kernel
