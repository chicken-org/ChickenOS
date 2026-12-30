/**
 * @file    src/kernel/panic.cpp
 * @brief   Full-screen crash report on screen and COM1.
 * @usage   Never returns.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/arch/x86_64/cpu.h>
#include <chicken/drivers/serial.h>
#include <chicken/graphics/console.h>
#include <chicken/graphics/framebuffer.h>
#include <chicken/kernel/panic.h>
#include <chicken/lib/format.h>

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

    g_console.set_colors(theme::TEXT, theme::SURFACE);
    g_console.clear();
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
    fb.draw_rect(0, graphics::STATUS_BAR_HEIGHT, static_cast<int>(fb.info().width),
                 static_cast<int>(fb.info().height) - graphics::STATUS_BAR_HEIGHT,
                 graphics::theme::ERROR);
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
    emit_hex("\n  Error code: ", frame.error_code);
    emit_hex("\n\n  RIP=", frame.rip);
    emit_hex("   RSP=", frame.rsp);
    emit_hex("\n  RFLAGS=", frame.rflags);
    emit_hex("   CR2=", cpu_read_cr2());
    emit("\n\n  General purpose registers:");
    emit_registers(frame);
    finish();
}

void panic_message(const char* message) {
    begin_screen();
    emit("  ");
    emit(message);
    finish();
}

} // namespace chicken::kernel
