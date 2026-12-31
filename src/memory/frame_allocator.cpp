/**
 * @file    src/memory/frame_allocator.cpp
 * @brief   Bitmap frame allocator and bitmap placement.
 * @usage   No hardware, HHDM or globals; also exercised by host tests.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/lib/string.h>
#include <chicken/memory/frame_allocator.h>

namespace chicken::memory {

namespace {

/* --- Internal Constants --- */

constexpr uint64_t BITS = 8;
constexpr uint8_t FULL_BYTE = 0xFF;
constexpr uint64_t LOW_FRAMES = LOW_MEMORY_LIMIT / FRAME_SIZE;

/** A half-open run of page frame numbers. */
struct PfnRange {
    uint64_t first;
    uint64_t end;
};

/* --- Private Helpers --- */

/** Frames lying wholly inside [base, base + length): safe to give away. */
PfnRange inner_frames(uint64_t base, uint64_t length) {
    // Clamp instead of wrapping when the range reaches past the address space.
    const uint64_t end = length > UINT64_MAX - base ? UINT64_MAX : base + length;
    const uint64_t first = base / FRAME_SIZE + (base % FRAME_SIZE != 0);
    const uint64_t last = end / FRAME_SIZE;
    return {first, last > first ? last : first};
}

/** Every frame the range touches: what must be kept. */
PfnRange outer_frames(uint64_t base, uint64_t length) {
    if (length == 0) {
        return {0, 0};
    }
    // Work with the last byte, which cannot overflow the way an end can.
    const uint64_t last =
        length - 1 > UINT64_MAX - base ? UINT64_MAX : base + (length - 1);
    return {base / FRAME_SIZE, last / FRAME_SIZE + 1};
}

} // namespace

/* --- Public API --- */

uint64_t frames_to_track(const Region* regions, size_t count) {
    uint64_t total = 0;
    for (size_t i = 0; i < count; ++i) {
        const Region& r = regions[i];
        if (r.type != RegionType::Usable &&
            r.type != RegionType::BootloaderReclaimable) {
            continue;
        }
        const PfnRange frames = inner_frames(r.base, r.length);
        if (frames.end > frames.first && frames.end > total) {
            total = frames.end;
        }
    }
    return total;
}

uint64_t bitmap_bytes_for(uint64_t total_frames) {
    // Not (total + 7) / 8, which wraps for absurd totals.
    return total_frames / BITS + (total_frames % BITS != 0);
}

uint64_t bitmap_storage_for(uint64_t total_frames) {
    const uint64_t bytes = bitmap_bytes_for(total_frames);
    // bytes is at most 2^61, so rounding up cannot wrap.
    return (bytes / FRAME_SIZE + (bytes % FRAME_SIZE != 0)) * FRAME_SIZE;
}

bool find_bitmap_home(const Region* regions, size_t count, uint64_t bytes,
                      uint64_t& out_phys) {
    const uint64_t floors[] = {LOW_MEMORY_LIMIT, FRAME_SIZE};
    for (const uint64_t floor : floors) {
        for (size_t i = 0; i < count; ++i) {
            if (regions[i].type != RegionType::Usable) {
                continue;
            }
            const PfnRange frames = inner_frames(regions[i].base, regions[i].length);
            const uint64_t first =
                frames.first > floor / FRAME_SIZE ? frames.first : floor / FRAME_SIZE;
            if (bytes != 0 && frames.end > first &&
                (frames.end - first) >= bytes / FRAME_SIZE + (bytes % FRAME_SIZE != 0)) {
                out_phys = first * FRAME_SIZE;
                return true;
            }
        }
    }
    return false;
}

void FrameAllocator::init(uint8_t* bitmap, uint64_t total_frames,
                          uint64_t bitmap_phys, const Region* regions, size_t count) {
    m_bitmap = bitmap;
    m_total = bitmap != nullptr ? total_frames : 0;
    m_bitmap_phys = bitmap_phys;
    m_free = 0;
    m_usable = 0;
    m_hint = 0;

    // Whitelist: every frame starts used, so gaps, firmware regions, unknown
    // memory and the spare bits of the last byte are safe without listing them.
    if (m_total != 0) {
        memset(m_bitmap, FULL_BYTE, bitmap_bytes_for(m_total));
    }
    for (size_t i = 0; i < count; ++i) {
        if (regions[i].type != RegionType::Usable) {
            continue;
        }
        const PfnRange frames = inner_frames(regions[i].base, regions[i].length);
        for (uint64_t pfn = frames.first; pfn < frames.end && pfn < m_total; ++pfn) {
            ++m_usable;
            // Below 1 MiB stays used: physical 0, BIOS data, VGA, and room for
            // real-mode trampolines. The bitmap must not hand out itself.
            if (!is_protected(pfn) && used(pfn)) {
                mark_free(pfn);
            }
        }
    }
}

bool FrameAllocator::alloc_frame(uint64_t& out_phys) {
    uint64_t pfn = 0;
    // From the hint to the end, then wrap round to what lies before it.
    if (m_free == 0 ||
        (!find_free(m_hint, m_total, pfn) && !find_free(0, m_hint, pfn))) {
        return false;
    }
    mark_used(pfn);
    m_hint = pfn + 1 < m_total ? pfn + 1 : 0;
    out_phys = pfn * FRAME_SIZE;
    return true;
}

bool FrameAllocator::free_frame(uint64_t phys) {
    return free_contiguous(phys, 1);
}

bool FrameAllocator::alloc_contiguous(size_t count, uint64_t& out_phys) {
    if (count == 0 || count > m_free) {
        return false;
    }
    uint64_t run = 0;
    for (uint64_t pfn = 0; pfn < m_total; ++pfn) {
        if (pfn % BITS == 0 && m_bitmap[pfn / BITS] == FULL_BYTE) {
            run = 0;
            pfn += BITS - 1; // the loop adds the last one
            continue;
        }
        run = used(pfn) ? 0 : run + 1;
        if (run == count) {
            const uint64_t first = pfn + 1 - run;
            for (uint64_t taken = first; taken <= pfn; ++taken) {
                mark_used(taken);
            }
            out_phys = first * FRAME_SIZE;
            return true;
        }
    }
    return false;
}

bool FrameAllocator::free_contiguous(uint64_t phys, size_t count) {
    const uint64_t first = phys / FRAME_SIZE;
    // Compare count with the room left, so first + count is never computed early.
    if (phys % FRAME_SIZE != 0 || count == 0 || first >= m_total ||
        count > m_total - first) {
        return false;
    }
    // Check the whole run before touching it: a bad call must change nothing.
    for (uint64_t pfn = first; pfn < first + count; ++pfn) {
        if (!freeable(pfn)) {
            return false;
        }
    }
    for (uint64_t pfn = first; pfn < first + count; ++pfn) {
        mark_free(pfn);
    }
    if (first < m_hint) {
        m_hint = first;
    }
    return true;
}

void FrameAllocator::reserve_range(uint64_t base, uint64_t length) {
    const PfnRange frames = outer_frames(base, length);
    for (uint64_t pfn = frames.first; pfn < frames.end && pfn < m_total; ++pfn) {
        if (!used(pfn)) { // count only real changes, so repeats are harmless
            mark_used(pfn);
        }
    }
}

void FrameAllocator::release_range(uint64_t base, uint64_t length) {
    const PfnRange frames = inner_frames(base, length);
    for (uint64_t pfn = frames.first; pfn < frames.end && pfn < m_total; ++pfn) {
        if (freeable(pfn)) {
            mark_free(pfn);
            if (pfn < m_hint) {
                m_hint = pfn;
            }
        }
    }
}

void FrameAllocator::reclaim_range(uint64_t base, uint64_t length) {
    const uint64_t before = m_free;
    release_range(base, length);
    m_usable += m_free - before;
}

bool FrameAllocator::is_allocated(uint64_t phys) const {
    const uint64_t pfn = phys / FRAME_SIZE;
    return phys % FRAME_SIZE != 0 || pfn >= m_total || used(pfn);
}

FrameStats FrameAllocator::stats() const {
    return {m_total,  m_free, m_total - m_free, m_usable, bitmap_bytes_for(m_total),
            m_bitmap_phys};
}

/* --- Private Helpers --- */

bool FrameAllocator::used(uint64_t pfn) const {
    return (m_bitmap[pfn / BITS] >> (pfn % BITS)) & 1u;
}

// Frames that must survive even a careless release, such as reclaiming a
// bootloader region that starts at physical 0.
bool FrameAllocator::is_protected(uint64_t pfn) const {
    const uint64_t bitmap_first = m_bitmap_phys / FRAME_SIZE;
    return pfn < LOW_FRAMES ||
           (pfn >= bitmap_first &&
            pfn - bitmap_first < bitmap_storage_for(m_total) / FRAME_SIZE);
}

bool FrameAllocator::freeable(uint64_t pfn) const {
    return used(pfn) && !is_protected(pfn);
}

void FrameAllocator::mark_used(uint64_t pfn) {
    m_bitmap[pfn / BITS] |= static_cast<uint8_t>(1u << (pfn % BITS));
    --m_free;
}

void FrameAllocator::mark_free(uint64_t pfn) {
    m_bitmap[pfn / BITS] &= static_cast<uint8_t>(~(1u << (pfn % BITS)));
    ++m_free;
}

bool FrameAllocator::find_free(uint64_t from, uint64_t to, uint64_t& pfn) const {
    for (uint64_t at = from; at < to;) {
        if (at % BITS == 0 && m_bitmap[at / BITS] == FULL_BYTE) {
            at += BITS; // skip eight taken frames at once
        } else if (used(at)) {
            ++at;
        } else {
            pfn = at;
            return true;
        }
    }
    return false;
}

} // namespace chicken::memory
