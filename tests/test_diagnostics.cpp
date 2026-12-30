/**
 * @file    tests/test_diagnostics.cpp
 * @brief   Tests for font orientation, CPU flags, Esc, line kills, scrollbar and RTC.
 * @usage   Part of `make test`; run from the repository root.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/arch/x86_64/cpuid.h>
#include <chicken/drivers/rtc_decode.h>
#include <chicken/drivers/scancode.h>
#include <chicken/graphics/font.h>
#include <chicken/graphics/scrollbar.h>
#include <chicken/lib/string.h>
#include <chicken/shell/line_buffer.h>

#include <stdio.h>
#include <stdlib.h>

#include "test.h"

using namespace chicken;

namespace {

bool same(const char* a, const char* b) { return strcmp(a, b) == 0; }

/* --- Font --- */

// Ink in the left and right halves of a glyph, with bit 7 as the left edge.
void ink(char c, int& left, int& right) {
    left = right = 0;
    for (int row = 0; row < graphics::FONT_HEIGHT; ++row) {
        const uint8_t bits = graphics::font_glyph(c)[row];
        for (int column = 0; column < 8; ++column) {
            if (bits & (0x80u >> column)) ++(column < 4 ? left : right);
        }
    }
}

void test_font_orientation() {
    const char letters[] = {'F', 'L', 'E'};
    for (const char c : letters) {
        int left, right;
        ink(c, left, right);
        CHECK(left > right); // the stem is on the left
    }
    bool mirrored = true;
    const uint8_t* one = graphics::font_glyph('1');
    for (int row = 0; row < 16; ++row) {
        uint8_t flipped = 0;
        for (int bit = 0; bit < 8; ++bit) flipped |= ((one[row] >> bit) & 1) << (7 - bit);
        mirrored = mirrored && flipped == one[row];
    }
    CHECK(!mirrored); // '1' is asymmetric, so orientation is observable
}

// Reads the vendored BDF independently of the converter and compares.
void test_font_matches_bdf() {
    FILE* file = fopen("third_party/spleen/spleen-8x16.bdf", "r");
    CHECK(file != nullptr);
    if (file == nullptr) return;
    char line[128];
    int code = -1, row = -1, top = 0, x = 0, compared = 0;
    uint8_t cell[16] = {};
    while (fgets(line, sizeof(line), file) != nullptr) {
        int w, h, xoff, yoff;
        if (strncmp(line, "ENCODING ", 9) == 0) {
            code = atoi(line + 9);
        } else if (sscanf(line, "BBX %d %d %d %d", &w, &h, &xoff, &yoff) == 4) {
            top = 12 - (yoff + h); // FONT_ASCENT is 12
            x = xoff;
        } else if (strncmp(line, "BITMAP", 6) == 0) {
            row = 0;
            memset(cell, 0, sizeof(cell));
        } else if (strncmp(line, "ENDCHAR", 7) == 0) {
            if (code >= 32 && code <= 126) {
                CHECK(memcmp(cell, graphics::font_glyph(static_cast<char>(code)), 16) == 0);
                ++compared;
            }
            row = -1;
        } else if (row >= 0 && code >= 32 && code <= 126 && top + row < 16) {
            cell[top + row++] = static_cast<uint8_t>(strtoul(line, nullptr, 16) >> x);
        }
    }
    fclose(file);
    CHECK(compared == 95);
}

/* --- CPU features --- */

uint32_t g_basic, g_extended, g_bits;

arch::CpuidRegisters fake(uint32_t leaf) {
    if (leaf == 0) return {g_basic, 0, 0, 0};
    if (leaf == 0x80000000) return {g_extended, 0, 0, 0};
    CHECK(leaf != 7 || g_basic >= 7);
    CHECK(leaf != 0x80000001 || g_extended >= 0x80000001);
    CHECK(leaf < 0x80000002 || g_extended >= 0x80000004);
    return {0, g_bits, g_bits & ~(1u << 31), g_bits}; // no hypervisor bit
}

void test_cpu_features() {
    arch::CpuInfo cpu;
    char list[128];
    g_basic = 7;
    g_extended = 0x80000001;
    g_bits = 0xFFFFFFFF;
    arch::cpu_identify(fake, cpu);
    arch::cpu_feature_list(cpu.features, list, sizeof(list));
    CHECK(same(list, "PAE MSR TSC APIC x2APIC SSE SSE2 AVX FSGSBASE NX PDPE1GB"));
    char small[8];
    CHECK(arch::cpu_feature_list(cpu.features, small, sizeof(small)) == 7);

    g_basic = 6;
    g_extended = 0x80000000;
    arch::cpu_identify(fake, cpu);
    CHECK(cpu.features.pae && !cpu.features.fsgsbase && !cpu.features.nx &&
          !cpu.features.page_1g);

    g_bits = 0;
    g_basic = 7;
    g_extended = 0x80000001;
    arch::cpu_identify(fake, cpu);
    CHECK(arch::cpu_feature_list(cpu.features, list, sizeof(list)) == 0 && same(list, ""));
}

/* --- Esc --- */

void test_escape_key() {
    ScancodeDecoder decoder{};
    KeyEvent event{};
    CHECK(scancode_decode(&decoder, 0x01, &event) && event.type == KEY_ESC &&
          event.ascii == 0 && event.modifiers == 0);
    CHECK(!scancode_decode(&decoder, 0x81, &event));
    scancode_decode(&decoder, 0x1D, &event);
    scancode_decode(&decoder, 0x2A, &event);
    CHECK(scancode_decode(&decoder, 0x01, &event) &&
          event.modifiers == (KEY_MOD_CTRL | KEY_MOD_SHIFT));
    CHECK(same(key_type_name(KEY_ESC), "KEY_ESC") && same(key_type_name(200), "KEY_?"));
}

/* --- Line kills --- */

bool is(const shell::LineBuffer& line, const char* text, size_t cursor) {
    return same(line.text(), text) && line.cursor() == cursor && line.length() == strlen(text);
}

void test_line_kills() {
    shell::LineBuffer line;
    CHECK(!line.kill_to_start() && !line.kill_to_end() && !line.delete_word_left());
    line.set("echo one  two  ");
    CHECK(line.delete_word_left() && is(line, "echo one  ", 10));
    line.word_left();
    CHECK(line.kill_to_end() && is(line, "echo ", 5));
    line.set("abc def");
    line.word_left();
    CHECK(line.kill_to_start() && is(line, "def", 0) && !line.delete_word_left());
    line.set("  ");
    CHECK(line.delete_word_left() && is(line, "", 0));
    line.set(nullptr);
    CHECK(is(line, "", 0));
}

/* --- Scrollbar --- */

void test_scrollbar() {
    using graphics::scroll_thumb;
    CHECK(scroll_thumb(40, 40, 0, 400).height == 0); // everything fits
    CHECK(scroll_thumb(0, 80, 1, 400).height == 0 && scroll_thumb(40, 80, 1, 0).height == 0);
    CHECK(scroll_thumb(40, 80, 40, 400).y == 0 && scroll_thumb(40, 80, 40, 400).height == 200);
    CHECK(scroll_thumb(40, 80, 20, 400).y == 100);
    CHECK(scroll_thumb(40, 80, 0, 400).y == 200);
    CHECK(scroll_thumb(40, 80, 999, 400).y == 0 && scroll_thumb(40, 80, -5, 400).y == 200);
    CHECK(scroll_thumb(40, 80, 0, 5).height == 5 && scroll_thumb(40, 80, 0, 5).y == 0);
    const graphics::ScrollThumb huge = scroll_thumb(40, 2000000000, 0, 776);
    CHECK(huge.height == graphics::SCROLLBAR_MIN_THUMB && huge.y == 776 - huge.height);
}

/* --- RTC --- */

bool decodes(rtc_raw_t raw, uint32_t year, int month, int day, int hour) {
    utc_time_t t{};
    return rtc_decode(&raw, &t) && t.year == year && t.month == month && t.day == day &&
           t.hour == hour;
}

bool rejects(rtc_raw_t raw) {
    utc_time_t t{};
    return !rtc_decode(&raw, &t);
}

void test_rtc() {
    // second, minute, hour, day, month, year, century, status B
    const rtc_raw_t bcd = {0x59, 0x34, 0x23, 0x29, 0x12, 0x26, 0x20, 0x02};
    CHECK(decodes(bcd, 2026, 12, 29, 23));
    utc_time_t t{};
    CHECK(rtc_decode(&bcd, &t) && t.minute == 34 && t.second == 59);
    CHECK(decodes({1, 2, 13, 29, 12, 26, 20, 0x06}, 2026, 12, 29, 13)); // binary
    CHECK(decodes({0, 0, 0x12, 1, 1, 0x26, 0, 0x00}, 2026, 1, 1, 0));   // 12 AM
    CHECK(decodes({0, 0, 0x92, 1, 1, 0x26, 0, 0x00}, 2026, 1, 1, 12));  // 12 PM
    CHECK(decodes({0, 0, 0x01, 1, 1, 0x26, 0, 0x00}, 2026, 1, 1, 1));   // 1 AM
    CHECK(decodes({0, 0, 0x91, 1, 1, 0x26, 0, 0x00}, 2026, 1, 1, 23));  // 11 PM
    CHECK(decodes({0, 0, 0x8B, 1, 1, 26, 20, 0x04}, 2026, 1, 1, 23));   // binary 12h
    CHECK(decodes({0, 0, 0, 1, 1, 0x26, 0x21, 0x02}, 2126, 1, 1, 0));   // century used
    CHECK(decodes({0, 0, 0, 1, 1, 0x26, 0xFF, 0x02}, 2026, 1, 1, 0));   // garbage
    CHECK(decodes({0, 0, 0, 1, 1, 0x26, 0x19, 0x02}, 2026, 1, 1, 0));   // implausible
    CHECK(decodes({0, 0, 0, 0x29, 2, 0x24, 0, 0x02}, 2024, 2, 29, 0));
    CHECK(rejects({0, 0, 0, 0x29, 2, 0x26, 0, 0x02}));    // not a leap year
    CHECK(rejects({0, 0, 0, 1, 0x13, 0x26, 0, 0x02}));    // month
    CHECK(rejects({0, 0, 0, 0, 1, 0x26, 0, 0x02}));       // day
    CHECK(rejects({0, 0, 0x24, 1, 1, 0x26, 0, 0x02}));    // hour
    CHECK(rejects({0, 0, 0x00, 1, 1, 0x26, 0, 0x00}));    // hour 0 in 12h mode
    CHECK(rejects({0x60, 0, 0, 1, 1, 0x26, 0, 0x02}));    // second
    CHECK(rejects({0x0A, 0, 0, 1, 1, 0x26, 0, 0x02}));    // not BCD
    CHECK(!rtc_decode(nullptr, &t));
}

void test_timestamp_add() {
    int64_t out = 7;
    CHECK(timestamp_add(100, 5, &out) && out == 105);
    CHECK(timestamp_add(INT64_MAX - 1, 1, &out) && out == INT64_MAX);
    CHECK(!timestamp_add(INT64_MAX, 1, &out) && out == INT64_MAX);
    CHECK(!timestamp_add(0, UINT64_MAX, &out));
    CHECK(timestamp_add(INT64_MIN, UINT64_MAX, &out) && out == INT64_MAX);
    CHECK(!timestamp_add(0, 0, nullptr));
}

} // namespace

void test_diagnostics() {
    test_font_orientation();
    test_font_matches_bdf();
    test_cpu_features();
    test_escape_key();
    test_line_kills();
    test_scrollbar();
    test_rtc();
    test_timestamp_add();
}
