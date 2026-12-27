// T22 gang TEXT-colour LUT (graduation): retail
// byte_7AF9FC = u8[4] palette indices {188, 8, 227, 209}, indexed by the
// gang's colour row (game+0x214[gang] — the same row that picks Dots.spr
// art). Every retail surface that prints a gang-coloured name/number
// resolves its text colour through this LUT (corpus xrefs, the closed
// consumer set: seen-rival colour-name slot 0x481000, week-ended 0x43E730,
// objectives 0x704E30, newspaper/HUD 0x5FD8A0/0x503880/0x750750/0x6C7390,
// popup panels 0x6B4D60/0x6B4F20, shared helper 0x6C9560).
//
// game.pal resolution (JASC text palette, install-stable — pinned by
// test_poi_icons' bake-equivalence test):
//   row 0: pal 188 = (215,  37,  77)  red
//   row 1: pal   8 = (  0, 206,   0)  green
//   row 2: pal 227 = (107, 156, 211)  blue
//   row 3: pal 209 = (242, 144,  25)  orange
//
// The row is the gang's own colour row
// (GangDef::colour_index = game+0x214[gang]) — gang_text_colour_row is
// every caller's lookup (0x666AB0: game+0x214[gang]; no fixed slot binding).
#pragma once

#include <cstdint>

#include "assets/pal/palette.h"
#include "data/gangs.h"
#include "present/views/poi_icons.h"

namespace goc::present {

// byte_7AF9FC, bank-row order (red/green/blue/orange), then a custom game's other gangs (data/gangs.h).
inline constexpr const auto& kGangTextPalIndex = kGangInk;

// game.pal-resolved RGBA per bank row (bake-equivalence pinned in tests).
constexpr goc::assets::Rgba kGangTextRowRgba[kMaxGangs] = {
    {215, 37, 77, 255},    // pal 188
    {0, 206, 0, 255},      // pal 8
    {107, 156, 211, 255},  // pal 227
    {242, 144, 25, 255},   // pal 209
    // Not the original's: purple, teal, pink and a yellow dark enough to read on paper.
    {160, 66, 206, 255}, {0, 150, 143, 255}, {232, 84, 172, 255}, {176, 144, 0, 255},
};

// Colour row (GangDef::colour_index) -> retail text colour.
constexpr goc::assets::Rgba gang_text_colour_row(int row) {
    return kGangTextRowRgba[static_cast<std::size_t>(row & (kMaxGangs - 1))];
}

// The colour of an ink number in a text or a graph: the palette's, or one of the gangs' that the palette has not.
inline goc::assets::Rgba ink_colour(const goc::assets::Palette& pal, std::uint8_t ink) {
    for (std::size_t row = kGangs; row < kMaxGangs; ++row)
        if (kGangInk[row] == ink) return kGangTextRowRgba[row];
    return pal[ink];
}

// The same four colours on the maps, a little stronger.
constexpr goc::assets::Rgba gang_map_colour_row(int row) {
    constexpr goc::assets::Rgba kMore[kMaxGangs - kGangs] = {
        {168, 72, 214, 255}, {0, 168, 160, 255}, {244, 112, 190, 255}, {236, 212, 40, 255}};
    return row < kGangs ? gang_text_colour_row(row) : kMore[static_cast<std::size_t>(row & 3)];
}

}  // namespace goc::present
