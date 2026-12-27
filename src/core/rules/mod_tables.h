// The data files of a mod. Players of the original changed the game by editing its tables; a custom
// game may bring such files along (CustomGame::files), and they stand in for the player's own in that game
// only. A file is checked against the shape of the original's: a half-edited one must stop the start with its
// name and the reason, not build a broken city.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/rules/custom_rules.h"
#include "data/names/names_dat.h"
#include "data/xtx/combat_tables.h"
#include "data/xtx/constants.h"
#include "data/xtx/gen_tables.h"
#include "data/xtx/xtx_tables.h"

namespace goc::core {

// The files a mod may hold, in the order a game keeps them.
struct ModFileKind {
    const char* name;    // ModFile::name, "Constants.txt"
    const char* shown;   // as a player reads it, "Constants"
    bool new_city_only;  // a ready-made map's own file holds this; only a New City takes it from a mod
};
std::span<const ModFileKind> mod_file_kinds();

// A mod's tables. Empty where it has no such file: the player's own serves.
struct ModTables {
    std::optional<data::GameConstants> constants;
    std::optional<data::CrimeTable> crime;
    std::vector<std::vector<int>> hit, damage;
    std::optional<data::EconomicsTable> economics;
    std::optional<data::IllegalEconomicsTable> illegal_economics;
    std::optional<data::IntTable> income_groups, running_costs, empty_land_cost, illegal_profit, suspicion;
    std::optional<data::MarketShareTable> market_share;
    std::optional<std::array<std::uint8_t, 5>> land_value_reductions;
    std::optional<data::CartTable> cart;
    std::optional<data::CharGenTable> chargen;
    std::optional<data::HoodsTable> hoods;
    std::optional<data::NamesDat> names;
    std::vector<std::string> street_ver, street_hor;

    // The tables a New City is made from: the player's own with the mod's in their places. The businesses
    // keep the player's names, which the custom game's amounts go by.
    void overlay(data::EconomyTables& own) const;
    // Whether a New City's weekly money is another than with the player's own tables.
    bool changes_money(const data::EconomyTables& own) const;
};

// Reads every file of a mod. False at the first that cannot be used; `problem` then names it and says why, in
// a player's words ("Constants.txt has 130 numbers, the game needs 138"), and `file` is its name.
bool read_mod_tables(const std::vector<ModFile>& files, ModTables& out, std::string* problem = nullptr,
                     std::string* file = nullptr);

// A table's text without what an editor or the original's packing leaves around it: the byte order mark in
// front, and the stray bytes the .xtx files end in.
std::string mod_text_clean(std::string_view text);

}  // namespace goc::core
