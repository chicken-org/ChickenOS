/**
 * @file    src/drivers/pic.c
 * @brief   8259 PIC remapping, masking and end-of-interrupt.
 * @usage   Initialised before interrupts are enabled.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/cpu.h>
#include <chicken/drivers/pic.h>
#include <chicken/drivers/port_io.h>

/* --- Internal Constants --- */

#define MASTER_COMMAND 0x20
#define MASTER_DATA 0x21
#define SLAVE_COMMAND 0xA0
#define SLAVE_DATA 0xA1
#define COMMAND_EOI 0x20
#define COMMAND_READ_ISR 0x0B
#define IRQ_COUNT 16

/* --- Private Helpers --- */

static void write_and_wait(uint16_t port, uint8_t value) {
    outb(port, value);
    io_wait();
}

static uint8_t in_service(uint16_t command_port) {
    outb(command_port, COMMAND_READ_ISR);
    return inb(command_port);
}

/* --- Public API --- */

void pic_init(void) {
    write_and_wait(MASTER_COMMAND, 0x11); /* ICW1: init, expect ICW4 */
    write_and_wait(SLAVE_COMMAND, 0x11);
    write_and_wait(MASTER_DATA, PIC_MASTER_OFFSET); /* ICW2: vector base */
    write_and_wait(SLAVE_DATA, PIC_SLAVE_OFFSET);
    write_and_wait(MASTER_DATA, 0x04); /* ICW3: slave on IRQ2 (bit mask) */
    write_and_wait(SLAVE_DATA, 0x02);  /* ICW3: slave identity */
    write_and_wait(MASTER_DATA, 0x01); /* ICW4: 8086 mode */
    write_and_wait(SLAVE_DATA, 0x01);
    outb(MASTER_DATA, 0xFF); /* mask all; drivers unmask what they handle */
    outb(SLAVE_DATA, 0xFF);
}

/* Read-modify-write of a mask register; an IRQ must not interleave. */
static void set_masked(uint8_t irq, bool masked) {
    const uint16_t port = (irq < 8) ? MASTER_DATA : SLAVE_DATA;
    const uint8_t bit = (uint8_t)(1u << (irq & 7));
    const uint8_t value = inb(port);
    outb(port, masked ? (uint8_t)(value | bit) : (uint8_t)(value & ~bit));
}

void pic_unmask(uint8_t irq) {
    if (irq >= IRQ_COUNT) {
        return;
    }
    const uint64_t flags = cpu_irq_save();
    set_masked(irq, false);
    if (irq >= 8) {
        set_masked(2, false); /* the cascade line must be open too */
    }
    cpu_irq_restore(flags);
}

void pic_mask(uint8_t irq) {
    if (irq >= IRQ_COUNT) {
        return;
    }
    const uint64_t flags = cpu_irq_save();
    set_masked(irq, true);
    cpu_irq_restore(flags);
}

void pic_send_eoi(uint8_t irq) {
    if (irq >= IRQ_COUNT) {
        return;
    }
    if (irq >= 8) {
        outb(SLAVE_COMMAND, COMMAND_EOI);
    }
    outb(MASTER_COMMAND, COMMAND_EOI);
}

bool pic_handle_spurious(uint8_t irq) {
    if (irq == 7) {
        return (in_service(MASTER_COMMAND) & 0x80) == 0;
    }
    if (irq == 15 && (in_service(SLAVE_COMMAND) & 0x80) == 0) {
        outb(MASTER_COMMAND, COMMAND_EOI); /* master did see the cascade */
        return true;
    }
    return false;
}
