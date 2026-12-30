/**
 * @file    src/arch/x86_64/tss_layout.cpp
 * @brief   Encodes the GDT descriptor that points at a TSS.
 * @usage   Pure logic, also exercised by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/tss_layout.h>

namespace chicken::arch {

/* --- Public API --- */

SystemDescriptor encode_tss_descriptor(uint64_t base, uint32_t limit) {
    // The x86 descriptor scatters base and limit for 80286 compatibility.
    // Flags (G, L, D/B, AVL) stay zero: the limit is counted in bytes.
    const uint64_t low =
        static_cast<uint64_t>(limit & 0xFFFFu) |
        ((base & 0xFFFFFFu) << 16) |
        (static_cast<uint64_t>(TSS_ACCESS_AVAILABLE) << 40) |
        (static_cast<uint64_t>((limit >> 16) & 0xFu) << 48) |
        (((base >> 24) & 0xFFu) << 56);
    // The second slot extends the base to 64 bits; its upper half must be zero.
    return {low, base >> 32};
}

} // namespace chicken::arch
