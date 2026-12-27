// The tables the screens read are the playing game's, which may be a mod's. The world has them from
// Session::inject_tables; the player's own serve a world without (a table-less fixture).
#pragma once

#include "core/sim/world.h"
#include "game/app_assets.h"

namespace goc::game {

inline const data::EconomicsTable* playing_economics(const core::World& w, const AppAssets& a) {
    return w.economics_table() ? w.economics_table() : a.econ ? &*a.econ : nullptr;
}

inline const data::NamesDat* playing_names(const core::World& w, const AppAssets& a) {
    return w.names() ? w.names() : a.names_dat ? &*a.names_dat : nullptr;
}

}  // namespace goc::game
