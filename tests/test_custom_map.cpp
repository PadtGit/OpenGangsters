// A custom game's bigger city, up to 51 x 51 blocks. Every size is a whole city that runs, and a city
// with more blocks than the original's 1,280 holds more of what the original has several of.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "core/map/city_grid.h"
#include "core/sim/save_state.h"
#include "custom_rig.h"
#include "game/command_log.h"
#include "present/views/city_plan_view.h"

using goc::core::CustomRules;
using goc::core::Entity;
using goc::core::EntityKind;
using goc::core::Rule;
using goc::game::replay_state_hash;
using goctest::CustomRig;
using goctest::rules_with;

namespace {

CustomRules sized(int w, int h) { return rules_with({{Rule::MapWidth, w}, {Rule::MapHeight, h}}); }

// What stands and walks in a city.
struct Census {
    int citizens = 0, police = 0, trams = 0, cars = 0, shops = 0;
    int dept_stores = 0, churches = 0, schools = 0, newspapers = 0, radios = 0;
    int city_halls = 0, hospitals = 0, police_hqs = 0, docks = 0;
    std::array<int, 4> citizens_in{}, cars_in{};   // by quarter of the city
    int outside = 0, homes_outside = 0;
};

int quarter(const goc::core::CityGrid& g, int col, int row) {
    return (col >= static_cast<int>(g.fine_width()) / 2 ? 1 : 0) +
           (row >= static_cast<int>(g.fine_height()) / 2 ? 2 : 0);
}

bool inside(const goc::core::CityGrid& g, int col, int row) {
    return col >= 0 && row >= 0 && col < static_cast<int>(g.fine_width()) && row < static_cast<int>(g.fine_height());
}

Census census(const goc::core::World& w) {
    Census c;
    const auto& g = *w.grid();
    for (const Entity& e : w.entities().all()) {
        if (!e.alive || e.detached) continue;
        const bool person = e.kind == EntityKind::Person, vehicle = e.kind == EntityKind::Vehicle;
        if (!person && !vehicle) continue;
        const int col = static_cast<std::int16_t>(e.fine_col), row = static_cast<std::int16_t>(e.fine_row);
        if (vehicle && (e.raw_tag == 9 || e.raw_tag == 10)) continue;   // carriages wait above the map
        if (!inside(g, col, row)) {
            // -1: not on the map at all. A tram turns one square past the end of its line.
            const bool turning = vehicle && e.raw_tag == 8 && col <= static_cast<int>(g.fine_width()) &&
                                 row <= static_cast<int>(g.fine_height());
            if (col >= 0 && row >= 0 && !turning) {
                ++c.outside;
                std::printf("    off the map: kind %d tag %d at %d,%d\n", static_cast<int>(e.kind), e.raw_tag, col, row);
            }
            continue;
        }
        if (person && e.has_home && !inside(g, e.home_col, e.home_row)) ++c.homes_outside;
        if (person && e.raw_tag == 16) {
            ++c.citizens;
            ++c.citizens_in[static_cast<std::size_t>(quarter(g, col, row))];
        }
        if (person && (e.raw_tag == 17 || e.raw_tag == 18)) ++c.police;
        if (vehicle && e.raw_tag == 8) ++c.trams;
        if (vehicle && (e.raw_tag == 12 || e.raw_tag == 13)) {
            ++c.cars;
            ++c.cars_in[static_cast<std::size_t>(quarter(g, col, row))];
        }
    }
    for (std::size_t b = 0; b < static_cast<std::size_t>(g.width()) * g.height(); ++b) {
        switch (g.block_zone(b)) {
            case 0x31: ++c.dept_stores; break;
            case 0x05: case 0x44: case 0x45: case 0x46: ++c.churches; break;
            case 0x39: ++c.schools; break;
            case 0x07: ++c.newspapers; break;
            case 0x04: ++c.radios; break;
            case 0x2A: ++c.city_halls; break;
            case 0x2B: ++c.hospitals; break;
            case 0x2C: ++c.police_hqs; break;
            case 0x09: ++c.docks; break;
            default: break;
        }
    }
    for (const goc::core::Cell& cell : g.cells())
        if (cell.type == 3 && cell.master_col == 0xFFFF && cell.master_row == 0xFFFF) ++c.shops;
    return c;
}

void print(const char* what, const Census& c) {
    std::printf("    %s: %d citizens, %d police, %d cars, %d trams, %d businesses, %d department stores, "
                "%d churches, %d schools, %d newspapers, %d radio stations\n",
                what, c.citizens, c.police, c.cars, c.trams, c.shops, c.dept_stores, c.churches, c.schools,
                c.newspapers, c.radios);
}

// Every gang has its headquarters in its own quarter of the city, not huddled together. The original's
// quarters overlap: the middle column and row of blocks are in both.
void check_headquarters(const goc::core::World& w) {
    const auto& g = *w.grid();
    const int half_w = static_cast<int>(g.width()) / 2, half_h = static_cast<int>(g.height()) / 2;
    std::vector<std::pair<int, int>> blocks;
    for (const auto& gang : w.gangs()) {
        if (!gang.active || gang.hq_col < 0) continue;
        EXPECT(inside(g, gang.hq_col, gang.hq_row));
        blocks.emplace_back(gang.hq_col / 5, gang.hq_row / 5);
    }
    EXPECT(blocks.size() >= 2 && blocks.size() <= 4);
    std::array<int, 4> order{0, 1, 2, 3};   // a quarter for each headquarters, no two the same
    bool each_its_own = false;
    do {
        bool fits = blocks.size() <= 4;
        for (std::size_t k = 0; fits && k < blocks.size(); ++k) {
            const int x0 = order[k] % 2 ? half_w : 0, y0 = order[k] / 2 ? half_h : 0;
            fits = blocks[k].first >= x0 && blocks[k].first <= x0 + half_w &&
                   blocks[k].second >= y0 && blocks[k].second <= y0 + half_h;
        }
        each_its_own = each_its_own || fits;
    } while (std::next_permutation(order.begin(), order.end()));
    EXPECT(each_its_own);
}

void every_size(const char* tag, std::uint32_t seed) {
    CustomRig rig(tag);
    if (!rig.ok) { std::puts("  (skipped: no install)"); return; }
    for (const auto& [bw, bh] : {std::pair{40, 32}, {44, 36}, {48, 40}, {51, 51}, {40, 51}, {51, 32}}) {
        CustomRules r = sized(bw, bh);
        r.set(Rule::Money, 40000);   // so that 40 x 32 is a custom game too
        EXPECT(rig.city(seed, &r));
        if (!rig.world.grid()) continue;
        const auto& g = *rig.world.grid();
        EXPECT_EQ(static_cast<int>(g.width()), bw);
        EXPECT_EQ(static_cast<int>(g.height()), bh);
        const Census c = census(rig.world);
        char name[32];
        std::snprintf(name, sizeof name, "%dx%d seed %u", bw, bh, static_cast<unsigned>(seed));
        print(name, c);
        EXPECT_EQ(c.outside, 0);
        EXPECT_EQ(c.homes_outside, 0);
        for (int q = 0; q < 4; ++q) {
            EXPECT(c.citizens_in[static_cast<std::size_t>(q)] > 0);
            EXPECT(c.cars_in[static_cast<std::size_t>(q)] > 0);
        }
        EXPECT_EQ(c.city_halls, 1);
        EXPECT_EQ(c.police_hqs, 1);
        EXPECT(c.hospitals <= 1);   // the original drops one in about 1,000 cities
        check_headquarters(rig.world);
        // Every road junction has its own number: in a 51-block-wide city the original's 11 bits wrap.
        int gates = 0, wrong = 0;
        const auto& vertices = g.road_vertices();
        for (const goc::core::Cell& cell : g.cells()) {
            if (!cell.vertex_gate) continue;
            ++gates;
            const std::size_t i = (cell.word30 & 0x1FFE0u) >> 5;
            if (i >= vertices.size() || !vertices[i].present ||
                std::abs(static_cast<int>(vertices[i].x) - static_cast<int>(cell.fine_col)) > 9 ||
                std::abs(static_cast<int>(vertices[i].y) - static_cast<int>(cell.fine_row)) > 9)
                ++wrong;
        }
        EXPECT(gates > 1000);
        EXPECT_EQ(wrong, 0);
    }
}

// Where the things that move were last seen, and how many of them have moved since the first look.
struct Watch {
    std::map<std::size_t, std::pair<int, int>> first;
    std::set<std::size_t> moved;
    std::array<std::set<std::size_t>, 4> cars, police, citizens;   // movers seen in each quarter
    std::set<std::size_t> past;   // cars that drove past the original's last column or row

    void look(const goc::core::World& w) {
        const auto& g = *w.grid();
        const auto& all = w.entities().all();
        for (std::size_t i = 0; i < all.size(); ++i) {
            const Entity& e = all[i];
            const int col = static_cast<std::int16_t>(e.fine_col), row = static_cast<std::int16_t>(e.fine_row);
            if (!e.alive || e.detached || !inside(g, col, row)) continue;
            const auto [at, fresh] = first.try_emplace(i, col, row);
            if (fresh || at->second == std::pair{col, row}) continue;
            moved.insert(i);
            const auto q = static_cast<std::size_t>(quarter(g, col, row));
            if (e.kind == EntityKind::Vehicle && (e.raw_tag == 12 || e.raw_tag == 13)) {
                cars[q].insert(i);
                if (col >= 200 || row >= 160) past.insert(i);
            }
            if (e.kind == EntityKind::Person && (e.raw_tag == 17 || e.raw_tag == 18)) police[q].insert(i);
            if (e.kind == EntityKind::Person && e.raw_tag == 16) citizens[q].insert(i);
        }
    }
    int count(const goc::core::World& w, int tag) const {
        int n = 0;
        for (const std::size_t i : moved)
            if (i < w.entities().all().size() && w.entities().all()[i].raw_tag == tag &&
                w.entities().all()[i].kind == EntityKind::Vehicle)
                ++n;
        return n;
    }
};

// `weeks` weeks of the city. A car that sticks makes the mover spin, and that ends the test program
// (test_main.cpp sets mover_spin_fatal).
void run_city(CustomRig& rig, int weeks, const char* name) {
    Watch watch;
    watch.look(rig.world);
    auto& w = rig.world;
    w.set_planning_enabled(false);
    if (w.planning()) w.begin_working_week();
    w.set_ticks_per_week(400);
    const unsigned stop = w.week() + static_cast<unsigned>(weeks);
    for (int step = 0; w.week() < stop && step < 100000; ++step) {
        w.advance(0.03);
        if (w.planning()) w.begin_working_week();
        if (step % 50 == 0) watch.look(w);
    }
    watch.look(w);
    EXPECT_EQ(w.week(), stop);
    const Census c = census(w);
    print(name, c);
    EXPECT_EQ(c.outside, 0);
    EXPECT_EQ(c.homes_outside, 0);
    for (std::size_t q = 0; q < 4; ++q) {
        std::printf("    quarter %d: %d cars, %d policemen, %d citizens moved through it\n", static_cast<int>(q),
                    static_cast<int>(watch.cars[q].size()), static_cast<int>(watch.police[q].size()),
                    static_cast<int>(watch.citizens[q].size()));
        EXPECT(!watch.cars[q].empty());
        EXPECT(!watch.police[q].empty());
        EXPECT(!watch.citizens[q].empty());
    }
    const int trams = watch.count(w, 8), trains = watch.count(w, 9);
    std::printf("    week %u: %d of %d trams and %d train engines have moved\n", w.week(), trams, c.trams, trains);
    EXPECT(trams * 10 >= c.trams * 9);
    std::printf("    %d cars have driven past column 200 or row 160\n", static_cast<int>(watch.past.size()));
    EXPECT(watch.past.size() > 10);
}

}  // namespace

GOC_TEST(cg16_map_every_size_is_a_city_one) { every_size("size_a", 7); }
GOC_TEST(cg16_map_every_size_is_a_city_two) { every_size("size_b", 1234); }

// The City Plan draws its ring of edge tiles round the city's own edge (the original hard-codes 40 x 32).
GOC_TEST(cg16_map_city_plan_edge) {
    using View = goc::present::CityPlanView;
    EXPECT_EQ(View::border_frame(40, 10), 1);           // the right edge of the original's city
    EXPECT_EQ(View::border_frame(40, 10, 51, 51), -1);  // inside a bigger one
    EXPECT_EQ(View::border_frame(51, 10, 51, 51), 1);
    EXPECT_EQ(View::border_frame(10, 51, 51, 51), 3);
    EXPECT_EQ(View::border_frame(51, 51, 51, 51), 7);
}

GOC_TEST(cg16_map_a_bigger_city_holds_more) {
    CustomRig rig("holds");
    if (!rig.ok) { std::puts("  (skipped: no install)"); return; }
    CustomRules stock = rules_with({{Rule::Money, 40000}});
    EXPECT(rig.city(7, &stock));
    const Census small = census(rig.world);
    print("40x32", small);
    CustomRules big_rules = sized(51, 51);
    EXPECT(rig.city(7, &big_rules));
    const Census big = census(rig.world);
    print("51x51", big);
    // 2,601 blocks against 1,280.
    EXPECT_EQ(small.police, 400);
    EXPECT_EQ(big.police, 813);
    EXPECT(big.citizens > small.citizens * 19 / 10);
    EXPECT_EQ(small.trams, 64);
    EXPECT_EQ(big.trams, 104);   // twice the city, but no more than its lines have room for
    // The traffic (150 at most, in proportion in the bigger city) and the gangs' and police cars.
    EXPECT(big.cars >= small.cars + 140);
    EXPECT(big.shops > small.shops * 3 / 2);
    EXPECT(big.dept_stores >= small.dept_stores + 4);
    EXPECT(big.churches >= small.churches + 2);
    EXPECT(big.schools >= small.schools + 2);
    // One of each stays one, and the four newspapers and radio stations serve a quarter each.
    EXPECT_EQ(big.city_halls, 1);
    EXPECT_EQ(big.police_hqs, 1);
    EXPECT_EQ(big.docks, small.docks);
    EXPECT_EQ(big.newspapers, small.newspapers);
    EXPECT_EQ(big.radios, small.radios);
    // The settings count on top of the size: "Citizens 1,000" is 1,000 in a city of the original's size.
    CustomRules few = sized(51, 51);
    few.set(Rule::People, 1000);
    few.set(Rule::Police, 100);
    few.set(Rule::BusinessBlocks, 50);
    EXPECT(rig.city(7, &few));
    const Census thin = census(rig.world);
    print("51x51, 1000 citizens, 100 police, business 50%", thin);
    EXPECT_EQ(thin.police, 203);
    EXPECT(thin.citizens < big.citizens * 6 / 10);
    EXPECT(thin.shops < big.shops * 8 / 10);
}

GOC_TEST(cg16_map_a_big_city_runs_four_weeks) {
    CustomRig a("run_from"), b("run_to");
    if (!a.ok || !b.ok) { std::puts("  (skipped: no install)"); return; }
    const CustomRules rules = sized(51, 51);
    EXPECT(a.city(1234, &rules));   // a city with one of the rivals' headquarters far down
    run_city(a, 4, "51x51 after four weeks");
    // The other gangs hold ground past the original's 40 x 32 blocks.
    const auto& g = *a.world.grid();
    int far = 0, held = 0;
    for (std::uint32_t br = 0; br < g.height(); ++br)
        for (std::uint32_t bc = 0; bc < g.width(); ++bc) {
            const auto* claims = g.block_claims(bc, br);
            if (!claims || ((*claims)[1] == 0 && (*claims)[2] == 0 && (*claims)[3] == 0)) continue;
            ++held;
            if (bc >= 40 || br >= 32) ++far;
        }
    std::printf("    the rivals hold %d blocks, %d of them past column 40 or row 32\n", held, far);
    EXPECT(far > 0);
    const std::filesystem::path file = goctest::temp_fixture("cg16_big_save");
    EXPECT(goc::core::save_world_state(a.world, a.session->scene_name, file.string()));
    const auto back = b.session->start_save(file.string(), 1, 1, "");
    EXPECT(back.started);
    if (back.started) {
        EXPECT_EQ(static_cast<int>(b.world.grid()->width()), 51);
        EXPECT(a.world.grid()->searched_whole());
        EXPECT(b.world.grid()->searched_whole());   // the loaded city is searched whole too
        EXPECT_EQ(replay_state_hash(b.world), replay_state_hash(a.world));
        a.world.debug_run_ticks(200);
        b.world.debug_run_ticks(200);
        EXPECT_EQ(replay_state_hash(b.world), replay_state_hash(a.world));
    } else {
        std::printf("    %s\n", back.load_fail_detail.c_str());
    }
    std::error_code ec;
    std::filesystem::remove(file, ec);
}

GOC_TEST(cg16_map_a_tall_city_runs) {
    CustomRig rig("tall");
    if (!rig.ok) { std::puts("  (skipped: no install)"); return; }
    const CustomRules rules = sized(40, 51);
    EXPECT(rig.city(1234, &rules));
    run_city(rig, 2, "40x51 after two weeks");
}

GOC_TEST(cg16_map_a_wide_city_runs) {
    CustomRig rig("wide");
    if (!rig.ok) { std::puts("  (skipped: no install)"); return; }
    const CustomRules rules = sized(51, 32);
    EXPECT(rig.city(1234, &rules));
    run_city(rig, 2, "51x32 after two weeks");
}

// The original gives every shopkeeper his feelings about each gang by how far he is from its headquarters,
// over its 200 x 160 squares. A bigger city gets it everywhere.
GOC_TEST(cg16_map_the_far_side_knows_the_gangs) {
    CustomRig rig("feelings");
    if (!rig.ok) { std::puts("  (skipped: no install)"); return; }
    const CustomRules rules = sized(51, 51);
    EXPECT(rig.city(991, &rules));
    int total = 0;
    for (std::size_t gi = 0; gi < 4 && gi < rig.world.gangs().size(); ++gi) {
        const auto& gang = rig.world.gangs()[gi];
        if (!gang.active || gang.hq_col < 0) continue;
        int near = 0, near_ok = 0, far = 0, far_ok = 0;
        for (const goc::core::Cell& c : rig.world.grid()->cells()) {
            if (c.fine_col < 200 && c.fine_row < 160) continue;
            if (c.master_col != 0xFFFF || c.master_row != 0xFFFF) continue;
            if (c.type < 1 || c.type > 10 || !c.occupied || c.premises || c.runner_gang >= 0) continue;
            const double dx = 96.0 * (c.fine_col - gang.hq_col), dy = 96.0 * (c.fine_row - gang.hq_row);
            const int band = static_cast<int>(std::sqrt(dx * dx + dy * dy)) / 480;   // blocks from the HQ
            if (band <= 10) {
                ++near;
                if (c.occ_fear[gi] >= 50) ++near_ok;   // the least a near one starts with
            } else {
                ++far;
                if (c.occ_hostility[gi] >= 2 * band) ++far_ok;
            }
        }
        std::printf("    gang %d, past column 200 or row 160: %d of %d near, %d of %d far\n",
                    static_cast<int>(gi), near_ok, near, far_ok, far);
        EXPECT_EQ(near_ok, near);
        EXPECT_EQ(far_ok, far);
        total += near + far;
    }
    EXPECT(total > 1000);
}

// A telegram names the streets round a place; the original's city has a name for every square.
GOC_TEST(cg16_map_every_square_has_an_address) {
    CustomRig rig("addresses");
    if (!rig.ok) { std::puts("  (skipped: no install)"); return; }
    for (const auto& [bw, bh] : {std::pair{51, 51}, {40, 51}, {51, 32}}) {
        const CustomRules rules = sized(bw, bh);
        EXPECT(rig.city(7, &rules));
        if (!rig.world.grid()) continue;
        int blank = 0;
        for (int y = 0; y < 5 * bh; ++y)
            for (int x = 0; x < 5 * bw; ++x) {
                const std::string at = rig.world.telegram_location_60c590(x, y);
                if (at.empty() || at.find("(null)") != std::string::npos) ++blank;
            }
        std::printf("    %dx%d: %d squares without an address\n", bw, bh, blank);
        EXPECT_EQ(blank, 0);
    }
}

// A tram coming back onto its line waits until the one ahead is 40 squares in (32 going north and south).
// With more trams than that leaves room for, some stand off the map for good. A tram started on a crossing
// can be taken for one on the other line, and fills that one.
GOC_TEST(cg16_map_a_tram_line_holds_its_trams) {
    CustomRig rig("tram_lines");
    if (!rig.ok) { std::puts("  (skipped: no install)"); return; }
    for (const auto& [bw, bh, seed] : {std::array{51, 51, 7}, {40, 51, 7}, {51, 32, 777}}) {
        const CustomRules rules = sized(bw, bh);
        EXPECT(rig.city(static_cast<std::uint32_t>(seed), &rules));
        std::map<std::array<int, 3>, int> on_rail;
        int wrong_way = 0;   // north and south or not, the line, the rail
        for (std::size_t k = 0; k < rig.world.rail().tram_count(); ++k) {
            std::uint32_t entity = 0;
            bool vertical = false;
            int fixed = 0, rail = 0;
            if (!rig.world.rail().debug_tram_run(k, entity, vertical, fixed, rail)) continue;
            ++on_rail[{vertical ? 1 : 0, fixed, rail}];
            // Off its starting place a north-south tram is across the square, an east-west one down it.
            if (vertical != (rig.world.entities().all()[entity].sub_x != 48)) ++wrong_way;
        }
        int most_ew = 0, most_ns = 0;
        for (const auto& [at, n] : on_rail) (at[0] ? most_ns : most_ew) = std::max(at[0] ? most_ns : most_ew, n);
        std::printf("    %dx%d: %zu rails, at most %d trams going east or west and %d north or south\n", bw, bh,
                    on_rail.size(), most_ew, most_ns);
        EXPECT_EQ(on_rail.size(), std::size_t{16});
        EXPECT_EQ(wrong_way, 0);
        EXPECT(most_ew >= 4 && most_ew * 40 <= 5 * bw);
        EXPECT(most_ns >= 4 && most_ns * 32 <= 5 * bh);
    }
}

// The police come from one headquarters, wherever in the city they are wanted: a raid on the far corner of
// the biggest city gets there.
GOC_TEST(cg16_map_the_police_reach_the_far_corner) {
    CustomRig rig("police_far");
    if (!rig.ok) { std::puts("  (skipped: no install)"); return; }
    const CustomRules rules = sized(51, 51);
    EXPECT(rig.city(64, &rules));
    goc::core::World& w = rig.world;
    w.debug_run_ticks(2);
    const goc::core::Cell* site = nullptr;
    for (const goc::core::Cell& c : w.grid()->cells()) {
        if (!c.is_business() || c.master_col != 0xFFFF || c.master_row != 0xFFFF) continue;
        if (!site || c.fine_col + c.fine_row > site->fine_col + site->fine_row) site = &c;
    }
    EXPECT(site != nullptr);
    if (!site) return;
    const int col = site->fine_col, row = site->fine_row;
    EXPECT(col >= 200 && row >= 160);
    // A solved F.B.I. case about that place, which the police answer with a raid.
    goc::core::CrimeEvent crime;
    crime.serial = w.justice().next_serial();
    w.justice().set_next_serial(crime.serial + 1);
    crime.order_type = 5;
    crime.state = goc::core::CrimeState::Solved;
    crime.owner = 1;
    crime.gang = 0;
    crime.suspicion = 100;
    crime.col = static_cast<std::uint16_t>(col);
    crime.row = static_cast<std::uint16_t>(row);
    w.justice().crimes_mutable().push_back(crime);
    w.debug_run_police_raids();
    EXPECT_EQ(w.raid_squads().squads().size(), std::size_t{1});
    if (w.raid_squads().squads().size() != 1) return;
    const int from_col = w.raid_squads().squads().front().station_col;
    const int from_row = w.raid_squads().squads().front().station_row;
    int ticks = 0;
    while (ticks < 30000 && !w.raid_squads().squads().empty() &&
           w.raid_squads().squads().front().phase == goc::core::RaidSquadPhase::Travel) {
        w.debug_run_ticks(50);
        ticks += 50;
    }
    int near = 0, members = 0;
    if (!w.raid_squads().squads().empty())
        for (const auto& m : w.raid_squads().squads().front().members) {
            const auto& e = w.entities().all()[m.index1 - 1];
            ++members;
            if (std::abs(static_cast<int>(e.fine_col) - col) <= 10 &&
                std::abs(static_cast<int>(e.fine_row) - row) <= 10)
                ++near;
        }
    std::printf("    from %d,%d to %d,%d: %d of %d men there after %d steps\n", from_col, from_row, col, row,
                near, members, ticks);
    EXPECT(ticks < 30000);
    EXPECT(members > 0 && near == members);
}
