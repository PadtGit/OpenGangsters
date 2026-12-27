// The front-end menu over stub hooks, for the tests of its pages (test_menu_screen, test_custom_setup).
#pragma once

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/sim/world.h"
#include "game/app.h"
#include "game/app_assets.h"
#include "game/app_context.h"
#include "game/app_dumps.h"
#include "game/display_modes.h"
#include "game/frame_context.h"
#include "game/menu_catalog.h"
#include "game/page_transitions.h"
#include "game/settings.h"
#include "game/sim_commands.h"
#include "game/ui/hud_style.h"
#include "game/ui/menu_screen.h"
#include "game/ui/page_space.h"
#include "platform/audio/audio.h"
#include "platform/sdl/sdl_platform.h"
#include "platform/vfs/vfs.h"
#include "present/camera/camera.h"
#include "test_framework.h"

namespace goctest::menu {

namespace fs = std::filesystem;
using goc::game::FrameContext;
using goc::game::MenuPage;
using goc::game::Selection;
using goc::game::ui::MenuWidget;
using goc::game::ui::UiCue;
using namespace goc::game::ui::menu_id;

struct CueLog final : goc::game::ui::UiCues {
    std::vector<std::pair<UiCue, float>> rows;
    void play(UiCue c) override { rows.emplace_back(c, 0.0f); }
};

inline goc::platform::AudioSystem& shared_audio() {
    static goc::platform::AudioSystem a;
    return a;
}

// One rig: the install's VFS (the catalog scan; empty lists without it), no
// asset banks (the layout and the input never read them), a fresh settings
// file, a default World, the menu over a 1024x768 frame (the 800 rung:
// page point -> screen (112 + 1.25x, 84 + 1.25y)).
struct Rig {
    goc::platform::Vfs vfs{GOC_GAME_ROOT};
    goc::game::AppAssets assets;
    goc::game::AppConfig cfg;
    std::unique_ptr<goc::game::Settings> settings;
    goc::core::World world;
    goc::game::SimCommands cmd{world};
    std::unique_ptr<goc::game::AppContext> ctx;
    CueLog cues;
    goc::game::MenuCatalog catalog{vfs, "Scene1"};
    goc::game::PageTransitions transitions;
    goc::game::DisplayModes display;
    std::vector<goc::game::HofRecord> hof;
    int hof_highlight = -1;
    std::unique_ptr<goc::game::ui::MenuScreen> menu;
    goc::present::Framebuffer fb;
    goc::present::Camera cam;
    Selection sel;
    int quits = 0, starts = 0, resumes = 0;
    std::string last_pick;

    explicit Rig(const std::string& tag) {
        const fs::path ini = fs::path(
            goctest::temp_fixture_dir("goc_menu_" + tag).string() + ".ini");
        std::error_code ec;
        fs::remove(ini, ec);
        settings = std::make_unique<goc::game::Settings>(ini);
        ctx = std::make_unique<goc::game::AppContext>(goc::game::AppContext{
            cfg, vfs, assets, *settings, world, world, cmd});
        build_menu();
        fb.w = 1024;
        fb.h = 768;
        fb.px.assign(static_cast<std::size_t>(fb.w) * fb.h,
                     goc::assets::Rgba{0, 0, 0, 255});
    }
    // (Re)build the screen over the rig's services (the asset rig rebuilds
    // it once the install's banks are loaded — production order).
    void build_menu() {
        menu = std::make_unique<goc::game::ui::MenuScreen>(
            *ctx, catalog, transitions, display, shared_audio(), cues, hof,
            hof_highlight);
        menu->hooks.quit = [this] { ++quits; };
        menu->hooks.start = [this](const std::string& p) {
            ++starts;
            last_pick = p;
        };
    }
    FrameContext frame() { return FrameContext{fb, cam, 2, sel}; }
    // One menu frame: timers, layout, input.
    void step(const goc::platform::InputFrame& in) {
        FrameContext fc = frame();
        transitions.tick(1.0 / 60.0);
        if (transitions.at_black()) {
            if (std::function<void()> swap = transitions.take_pending())
                swap();
            transitions.begin_in(5, 0);
        }
        goc::platform::InputFrame f = in;
        transitions.filter_input(f);
        menu->tick(1.0 / 60.0);
        menu->layout(fc);
        menu->update(fc, f);
    }
    // Idle frames until any transition completes.
    void settle() {
        for (int i = 0; i < 200 && transitions.active(); ++i) step({});
        step({});
    }
    // A press at page point (x,y).
    void click_page(int x, int y) {
        const goc::game::ui::PageSpace ps =
            goc::game::ui::canvas_space(fb.w, fb.h);
        goc::platform::InputFrame in;
        in.clicked = true;
        in.click_x = static_cast<float>(ps.X(x));
        in.click_y = static_cast<float>(ps.Y(y));
        in.mouse_x = in.click_x;
        in.mouse_y = in.click_y;
        step(in);
    }
    const MenuWidget* item(int id) const {
        for (const MenuWidget& w : menu->items())
            if (w.id == id) return &w;
        return nullptr;
    }
    // A press at window point (x,y), optionally held (a drag start).
    void click_win(float x, float y, bool held = false) {
        goc::platform::InputFrame in;
        in.clicked = true;
        in.click_x = x;
        in.click_y = y;
        in.mouse_x = x;
        in.mouse_y = y;
        in.lmb_down = held;
        step(in);
    }
};

// The pixels of one page at 640x480 (the 640 rung maps page px 1:1), with
// the install's asset banks; false when the install's fonts are missing.
struct PaintRig : Rig {
    bool ok = false;
    explicit PaintRig(const std::string& tag) : Rig(tag) {
        ok = assets.load(vfs) && assets.ui_font.has_value();
        build_menu();   // the banks exist now (the head pools, the fonts)
        fb.w = 640;
        fb.h = 480;
        fb.px.assign(static_cast<std::size_t>(fb.w) * fb.h,
                     goc::assets::Rgba{0, 0, 0, 255});
    }
    void paint(MenuPage page) {
        menu->state.page = page;
        FrameContext fc = frame();
        menu->layout(fc);
        menu->hit(fc, -1.0f, -1.0f);
        menu->draw(fc);
    }
    // Pixels of exactly `c` inside the page rect (x,y,w,h).
    int count(goc::assets::Rgba c, int x, int y, int w, int h) const {
        int n = 0;
        for (int yy = y; yy < y + h; ++yy)
            for (int xx = x; xx < x + w; ++xx) {
                const goc::assets::Rgba p =
                    fb.px[static_cast<std::size_t>(yy) * fb.w + xx];
                if (p.r == c.r && p.g == c.g && p.b == c.b) ++n;
            }
        return n;
    }
};

}  // namespace goctest::menu
