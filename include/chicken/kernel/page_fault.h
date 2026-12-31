/**
 * @file    include/chicken/kernel/page_fault.h
 * @brief   Turns a page fault error code into words.
 * @usage   Used by Chicken Panic; host-tested.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_KERNEL_PAGE_FAULT_H
#define CHICKEN_KERNEL_PAGE_FAULT_H

#include <chicken/lib/types.h>

namespace chicken::kernel {

/** @brief @param error_code As pushed by vector 14. @return A short description. */
const char* page_fault_cause(uint64_t error_code);

} // namespace chicken::kernel

#endif /* CHICKEN_KERNEL_PAGE_FAULT_H */
