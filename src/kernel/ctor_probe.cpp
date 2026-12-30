/**
 * @file    src/kernel/ctor_probe.cpp
 * @brief   A global whose constructor sets a flag.
 * @usage   Linked into the kernel only.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/kernel/ctor_probe.h>

namespace chicken::kernel {

namespace {

// Only a real constructor call sets the flag; noinline and volatile keep the
// compiler from folding it into static initialisation.
struct ConstructorProbe {
    volatile bool ran = false;
    __attribute__((noinline)) ConstructorProbe() { ran = true; }
};
ConstructorProbe probe;

} // namespace

/* --- Public API --- */

bool global_constructors_ran() { return probe.ran; }

} // namespace chicken::kernel
