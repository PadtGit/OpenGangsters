// The player reports on 1.5 (2026-12-27): the area of an Extort order, the business lists on the
// organiser's map.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <set>
#include <utility>
#include <vector>

#include "core/orders/group_time.h"
#include "core/orders/orders.h"
#include "core/sim/world.h"
#include "game/setup_cover.h"
#include "game/ui/area_band.h"
#include "game/ui/book/book_state.h"
#include "game/ui/book/gang_page.h"
#include "game/ui/book/map_page.h"
#include "game/ui/world_strip.h"
#include "game/world_queries.h"
#include "rev3_rig.h"
#include "test_framework.h"

namespace ui = goc::game::ui;
namespace book = goc::game::ui::book;
using goc::core::Cell;
using goc::core::Order;
using goc::core::OrderKind;
using rev3::BookRig;
using rev3::press;
using Plane = std::vector<std::uint8_t>;

namespace {

constexpr const char* kNoGame = "  (skipped: no install)\n";

struct Desk {
    BookRig r;
    std::size_t lead = SIZE_MAX, hg = 0;
    int fw = 0, fh = 0, hx = 0, hy = 0;   // hx / hy: the HQ's block
    ui::PageSpace ps = ui::page_space(640, 480);
    bool ok = false;

    explicit Desk(const char* tag) : r(tag) {
        if (!r.load() || !r.world.grid()) return;
        const std::size_t row = r.roster_row_with_tag(28);
        if (row == SIZE_MAX) return;
        lead = r.st.roster[row];
        r.st.roster_sel = static_cast<int>(row);
        r.st.left_mode = ui::BookLeft::Gang;
        r.st.right_mode = ui::BookRight::Map;
        r.world.set_planning_enabled(true);
        r.world.enter_planning();
        r.st.book_open = true;
        hg = goc::game::human_gang_slot(r.world);
        fw = static_cast<int>(r.world.grid()->fine_width());
        fh = static_cast<int>(r.world.grid()->fine_height());
        hx = r.world.gangs()[hg].hq_col / 5;
        hy = r.world.gangs()[hg].hq_row / 5;
        ok = true;
    }
    const Cell& cell(int x, int y) const {
        return *r.world.grid()->at(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y));
    }
    std::pair<int, int> main_of(int x, int y) const {
        const Cell& c = cell(x, y);
        return c.master_col != 0xFFFF ? std::pair<int, int>{c.master_col, c.master_row}
                                      : std::pair<int, int>{x, y};
    }
    std::set<std::pair<int, int>> shops(const Plane& sel) const {
        std::set<std::pair<int, int>> s;
        for (std::size_t i = 0; i < sel.size(); ++i)
            if (sel[i]) s.insert(main_of(static_cast<int>(i) % fw, static_cast<int>(i) / fw));
        return s;
    }
    // Drag (or, one tile, click) from one cell to another, at the level the map shows.
    void drag(int kind, int c0, int r0, int c1, int r1, bool plan) {
        if (r.st.order_pending != kind) book::arm_job_card(r.st, kind);
        r.st.map_scale = 1.0f;
        r.st.band_plan = plan;
        r.st.band_c0 = c0;
        r.st.band_r0 = r0;
        r.st.band_c1 = c1;
        r.st.band_r1 = r1;
        const bool click = c0 == c1 && r0 == r1;
        (click ? r.st.area_click_pending : r.st.area_band) = true;
        // The release reads the pointer (past the window too), so it stands on the last cell.
        const auto wr = book::book_map_wrect(r.st, ps);
        const auto pj = book::book_map_proj(r.st, ps, r.world.grid());
        const float mx = static_cast<float>(wr.x) + pj.px_x(ui::book_cell_world(c1));
        const float my = static_cast<float>(wr.y) + pj.px_y(ui::book_cell_world(r1));
        r.screen->map.band_step(ps, mx, my, mx, my, false, !click, false);
    }
    void drag_blocks(int kind, int bx0, int by0, int bx1, int by1, bool plan) {
        drag(kind, bx0 * 5, by0 * 5, bx1 * 5 + 4, by1 * 5 + 4, plan);
    }
    const goc::data::EconState* econ() const {
        return r.world.economy() ? &r.world.economy()->state() : nullptr;
    }
};

int set_cells(const Plane& p) {
    return static_cast<int>(std::count_if(p.begin(), p.end(), [](std::uint8_t v) { return v != 0; }));
}

}  // namespace

// 0x49C890, the end of 0x48F860 (an order joins a team's list): the listed area keeps one cell per
// building, its main one, while the player's pick shows whole buildings. 0x5679E0 then charges each
// shop once, whoever orders it. The original's own saves say the same: the 100 Extort
// orders of its rivals hold 1,311 cells, all main cells, over 378 buildings of several cells.
GOC_TEST(reports16_a_listed_area_holds_one_cell_per_building) {
    Desk d("reports16_area");
    if (!d.ok) { std::printf(kNoGame); return; }
    for (const OrderKind kind : {OrderKind::ExtortBusiness, OrderKind::Recruit, OrderKind::IntimidatePerson}) {
        d.r.world.plan_clear_unit(static_cast<std::uint32_t>(d.hg), static_cast<std::uint32_t>(d.lead));
        const auto sites = goc::game::build_setup_sites(*d.r.world.grid(), d.r.world.entities().all(),
                                                        static_cast<int>(d.hg),
                                                        &d.r.world.movement().walk_quad_rows());
        Order o;
        o.kind = kind;
        o.crew = 1;
        o.area.resize(static_cast<std::uint16_t>(d.fw), static_cast<std::uint16_t>(d.fh));
        std::set<std::pair<int, int>> shops, blocks;
        int picked = 0;
        for (int y = 5 * d.hy; y < 5 * d.hy + 5; ++y)
            for (int x = 5 * (d.hx - 3); x < 5 * d.hx; ++x)
                if (sites.extort.test(x, y)) {
                    o.area.set(x, y);
                    ++picked;
                    shops.insert(d.main_of(x, y));
                    blocks.insert({x / 5, y / 5});
                    if (o.dest_col == 0xFFFF) {
                        o.dest_col = static_cast<std::uint16_t>(x);
                        o.dest_row = static_cast<std::uint16_t>(y);
                    }
                }
        EXPECT(picked > static_cast<int>(shops.size()) && blocks.size() >= 2);
        EXPECT_EQ(d.r.world.plan_assign(d.hg, d.lead, o), goc::core::kRefusalNone);
        const auto& es = d.r.world.week_plan(d.hg).entries;
        EXPECT(!es.empty());
        if (es.empty()) continue;
        const auto& a = es.back().order.area;
        EXPECT_EQ(a.count(), static_cast<int>(shops.size()));
        for (const auto& [x, y] : shops) EXPECT(a.test(x, y));
        // Listing it again changes nothing (an older save's plan passes through the same step).
        Order again = es.back().order;
        d.r.world.reduce_booked_area(again);
        EXPECT(again.area.bits == a.bits);
        std::printf("  kind %02X: %d cells picked, %zu shops listed, %zu blocks\n", static_cast<int>(kind),
                    picked, shops.size(), blocks.size());
    }
    // A block area (Patrol) is not looked at: only a 200 x 160 one is.
    Order p;
    p.kind = OrderKind::Patrol;
    p.area.resize(static_cast<std::uint16_t>(d.fw / 5), static_cast<std::uint16_t>(d.fh / 5));
    for (int x = 0; x < 9; ++x) p.area.set(x, 3);
    d.r.world.reduce_booked_area(p);
    EXPECT_EQ(p.area.count(), 9);
}

// 0x755FF0 / 0x4ED4F0: every further click or drag adds to the area, on both levels of the map, and
// the confirm books all of it.
GOC_TEST(reports16_several_blocks_stay_picked_and_are_booked) {
    Desk d("reports16_blocks");
    if (!d.ok) { std::printf(kNoGame); return; }
    const int kind = static_cast<int>(OrderKind::ExtortBusiness);
    for (const bool plan : {false, true}) {
        d.r.world.plan_clear_unit(static_cast<std::uint32_t>(d.hg), static_cast<std::uint32_t>(d.lead));
        d.r.st.order_pending = -1;
        d.r.st.area_sel.clear();
        // Four blocks one after the other, then one more by a single click.
        std::vector<std::pair<int, int>> want;
        for (int by = d.hy - 1; by <= d.hy + 1 && want.size() < 4; ++by)
            for (int bx = d.hx - 3; bx < d.hx && want.size() < 4; ++bx) {
                const int before = set_cells(d.r.st.area_sel);
                d.drag_blocks(kind, bx, by, bx, by, plan);
                if (set_cells(d.r.st.area_sel) > before) want.push_back({bx, by});
            }
        EXPECT_EQ(want.size(), std::size_t{4});
        const auto has_block = [&](int bx, int by) {
            for (int y = by * 5; y < by * 5 + 5; ++y)
                for (int x = bx * 5; x < bx * 5 + 5; ++x)
                    if (d.r.st.area_sel[static_cast<std::size_t>(y) * d.fw + x]) return true;
            return false;
        };
        for (const auto& [bx, by] : want) EXPECT(has_block(bx, by));
        const std::size_t shops = d.shops(d.r.st.area_sel).size();
        // One click: a building on the Rooftop level, the whole block on the City Plan.
        const auto [cx, cy] = want.front();
        int px = -1, py = -1;
        for (int y = cy * 5; y < cy * 5 + 5 && px < 0; ++y)
            for (int x = cx * 5; x < cx * 5 + 5 && px < 0; ++x)
                if (d.r.st.area_sel[static_cast<std::size_t>(y) * d.fw + x]) px = x, py = y;
        d.drag(kind, px, py, px, py, plan);
        const std::size_t fewer = d.shops(d.r.st.area_sel).size();
        if (plan) EXPECT(fewer < shops && !has_block(cx, cy));
        else EXPECT_EQ(fewer, shops - 1);
        d.drag(kind, px, py, px, py, plan);
        EXPECT_EQ(d.shops(d.r.st.area_sel).size(), shops);
        EXPECT(press(d.r.screen->gang, d.ps, book::kTrayIssueId));
        const auto& es = d.r.world.week_plan(d.hg).entries;
        EXPECT_EQ(d.r.st.order_pending, -1);
        EXPECT(!es.empty());
        if (es.empty()) continue;
        EXPECT_EQ(es.back().order.area.count(), static_cast<int>(shops));
        std::printf("  %s: 4 blocks, %zu shops booked\n", plan ? "City Plan" : "Rooftop", shops);
        d.r.st.strip_cover = {};
    }
}

// 0x5B3440 (browse / Edit) and 0x5B9C00's "Only this much" set the selection to the order's area and
// run 0x688BA0 over it: the card shows whole buildings again, and Edit gives the whole pick back.
GOC_TEST(reports16_edit_and_only_this_much_show_whole_buildings) {
    Desk d("reports16_edit");
    if (!d.ok) { std::printf(kNoGame); return; }
    const int kind = static_cast<int>(OrderKind::ExtortBusiness);
    d.drag_blocks(kind, d.hx - 2, d.hy, d.hx - 1, d.hy, false);
    EXPECT(d.r.st.target_staged);
    const Plane pick = d.r.st.area_sel;
    EXPECT(set_cells(pick) > static_cast<int>(d.shops(pick).size()));
    EXPECT(press(d.r.screen->gang, d.ps, book::kTrayIssueId));
    EXPECT_EQ(d.r.world.week_plan(d.hg).entries.size(), std::size_t{1});
    d.drag_blocks(kind, d.hx - 2, d.hy, d.hx - 1, d.hy, false);
    EXPECT(d.r.st.area_sel.empty());   // booked: the whole buildings left the page's plane
    d.r.st.order_pending = -1;
    d.r.st.card_idx = 0;
    EXPECT(press(d.r.screen->gang, d.ps, book::kJcEditId));
    EXPECT_EQ(d.r.st.order_pending, kind);
    EXPECT(d.r.st.area_sel == pick);
    // More than a week: the trimmed area comes back in whole buildings, and it books as it stands.
    // One drag over 9 x 7 blocks turns each block round (0x4ED4F0): the two of the order go, the
    // rest come. A second drag would bring the two back.
    d.drag_blocks(kind, d.hx - 4, d.hy - 3, d.hx + 4, d.hy + 3, true);
    const std::size_t asked = d.shops(d.r.st.area_sel).size();
    EXPECT(asked > 2 * d.shops(pick).size());
    d.r.refusals_g.clear();
    d.r.refusals.clear();
    EXPECT(press(d.r.screen->gang, d.ps, book::kTrayIssueId));
    EXPECT_EQ(d.r.world.week_plan(d.hg).entries.size(), std::size_t{0});
    const Plane kept = d.r.st.area_sel;
    const std::size_t left = d.shops(kept).size();
    EXPECT(left > 0 && left < asked);
    Plane whole = kept;
    goc::game::footprint_paint_all(*d.r.world.grid(), d.econ(), whole);
    EXPECT(whole == kept);
    EXPECT(set_cells(kept) > static_cast<int>(left));
    EXPECT(press(d.r.screen->gang, d.ps, book::kTrayIssueId));
    const auto& es = d.r.world.week_plan(d.hg).entries;
    EXPECT_EQ(es.size(), std::size_t{1});
    if (!es.empty()) EXPECT_EQ(es.back().order.area.count(), static_cast<int>(left));
    std::printf("  asked %zu shops, \"Only this much\" left %zu, %d of the week\n", asked, left,
                d.r.world.team_time_used(d.hg, d.lead));
}

// 0x5E5C40 cases 5 / 9 -> 0x754960 / 0x4EBF00: the organiser's Controlled Businesses and Business
// Types buttons open the list window of the full-screen maps; one at a time (0x759DA0 / 0x4F03E0).
GOC_TEST(reports16_the_organisers_map_opens_the_business_lists) {
    Desk d("reports16_lists");
    if (!d.ok) { std::printf(kNoGame); return; }
    const auto& map = d.r.screen->map;
    const auto filter = [&](unsigned mask) {
        for (int i = 0; i < 9; ++i)
            if (static_cast<unsigned>(ui::WorldStripWindow::layer_mask(108 + i)) == mask)
                return press(map, d.ps, book::kMapFilterId0 + i);
        return false;
    };
    map.legend_sync(d.ps, 480, 1);
    EXPECT(!map.legends.types_open() && !map.legends.control_open());
    EXPECT(filter(0x100u));
    map.legend_sync(d.ps, 480, 1);
    EXPECT(map.legends.types_open() && !map.legends.control_open());
    EXPECT(map.legends.types_list().rows.size() > 20);
    EXPECT(map.legends.kind_pick() >= 0);
    EXPECT(map.legends.over(410.0f, 80.0f) && !map.legends.over(20.0f, 20.0f));
    // The box finds a type by its name; the plan is drawn again for it.
    EXPECT(map.legends.click(420.0f, 85.0f, 1) || map.legends.over(420.0f, 85.0f));
    EXPECT(filter(0x20u));
    map.legend_sync(d.ps, 480, 1);
    EXPECT(map.legends.control_open() && !map.legends.types_open());
    // The page away: the windows go with it, and come back with the page (the layer stays on).
    d.r.st.right_mode = ui::BookRight::Diplomacy;
    map.legend_sync(d.ps, 480, 1);
    const bool gone = !map.legends.control_open();
    d.r.st.right_mode = ui::BookRight::Map;
    map.legend_sync(d.ps, 480, 1);
    EXPECT(gone && map.legends.control_open());
    EXPECT(filter(0x20u));
    map.legend_sync(d.ps, 480, 1);
    EXPECT(!map.legends.control_open());
}
