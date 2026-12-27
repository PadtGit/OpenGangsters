// 0x6A3910, the retail word-wrap break (three more callers: 0x4AEF30, 0x5B7AD0,
// 0x751370), over the 0x6A31E0 measure (SprFont::measure_6a31e0).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>

#include "game/spr_font.h"

namespace goc::game::ui {

// One line break of `text` from `start`: sets `end` (the line is text[start, end), trailing
// space kept) and returns true, or returns false when the text is used up
// (strlen <= start, @0x6A3940-@0x6A3951). A space candidate (the span INCLUDING the space)
// breaks when wider than `width` (`jg` @0x6A39A6); any other char breaks when the span
// including it is `>= width` (`jge` @0x6A39E8). A first word that does not fit gives a
// one-character line (@0x6A3A71-@0x6A3A7B).
// `measure` gives a text's width in the units of `width`.
template <class Measure>
bool retail_break_6a3910(const Measure& measure, const std::string& text, int width,
                         std::size_t start, std::size_t& end) {
    const std::size_t len = text.size();
    if (len <= start) return false;
    std::size_t v6 = 0, v5 = 0;
    for (;;) {
        const std::size_t idx = start + v6;
        if (idx >= len) {   // end of string: the rest is one line
            end = len;
            return true;
        }
        if (text[idx] == ' ') {
            ++v6;
            if (measure(text.substr(start, v6)) > width) break;
            v5 = v6;
        } else {
            if (measure(text.substr(start, v6 + 1)) >= width) break;
            ++v6;
        }
    }
    end = v5 != 0 ? std::min(start + v5, len) : std::min(start + 1, len);
    return true;
}
inline bool retail_break_6a3910(const SprFont& f, const std::string& text, int width,
                                std::size_t start, std::size_t& end) {
    return retail_break_6a3910([&f](const std::string& t) { return f.measure_6a31e0(t); }, text,
                               width, start, end);
}

// The width a book page measures a line at. 640: 0x6A31E0 on the page font. 800 and up: the width the
// page really draws it at, in the 800 page's px. The book's text is drawn a little larger there than
// Interface\800\Font.spr is, so that a line broken by the font's own width ran past its paper.
struct PageMeasure {
    const SprFont& font;   // the page font (AppAssets::ui_font)
    bool hi;               // PageSpace::hi
    float s, ts;           // PageSpace::s / ::ts
    int operator()(const std::string& t) const {
        if (!hi) return font.measure_6a31e0(t);
        return static_cast<int>(std::ceil(static_cast<float>(font.text_width(t, ts)) / s));
    }
};

// 0x6C8350: the Legal Proceedings sentence into rows 1..5 (at most five lines; the rest ""),
// every line broken at row 1's width (168 at 640, 211 at 800 / 1024).
template <class Measure>
std::array<std::string, 5> lawyer_rows_6c8350(const Measure& f, const std::string& text, int width) {
    std::array<std::string, 5> rows;
    std::size_t start = 0, end = 0, n = 0;
    while (n < rows.size() && retail_break_6a3910(f, text, width, start, end)) {
        rows[n++] = text.substr(start, end - start);
        start = end;
    }
    return rows;
}

}  // namespace goc::game::ui
