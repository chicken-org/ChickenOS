/**
 * @file    include/chicken/kernel/ctor_probe.h
 * @brief   Evidence that global constructors ran.
 * @usage   Logged at boot and shown by selftest.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_KERNEL_CTOR_PROBE_H
#define CHICKEN_KERNEL_CTOR_PROBE_H

namespace chicken::kernel {

/** @brief @return true only if .init_array was executed. */
bool global_constructors_ran();

} // namespace chicken::kernel

#endif /* CHICKEN_KERNEL_CTOR_PROBE_H */
