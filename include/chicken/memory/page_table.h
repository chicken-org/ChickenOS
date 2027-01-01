/**
 * @file    include/chicken/memory/page_table.h
 * @brief   Helpers for x86_64 4-level page tables.
 * @usage   Pure logic over caller-supplied memory callbacks; see paging.h.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 *
 * Nothing here touches CR3 or the TLB. Whoever edits a live address space must
 * invalidate it, including before a freed table frame is reused, because the
 * CPU also caches intermediate entries. Not locked.
 */
#ifndef CHICKEN_MEMORY_PAGE_TABLE_H
#define CHICKEN_MEMORY_PAGE_TABLE_H

#include <stddef.h>
#include <stdint.h>

namespace chicken::memory {

/* --- Internal Constants --- */

/** @brief Size of a small page and of one table. */
constexpr uint64_t PAGE_SIZE = 4096;
/** @brief Entries per table at every level. */
constexpr size_t PAGE_TABLE_ENTRIES = 512;
/** @brief Sizes of the pages a PD or PDPT entry can map directly. */
constexpr uint64_t PAGE_SIZE_2M = 2ull << 20;
constexpr uint64_t PAGE_SIZE_1G = 1ull << 30;

/** @brief Physical address bits of a table or 4 KiB entry (51:12). */
constexpr uint64_t PAGE_ADDR_MASK = 0x000FFFFFFFFFF000ull;
/** @brief Address bits of a 2 MiB entry; bit 12 there is PAT. */
constexpr uint64_t PAGE_ADDR_MASK_2M = 0x000FFFFFFFE00000ull;
/** @brief Address bits of a 1 GiB entry. */
constexpr uint64_t PAGE_ADDR_MASK_1G = 0x000FFFFFC0000000ull;

constexpr uint64_t PAGE_PRESENT = 1ull << 0;
constexpr uint64_t PAGE_WRITABLE = 1ull << 1;
constexpr uint64_t PAGE_USER = 1ull << 2;
constexpr uint64_t PAGE_WRITE_THROUGH = 1ull << 3;
constexpr uint64_t PAGE_CACHE_DISABLE = 1ull << 4;
constexpr uint64_t PAGE_ACCESSED = 1ull << 5;
constexpr uint64_t PAGE_DIRTY = 1ull << 6;
/** @brief Page size bit in a PDPT or PD entry. In a 4 KiB entry bit 7 is PAT. */
constexpr uint64_t PAGE_HUGE = 1ull << 7;
constexpr uint64_t PAGE_GLOBAL = 1ull << 8;
/**
 * @brief Asks for the PAT bit of a 4 KiB page, in flags arguments and results.
 *
 * The entry holds PAT in bit 7, which is PAGE_HUGE higher up, so callers use
 * this separate value and the helpers translate it. It is never stored as is.
 */
constexpr uint64_t PAGE_PAT = 1ull << 12;
/** @brief Takes effect only once EFER.NXE is set. */
constexpr uint64_t PAGE_NO_EXECUTE = 1ull << 63;

/* --- Public API --- */

/** @brief The table slot a virtual address selects at each level. */
struct PageIndices {
    size_t pml4, pdpt, pd, pt;
};

/** @brief Outcome of a page-table operation. */
enum class PageResult {
    Ok, NonCanonical, Unaligned, InvalidPhys, AlreadyMapped, HugePageConflict,
    NotMapped, OutOfMemory, InvalidRange, NullCallback
};

/** @brief How the helpers reach memory. */
struct PageTableOps {
    void* context; /**< Passed to every callback. */
    /** Give a 4 KiB-aligned ZEROED frame. */
    bool (*alloc_table)(void* context, uint64_t& out_phys);
    /** Take a table back. May be null: then nothing is pruned or rolled back. */
    void (*free_table)(void* context, uint64_t phys);
    /** Writable pointer to a table frame. */
    void* (*phys_to_virt)(void* context, uint64_t phys);
    /**
     * Drop any cached translation of one address. Called when a mapping is
     * removed or changed. May be null for tables no CPU is using.
     */
    void (*flush)(void* context, uint64_t virt) = nullptr;
};

/** @brief What an address resolves to. */
struct Translation {
    uint64_t phys;      /**< Including the offset inside the page. */
    uint64_t flags;     /**< Effective over all levels; PAGE_HUGE for large pages. */
    uint64_t page_size; /**< 4 KiB, 2 MiB or 1 GiB. */
};

/** @brief @return true if bits 63:47 are all equal, as the CPU requires. */
bool is_canonical(uint64_t virt);
/** @brief Split an address into its four table indices. */
PageIndices page_indices(uint64_t virt);

/**
 * @brief Map one 4 KiB page, creating tables as needed.
 *
 * PAGE_PRESENT is implied. Of flags, only write, user, caching (including
 * PAGE_PAT), accessed, dirty, global and no-execute are stored. Write and user
 * are also added to the entries above; no-execute never is. Nothing changes
 * unless it returns Ok.
 */
PageResult map_page(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                    uint64_t phys, uint64_t flags);

/**
 * @brief Remove one 4 KiB mapping.
 * @param out_phys    Receives the frame it pointed to; the caller still owns it.
 * @param prune_empty Also free the PT, PD and PDPT if they become empty.
 * @param keep_pdpt   With prune_empty: stop below the PML4 entry, leaving it
 *                    and its PDPT in place for address spaces that share them.
 */
PageResult unmap_page(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                      uint64_t& out_phys, bool prune_empty = true,
                      bool keep_pdpt = false);

/**
 * @brief Give an unused PML4 entry an empty PDPT, supervisor and writable.
 * @return AlreadyMapped if the entry is in use.
 */
PageResult create_top_entry(const PageTableOps& ops, uint64_t pml4_phys,
                            uint64_t virt);

/** @brief Replace a mapping's flags, keeping its frame, accessed and dirty bits. */
PageResult update_flags(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                        uint64_t flags);

/** @brief Resolve any address, through large pages too. @param out Set only on Ok. */
PageResult translate(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                     Translation& out);

/**
 * @brief Map consecutive pages. All or nothing: conflicts are found before any
 * change, and running out of memory undoes the pages already mapped.
 */
PageResult map_range(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                     uint64_t phys, uint64_t length, uint64_t flags);

/** @brief Unmap consecutive pages, or none if any of them cannot be. */
PageResult unmap_range(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                       uint64_t length, bool prune_empty = true);

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_PAGE_TABLE_H */
