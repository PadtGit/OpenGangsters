#include "present/views/gang_art.h"

#include <algorithm>

#include "present/views/gang_text.h"

namespace goc::present {

namespace {
// A shade of red as the same shade of `c`: as bright, and as far towards white.
assets::Rgba shade(const assets::Rgba& red, const assets::Rgba& c) {
    const int hi = std::max({red.r, red.g, red.b}), lo = std::min({red.r, red.g, red.b});
    if (hi == 0) return red;
    const int top = std::max({c.r, c.g, c.b});
    const int bright = hi * (115 + 140 * top / 255) / 255;   // a dark colour stays a little darker than the red
    const auto mix = [&](int v) {
        const int full = v * 255 / top;
        return static_cast<std::uint8_t>(std::min(255, bright * (full * (hi - lo) + 255 * lo) / hi / 255));
    };
    return {mix(c.r), mix(c.g), mix(c.b), red.a};
}
}  // namespace

std::vector<assets::Rgba> in_gang_colour(const std::vector<assets::Rgba>& red, const std::vector<assets::Rgba>& blue,
                                         int row) {
    std::vector<assets::Rgba> out = red;
    const assets::Rgba c = gang_map_colour_row(row);
    for (std::size_t i = 0; i < out.size() && i < blue.size(); ++i) {
        const assets::Rgba& a = red[i];
        const assets::Rgba& b = blue[i];
        if (a.a != 0 && (a.r != b.r || a.g != b.g || a.b != b.b)) out[i] = shade(a, c);
    }
    return out;
}

assets::Rgba blue_in_gang_colour(const assets::Rgba& px, int row) {
    const int hi = std::max({px.r, px.g, px.b}), lo = std::min({px.r, px.g, px.b});
    // Blue to blue-green, and not nearly grey: the hats' bands, the frames and the marks, not the men's hair.
    const bool blue = px.r == lo && px.b >= px.g * 9 / 10 && (hi - lo) * 100 >= hi * 36;
    if (!blue) return px;
    const auto up = [](std::uint8_t v) { return static_cast<std::uint8_t>(std::min(255, v * 5 / 4)); };   // the darkest of the four
    return shade({up(px.r), up(px.g), up(px.b), px.a}, gang_map_colour_row(row));
}

void add_gang_frames(assets::SpriteBank& bank, std::initializer_list<int> groups) {
    for (const int first : groups)
        for (int row = kGangs; row < kMaxGangs; ++row) {
            assets::Sprite s = bank[static_cast<std::size_t>(first)];
            s.pixels = in_gang_colour(s.pixels, bank[static_cast<std::size_t>(first) + 2].pixels, row);
            s.hi.clear();   // recoloured: the 2x pack's red twin would draw in the wrong colour
            s.hi_scale = 0;
            s.hi_ref = {};
            bank.append(std::move(s));
        }
}

}  // namespace goc::present
