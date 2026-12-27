#include "game/ui/book/gang_tabs.h"

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "core/sim/world.h"
#include "game/ui/hud_style.h"
#include "game/ui/scaled_blit.h"
#include "present/views/gang_art.h"
#include "present/views/poi_icons.h"

namespace goc::game::ui::book {

namespace {
constexpr std::size_t kPlate = 51;   // ClipboardB.spr: an empty place of its strips
constexpr std::size_t kBlue = 2;     // the third of each group

WidgetRect switch_rect(const AppAssets& a, const PageSpace& ps, const B& at) {
    WidgetRect r{ps.BX(at), ps.BY(at), ps.W(23), ps.W(22)};
    const auto& bank = book_bank(a, ps.hi, a.mg_cb);
    if (ps.hi && bank && bank->size() > kPlate) {
        r.w = static_cast<int>(static_cast<float>((*bank)[kPlate].w) * ps.s);
        r.h = static_cast<int>(static_cast<float>((*bank)[kPlate].h) * ps.s);
    }
    return r;
}
}  // namespace

bool more_gangs(const BookContext& bx) { return bx.app.world.gang_slots().n > kGangs; }

int gang_tab_row(const BookContext& bx, int tab) { return tab + (more_gangs(bx) && bx.st.second_gangs ? kGangs : 0); }

void show_gang_row(const BookContext& bx, int row) { bx.st.second_gangs = more_gangs(bx) && row >= kGangs; }

void gang_switch_layout(const BookContext& bx, const PageSpace& ps, WidgetList& wl, const B& at,
                        std::function<void()> turned) {
    if (!more_gangs(bx)) return;
    wl.add(kGangSwitchId, switch_rect(bx.app.assets, ps, at), [&bx, turned = std::move(turned)] {
        bx.st.second_gangs = !bx.st.second_gangs;
        bx.cues.play(UiCue::Click);
        if (turned) turned();
    });
}

void gang_switch_draw(const BookContext& bx, const BookPaint& p, const B& at, float mx, float my) {
    if (!more_gangs(bx)) return;
    const AppAssets& a = bx.app.assets;
    const WidgetRect r = switch_rect(a, p.ps, at);
    p.put_at(a.mg_cb, kPlate, r.x, r.y, false);
    if (a.dots_bank) {
        const int first = bx.st.second_gangs ? 0 : kGangs;
        const int size = std::max(6, r.w * 2 / 5), gap = (r.w - 2 * size) / 3, top = (r.h - 2 * size) / 3;
        for (int k = 0; k < kGangs && first + k < bx.app.world.gang_slots(); ++k) {
            const auto dot = static_cast<std::size_t>(present::poi::dots_ring_row(first + k));
            if (dot < a.dots_bank->size())
                draw_sprite_scaled(p.out, (*a.dots_bank)[dot], r.x + gap + (k & 1) * (size + gap),
                                   r.y + top + (k >> 1) * (size + top), size, size);
        }
    }
    if (point_in_rect(mx, my, r.x, r.y, r.w, r.h))
        tip_post(bx.st, kGangSwitchId, r.x, r.y + r.h + 4, "The other gangs", BookState::kTipCurl);
}

WidgetRect picture_rect(const BookPaint& p, const std::optional<assets::SpriteBank>& bank, std::size_t fr, int x, int y) {
    const auto& b = p.bk(bank);
    if (!b || fr >= b->size()) return {x, y, 0, 0};
    const assets::Sprite& s = (*b)[fr];   // BookPaint::put_at's arithmetic
    const float k = p.ps.s;
    return {x + static_cast<int>(static_cast<float>(s.hotspot_x) * k), y + static_cast<int>(static_cast<float>(s.hotspot_y) * k),
            p.ps.hi ? static_cast<int>(static_cast<float>(s.w) * k) : p.ps.W(s.w),
            p.ps.hi ? static_cast<int>(static_cast<float>(s.h) * k) : p.ps.W(s.h)};
}

void put_gang_picture(const BookPaint& p, const std::optional<assets::SpriteBank>& bank, std::size_t red, int row, int x,
                      int y, std::size_t step) {
    const std::size_t fr = red + step * (row < kGangs ? static_cast<std::size_t>(row) : kBlue);
    p.put_at(bank, fr, x, y, true);
    if (row >= kGangs) blue_to_gang(p.out, picture_rect(p, bank, fr, x, y), row);
}

void second_gang_tabs(const BookPaint& p, const std::array<WidgetRect, 4>& tabs) {
    present::Framebuffer& fb = p.out;
    const WidgetRect& blue = tabs[kBlue];
    const auto at = [&](int x, int y) -> assets::Rgba* {
        if (x < 0 || y < 0 || x >= fb.w || y >= fb.h) return nullptr;
        return &fb.px[static_cast<std::size_t>(y) * static_cast<std::size_t>(fb.w) + static_cast<std::size_t>(x)];
    };
    std::vector<assets::Rgba> pic(static_cast<std::size_t>(std::max(0, blue.w * blue.h)));
    for (int y = 0; y < blue.h; ++y)
        for (int x = 0; x < blue.w; ++x)
            if (const assets::Rgba* s = at(blue.x + x, blue.y + y))
                pic[static_cast<std::size_t>(y) * static_cast<std::size_t>(blue.w) + static_cast<std::size_t>(x)] = *s;
    for (int k = 0; k < kGangs; ++k)
        for (int y = 0; y < blue.h; ++y)
            for (int x = 0; x < blue.w; ++x) {
                const assets::Rgba& s = pic[static_cast<std::size_t>(y) * static_cast<std::size_t>(blue.w) + static_cast<std::size_t>(x)];
                if (s.a == 0) continue;   // it was off the frame
                if (assets::Rgba* d = at(tabs[static_cast<std::size_t>(k)].x + x, tabs[static_cast<std::size_t>(k)].y + y))
                    *d = present::blue_in_gang_colour(s, kGangs + k);
            }
}

void blue_to_gang(present::Framebuffer& fb, const WidgetRect& r, int row) {
    for (int y = std::max(0, r.y); y < std::min(fb.h, r.y + r.h); ++y)
        for (int x = std::max(0, r.x); x < std::min(fb.w, r.x + r.w); ++x) {
            assets::Rgba& px = fb.px[static_cast<std::size_t>(y) * static_cast<std::size_t>(fb.w) + static_cast<std::size_t>(x)];
            px = present::blue_in_gang_colour(px, row);
        }
}

}  // namespace goc::game::ui::book
