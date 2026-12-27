// A Session a test can start custom games in (the app's own path, no window).
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "core/rules/custom_rules.h"
#include "core/sim/save_state.h"
#include "core/sim/world.h"
#include "game/app.h"
#include "game/app_assets.h"
#include "game/session.h"
#include "game/settings.h"
#include "game/sim_commands.h"
#include "platform/vfs/vfs.h"
#include "test_framework.h"

namespace goctest {

struct CustomRig {
    using Rules = goc::core::CustomRules;

    goc::platform::Vfs vfs{GOC_GAME_ROOT};
    goc::game::AppAssets assets;
    goc::game::AppConfig cfg;
    std::filesystem::path ini;
    std::unique_ptr<goc::game::Settings> settings;
    goc::core::World world;
    std::unique_ptr<goc::game::SimCommands> cmd;
    std::unique_ptr<goc::game::AppContext> ctx;
    std::unique_ptr<goc::game::Session> session;
    bool ok = false;   // false without the original game's files: the test skips

    explicit CustomRig(const char* tag) {
        if (!assets.load(vfs)) return;
        cfg.game_root = GOC_GAME_ROOT;
        cfg.scene = "Scene1";
        ini = std::filesystem::path(temp_fixture_dir(std::string("cg16_") + tag).string() + ".ini");
        std::error_code ec;
        std::filesystem::remove(ini, ec);
        settings = std::make_unique<goc::game::Settings>(ini);
        cmd = std::make_unique<goc::game::SimCommands>(world);
        ctx = std::make_unique<goc::game::AppContext>(
            goc::game::AppContext{cfg, vfs, assets, *settings, world, world, *cmd});
        session = std::make_unique<goc::game::Session>(*ctx);
        ok = true;
    }
    ~CustomRig() {
        std::error_code ec;
        std::filesystem::remove(ini, ec);
    }

    // A new city: a normal New Game without rules, else a custom game (also when nothing is changed).
    bool city(std::uint32_t seed, const Rules* rules = nullptr, std::vector<goc::core::ModFile> files = {}) {
        goc::game::Session::CustomGamePtr game;
        if (rules)
            game = std::make_shared<const goc::core::CustomGame>(goc::core::CustomGame{*rules, std::move(files)});
        const int normal = goc::core::rule_def(goc::core::Rule::Attitude).stock;
        return session->generate_scene(seed, 1, normal, "", nullptr, std::move(game));
    }
    // Weeks without the planning window, as the app's autoplay runs them.
    void weeks(unsigned n, int ticks_per_week = 400) {
        world.set_planning_enabled(false);
        if (world.planning()) world.begin_working_week();
        world.set_ticks_per_week(ticks_per_week);
        const unsigned stop = world.week() + n;
        for (int guard = 0; world.week() < stop && guard < 400000; ++guard) {
            world.advance(0.03);
            if (world.planning()) world.begin_working_week();
        }
    }
};

// The parts of two games' saves that differ, for a message when their state hashes do.
inline std::string differing_parts(const goc::core::World& a, const goc::core::World& b) {
    const auto one = goc::core::debug_save_section_hashes(a), two = goc::core::debug_save_section_hashes(b);
    std::string out;
    for (std::size_t i = 0; i < one.size() && i < two.size(); ++i)
        if (one[i].second != two[i].second && one[i].first != "hdr_meta") out += " " + one[i].first;
    return out;
}

inline goc::core::CustomRules rules_with(
    std::initializer_list<std::pair<goc::core::Rule, std::int32_t>> values) {
    goc::core::CustomRules r;
    for (const auto& [id, v] : values) r.set(id, v);
    return r;
}

}  // namespace goctest
