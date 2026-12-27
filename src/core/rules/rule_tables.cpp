#include "core/rules/rule_tables.h"

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "core/map/city_gen.h"
#include "core/orders/orders.h"
#include "core/rules/characters.h"

namespace goc::core {
namespace {

int scaled(std::int64_t v, std::int32_t percent) { return static_cast<int>(v * percent / 100); }

// The game rolls these attitudes as base + rand % range and keeps the low byte, so a value past 255 would
// come out near 0 and a friendly man would be an enemy. The rolled band moves by `by` and is cut at the ends.
// Returns how far its middle moved, which is less than `by` when an end was cut.
std::int32_t move_band(data::GameConstants& c, std::size_t range_at, std::size_t base_at, std::int32_t by) {
    const std::int32_t was_lo = c.at(base_at), was_hi = was_lo + std::max(1, c.at(range_at));
    const std::int32_t from = std::clamp(was_lo + by, 0, 255), to = std::clamp(was_hi + by, from + 1, 256);
    c.set(base_at, from);
    c.set(range_at, to - from);
    return (from + to - was_lo - was_hi) / 2;
}

}  // namespace

void apply_rules(const CustomRules& r, data::GameConstants& c) {
    using G = data::GameConstants;
    const auto changed = [&r](Rule id) { return !r.is_stock(id); };
    const auto put = [&](Rule id, std::size_t at) { if (changed(id)) c.set(at, r.get(id)); };
    const auto add = [&](Rule id, std::size_t at, std::int32_t times = 1) { c.set(at, c.at(at) + times * r.get(id)); };
    const auto band = [&](Rule id, std::size_t range_at, std::size_t base_at) {
        return changed(id) ? move_band(c, range_at, base_at, r.get(id)) : 0;
    };
    put(Rule::People, G::kCiviliansInCity);
    put(Rule::Police, G::kPoliceInCity);
    put(Rule::Fbi, G::kFbiInCity);
    put(Rule::Dynamite, G::kStartingExplosives);
    put(Rule::SplitLoyalty, G::kSplitLoyalty);
    put(Rule::CaseAgainst, G::kCaseAgainstMult);
    put(Rule::CaseFor, G::kCaseForMult);
    put(Rule::ElectionBlocks, G::kElectionMinBlocks);
    put(Rule::Judges, G::kJudges);
    // A campaign costs the land's value over this number, 4 in the original.
    if (changed(Rule::ElectionCost))
        c.set(G::kElectionCostDivisor, std::max(1, (c.at(G::kElectionCostDivisor) * 4) >> r.get(Rule::ElectionCost)));
    // The week's beats are the force's free men over this number.
    if (changed(Rule::Patrols))
        c.set(G::kMayorPolicePatrolDivisor,
              std::max(1, c.at(G::kMayorPolicePatrolDivisor) * 100 / r.get(Rule::Patrols)));
    // Bases and multipliers of every bribe but the snitches', which have no reader.
    if (changed(Rule::BribePrices))
        for (std::size_t i = G::kOwnerCaseBribeBase; i < G::kElectionMinBlocks; ++i)
            if (i != G::kSnitchBribeBase && i != G::kSnitchBribeMult) c.set(i, scaled(c.at(i), r.get(Rule::BribePrices)));
    // Fear stops at 0 and 255 wherever it is rolled; hostility and loyalty do not.
    add(Rule::OwnerFear, G::kOwnerFearBase);
    add(Rule::CitizenFear, G::kCivilianFearBase);
    // A shopkeeper's and a citizen's fear is rolled on top of his hostility, so moving hostility alone would
    // change nothing they do. Taking off the fear what their hostility gained keeps them as frightened as before.
    const auto calm = [&](std::int32_t gained, std::size_t fear_at) { c.set(fear_at, c.at(fear_at) - gained); };
    calm(band(Rule::OwnerHostility, G::kOwnerHostilityRange, G::kOwnerHostilityBase), G::kOwnerFearBase);
    calm(band(Rule::CitizenHostility, G::kCivilianHostilityRange, G::kCivilianHostilityBase), G::kCivilianFearBase);
    band(Rule::PoliceHostility, G::kPoliceHostilityRange, G::kPoliceHostilityBase);
    band(Rule::Loyalty, G::kLoyaltyRange, G::kLoyaltyBase);
    // A man's skills are weighed against these; the first is divided by 4 there (0x4CF0A0).
    add(Rule::RecruitEase, G::kRecruitIntelligenceAdd, 4);
    add(Rule::RecruitEase, G::kRecruitSizeAddAvg);
    add(Rule::RecruitEase, G::kRecruitSizeAddHigh);
}

void apply_rules(const CustomRules& r, data::CrimeTable& t) {
    // The week: 250% at the most, as an order counts its time down in 16 bits.
    const std::int32_t length = r.get(Rule::WeekLength);
    const int week = scaled(data::CrimeTable::kWeek, length);
    t.set_week(week);
    // A racket's row is multiplied by up to 4 and kept in a byte (0x6EC950).
    constexpr std::size_t kFirstRacket = 44;
    for (std::size_t i = 0; i < t.size(); ++i) {
        data::CrimeRow& row = t.row(i);
        std::int64_t percent = r.get(Rule::OrderTimes);
        switch (static_cast<OrderKind>(i)) {
            case OrderKind::ExtortBusiness: percent *= r.get(Rule::ExtortTime); break;
            case OrderKind::CollectProtection: percent *= r.get(Rule::CollectTime); break;
            case OrderKind::Recruit: percent *= r.get(Rule::RecruitTime); break;
            case OrderKind::Explore: percent *= r.get(Rule::ExploreTime); break;
            default: percent *= 100; break;
        }
        if (row.order_time >= data::CrimeTable::kWeek) {   // takes all week, however long that is
            row.order_time = scaled(row.order_time, length);
        } else if (row.order_time > 0) {
            // The way there comes on top, and a job that does not fit into the week cannot be ordered. So it takes
            // half the week at the most, as the longest one does in the original (Export), or a mod's own share.
            const std::int64_t most = std::max(week / 2, scaled(row.order_time, length));
            row.order_time = static_cast<int>(std::clamp<std::int64_t>(row.order_time * percent / (100 * 100), 1, most));
        }
        if (!r.is_stock(Rule::Suspicion))
            row.suspicion = std::min(scaled(row.suspicion, r.get(Rule::Suspicion)), i >= kFirstRacket ? 63 : 255);
    }
}

void apply_rules(const CustomRules& r, data::HitDamageTables& t) {
    // 0 is "out of range"; nothing else may become it.
    if (!r.is_stock(Rule::HitChance))
        for (auto& row : t.edit_hit())
            for (int& v : row)
                if (v > 0) v = std::max(1, scaled(v, r.get(Rule::HitChance)));
    // Wound classes: 1 and 2 are grazes, 3 and 4 kill (0x516860).
    const std::int32_t by = r.get(Rule::DeadlyShots) - rule_def(Rule::DeadlyShots).stock;
    if (by != 0)
        for (auto& row : t.edit_damage())
            for (int& v : row)
                if (v > 0) v = std::clamp(v + by, 1, 4);
}

void apply_rules(const CustomRules& r, data::CartTable& t) {
    // What a blow takes off a man's stamina in a fight (0x465C20). It is kept in a byte.
    if (r.is_stock(Rule::BlowDamage)) return;
    for (std::size_t i = 0; i < t.size(); ++i)
        for (auto& section : t.edit_type(i).sections)
            for (data::CartRow& row : section)
                if (row.damage != 0)
                    row.damage = static_cast<std::uint8_t>(
                        std::clamp(scaled(row.damage, r.get(Rule::BlowDamage)), 1, 255));
}

void apply_rules(const CustomRules& r, data::EconState& st, const data::EconomicsTable* kinds, bool new_city) {
    const auto changed = [&r](Rule id) { return !r.is_stock(id); };
    const std::int32_t legal = r.get(Rule::LegalProfit), illegal = r.get(Rule::IllegalProfit);
    // A profit below 0 is a loss; more profit must not mean a bigger loss.
    const auto profit = [](int& v, std::int32_t percent) { if (v > 0) v = scaled(v, percent); };
    std::vector<bool> racket_column;   // of the profit table: the columns rackets read
    for (const data::IllegalRecord& rec : st.illegal_records) {
        const auto col = static_cast<std::size_t>(std::max(0, rec.profit_group));
        if (racket_column.size() <= col) racket_column.resize(col + 1, false);
        racket_column[col] = true;
    }
    if (changed(Rule::LegalProfit) || changed(Rule::IllegalProfit))
        for (auto& row : st.income_groups)
            for (std::size_t col = 0; col < row.size(); ++col)
                profit(row[col], col < racket_column.size() && racket_column[col] ? illegal : legal);
    const std::int32_t running = r.get(Rule::RunningCosts), setup = r.get(Rule::SetupCosts);
    if (changed(Rule::RunningCosts))
        for (auto& row : st.running_costs)
            for (int& v : row) v = scaled(v, running);
    if (changed(Rule::SetupCosts)) st.setup_pct = setup;
    if (changed(Rule::ExportPay)) st.export_pct = r.get(Rule::ExportPay);
    if (changed(Rule::LandPrice))
        for (auto& row : st.empty_land_cost)
            for (int& v : row) v = scaled(v, r.get(Rule::LandPrice));
    for (data::IllegalRecord& rec : st.illegal_records) {
        profit(rec.inherent_profit, illegal);
        rec.inherent_costs = scaled(rec.inherent_costs, running);
        rec.setup_cost = scaled(rec.setup_cost, setup);
    }
    for (std::size_t k = 0; k < st.records.size(); ++k) {
        data::EconRecord& rec = st.records[k];
        profit(rec.inherent_profit, legal);
        rec.inherent_costs = scaled(rec.inherent_costs, running);
        // The computer gangs weigh what they can open by this. A charity's is also its price when it changes hands.
        if (static_cast<int>(k) < st.group_starts[5]) rec.setup_cost = scaled(rec.setup_cost, setup);
        // 0 is a business nobody can protect (a church, a school); the rest keep at least a dollar.
        if (rec.protection > 0) rec.protection = std::max(1, scaled(rec.protection, r.get(Rule::Protection)));
        if (!new_city || (rec.group != 0 && rec.group != 1)) continue;   // shops and factories
        if (city_plan_sets_number(static_cast<int>(k))) continue;        // there are as many as ever
        const std::int64_t amount = static_cast<std::int64_t>(r.get(Rule::BusinessBlocks)) *
                                    (kinds && k < kinds->size() ? r.amount((*kinds)[k].name) : 100);
        if (amount == 100 * 100) continue;
        // 64 units are one business. A kind that is wanted at all keeps room for one; a capacity of 0 with
        // a maximum is one the city picks freely, and stays so.
        const auto share = [amount](std::int32_t v) { return static_cast<std::int32_t>(v * amount / (100 * 100)); };
        const auto room = [&](std::int32_t v) { return amount == 0 || v == 0 ? 0 : std::max(64, share(v)); };
        rec.city_capacity = room(rec.city_capacity);
        rec.cc_min = share(rec.cc_min);
        rec.cc_max = room(rec.cc_max);
    }
    // The original keeps a week's money in 16 bits: $35,000 becomes a loss of $30,536. Higher profits would
    // meet that far more often, so a game with changed money or other numbers of businesses stops at the top.
    if (changed(Rule::Economy) || changed(Rule::LegalProfit) || changed(Rule::IllegalProfit) ||
        changed(Rule::RunningCosts) || (new_city && (changed(Rule::BusinessBlocks) || !r.amounts().empty())))
        st.money_stops_at_top = true;
}

std::shared_ptr<const CustomTables> make_custom_tables(CustomGame game, const data::GameConstants* constants,
                                                       const data::CrimeTable* crime,
                                                       const data::HitDamageTables* combat,
                                                       const data::CartTable* cart, CustomSources sources) {
    auto t = std::make_shared<CustomTables>();
    t->game = std::move(game);
    // The session has checked the files before it gets here (Session::check_mod).
    read_mod_tables(t->game.files, t->mod);
    if (t->mod.constants) constants = &*t->mod.constants;
    if (t->mod.crime) crime = &*t->mod.crime;
    if (t->mod.cart) cart = &*t->mod.cart;
    if (constants) apply_rules(t->game.rules, t->constants.emplace(*constants));
    if (crime) apply_rules(t->game.rules, t->crime.emplace(*crime));
    if (combat) {
        t->combat.emplace(*combat);
        if (!t->mod.hit.empty()) t->combat->edit_hit() = t->mod.hit;
        if (!t->mod.damage.empty()) t->combat->edit_damage() = t->mod.damage;
        apply_rules(t->game.rules, *t->combat);
    }
    if (cart) apply_rules(t->game.rules, t->cart.emplace(*cart));
    if (const data::HoodRecord* r = character_record(t->game.leader, sources.hoods)) t->leader = *r;
    for (const CharacterId who : t->game.crew)
        if (const data::HoodRecord* r = character_record(who, sources.hoods)) t->crew.push_back(*r);
    t->unused = std::move(sources.unused);
    t->historical = std::move(sources.historical);
    return t;
}

}  // namespace goc::core
