/**
 * @file    include/chicken/arch/x86_64/tss_layout.h
 * @brief   64-bit TSS memory layout and GDT descriptor encoding.
 * @usage   Pure definitions shared by the kernel and the host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_ARCH_TSS_LAYOUT_H
#define CHICKEN_ARCH_TSS_LAYOUT_H

#include <stddef.h>
#include <stdint.h>

namespace chicken::arch {

/* --- Internal Constants --- */

/** @brief Hardware IST slot (1-7) used by the Double Fault gate. */
constexpr uint8_t IST_DOUBLE_FAULT = 1;
/** @brief Hardware IST slot (1-7) used by the NMI gate. */
constexpr uint8_t IST_NMI = 2;

/** @brief Access byte: present, DPL 0, system segment, available 64-bit TSS. */
constexpr uint8_t TSS_ACCESS_AVAILABLE = 0x89;

/* --- Public API --- */

/**
 * @brief The Task State Segment as the CPU reads it in long mode.
 *
 * Packed because rsp[0] sits at offset 4: natural alignment would insert four
 * bytes of padding and silently shift every later field.
 */
struct __attribute__((packed)) Tss64 {
    uint32_t reserved0;
    uint64_t rsp[3]; /**< Stacks for entry into rings 0-2. */
    uint64_t reserved1;
    uint64_t ist[7]; /**< ist[0] is IST1: the hardware counts from 1. */
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iopb_offset; /**< At or past the limit means no I/O bitmap. */
};

static_assert(sizeof(Tss64) == 104, "the 64-bit TSS is 104 bytes");
static_assert(offsetof(Tss64, rsp) == 0x04, "RSP0 offset");
static_assert(offsetof(Tss64, ist) == 0x24, "IST1 offset");
static_assert(offsetof(Tss64, iopb_offset) == 0x66, "I/O map base offset");

/** @brief A 16-byte system descriptor, as two GDT slots. */
struct SystemDescriptor {
    uint64_t low;
    uint64_t high;
};

/**
 * @brief Encode an available 64-bit TSS descriptor.
 * @param base  Linear address of the TSS.
 * @param limit Last valid byte offset (20 bits).
 * @return The two GDT slots, with the Busy bit clear.
 */
SystemDescriptor encode_tss_descriptor(uint64_t base, uint32_t limit);

} // namespace chicken::arch

#endif /* CHICKEN_ARCH_TSS_LAYOUT_H */
