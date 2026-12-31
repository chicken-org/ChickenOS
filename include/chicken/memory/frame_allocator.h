/**
 * @file    include/chicken/memory/frame_allocator.h
 * @brief   Bitmap allocator for 4 KiB physical frames.
 * @usage   Pure logic over a caller-supplied bitmap; pmm.cpp wraps it.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef CHICKEN_MEMORY_FRAME_ALLOCATOR_H
#define CHICKEN_MEMORY_FRAME_ALLOCATOR_H

#include <chicken/memory/memory_map.h>

namespace chicken::memory {

/** @brief Size of one physical frame. */
constexpr uint64_t FRAME_SIZE = 4096;
/** @brief Frames below this address (1 MiB) are never handed out. */
constexpr uint64_t LOW_MEMORY_LIMIT = 0x100000;

/** @brief Counters of a FrameAllocator. free_frames + used_frames == total_frames. */
struct FrameStats {
    uint64_t total_frames;  /**< Frames tracked, starting at physical 0. */
    uint64_t free_frames;   /**< Available now. */
    uint64_t used_frames;   /**< Allocated, reserved or not RAM. */
    uint64_t usable_frames; /**< Frames the memory map calls Usable. */
    uint64_t bitmap_bytes;  /**< One bit per tracked frame. */
    uint64_t bitmap_phys;   /**< Where the bitmap lives. */
};

/**
 * @brief Frames the bitmap must cover: up to the highest Usable or
 * BootloaderReclaimable page. Reserved and MMIO holes above that are ignored.
 */
uint64_t frames_to_track(const Region* regions, size_t count);

/** @brief @return Bytes holding one bit for each of total_frames. */
uint64_t bitmap_bytes_for(uint64_t total_frames);

/** @brief @return Bytes of whole frames needed to store that bitmap. */
uint64_t bitmap_storage_for(uint64_t total_frames);

/**
 * @brief Choose a physical home for the bitmap: Usable memory at or above
 * 1 MiB, or failing that anywhere above the first frame.
 * @param regions Sanitized map. @param count Entries. @param bytes Size needed.
 * @param out_phys Receives the frame-aligned address.
 * @return false if nothing is large enough.
 */
bool find_bitmap_home(const Region* regions, size_t count, uint64_t bytes,
                      uint64_t& out_phys);

/**
 * @brief Tracks which physical frames are taken; 1 bits are taken.
 *
 * Never touches the frames themselves. Not locked: single core and not for
 * interrupt handlers until spinlocks arrive in v0.3.0.
 */
class FrameAllocator {
public:
    /**
     * @brief Mark everything used, then free only what is safe.
     * @param bitmap       bitmap_bytes_for(total_frames) writable bytes.
     * @param total_frames Frames to track.
     * @param bitmap_phys  Physical address of the bitmap, so it stays reserved.
     * @param regions      Sanitized map. @param count Entries.
     */
    void init(uint8_t* bitmap, uint64_t total_frames, uint64_t bitmap_phys,
              const Region* regions, size_t count);

    /** @brief Take one frame. @param out_phys Its address. @return false if none is free. */
    bool alloc_frame(uint64_t& out_phys);
    /** @brief Return one frame. @return false if unaligned, untracked, protected or already free. */
    bool free_frame(uint64_t phys);
    /** @brief Take count adjacent frames. @return false, changing nothing, if no run is long enough. */
    bool alloc_contiguous(size_t count, uint64_t& out_phys);
    /** @brief Return a run. @return false, changing nothing, unless every frame could be freed. */
    bool free_contiguous(uint64_t phys, size_t count);

    /** @brief Mark every frame the range touches as used. Idempotent. */
    void reserve_range(uint64_t base, uint64_t length);
    /** @brief Free every frame wholly inside the range, except protected ones. Idempotent. */
    void release_range(uint64_t base, uint64_t length);

    /**
     * @brief release_range() for memory that has just become Usable, so it is
     * counted as such. Only for ranges never handed out.
     */
    void reclaim_range(uint64_t base, uint64_t length);

    /** @brief @return true if phys is taken, unaligned or untracked. */
    bool is_allocated(uint64_t phys) const;
    /** @brief @return Current counters. */
    FrameStats stats() const;

private:
    bool used(uint64_t pfn) const;
    bool is_protected(uint64_t pfn) const;
    bool freeable(uint64_t pfn) const;
    void mark_used(uint64_t pfn);
    void mark_free(uint64_t pfn);
    bool find_free(uint64_t from, uint64_t to, uint64_t& pfn) const;

    uint8_t* m_bitmap = nullptr;
    uint64_t m_total = 0;
    uint64_t m_free = 0;
    uint64_t m_usable = 0;
    uint64_t m_bitmap_phys = 0;
    uint64_t m_hint = 0; // where the next single-frame search starts
};

} // namespace chicken::memory

#endif /* CHICKEN_MEMORY_FRAME_ALLOCATOR_H */
