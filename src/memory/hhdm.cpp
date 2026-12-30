/**
 * @file    src/memory/hhdm.cpp
 * @brief   Storage for the direct map offset.
 * @usage   Set once by kernel_main.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/hhdm.h>

namespace chicken::memory {

/* --- Public API --- */

uint64_t g_hhdm_offset = 0;

} // namespace chicken::memory
