/**
 * @file    src/memory/reclaim.cpp
 * @brief   Selects the bootloader memory that is safe to give away.
 * @usage   No hardware or globals; also exercised by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/memory/frame_allocator.h>
#include <chicken/memory/reclaim.h>

namespace chicken::memory {

namespace {

/* --- Private Helpers --- */

/** The whole pages at or above 1 MiB inside a reclaimable region, else empty. */
PhysRange freeable_part(const Region& r) {
    if (r.type != RegionType::BootloaderReclaimable) {
        return {0, 0};
    }
    const uint64_t end =
        r.length > UINT64_MAX - r.base ? UINT64_MAX : r.base + r.length;
    uint64_t first = r.base > LOW_MEMORY_LIMIT ? r.base : LOW_MEMORY_LIMIT;
    if (first % FRAME_SIZE != 0) {
        // A region starting in the last partial page has nothing to give.
        if (first > UINT64_MAX - FRAME_SIZE) {
            return {0, 0};
        }
        first += FRAME_SIZE - first % FRAME_SIZE;
    }
    const uint64_t last = end - end % FRAME_SIZE;
    return last > first ? PhysRange{first, last - first} : PhysRange{0, 0};
}

bool overlaps(const PhysRange& a, const PhysRange& b) {
    // Compared by last byte, which cannot overflow the way an end can.
    if (a.length == 0 || b.length == 0) {
        return false;
    }
    const auto last = [](const PhysRange& r) {
        return r.length - 1 > UINT64_MAX - r.base ? UINT64_MAX
                                                  : r.base + (r.length - 1);
    };
    return a.base <= last(b) && b.base <= last(a);
}

/** Append, joining a touching region of the same type. */
void append(Region* out, size_t& count, const Region& region) {
    if (region.length == 0) {
        return;
    }
    if (count > 0 && out[count - 1].type == region.type &&
        out[count - 1].base + out[count - 1].length == region.base) {
        out[count - 1].length += region.length;
        return;
    }
    out[count++] = region;
}

} // namespace

/* --- Public API --- */

size_t plan_reclaim(const Region* in, size_t count, const PhysRange* needed,
                    size_t needed_count, Region* out, size_t capacity,
                    PhysRange* released, size_t& released_count,
                    ReclaimStats& stats) {
    stats = {};
    released_count = 0;
    size_t written = 0;
    for (size_t i = 0; i < count; ++i) {
        const Region& r = in[i];
        const PhysRange part = freeable_part(r);
        if (part.length == 0) {
            append(out, written, r);
            continue;
        }
        bool keep = false;
        for (size_t n = 0; n < needed_count; ++n) {
            keep = keep || overlaps(part, needed[n]);
        }
        const uint64_t part_end = part.base + part.length;
        const uint64_t end = r.base + r.length;
        const size_t pieces = 1 + (part.base > r.base) + (end > part_end);
        // Leave one slot for every region still to come.
        keep = keep || written + pieces + (count - i - 1) > capacity;
        if (keep) {
            ++stats.kept_regions;
            append(out, written, r);
            continue;
        }
        append(out, written, {r.base, part.base - r.base, r.type});
        append(out, written, {part.base, part.length, RegionType::Usable});
        append(out, written, {part_end, end - part_end, r.type});
        released[released_count++] = part;
        stats.bytes += part.length;
    }
    return written;
}

uint64_t reclaimable_bytes(const Region* regions, size_t count) {
    uint64_t total = 0;
    for (size_t i = 0; i < count; ++i) {
        total += freeable_part(regions[i]).length;
    }
    return total;
}

} // namespace chicken::memory
