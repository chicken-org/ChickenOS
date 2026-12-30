/**
 * @file    src/drivers/pic.c
 * @brief   8259 PIC remapping, masking and end-of-interrupt.
 * @usage   Initialised before interrupts are enabled.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/drivers/pic.h>
#include <chicken/drivers/port_io.h>

/* --- Internal Constants --- */

#define MASTER_COMMAND 0x20
#define MASTER_DATA 0x21
#define SLAVE_COMMAND 0xA0
#define SLAVE_DATA 0xA1
#define COMMAND_EOI 0x20
#define COMMAND_READ_ISR 0x0B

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

void pic_unmask(uint8_t irq) {
    const uint16_t port = (irq < 8) ? MASTER_DATA : SLAVE_DATA;
    outb(port, (uint8_t)(inb(port) & ~(1u << (irq & 7))));
    if (irq >= 8) {
        pic_unmask(2); /* the cascade line must be open too */
    }
}

void pic_mask(uint8_t irq) {
    const uint16_t port = (irq < 8) ? MASTER_DATA : SLAVE_DATA;
    outb(port, (uint8_t)(inb(port) | (1u << (irq & 7))));
}

void pic_send_eoi(uint8_t irq) {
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
