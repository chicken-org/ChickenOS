/**
 * @file    src/kernel/limine_boot.cpp
 * @brief   Limine protocol requests and translation into BootInfo.
 * @usage   The only kernel module that knows about Limine types.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/kernel/boot_info.h>
#include <chicken/lib/string.h>
#include <chicken/memory/memory_map.h>
#include <limine.h>

/* --- Internal Constants --- */

// Never const: the loader writes into these. volatile stops the compiler from
// assuming the values it compiled in are still there.
#define LIMINE_REQUEST __attribute__((used, section(".limine_requests"))) static volatile

__attribute__((used, section(".limine_requests_start"))) static volatile uint64_t
    requests_start[] = LIMINE_REQUESTS_START_MARKER;

// Deliberately 4. From revision 5 the local APIC arrives with LINT0 masked,
// which cuts off the 8259 PIC (timer and keyboard). Raising this needs the APIC
// registers mapped so that LINT0 can be unmasked.
LIMINE_REQUEST uint64_t base_revision[] = LIMINE_BASE_REVISION(4);

LIMINE_REQUEST limine_framebuffer_request framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST_ID, .revision = 0, .response = nullptr};
LIMINE_REQUEST limine_memmap_request memmap_request = {
    .id = LIMINE_MEMMAP_REQUEST_ID, .revision = 0, .response = nullptr};
LIMINE_REQUEST limine_hhdm_request hhdm_request = {
    .id = LIMINE_HHDM_REQUEST_ID, .revision = 0, .response = nullptr};
LIMINE_REQUEST limine_executable_address_request address_request = {
    .id = LIMINE_EXECUTABLE_ADDRESS_REQUEST_ID, .revision = 0, .response = nullptr};
LIMINE_REQUEST limine_bootloader_info_request loader_request = {
    .id = LIMINE_BOOTLOADER_INFO_REQUEST_ID, .revision = 0, .response = nullptr};
LIMINE_REQUEST limine_rsdp_request rsdp_request = {
    .id = LIMINE_RSDP_REQUEST_ID, .revision = 0, .response = nullptr};
LIMINE_REQUEST limine_firmware_type_request firmware_request = {
    .id = LIMINE_FIRMWARE_TYPE_REQUEST_ID, .revision = 0, .response = nullptr};
LIMINE_REQUEST limine_date_at_boot_request date_request = {
    .id = LIMINE_DATE_AT_BOOT_REQUEST_ID, .revision = 0, .response = nullptr};

__attribute__((used, section(".limine_requests_end"))) static volatile uint64_t
    requests_end[] = LIMINE_REQUESTS_END_MARKER;

namespace chicken::kernel {

namespace {

BootInfo info;

/* --- Private Helpers --- */

memory::RegionType region_type(uint64_t type) {
    using memory::RegionType;
    switch (type) {
        case LIMINE_MEMMAP_USABLE: return RegionType::Usable;
        case LIMINE_MEMMAP_ACPI_RECLAIMABLE: return RegionType::AcpiReclaimable;
        case LIMINE_MEMMAP_ACPI_NVS: return RegionType::AcpiNvs;
        case LIMINE_MEMMAP_BAD_MEMORY: return RegionType::BadMemory;
        case LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE: return RegionType::BootloaderReclaimable;
        case LIMINE_MEMMAP_EXECUTABLE_AND_MODULES: return RegionType::ExecutableAndModules;
        case LIMINE_MEMMAP_FRAMEBUFFER: return RegionType::Framebuffer;
        case LIMINE_MEMMAP_RESERVED_MAPPED: return RegionType::ReservedMapped;
        default: return RegionType::Reserved; // unknown types are never used
    }
}

void read_memory_map(const limine_memmap_response& response) {
    memory::memory_map_reset();
    for (uint64_t i = 0; i < response.entry_count; ++i) {
        const limine_memmap_entry* entry = response.entries[i];
        memory::memory_map_add({entry->base, entry->length, region_type(entry->type)});
    }
}

Firmware firmware_kind(uint64_t type) {
    switch (type) {
        case LIMINE_FIRMWARE_TYPE_X86BIOS: return Firmware::Bios;
        case LIMINE_FIRMWARE_TYPE_EFI32: return Firmware::Uefi32;
        case LIMINE_FIRMWARE_TYPE_EFI64: return Firmware::Uefi64;
        default: return Firmware::Unknown;
    }
}

// Takes the first mode that passes validation; others may be unusable.
void read_framebuffer(const limine_framebuffer_response& response) {
    for (uint64_t i = 0; i < response.framebuffer_count; ++i) {
        const limine_framebuffer& fb = *response.framebuffers[i];
        const graphics::FramebufferInfo mode{
            reinterpret_cast<uint64_t>(fb.address), fb.pitch, fb.width, fb.height,
            fb.bpp, fb.memory_model,
            fb.red_mask_size, fb.red_mask_shift,
            fb.green_mask_size, fb.green_mask_shift,
            fb.blue_mask_size, fb.blue_mask_shift};
        if (graphics::framebuffer_is_valid(mode)) {
            info.framebuffer = mode;
            info.has_framebuffer = true;
            return;
        }
    }
}

} // namespace

/* --- Public API --- */

bool boot_read_info(BootInfo& out) {
    if (!LIMINE_BASE_REVISION_SUPPORTED(base_revision)) {
        return false;
    }
    const limine_hhdm_response* hhdm = hhdm_request.response;
    const limine_memmap_response* map = memmap_request.response;
    if (hhdm == nullptr || map == nullptr) {
        return false;
    }
    info.hhdm_offset = hhdm->offset;
    read_memory_map(*map);
    if (const limine_executable_address_response* address = address_request.response) {
        info.kernel_phys_base = address->physical_base;
        info.kernel_virt_base = address->virtual_base;
    }

    if (const limine_framebuffer_response* fb = framebuffer_request.response) {
        read_framebuffer(*fb);
    }
    if (const limine_bootloader_info_response* loader = loader_request.response) {
        str_copy(info.bootloader_name, sizeof(info.bootloader_name), loader->name);
        str_copy(info.bootloader_version, sizeof(info.bootloader_version),
                 loader->version);
    }
    if (const limine_rsdp_response* rsdp = rsdp_request.response) {
        info.rsdp_address = reinterpret_cast<uint64_t>(rsdp->address);
    }
    if (const limine_date_at_boot_response* date = date_request.response) {
        info.boot_time = date->timestamp;
        info.has_boot_time = true;
    }
    if (const limine_firmware_type_response* firmware = firmware_request.response) {
        info.firmware = firmware_kind(firmware->firmware_type);
    }
    arch::cpu_detect(info.cpu);
    out = info;
    return true;
}

void boot_drop_loader_responses() {
    framebuffer_request.response = nullptr;
    memmap_request.response = nullptr;
    hhdm_request.response = nullptr;
    address_request.response = nullptr;
    loader_request.response = nullptr;
    rsdp_request.response = nullptr;
    firmware_request.response = nullptr;
    date_request.response = nullptr;
}

const BootInfo& boot_info() { return info; }

} // namespace chicken::kernel
