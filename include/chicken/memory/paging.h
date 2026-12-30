/**
 * @file    include/chicken/memory/paging.h
 * @brief   Page-table helpers backed by the PMM and the HHDM.
 * @usage   Pass kernel_page_table_ops() to the functions in page_table.h.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_MEMORY_PAGING_H
#define CHICKEN_MEMORY_PAGING_H

#include <chicken/memory/page_table.h>

namespace chicken::memory {

/** @brief @return Callbacks that take tables from the PMM. Needs pmm_init(). */
const PageTableOps& kernel_page_table_ops();

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_PAGING_H */
