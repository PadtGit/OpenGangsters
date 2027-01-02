// The 1024-model desk surround (newspaper1024.bmp) the book spread and the
// newspaper page share: scaled by the page scale and anchored so the
// bmp's page origin (112,84) lands on the canvas origin — at exactly
// 1024x768 / s=1 that is the authored 1:1 composition; other window shapes
// keep the desk under the borders and fall back to felt where the bmp runs
// out. Moved out of app.cpp's run() with the newspaper.
#pragma once

#include <cstddef>
#include <optional>

#include "assets/bmp/bmp.h"
#include "assets/hires/hires.h"
#include "game/ui/page_space.h"
#include "present/views/iso_view.h"

namespace goc::game::ui {

inline void draw_desk_surround(present::Framebuffer& out, const PageSpace& ps,
                               const std::optional<assets::Bmp8>& desk) {
    if (!desk || desk->image.w <= 0) {
        out.clear(assets::Rgba{12, 10, 8, 255});
        return;
    }
    const assets::Tile& bm = desk->image;
    const assets::Rgba felt =
        bm.pixels[static_cast<std::size_t>(4) * bm.w + 4];
    // Window px -> bmp px: the bmp's (112,84) pins to (ox,oy).
    const float inv = 1.0f / ps.s;
    // 2x art pack: sample the hi-res twin when the desk is shown enlarged.
    const bool hi = ps.s > 1.0f && assets::hires::ensure(bm);
    const int hs = hi ? bm.hi_scale : 1;
    const assets::Rgba* src = hi ? bm.hi.data() : bm.pixels.data();
    const int sw = bm.w * hs;
    for (int y = 0; y < out.h; ++y) {
        const float fy = 84.0f + (y - ps.oy) * inv;
        const int by = static_cast<int>(fy);
        const bool yok = by >= 0 && by < bm.h;
        const int sy = static_cast<int>(fy * hs);
        for (int x = 0; x < out.w; ++x) {
            const float fx = 112.0f + (x - ps.ox) * inv;
            const int bx = static_cast<int>(fx);
            out.px[static_cast<std::size_t>(y) * out.w + x] =
                (yok && bx >= 0 && bx < bm.w)
                    ? src[static_cast<std::size_t>(sy) * sw + static_cast<int>(fx * hs)]
                    : felt;
        }
    }
}

}  // namespace goc::game::ui
