// Player reports from the Mac test builds (2026-12-28): the drop of a man on the team page, the message
// reader's View Event with the Rooftop View or the City Plan up, the arrow keys / WASD there, and the
// lines that ran past their paper on the 800 page.
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "game/input_router.h"
#include "game/ui/book/diplomacy_page.h"
#include "game/ui/book/hire_page.h"
#include "game/ui/book_layout.h"
#include "game/ui/city_plan_window.h"
#include "game/ui/drag_payload.h"
#include "game/ui/msg_reader.h"
#include "game/ui/page_space.h"
#include "game/ui/retail_text_break.h"
#include "game/ui/rooftop_window.h"
#include "game/ui/street_screen.h"
#include "present/camera/camera.h"
#include "rev3_rig.h"
#include "test_framework.h"

namespace {
namespace ui = goc::game::ui;
namespace book = goc::game::ui::book;
using ui::PageDrop;
constexpr const char* kSkip = "  (no install - skip)";
}  // namespace

// 0x5E6C20: the drop table of the left page.
GOC_TEST(reports_page_drop_table_5E6C20) {
    const auto drop = [](int code, bool page, bool clip, bool tab, int lieuts, bool specialist = false) {
        return ui::page_drop_0x5E6C20(code, {page, page, clip, tab}, lieuts, specialist);
    };
    // A pool hood: the team, a tab promotes; the first lieutenant comes of a drop anywhere.
    EXPECT(drop(ui::kDragPoolHood, true, false, false, 3) == PageDrop::Assign);
    EXPECT(drop(ui::kDragPoolHood, true, false, true, 3) == PageDrop::Promote);
    EXPECT(drop(ui::kDragPoolHood, true, false, true, 8) == PageDrop::None);
    EXPECT(drop(ui::kDragPoolHood, true, false, false, 8) == PageDrop::Assign);
    EXPECT(drop(ui::kDragPoolHood, true, false, false, 0) == PageDrop::Promote);
    EXPECT(drop(ui::kDragPoolHood, false, false, false, 3) == PageDrop::None);
    // A hire row: the Pool clip first, then the same, an accountant / lawyer never as a lieutenant.
    EXPECT(drop(ui::kDragHireRow, true, true, false, 3) == PageDrop::HirePool);
    EXPECT(drop(ui::kDragHireRow, true, false, false, 3) == PageDrop::HireMember);
    EXPECT(drop(ui::kDragHireRow, true, false, true, 3) == PageDrop::HireLieutenant);
    EXPECT(drop(ui::kDragHireRow, true, false, true, 3, true) == PageDrop::HireMember);
    EXPECT(drop(ui::kDragHireRow, true, false, true, 8) == PageDrop::None);
    EXPECT(drop(ui::kDragHireRow, true, false, false, 0) == PageDrop::HireLieutenant);
    EXPECT(drop(ui::kDragHireRow, false, false, false, 3) == PageDrop::None);
    // The other payloads have their own arms.
    EXPECT(drop(ui::kDragMember, true, false, false, 3) == PageDrop::None);
}

// The whole left page takes the man, not only the note pad under the card: a hood of the pool dropped at
// four heights of the team page, through the book's real pointer input.
GOC_TEST(reports_a_hood_drops_on_the_team_page_at_any_height) {
    rev3::BookRig r("reports_drop");
    if (!r.load()) { std::puts(kSkip); return; }
    const std::size_t lt = r.roster_row_with_tag(28);
    if (lt == SIZE_MAX) { std::puts("  (no lieutenant - skip)"); return; }
    r.st.roster_sel = static_cast<int>(lt);
    const std::size_t leader = r.st.roster[lt];
    goc::present::Framebuffer fb;
    fb.w = 1024;
    fb.h = 768;
    fb.px.assign(1024u * 768u, goc::assets::Rgba{0, 0, 0, 255});
    goc::present::Camera cam;
    goc::game::Selection sel;
    const ui::PageSpace ps = ui::page_space(fb.w, fb.h);
    EXPECT(ps.hi);
    const auto put = [&](float x, float y) {   // the first pool row to a page point; true = he joined
        book::set_pages(r.st, r.confirm, ui::BookLeft::Gang, ui::BookRight::Hoods);
        const std::vector<std::size_t> rows = book::hire_page_rows(r.st, r.world);
        const std::size_t at = static_cast<std::size_t>(r.st.pers_scroll);
        if (at >= rows.size()) return false;
        const std::size_t man = rows[at];
        if (!book::hp_slot_draggable(r.world, man)) return false;
        const ui::WidgetRect from = book::hp_portrait_widget(ps, 0);
        ui::DragLatch latch;
        const auto step = [&](float mx, float my, bool down) {
            goc::platform::InputFrame in;
            in.mouse_x = mx;
            in.mouse_y = my;
            in.lmb_down = down;
            goc::game::FrameContext fc{fb, cam, 1, sel};
            r.screen->input(fc, in, latch, r.drag);
        };
        step(from.x + 10.0f, from.y + 10.0f, true);
        step(from.x + 11.0f, from.y + 12.0f, true);
        EXPECT_EQ(r.drag.code, static_cast<int>(ui::kDragPoolHood));
        step(x, y, true);
        step(x, y, false);
        EXPECT(!r.drag.active());
        return r.world.entities().all()[man].crew_leader_index1 == leader + 1;
    };
    int joined = 0;
    for (const int y : {120, 260, 330, 520}) joined += put(static_cast<float>(ps.ox + 180), static_cast<float>(ps.oy + y));
    std::printf("  %d of 4 heights took the man\n", joined);
    EXPECT_EQ(joined, 4);
    // Not on the spine (x >= 307) and not left of the page.
    EXPECT(!put(static_cast<float>(ps.ox + 340), static_cast<float>(ps.oy + 260)));
    EXPECT(!put(static_cast<float>(ps.ox + 5), static_cast<float>(ps.oy + 20)));
    EXPECT(!r.confirm.active);
    // On another tab: the promotion's question, as in the original.
    const ui::B tab = ui::kBTeamDropX0;
    EXPECT(!put(static_cast<float>(ps.BX(tab) + 20), static_cast<float>(ps.oy + 150)));
}

// 0x69B4B0, Ctrl+F5-F8 and the right button on a message icon: vt+0x74 of the view that is up.
GOC_TEST(reports_view_event_moves_the_view_that_is_up) {
    rev3::BookRig r("reports_event");
    ui::MsgReader reader(*r.ctx, r.cues);
    reader.inbox.mute_all = true;
    reader.enqueue(0, "seen", "b", 7, 9, false, 0, 30, 40, 5, 6);
    int wx = 0, wy = 0, calls = 0;
    bool map_up = true;
    reader.centre_map_view = [&](int x, int y) {
        if (!map_up) return false;
        wx = x;
        wy = y;
        ++calls;
        return true;
    };
    goc::present::Camera cam;
    cam.set_focus(1.0f, 2.0f);
    EXPECT(reader.strip_rmb_centre(408, true, false, cam));
    EXPECT(calls == 1 && wx == 96 * 30 + 5 && wy == 96 * 40 + 6);
    EXPECT(cam.x() == 1.0f && cam.y() == 2.0f);   // the street under the map stays
    int px = 0, py = 0;
    EXPECT(ui::MsgReader::point_of(reader.inbox.msgs.back(), px, py) && px == wx && py == wy);
    ui::Msg bare;
    EXPECT(!ui::MsgReader::point_of(bare, px, py));
    map_up = false;   // the street: its camera goes there
    reader.centre(cam, wx, wy);
    float ex = 0.0f, ey = 0.0f;
    ui::RooftopWindow::world_to_focus(wx, wy, ex, ey);
    EXPECT(cam.x() == ex && cam.y() == ey && calls == 1);
}

// The arrow keys and WASD in the Rooftop View and the City Plan (ours: the original scrolls only the street).
GOC_TEST(reports_keys_scroll_the_rooftop_and_the_plan) {
    rev3::BookRig r("reports_keys");
    if (!r.load() || !r.world.grid()) { std::puts(kSkip); return; }
    const goc::core::CityGrid& grid = *r.world.grid();
    ui::RooftopWindow rooftop{r.assets};
    ui::CityPlanWindow plan{r.assets};
    ui::StreetScreen street{r.world, *r.wq, r.assets, rooftop, plan};
    goc::present::Framebuffer fb;
    fb.w = 1024;
    fb.h = 768;
    fb.px.assign(1024u * 768u, goc::assets::Rgba{0, 0, 0, 255});
    goc::present::Camera cam;
    goc::game::Selection sel;
    const auto frame = [&](float arrows_x, float wasd_y, float drag_x) {
        goc::platform::InputFrame in;
        in.mouse_x = 500.0f;
        in.mouse_y = 400.0f;
        in.held_pan_x = arrows_x;
        in.pan_x = arrows_x + drag_x;
        in.key_pan_y = wasd_y;
        goc::game::add_street_held_pan(in);
        goc::game::FrameContext fc{fb, cam, 1, sel};
        street.view_input(fc, goc::game::ActionFrame::route(in), in, false, true, false, 0.016);
        EXPECT(in.pan_x == 0.0f && in.pan_y == 0.0f);   // not the street under it
    };
    const int mid_x = 48 * static_cast<int>(grid.fine_width()), mid_y = 48 * static_cast<int>(grid.fine_height());
    rooftop.open(grid, mid_x, mid_y, fb.w, fb.h, 1, false);
    const int x0 = rooftop.cam_x(), y0 = rooftop.cam_y();
    frame(24.0f, -24.0f, 0.0f);
    EXPECT_EQ(rooftop.cam_x(), x0 + 24);
    EXPECT_EQ(rooftop.cam_y(), y0 - 24);
    frame(0.0f, 0.0f, 50.0f);   // the drag's part is the view's own business
    EXPECT_EQ(rooftop.cam_x(), x0 + 24);
    for (int i = 0; i < 600; ++i) frame(-24.0f, 0.0f, 0.0f);
    const int edge = rooftop.cam_x();
    frame(-24.0f, 0.0f, 0.0f);
    EXPECT_EQ(rooftop.cam_x(), edge);   // the edge holds
    rooftop.close();
    plan.open(grid, mid_x, mid_y, fb.w, fb.h, 1, 1);
    const int p0 = plan.cam_y();
    for (int i = 0; i < 40; ++i) frame(0.0f, 24.0f, 0.0f);
    const int low = plan.cam_y();
    for (int i = 0; i < 40; ++i) frame(0.0f, -24.0f, 0.0f);
    std::printf("  city plan y %d, down %d, up %d\n", p0, low, plan.cam_y());
    EXPECT(low >= p0 && plan.cam_y() <= p0 && low > plan.cam_y());
    // The quit question takes the keys' scroll with the pointer.
    goc::platform::InputFrame in;
    in.held_pan_x = in.pan_x = 24.0f;
    goc::game::eat_dialog_pointer(in, false);
    EXPECT(in.held_pan_x == 0.0f && in.pan_x == 0.0f);
}

// The informant's and the lawyer's sentences break at the width they are drawn at.
GOC_TEST(reports_wrapped_lines_stay_on_their_paper) {
    rev3::BookRig r("reports_wrap");
    if (!r.assets_ok || !r.assets.ui_font) { std::puts(kSkip); return; }
    const goc::game::SprFont& f = *r.assets.ui_font;
    const std::string ask = "Roxie Steele asks which gangs you want information on.";
    for (const auto& [w, h] : {std::pair{640, 480}, {800, 600}, {1024, 768}, {2048, 1536}}) {
        const ui::PageSpace ps = ui::page_space(w, h);
        const int width = ps.hi ? 237 : 194;
        const ui::PageMeasure m{f, ps.hi, ps.s, ps.ts};
        const auto rows = book::snitch_lines(m, ask, width);
        std::string all;
        int widest = 0;
        for (const std::string& t : rows) {
            all += t;
            std::string ink = t;   // the space a break keeps is not drawn over anything
            while (!ink.empty() && ink.back() == ' ') ink.pop_back();
            widest = std::max(widest, static_cast<int>(static_cast<float>(f.text_width(ink, ps.ts)) / ps.s + 0.5f));
        }
        std::printf("  %dx%d: \"%s\" widest %d of %d\n", w, h, rows[0].c_str(), widest, width);
        EXPECT(all == ask);
        if (ps.hi) EXPECT(widest <= width);
        for (const std::string& t : ui::lawyer_rows_6c8350(m, ask + " " + ask, ps.hi ? 211 : 168))
            EXPECT(m(t) <= (ps.hi ? 211 : 168) + 5);
    }
}
