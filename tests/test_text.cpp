/**
 * @file    tests/test_text.cpp
 * @brief   Tests for bounded strings, formatting, dates, word jumps and the font.
 * @usage   Part of `make test`.
 *
 * Copyright (c) 2026 ChickenOS Project.
 * SPDX-License-Identifier: Apache-2.0
 */
#include <chicken/graphics/font.h>
#include <chicken/lib/calendar.h>
#include <chicken/lib/human.h>
#include <chicken/lib/string.h>
#include <chicken/shell/line_buffer.h>

#include "test.h"

namespace {

bool same(const char* a, const char* b) { return strcmp(a, b) == 0; }

void test_bounded_strings() {
    char out[6] = "?????";
    CHECK(str_copy(out, sizeof(out), "") == 0 && same(out, ""));
    CHECK(str_copy(out, sizeof(out), "abcde") == 5 && same(out, "abcde")); // exact fit
    CHECK(str_copy(out, sizeof(out), "abcdefgh") == 5 && same(out, "abcde"));
    CHECK(str_copy(out, sizeof(out), nullptr) == 0 && same(out, ""));
    CHECK(str_copy(out, 0, "x") == 0 && str_copy(nullptr, 4, "x") == 0);
    str_copy(out, sizeof(out), "ab");
    CHECK(str_append(out, sizeof(out), "") == 2 && str_append(out, sizeof(out), nullptr) == 2);
    CHECK(str_append(out, sizeof(out), "cde") == 5 && same(out, "abcde"));
    CHECK(str_append(out, sizeof(out), "f") == 5 && same(out, "abcde"));
    CHECK(str_append(out, 0, "x") == 0 && same(out, "abcde"));
    CHECK(str_append(nullptr, 4, "x") == 0);
    char raw[3] = {'x', 'y', 'z'}; // no terminator: ASan would catch an overrun
    CHECK(str_append(raw, sizeof(raw), "q") == 2 && raw[2] == '\0');
}

void test_human() {
    char out[HUMAN_BUFFER_SIZE];
    const struct { uint64_t seconds; const char* text; } times[] = {
        {0, "00:00:00"}, {59, "00:00:59"}, {3661, "01:01:01"}, {360000, "100:00:00"}};
    for (const auto& t : times) {
        format_uptime(out, sizeof(out), t.seconds);
        CHECK(same(out, t.text));
    }
    char small[5];
    CHECK(format_uptime(small, sizeof(small), 3661) < sizeof(small) && strlen(small) < 5);
    CHECK(format_uptime(small, 0, 1) == 0);
    const struct { uint64_t bytes; const char* text; } sizes[] = {
        {0, "0 B"}, {512, "512 B"}, {1023, "1023 B"}, {1024, "1 KiB"},
        {655360, "640 KiB"}, {268435456, "256 MiB"}, {4294967296ULL, "4 GiB"},
        {UINT64_MAX, "15 EiB"}};
    for (const auto& s : sizes) {
        format_bytes_human(out, sizeof(out), s.bytes);
        CHECK(same(out, s.text));
    }
}

bool date_is(int64_t stamp, uint32_t year, int month, int day) {
    utc_time_t t{};
    return unix_to_utc(stamp, &t) && t.year == year && t.month == month && t.day == day;
}

void test_calendar() {
    CHECK(date_is(0, 1970, 1, 1));
    CHECK(date_is(951782400, 2000, 2, 29));
    CHECK(date_is(1709164800, 2024, 2, 29));
    CHECK(date_is(1798502400, 2026, 12, 29));
    CHECK(date_is(4107456000, 2100, 2, 28) && date_is(4107542400, 2100, 3, 1));
    CHECK(!is_leap_year(1900) && !is_leap_year(2100) && is_leap_year(2000) && is_leap_year(2024));
    utc_time_t t{};
    CHECK(unix_to_utc(86399, &t) && t.hour == 23 && t.minute == 59 && t.second == 59);
    CHECK(date_is(253402300799LL, 9999, 12, 31));
    CHECK(!unix_to_utc(-1, &t) && !unix_to_utc(253402300800LL, &t));
    CHECK(!unix_to_utc(INT64_MAX, &t) && !unix_to_utc(0, nullptr));
}

void test_word_jumps() {
    using chicken::shell::LineBuffer;
    LineBuffer line;
    CHECK(!line.word_left() && !line.word_right());
    line.set("echo  two words ");
    CHECK(line.word_left() && line.cursor() == 10);
    CHECK(line.word_left() && line.cursor() == 6);
    CHECK(line.word_left() && line.cursor() == 0 && !line.word_left());
    CHECK(line.word_right() && line.cursor() == 6);
    CHECK(line.word_right() && line.cursor() == 10);
    CHECK(line.word_right() && line.cursor() == 16 && !line.word_right());
}

void test_font() {
    using namespace chicken::graphics;
    static_assert(FONT_WIDTH == 8 && FONT_HEIGHT == 16);
    int inked = 0;
    for (int c = FONT_FIRST; c <= FONT_LAST; ++c) {
        const uint8_t* glyph = font_glyph(static_cast<char>(c));
        unsigned ink = 0;
        for (int row = 0; row < FONT_HEIGHT; ++row) ink |= glyph[row];
        inked += ink != 0;
    }
    CHECK(inked == 94); // every glyph except the space
    const uint8_t* fallback = font_glyph('?');
    CHECK(font_glyph('\0') == fallback && font_glyph(31) == fallback);
    CHECK(font_glyph(127) == fallback && font_glyph(static_cast<char>(0xC8)) == fallback);
}

} // namespace

void test_text_logic() {
    test_bounded_strings();
    test_human();
    test_calendar();
    test_word_jumps();
    test_font();
}
