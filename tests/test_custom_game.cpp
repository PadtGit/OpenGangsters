// The custom game. Its settings table and text, what every setting reaches, the save, and above all
// that a custom game with nothing changed is the normal New Game.
#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "core/map/city_grid.h"
#include "core/rules/custom_rules.h"
#include "core/rules/rule_tables.h"
#include "core/sim/save_state.h"
#include "custom_rig.h"
#include "game/command_log.h"

using goc::core::CustomGame;
using goc::core::CustomRules;
using goc::core::Rule;
using goc::core::RuleDef;
using goc::core::RuleKind;
using goc::game::replay_state_hash;
using goctest::CustomRig;
using goctest::rules_with;
namespace fs = std::filesystem;

namespace {

constexpr std::uint32_t kSeed = 20260712;

std::vector<char> bytes_of(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}

// Everything a setting can reach before the first tick, as one text per part of the game.
std::map<std::string, std::string> reach(const CustomRig& rig) {
    const auto& w = rig.world;
    std::map<std::string, std::string> out;
    out["world"] = std::to_string(replay_state_hash(w));
    out["economy"] = std::to_string(w.economy_strength());
    out["opponents"] = std::to_string(w.opponents_ai());
    out["bugs"] = std::to_string(w.fix_original_bugs());
    const auto& v = w.victory();
    out["goal"] = std::to_string(v.type) + "/" + std::to_string(v.target_blocks) + "/" +
                  std::to_string(v.target_assets) + "/" + std::to_string(v.target_weeks);
    return out;
}

}  // namespace

GOC_TEST(cg16_settings_table_is_sound) {
    std::set<std::string> keys, labels;
    std::size_t at = 0;
    for (const RuleDef& d : goc::core::rule_defs()) {
        EXPECT_EQ(static_cast<std::size_t>(d.id), at++);
        const std::string key = d.key, label = d.label, help = d.help;
        EXPECT(keys.insert(key).second);
        EXPECT(labels.insert(std::string(goc::core::rule_page_name(d.page)) + "/" + label).second);
        EXPECT(!key.empty() && key.find_first_of("=:# \r\n") == std::string::npos);
        EXPECT(!label.empty() && label.size() <= 26);
        EXPECT(!help.empty() && help.back() == '.' && help.size() <= 92);
        EXPECT(d.lo < d.hi && d.step > 0 && d.lo <= d.stock && d.stock <= d.hi);
        // The buttons step from one end to the other and must not miss the original's value.
        EXPECT_EQ((d.stock - d.lo) % d.step, 0);
        EXPECT_EQ((d.hi - d.lo) % d.step, 0);
        if (d.kind == RuleKind::Choice) {
            EXPECT_EQ(d.lo, 0);
            for (int i = d.lo; i <= d.hi; ++i) EXPECT(d.names[static_cast<std::size_t>(i)] != nullptr);
        }
        for (const std::int32_t v : {d.lo, d.stock, d.hi}) EXPECT(!goc::core::rule_value_text(d, v).empty());
        EXPECT_EQ(goc::core::find_rule(d.key), &d);
        EXPECT_EQ(CustomRules{}.get(d.id), d.stock);
    }
    EXPECT_EQ(at, goc::core::kRuleCount);
    EXPECT(goc::core::find_rule("nothing") == nullptr);
}

GOC_TEST(cg16_rules_text_round_trip) {
    CustomRules r;
    EXPECT(!r.changed());
    EXPECT(r.text().empty());
    EXPECT(CustomRules::parse("").value_or(rules_with({{Rule::Police, 0}})) == r);
    // Every setting at both ends.
    for (const bool high : {false, true}) {
        CustomRules all;
        for (const RuleDef& d : goc::core::rule_defs()) all.set(d.id, high ? d.hi : d.lo);
        all.set_amount("Pool hall", 0);
        all.set_amount("Boxing gym", goc::core::kAmountMax);
        std::string problem;
        const auto back = CustomRules::parse(all.text(), &problem);
        EXPECT(back.has_value());
        if (!back) { std::printf("  %s\n", problem.c_str()); continue; }
        EXPECT(*back == all);
        EXPECT_EQ(back->text(), all.text());
    }
    // Out of range is brought in by set and refused in a file.
    r.set(Rule::Police, 100000);
    EXPECT_EQ(r.get(Rule::Police), goc::core::rule_def(Rule::Police).hi);
    r.reset(Rule::Police);
    EXPECT(!r.changed());
    for (const char* bad : {"police=100000", "police=abc", "police", "polize=5", "business:=5", "business:Gym=9999"}) {
        std::string problem;
        EXPECT(!CustomRules::parse(bad, &problem).has_value());
        EXPECT(!problem.empty());
    }
    // A preset from another version: what it knows is taken and the rest reported.
    std::vector<std::string> skipped;
    const CustomRules loose = CustomRules::parse_loose("police=25\nzeppelins=3\n", &skipped);
    EXPECT_EQ(loose.get(Rule::Police), 25);
    EXPECT_EQ(skipped.size(), std::size_t{1});
}

// On a ready-made map the unchanged setting is the map's own, which is passive; Normal has its own number there.
GOC_TEST(cg16_rules_opponents_on_a_map) {
    using goc::core::rivals_attitude;
    CustomRules r;
    EXPECT(rivals_attitude(r, false) == 1 && rivals_attitude(r, true) == 0);
    for (const int v : {0, 2, 3}) {
        r.set(Rule::Attitude, v);
        EXPECT(rivals_attitude(r, false) == v && rivals_attitude(r, true) == v);
    }
    r.set(Rule::Attitude, goc::core::kNormalOnMap);
    EXPECT(rivals_attitude(r, false) == 1 && rivals_attitude(r, true) == 1);
}

GOC_TEST(cg16_nothing_changed_leaves_the_tables_alone) {
    CustomRig rig("tables");
    if (!rig.ok) { std::puts("  (skipped: no install)"); return; }
    const auto& a = rig.assets;
    EXPECT(a.game_constants && a.crime_table && a.combat);
    if (!a.game_constants || !a.crime_table || !a.combat) return;
    const auto t = goc::core::make_custom_tables({}, &*a.game_constants, &*a.crime_table, &*a.combat);
    for (std::size_t i = 0; i < a.game_constants->size(); ++i)
        EXPECT_EQ(t->constants->at(i), a.game_constants->at(i));
    auto crime = *a.crime_table;
    for (std::size_t i = 0; i < crime.size(); ++i) {
        const auto &was = crime.row(i), &is = (*t->crime)[i];
        EXPECT_EQ(is.order_time, was.order_time);
        EXPECT_EQ(is.suspicion, was.suspicion);
    }
    auto was = *a.combat, is = *t->combat;
    EXPECT(is.edit_hit() == was.edit_hit());
    EXPECT(is.edit_damage() == was.edit_damage());
}

GOC_TEST(cg16_nothing_changed_is_the_normal_new_game) {
    CustomRig normal("normal"), custom("custom");
    if (!normal.ok || !custom.ok) { std::puts("  (skipped: no install)"); return; }
    const CustomRules stock;
    EXPECT(normal.city(kSeed));
    EXPECT(custom.city(kSeed, &stock));
    EXPECT(custom.world.custom_game() == nullptr);
    EXPECT(reach(custom) == reach(normal));
    for (int part = 0; part < 4; ++part) {
        normal.world.debug_run_ticks(300);
        custom.world.debug_run_ticks(300);
        EXPECT_EQ(replay_state_hash(custom.world), replay_state_hash(normal.world));
    }
    normal.weeks(2);
    custom.weeks(2);
    EXPECT_EQ(replay_state_hash(custom.world), replay_state_hash(normal.world));
    // Its save is a normal game's, byte for byte.
    const fs::path a = goctest::temp_fixture("cg16_same_a"), b = goctest::temp_fixture("cg16_same_b");
    EXPECT(goc::core::save_world_state(normal.world, normal.session->scene_name, a.string()));
    EXPECT(goc::core::save_world_state(custom.world, custom.session->scene_name, b.string()));
    EXPECT(!bytes_of(a).empty());
    EXPECT(bytes_of(a) == bytes_of(b));
    fs::remove(a);
    fs::remove(b);
}
