// Nearest-neighbour stretch blits into a Framebuffer (opaque pixels only) —
// the app shell's one copy (hoisted out of app.cpp so the extracted
// dump drivers draw with the same routine as the live UI).
#pragma once

#include <cstddef>

#include "assets/hires/hires.h"
#include "assets/spr/spr.h"
#include "assets/tyl/tyl.h"
#include "present/views/iso_view.h"

namespace goc::game::ui {

namespace detail {
// Shared nearest stretch over (pixels, sw x sh) into the dest rect.
inline void stretch(present::Framebuffer& fb, const goc::assets::Rgba* src,
                    int sw, int sh, int dx, int dy, int dw, int dh) {
    if (sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;
    for (int y = 0; y < dh; ++y) {
        const int py = dy + y;
        if (py < 0 || py >= fb.h) continue;
        const int sy = static_cast<int>(static_cast<long long>(y) * sh / dh);
        for (int x = 0; x < dw; ++x) {
            const int px = dx + x;
            if (px < 0 || px >= fb.w) continue;
            const int sx = static_cast<int>(static_cast<long long>(x) * sw / dw);
            const goc::assets::Rgba c = src[static_cast<std::size_t>(sy) * sw + sx];
            if (c.a == 0) continue;
            fb.px[static_cast<std::size_t>(py) * fb.w + px] = c;
        }
    }
}
}  // namespace detail

// Stretch-blit a tile into a destination rect (nearest; opaque pixels only).
// With a 2x art-pack twin the twin is the source whenever the destination is
// bigger than the original, so enlarged UI samples real detail.
inline void draw_tile_scaled(present::Framebuffer& fb,
                             const goc::assets::Tile& t, int dx, int dy,
                             int dw, int dh) {
    if (t.w <= 0 || t.h <= 0) return;
    if ((dw > t.w || dh > t.h) && goc::assets::hires::ensure(t))
        detail::stretch(fb, t.hi.data(), t.w * t.hi_scale, t.h * t.hi_scale, dx, dy, dw, dh);
    else
        detail::stretch(fb, t.pixels.data(), t.w, t.h, dx, dy, dw, dh);
}

inline void draw_sprite_scaled(present::Framebuffer& fb,
                               const goc::assets::Sprite& s, int dx, int dy,
                               int dw, int dh) {
    if ((dw > s.w || dh > s.h) && goc::assets::hires::ensure(s))
        detail::stretch(fb, s.hi.data(), s.w * s.hi_scale, s.h * s.hi_scale, dx, dy, dw, dh);
    else
        detail::stretch(fb, s.pixels.data(), s.w, s.h, dx, dy, dw, dh);
}

}  // namespace goc::game::ui
