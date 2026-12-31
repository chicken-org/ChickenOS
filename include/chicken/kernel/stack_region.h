/**
 * @file    include/chicken/kernel/stack_region.h
 * @brief   Named kernel stacks and address lookup.
 * @usage   Chicken Panic uses it to decide which stack it may read.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_KERNEL_STACK_REGION_H
#define CHICKEN_KERNEL_STACK_REGION_H

#include <stddef.h>
#include <stdint.h>

namespace chicken::kernel {

/** @brief One stack, covering [low, high). */
struct StackRegion {
    const char* name;
    uint64_t low;
    uint64_t high;
};

/**
 * @brief Find the stack that contains an address.
 * @param regions Candidate stacks.
 * @param count   Number of candidates.
 * @param address Address to look up.
 * @return The matching region, or nullptr if the address is in none of them.
 */
const StackRegion* find_stack(const StackRegion* regions, size_t count,
                              uint64_t address);

/**
 * @brief Whether a fault is the stack running into its guard page.
 *
 * The CPU cannot push the page fault's frame on the exhausted stack, so an
 * overflow arrives as a double fault with CR2 still naming the guard.
 *
 * @param vector     Exception number.
 * @param cr2        Last page fault address.
 * @param guard_page Lowest address of the 4 KiB guard.
 */
bool is_stack_overflow(uint64_t vector, uint64_t cr2, uint64_t guard_page);

} // namespace chicken::kernel

#endif /* CHICKEN_KERNEL_STACK_REGION_H */
