/**
 * @file    src/lib/cxx_runtime.cpp
 * @brief   Minimal C++ ABI support: constructors, new/delete, pure virtual.
 * @usage   Required by freestanding C++; constructors run before kernel_main.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/kernel/panic.h>
#include <chicken/memory/early_allocator.h>

using Constructor = void (*)();
extern "C" Constructor __init_array_start[];
extern "C" Constructor __init_array_end[];

/* --- Private Helpers --- */

namespace {

// -fno-exceptions means new cannot throw, and returning null would be
// dereferenced, so running out of memory is fatal.
void* allocate_or_panic(size_t size, size_t alignment = 16) {
    // new must return a unique pointer even for zero bytes.
    void* block = chicken::memory::early_allocate(size != 0 ? size : 1, alignment);
    if (block == nullptr) {
        chicken::kernel::panic_message("operator new: out of early memory");
    }
    return block;
}

} // namespace

/* --- Public API --- */

extern "C" void cxx_run_global_constructors() {
    for (Constructor* entry = __init_array_start; entry != __init_array_end; ++entry) {
        (*entry)();
    }
}

extern "C" void __cxa_pure_virtual() {
    chicken::kernel::panic_message("pure virtual function called");
}

void* operator new(size_t size) { return allocate_or_panic(size); }
void* operator new[](size_t size) { return allocate_or_panic(size); }

// The bump allocator cannot free; v0.2's kernel heap replaces these.
void operator delete(void*) noexcept {}
void operator delete[](void*) noexcept {}
void operator delete(void*, size_t) noexcept {}
void operator delete[](void*, size_t) noexcept {}

// Over-aligned types (alignof > 16); GCC declares std::align_val_t implicitly.
void* operator new(size_t size, std::align_val_t a) { return allocate_or_panic(size, static_cast<size_t>(a)); }
void* operator new[](size_t size, std::align_val_t a) { return allocate_or_panic(size, static_cast<size_t>(a)); }
void operator delete(void*, std::align_val_t) noexcept {}
void operator delete[](void*, std::align_val_t) noexcept {}
void operator delete(void*, size_t, std::align_val_t) noexcept {}
void operator delete[](void*, size_t, std::align_val_t) noexcept {}
