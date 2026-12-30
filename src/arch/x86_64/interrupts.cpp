/**
 * @file    src/arch/x86_64/interrupts.cpp
 * @brief   C++ dispatcher for all exception and IRQ stubs.
 * @usage   Called only by isr_common in isr_stubs.asm.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/interrupt_frame.h>
#include <chicken/drivers/keyboard.h>
#include <chicken/drivers/pic.h>
#include <chicken/drivers/pit.h>
#include <chicken/kernel/panic.h>

/* --- Internal Constants --- */

namespace {
constexpr uint64_t FIRST_IRQ_VECTOR = PIC_MASTER_OFFSET;
constexpr uint8_t IRQ_TIMER = 0;
constexpr uint8_t IRQ_KEYBOARD = 1;
} // namespace

/* --- Public API --- */

extern "C" void interrupt_dispatch(chicken::arch::InterruptFrame* frame) {
    if (frame->vector < FIRST_IRQ_VECTOR) {
        chicken::kernel::panic_exception(*frame);
    }

    const auto irq = static_cast<uint8_t>(frame->vector - FIRST_IRQ_VECTOR);
    if (pic_handle_spurious(irq)) {
        return; // no real interrupt, so no normal EOI
    }
    if (irq == IRQ_TIMER) {
        pit_handle_irq();
    } else if (irq == IRQ_KEYBOARD) {
        keyboard_handle_irq();
    }
    pic_send_eoi(irq);
}
