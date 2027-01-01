/**
 * @file    src/memory/page_table.cpp
 * @brief   4-level page table walking, mapping and unmapping.
 * @usage   No globals or privileged instructions; exercised by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/page_table.h>

namespace chicken::memory {

namespace {

/* --- Internal Constants --- */

constexpr int LEVELS = 4; // 0 = PML4, 3 = PT
constexpr int LEAF = LEVELS - 1;
/** Bits a caller may choose for a 4 KiB page. */
constexpr uint64_t SETTABLE =
    PAGE_WRITABLE | PAGE_USER | PAGE_WRITE_THROUGH | PAGE_CACHE_DISABLE |
    PAGE_ACCESSED | PAGE_DIRTY | PAGE_GLOBAL | PAGE_NO_EXECUTE;
/** Where a 4 KiB entry keeps PAT. */
constexpr uint64_t PTE_PAT = 1ull << 7;
/** Permissions every level must grant before the CPU allows them. */
constexpr uint64_t INHERITED = PAGE_WRITABLE | PAGE_USER;

/** The path to a 4 KiB entry. */
struct Walk {
    uint64_t table[LEVELS];  /**< Physical address of each table. */
    uint64_t* entry[LEVELS]; /**< Entry used in each table. */
};

/* --- Private Helpers --- */

/** The caller's flags as the bits of a 4 KiB entry. */
uint64_t leaf_bits(uint64_t flags) {
    return (flags & SETTABLE) | ((flags & PAGE_PAT) != 0 ? PTE_PAT : 0);
}

void flush(const PageTableOps& ops, uint64_t virt) {
    if (ops.flush != nullptr) {
        ops.flush(ops.context, virt);
    }
}

bool valid_table(uint64_t phys) {
    // Frame 0 is never a table here, which catches uninitialised values.
    return phys != 0 && (phys & ~PAGE_ADDR_MASK) == 0;
}

uint64_t* table_at(const PageTableOps& ops, uint64_t phys) {
    return static_cast<uint64_t*>(ops.phys_to_virt(ops.context, phys));
}

size_t index_at(const PageIndices& indices, int level) {
    const size_t all[LEVELS] = {indices.pml4, indices.pdpt, indices.pd, indices.pt};
    return all[level];
}

/** Checks shared by every call that needs a page-aligned address. */
PageResult check(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt) {
    if (ops.phys_to_virt == nullptr) {
        return PageResult::NullCallback;
    }
    if (!valid_table(pml4_phys)) {
        return PageResult::InvalidPhys;
    }
    if (!is_canonical(virt)) {
        return PageResult::NonCanonical;
    }
    return virt % PAGE_SIZE == 0 ? PageResult::Ok : PageResult::Unaligned;
}

/** Follow existing tables down to the PT entry, which may be empty. */
PageResult find_leaf(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                     Walk& walk) {
    const PageIndices indices = page_indices(virt);
    uint64_t phys = pml4_phys;
    for (int level = 0; level < LEVELS; ++level) {
        uint64_t* table = table_at(ops, phys);
        if (table == nullptr) {
            return PageResult::InvalidPhys;
        }
        walk.table[level] = phys;
        walk.entry[level] = &table[index_at(indices, level)];
        if (level == LEAF) {
            break;
        }
        const uint64_t entry = *walk.entry[level];
        if ((entry & PAGE_PRESENT) == 0) {
            return PageResult::NotMapped;
        }
        // A large page ends the walk early; splitting one is not supported.
        if ((entry & PAGE_HUGE) != 0) {
            return PageResult::HugePageConflict;
        }
        phys = entry & PAGE_ADDR_MASK;
    }
    return PageResult::Ok;
}

/** find_leaf() plus "and something is mapped there". */
PageResult find_mapped(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                       Walk& walk) {
    const PageResult result = find_leaf(ops, pml4_phys, virt, walk);
    if (result != PageResult::Ok) {
        return result;
    }
    return (*walk.entry[LEAF] & PAGE_PRESENT) != 0 ? PageResult::Ok
                                                   : PageResult::NotMapped;
}

bool table_is_empty(const PageTableOps& ops, uint64_t phys) {
    const uint64_t* table = table_at(ops, phys);
    if (table == nullptr) {
        return false;
    }
    for (size_t i = 0; i < PAGE_TABLE_ENTRIES; ++i) {
        // Non-zero but absent entries may carry software data: keep them.
        if (table[i] != 0) {
            return false;
        }
    }
    return true;
}

/** Unlink and free the tables this call created, deepest first. */
void roll_back(const PageTableOps& ops, uint64_t* const* parents, int created) {
    // Without free_table, leaving them linked and empty beats leaking them.
    if (ops.free_table == nullptr) {
        return;
    }
    while (created-- > 0) {
        const uint64_t child = *parents[created] & PAGE_ADDR_MASK;
        *parents[created] = 0;
        ops.free_table(ops.context, child);
    }
}

/** Validate a multi-page request; nothing here may overflow. */
PageResult check_range(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                       uint64_t length) {
    const PageResult result = check(ops, pml4_phys, virt);
    if (result != PageResult::Ok) {
        return result;
    }
    if (length % PAGE_SIZE != 0) {
        return PageResult::Unaligned;
    }
    if (length == 0 || length - PAGE_SIZE > UINT64_MAX - virt) {
        return PageResult::InvalidRange;
    }
    // Both ends canonical and in the same half, so the hole is not crossed.
    const uint64_t last = virt + (length - PAGE_SIZE);
    return is_canonical(last) && (last >> 63) == (virt >> 63)
               ? PageResult::Ok
               : PageResult::NonCanonical;
}

} // namespace

/* --- Public API --- */

bool is_canonical(uint64_t virt) {
    // 48-bit addresses are sign-extended: bits 63:47 copy bit 47.
    const uint64_t top = virt >> 47;
    return top == 0 || top == 0x1FFFF;
}

PageIndices page_indices(uint64_t virt) {
    constexpr uint64_t MASK = PAGE_TABLE_ENTRIES - 1;
    return {static_cast<size_t>((virt >> 39) & MASK),
            static_cast<size_t>((virt >> 30) & MASK),
            static_cast<size_t>((virt >> 21) & MASK),
            static_cast<size_t>((virt >> 12) & MASK)};
}

PageResult map_page(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                    uint64_t phys, uint64_t flags) {
    if (ops.alloc_table == nullptr) {
        return PageResult::NullCallback;
    }
    const PageResult checked = check(ops, pml4_phys, virt);
    if (checked != PageResult::Ok) {
        return checked;
    }
    if (phys % PAGE_SIZE != 0) {
        return PageResult::Unaligned;
    }
    if ((phys & ~PAGE_ADDR_MASK) != 0) {
        return PageResult::InvalidPhys;
    }

    const PageIndices indices = page_indices(virt);
    uint64_t* parents[LEAF] = {};
    uint64_t* created[LEAF] = {};
    int created_count = 0;
    uint64_t table_phys = pml4_phys;

    for (int level = 0; level < LEAF; ++level) {
        uint64_t* table = table_at(ops, table_phys);
        if (table == nullptr) {
            roll_back(ops, created, created_count);
            return PageResult::InvalidPhys;
        }
        uint64_t* entry = &table[index_at(indices, level)];
        if ((*entry & PAGE_PRESENT) == 0) {
            uint64_t child = 0;
            if (!ops.alloc_table(ops.context, child)) {
                roll_back(ops, created, created_count);
                return PageResult::OutOfMemory;
            }
            if (!valid_table(child)) {
                roll_back(ops, created, created_count);
                return PageResult::InvalidPhys;
            }
            *entry = child | PAGE_PRESENT | (flags & INHERITED);
            created[created_count++] = entry;
        } else if ((*entry & PAGE_HUGE) != 0) {
            return PageResult::HugePageConflict; // nothing was created above one
        }
        parents[level] = entry;
        table_phys = *entry & PAGE_ADDR_MASK;
    }

    uint64_t* table = table_at(ops, table_phys);
    if (table == nullptr) {
        roll_back(ops, created, created_count);
        return PageResult::InvalidPhys;
    }
    uint64_t* leaf = &table[indices.pt];
    if ((*leaf & PAGE_PRESENT) != 0) {
        return PageResult::AlreadyMapped;
    }
    // Widen the existing path only now that the mapping is certain. The CPU
    // ANDs write and user over all levels, so a strict parent would win; the
    // leaf still restricts its neighbours.
    for (uint64_t* parent : parents) {
        *parent |= flags & INHERITED;
    }
    *leaf = phys | leaf_bits(flags) | PAGE_PRESENT;
    return PageResult::Ok;
}

PageResult unmap_page(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                      uint64_t& out_phys, bool prune_empty, bool keep_pdpt) {
    PageResult result = check(ops, pml4_phys, virt);
    Walk walk{};
    if (result == PageResult::Ok) {
        result = find_mapped(ops, pml4_phys, virt, walk);
    }
    if (result != PageResult::Ok) {
        return result;
    }
    out_phys = *walk.entry[LEAF] & PAGE_ADDR_MASK;
    *walk.entry[LEAF] = 0;
    flush(ops, virt);

    if (prune_empty && ops.free_table != nullptr) {
        // Bottom up, stopping at the first table still in use. The PML4 stays.
        for (int level = LEAF; level > (keep_pdpt ? 1 : 0); --level) {
            if (!table_is_empty(ops, walk.table[level])) {
                break;
            }
            *walk.entry[level - 1] = 0; // unlink before the frame is reused
            flush(ops, virt);           // the CPU caches upper entries too
            ops.free_table(ops.context, walk.table[level]);
        }
    }
    return PageResult::Ok;
}

PageResult create_top_entry(const PageTableOps& ops, uint64_t pml4_phys,
                            uint64_t virt) {
    if (ops.alloc_table == nullptr) {
        return PageResult::NullCallback;
    }
    const PageResult checked = check(ops, pml4_phys, virt);
    if (checked != PageResult::Ok) {
        return checked;
    }
    uint64_t* table = table_at(ops, pml4_phys);
    if (table == nullptr) {
        return PageResult::InvalidPhys;
    }
    uint64_t* entry = &table[page_indices(virt).pml4];
    if (*entry != 0) {
        return PageResult::AlreadyMapped;
    }
    uint64_t child = 0;
    if (!ops.alloc_table(ops.context, child)) {
        return PageResult::OutOfMemory;
    }
    if (!valid_table(child)) {
        return PageResult::InvalidPhys;
    }
    *entry = child | PAGE_PRESENT | PAGE_WRITABLE;
    return PageResult::Ok;
}

PageResult update_flags(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                        uint64_t flags) {
    PageResult result = check(ops, pml4_phys, virt);
    Walk walk{};
    if (result == PageResult::Ok) {
        result = find_mapped(ops, pml4_phys, virt, walk);
    }
    if (result != PageResult::Ok) {
        return result;
    }
    for (int level = 0; level < LEAF; ++level) {
        *walk.entry[level] |= flags & INHERITED;
    }
    // PAT is not kept: it is one of the three caching bits and follows flags.
    const uint64_t kept = PAGE_ADDR_MASK | PAGE_ACCESSED | PAGE_DIRTY;
    *walk.entry[LEAF] =
        (*walk.entry[LEAF] & kept) | leaf_bits(flags) | PAGE_PRESENT;
    flush(ops, virt);
    return PageResult::Ok;
}

PageResult translate(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                     Translation& out) {
    if (ops.phys_to_virt == nullptr) {
        return PageResult::NullCallback;
    }
    if (!valid_table(pml4_phys)) {
        return PageResult::InvalidPhys;
    }
    if (!is_canonical(virt)) {
        return PageResult::NonCanonical;
    }

    const PageIndices indices = page_indices(virt);
    uint64_t table_phys = pml4_phys;
    uint64_t allowed = INHERITED; // ANDed down the levels
    uint64_t no_execute = 0;      // ORed down the levels
    for (int level = 0; level < LEVELS; ++level) {
        const uint64_t* table = table_at(ops, table_phys);
        if (table == nullptr) {
            return PageResult::InvalidPhys;
        }
        const uint64_t entry = table[index_at(indices, level)];
        if ((entry & PAGE_PRESENT) == 0) {
            return PageResult::NotMapped;
        }
        allowed &= entry;
        no_execute |= entry & PAGE_NO_EXECUTE;

        const bool large = level != LEAF && (entry & PAGE_HUGE) != 0;
        if (large && level == 0) {
            return PageResult::HugePageConflict; // reserved bit in a PML4 entry
        }
        if (level == LEAF || large) {
            const uint64_t size = level == LEAF ? PAGE_SIZE
                                  : level == 2  ? PAGE_SIZE_2M
                                                : PAGE_SIZE_1G;
            const uint64_t mask = level == LEAF ? PAGE_ADDR_MASK
                                  : level == 2  ? PAGE_ADDR_MASK_2M
                                                : PAGE_ADDR_MASK_1G;
            const uint64_t own = PAGE_WRITE_THROUGH | PAGE_CACHE_DISABLE |
                                 PAGE_ACCESSED | PAGE_DIRTY | PAGE_GLOBAL;
            out.phys = (entry & mask) + (virt & (size - 1));
            out.flags = PAGE_PRESENT | allowed | no_execute | (entry & own) |
                        (large ? PAGE_HUGE : 0) |
                        (!large && (entry & PTE_PAT) != 0 ? PAGE_PAT : 0);
            out.page_size = size;
            return PageResult::Ok;
        }
        table_phys = entry & PAGE_ADDR_MASK;
    }
    return PageResult::NotMapped; // not reached: the leaf level returns above
}

PageResult map_range(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                     uint64_t phys, uint64_t length, uint64_t flags) {
    if (ops.alloc_table == nullptr) {
        return PageResult::NullCallback;
    }
    const PageResult checked = check_range(ops, pml4_phys, virt, length);
    if (checked != PageResult::Ok) {
        return checked;
    }
    if (phys % PAGE_SIZE != 0) {
        return PageResult::Unaligned;
    }
    const uint64_t last_offset = length - PAGE_SIZE;
    if (phys > PAGE_ADDR_MASK || last_offset > PAGE_ADDR_MASK - phys) {
        return PageResult::InvalidPhys;
    }
    // Look for conflicts first, so that they leave the tables untouched.
    for (uint64_t offset = 0; offset < length; offset += PAGE_SIZE) {
        Walk walk{};
        const PageResult found = find_mapped(ops, pml4_phys, virt + offset, walk);
        if (found == PageResult::Ok) {
            return PageResult::AlreadyMapped;
        }
        if (found != PageResult::NotMapped) {
            return found;
        }
    }
    for (uint64_t offset = 0; offset < length; offset += PAGE_SIZE) {
        const PageResult result =
            map_page(ops, pml4_phys, virt + offset, phys + offset, flags);
        if (result != PageResult::Ok) {
            while (offset != 0) {
                offset -= PAGE_SIZE;
                uint64_t unused = 0;
                unmap_page(ops, pml4_phys, virt + offset, unused);
            }
            return result;
        }
    }
    return PageResult::Ok;
}

PageResult unmap_range(const PageTableOps& ops, uint64_t pml4_phys, uint64_t virt,
                       uint64_t length, bool prune_empty) {
    const PageResult checked = check_range(ops, pml4_phys, virt, length);
    if (checked != PageResult::Ok) {
        return checked;
    }
    for (uint64_t offset = 0; offset < length; offset += PAGE_SIZE) {
        Walk walk{};
        const PageResult found = find_mapped(ops, pml4_phys, virt + offset, walk);
        if (found != PageResult::Ok) {
            return found;
        }
    }
    for (uint64_t offset = 0; offset < length; offset += PAGE_SIZE) {
        uint64_t unused = 0;
        const PageResult result =
            unmap_page(ops, pml4_phys, virt + offset, unused, prune_empty);
        if (result != PageResult::Ok) {
            return result;
        }
    }
    return PageResult::Ok;
}

} // namespace chicken::memory
