// Two text tables that the original ships in Data and its game never opens (sections
// 10 and 15). Two settings of a custom game bring them back.
#pragma once

#include <array>
#include <string>
#include <vector>

namespace goc::data {

struct UnusedTables {
    // Names\Team Names: what a team is called after its skill, in the order of a person's ten skills (Arson,
    // Fists, Driving, Business, Stealth, Explosives, Intimidation, Firearms, Knives, Organisation).
    std::array<std::string, 10> team_names{};
    // OrderFailed: what a man says when his order failed, a line for each kind of order. "" where it has NULL.
    std::vector<std::string> failed_orders;
};

// Whatever cannot be read stays empty, and the game says what it always did.
std::array<std::string, 10> parse_team_names(const std::string& text);
std::vector<std::string> parse_failed_orders(const std::string& text);

}  // namespace goc::data
