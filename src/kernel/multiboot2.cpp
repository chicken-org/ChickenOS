/**
 * @file    src/kernel/multiboot2.cpp
 * @brief   Walks Multiboot2 tags for memory map and framebuffer.
 * @usage   Runs before any memory is allocated.
 *
 * Copyright (c) 2026 ChickenOS Project. All rights reserved.
 */
#include <chicken/kernel/multiboot2.h>
#include <chicken/memory/memory_map.h>

namespace chicken::kernel {

namespace {

/* --- Internal Constants --- */

constexpr uint32_t TAG_END = 0;
constexpr uint32_t TAG_MEMORY_MAP = 6;
constexpr uint32_t TAG_FRAMEBUFFER = 8;

struct Tag {
    uint32_t type;
    uint32_t size;
};

struct MemoryMapTag {
    Tag tag;
    uint32_t entry_size;
    uint32_t entry_version;
};

struct MemoryMapEntry {
    uint64_t base;
    uint64_t length;
    uint32_t type;
    uint32_t reserved;
};

struct __attribute__((packed)) FramebufferTag {
    Tag tag;
    uint64_t address;
    uint32_t pitch, width, height;
    uint8_t bpp, type;
    uint16_t reserved;
    uint8_t red_shift, red_size, green_shift, green_size, blue_shift, blue_size;
};

/* --- Private Helpers --- */

void parse_memory_map(const MemoryMapTag* map) {
    if (map->entry_size < sizeof(MemoryMapEntry)) {
        return;
    }
    const uint64_t end = reinterpret_cast<uint64_t>(map) + map->tag.size;
    // Step by entry_size: newer boot loaders may append fields.
    for (uint64_t at = reinterpret_cast<uint64_t>(map + 1);
         at + map->entry_size <= end; at += map->entry_size) {
        const auto* entry = reinterpret_cast<const MemoryMapEntry*>(at);
        memory::memory_map_add({entry->base, entry->length, entry->type});
    }
}

void parse_framebuffer(const FramebufferTag* tag, BootInfo& out) {
    out.framebuffer = {tag->address, tag->pitch, tag->width, tag->height,
                       tag->bpp, tag->type, tag->red_shift, tag->green_shift,
                       tag->blue_shift};
    out.has_framebuffer = true;
}

} // namespace

/* --- Public API --- */

bool multiboot2_parse(uint32_t magic, uint64_t address, BootInfo& out) {
    out = {};
    if (magic != MULTIBOOT2_BOOT_MAGIC || address == 0 || (address & 7) != 0) {
        return false;
    }
    const uint32_t total_size = *reinterpret_cast<const uint32_t*>(address);
    if (total_size < 16) {
        return false;
    }
    out.info_end = address + total_size;

    // Tags start after the 8-byte header and are padded to 8 bytes.
    uint64_t at = address + 8;
    while (at + sizeof(Tag) <= out.info_end) {
        const auto* tag = reinterpret_cast<const Tag*>(at);
        if (tag->type == TAG_END || tag->size < sizeof(Tag) ||
            tag->size > out.info_end - at) {
            break;
        }
        if (tag->type == TAG_MEMORY_MAP && tag->size >= sizeof(MemoryMapTag)) {
            parse_memory_map(reinterpret_cast<const MemoryMapTag*>(tag));
        } else if (tag->type == TAG_FRAMEBUFFER && tag->size >= sizeof(FramebufferTag)) {
            parse_framebuffer(reinterpret_cast<const FramebufferTag*>(tag), out);
        }
        at += (static_cast<uint64_t>(tag->size) + 7) & ~7ULL;
    }
    return true;
}

} // namespace chicken::kernel
