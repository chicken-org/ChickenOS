/**
 * @file    src/arch/x86_64/tss.cpp
 * @brief   Owns the TSS and loads the task register.
 * @usage   Gives #DF and NMI a known-good stack each.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/gdt.h>
#include <chicken/arch/x86_64/tss.h>

extern "C" void tss_load(uint16_t selector);
extern "C" char ist1_stack_bottom[], ist1_stack_top[];
extern "C" char ist2_stack_bottom[], ist2_stack_top[];

namespace {

/* --- Internal Constants --- */

chicken::arch::Tss64 tss; // zeroed in .bss; rsp[] stays unused until ring 3

} // namespace

namespace chicken::arch {

/* --- Public API --- */

void tss_init() {
    // Hardware numbers the slots from 1, the array from 0.
    tss.ist[IST_DOUBLE_FAULT - 1] = tss_ist_stack(IST_DOUBLE_FAULT).top;
    tss.ist[IST_NMI - 1] = tss_ist_stack(IST_NMI).top;
    tss.iopb_offset = sizeof(Tss64); // past the limit: no I/O ports granted

    // Writing a fresh descriptor also clears the Busy bit left by an earlier
    // ltr; loading a busy TSS raises #GP.
    gdt_install_tss(encode_tss_descriptor(tss_address(), sizeof(Tss64) - 1));
    tss_load(TSS_SELECTOR);
}

uint16_t tss_task_register() {
    uint16_t selector;
    asm volatile("str %0" : "=r"(selector));
    return selector;
}

bool tss_loaded() {
    return tss_task_register() == TSS_SELECTOR;
}

uint64_t tss_address() {
    return reinterpret_cast<uint64_t>(&tss);
}

IstStack tss_ist_stack(uint8_t index) {
    if (index == IST_DOUBLE_FAULT) {
        return {reinterpret_cast<uint64_t>(ist1_stack_bottom),
                reinterpret_cast<uint64_t>(ist1_stack_top)};
    }
    if (index == IST_NMI) {
        return {reinterpret_cast<uint64_t>(ist2_stack_bottom),
                reinterpret_cast<uint64_t>(ist2_stack_top)};
    }
    return {0, 0};
}

bool tss_ist_ready(uint8_t index) {
    const uint64_t top = tss_ist_stack(index).top;
    return top != 0 && tss.ist[index - 1] == top;
}

} // namespace chicken::arch
