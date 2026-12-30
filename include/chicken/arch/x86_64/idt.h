/**
 * @file    include/chicken/arch/x86_64/idt.h
 * @brief   Interrupt Descriptor Table setup.
 * @usage   kernel_main calls idt_init() after gdt_init().
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#ifndef CHICKEN_ARCH_IDT_H
#define CHICKEN_ARCH_IDT_H

namespace chicken::arch {

/** @brief Fill vectors 0-47 with the assembly stubs and load the IDT. */
void idt_init();

} // namespace chicken::arch

#endif /* CHICKEN_ARCH_IDT_H */
