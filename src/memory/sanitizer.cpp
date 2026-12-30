/**
 * @file    src/memory/sanitizer.cpp
 * @brief   Sweep-line memory map sanitizer over page frame numbers.
 * @usage   Needs no allocator or hardware; also exercised by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/sanitizer.h>

namespace chicken::memory {

namespace {

/* --- Internal Constants --- */

constexpr uint64_t PAGE_SIZE = 4096;
/** One past the last page of the 64-bit address space. */
constexpr uint64_t PFN_LIMIT = 1ULL << 52;
constexpr size_t NO_SPAN = SIZE_MAX;

/** An input region in page frames, [start, end). */
struct Span {
    uint64_t start;
    uint64_t end;
    RegionType type;
};

Span spans[MEMORY_MAP_CAPACITY];
uint64_t bounds[2 * MEMORY_MAP_CAPACITY]; // every span contributes two edges

/* --- Private Helpers --- */

/** Higher wins: a page is only as free as its most restrictive claim. */
int priority(RegionType type) {
    switch (type) {
        case RegionType::BadMemory: return 9;
        case RegionType::Reserved: return 8;
        case RegionType::AcpiNvs: return 7;
        case RegionType::ReservedMapped: return 6;
        case RegionType::Framebuffer: return 5;
        case RegionType::ExecutableAndModules: return 4;
        case RegionType::AcpiReclaimable: return 3;
        case RegionType::BootloaderReclaimable: return 2;
        case RegionType::Usable: return 1;
    }
    return 8; // an unknown value is treated like Reserved
}

/** Types the kernel may one day write to must consist of whole pages. */
bool shrinks_inward(RegionType type) {
    return type == RegionType::Usable || type == RegionType::BootloaderReclaimable;
}

/**
 * Convert to page frames. PFN arithmetic cannot wrap: even the last byte of the
 * address space maps to an exclusive end of 2^52.
 */
bool to_span(const Region& region, Span& out) {
    const uint64_t room = UINT64_MAX - region.base;
    const uint64_t length = region.length < room ? region.length : room;
    if (length == 0) {
        // Only a claim on the very last byte clamps to nothing. A protective one
        // still taints the last page.
        if (region.length == 0 || shrinks_inward(region.type)) {
            return false;
        }
        out = {PFN_LIMIT - 1, PFN_LIMIT, region.type};
        return true;
    }
    const uint64_t end = region.base + length;
    if (shrinks_inward(region.type)) {
        // Round inward: a partly covered page is not ours to hand out.
        out = {region.base == 0 ? 0 : (region.base - 1) / PAGE_SIZE + 1,
               end / PAGE_SIZE, region.type};
    } else {
        // Round outward: one protected byte taints its whole page.
        out = {region.base / PAGE_SIZE, (end - 1) / PAGE_SIZE + 1, region.type};
    }
    return out.start < out.end;
}

/** Sort and deduplicate the boundaries. Insertion sort: at most 512 values. */
size_t sort_unique(uint64_t* values, size_t count) {
    for (size_t i = 1; i < count; ++i) {
        const uint64_t current = values[i];
        size_t j = i;
        for (; j > 0 && values[j - 1] > current; --j) {
            values[j] = values[j - 1];
        }
        values[j] = current;
    }
    size_t unique = 0;
    for (size_t i = 0; i < count; ++i) {
        if (unique == 0 || values[unique - 1] != values[i]) {
            values[unique++] = values[i];
        }
    }
    return unique;
}

/**
 * Pick the span that decides [low, high). No boundary falls inside, so a span
 * covers either all of it or none of it.
 * @param previous Winner of the preceding interval; kept on equal priority so
 *                 that merged_count only counts joins of different inputs.
 */
size_t winner(uint64_t low, uint64_t high, size_t span_count, size_t previous,
              size_t& covering) {
    size_t best = NO_SPAN;
    covering = 0;
    for (size_t i = 0; i < span_count; ++i) {
        if (spans[i].start > low || spans[i].end < high) {
            continue;
        }
        ++covering;
        if (best == NO_SPAN || priority(spans[i].type) > priority(spans[best].type) ||
            (i == previous && priority(spans[i].type) == priority(spans[best].type))) {
            best = i;
        }
    }
    return best;
}

Region to_region(uint64_t start, uint64_t end, RegionType type) {
    const uint64_t base = start * PAGE_SIZE;
    // 2^52 pages is 2^64 bytes, which would wrap to zero: clamp instead.
    const uint64_t length =
        end == PFN_LIMIT ? UINT64_MAX - base : (end - start) * PAGE_SIZE;
    return {base, length, type};
}

} // namespace

/* --- Public API --- */

size_t sanitize_regions(const Region* in, size_t in_count, Region* out,
                        size_t out_cap, SanitizeStats& stats) {
    stats = {};
    stats.raw_count = in_count;
    if (in_count > MEMORY_MAP_CAPACITY) {
        stats.dropped_count = in_count - MEMORY_MAP_CAPACITY;
        in_count = MEMORY_MAP_CAPACITY;
    }

    // Everything is read into spans first, which is why out may alias in.
    size_t span_count = 0;
    size_t bound_count = 0;
    for (size_t i = 0; i < in_count; ++i) {
        Span span{};
        if (to_span(in[i], span)) {
            spans[span_count++] = span;
            bounds[bound_count++] = span.start;
            bounds[bound_count++] = span.end;
        }
    }
    bound_count = sort_unique(bounds, bound_count);

    size_t count = 0;
    // The open output region. It is tracked even when out is full, so that
    // dropped_count counts regions and not the pieces they were built from.
    bool open = false;
    bool stored = false;
    uint64_t start = 0;
    uint64_t end = 0;
    RegionType type = RegionType::Reserved;
    size_t previous = NO_SPAN;

    for (size_t i = 0; i + 1 < bound_count; ++i) {
        const uint64_t low = bounds[i];
        const uint64_t high = bounds[i + 1];
        size_t covering = 0;
        const size_t best = winner(low, high, span_count, previous, covering);
        if (best == NO_SPAN) {
            previous = NO_SPAN;
            continue; // a hole in the map
        }
        if (covering > 1) {
            ++stats.overlaps_resolved;
        }
        if (open && end == low && type == spans[best].type) {
            if (best != previous) {
                ++stats.merged_count;
            }
        } else {
            open = true;
            start = low;
            type = spans[best].type;
            stored = count < out_cap;
            if (stored) {
                ++count;
            } else {
                ++stats.dropped_count;
            }
        }
        end = high;
        previous = best;
        if (stored) {
            out[count - 1] = to_region(start, end, type);
        }
    }
    stats.final_count = count;
    return count;
}

bool regions_are_sanitized(const Region* regions, size_t count) {
    uint64_t previous_end = 0;
    for (size_t i = 0; i < count; ++i) {
        const Region& r = regions[i];
        if (r.length == 0 || r.base % PAGE_SIZE != 0 || r.base < previous_end ||
            r.length > UINT64_MAX - r.base) {
            return false;
        }
        previous_end = r.base + r.length;
        if (previous_end % PAGE_SIZE != 0 && previous_end != UINT64_MAX) {
            return false;
        }
    }
    return true;
}

} // namespace chicken::memory
