// What a custom game's settings do to the game's data tables. Each function changes a copy that
// belongs to one game; the player's own tables are never touched. A setting that was not changed leaves
// its values alone, so an edited data file keeps its own numbers there.
#pragma once

#include <memory>
#include <optional>
#include <vector>

#include "core/rules/characters.h"
#include "core/rules/custom_rules.h"
#include "core/rules/mod_tables.h"
#include "data/scenario/econ_state.h"
#include "data/xtx/combat_tables.h"
#include "data/xtx/constants.h"
#include "data/xtx/gen_tables.h"
#include "data/xtx/unused_tables.h"
#include "data/xtx/xtx_tables.h"

namespace goc::core {

void apply_rules(const CustomRules& r, data::GameConstants& c);
void apply_rules(const CustomRules& r, data::CrimeTable& t);
void apply_rules(const CustomRules& r, data::HitDamageTables& t);
void apply_rules(const CustomRules& r, data::CartTable& t);

// A city's own economy: a new city's before its first building stands, a ready-made map's once its file is
// read. `kinds` names the records; only a new city uses the amounts (a ready-made one is already built).
void apply_rules(const CustomRules& r, data::EconState& st, const data::EconomicsTable* kinds, bool new_city);

// A custom game with its own copies of the tables it changes. The World keeps it for as long as it plays.
struct CustomTables {
    CustomGame game;
    std::optional<data::GameConstants> constants;
    std::optional<data::CrimeTable> crime;
    std::optional<data::HitDamageTables> combat;
    std::optional<data::CartTable> cart;
    // The game's edited data files. The four above are made from them where they hold one, with the
    // settings on top; the session takes the rest from here.
    ModTables mod;
    // What the game's leader, crew and Easter Egg settings take from the original's own files.
    std::optional<data::HoodRecord> leader;    // one of the forty; a man of the Hall of Fame has no skills
    std::vector<data::HoodRecord> crew;
    data::UnusedTables unused;
    std::vector<HistoricalPerson> historical;
};
// The files those come from. A missing one leaves its part out.
struct CustomSources {
    const data::HoodsTable* hoods = nullptr;
    data::UnusedTables unused;
    std::vector<HistoricalPerson> historical;
};
std::shared_ptr<const CustomTables> make_custom_tables(CustomGame game, const data::GameConstants* constants,
                                                       const data::CrimeTable* crime,
                                                       const data::HitDamageTables* combat,
                                                       const data::CartTable* cart = nullptr,
                                                       CustomSources sources = {});

}  // namespace goc::core
