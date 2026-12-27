#include "data/xtx/unused_tables.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace goc::data {
namespace {

std::string trimmed(const std::string& s) {
    const auto blank = [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; };
    const auto from = std::find_if_not(s.begin(), s.end(), blank);
    const auto to = std::find_if_not(s.rbegin(), std::string::const_reverse_iterator(from), blank).base();
    return std::string(from, to);
}

// A printable line of a sensible length: the first file ends in bytes that are no text.
bool readable(const std::string& s, std::size_t most) {
    return !s.empty() && s.size() <= most &&
           std::ranges::all_of(s, [](char c) { return static_cast<unsigned char>(c) >= 32; });
}

}  // namespace

std::array<std::string, 10> parse_team_names(const std::string& text) {
    static constexpr std::array<const char*, 10> kSkills{"Arson",      "Fists",        "Driving",  "Business", "Stealth",
                                                         "Explosives", "Intimidation", "Firearms", "Knives",   "Organisation"};
    std::array<std::string, 10> out{};
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {   // "Burners  #  Arson  #"
        const std::size_t one = line.find('#');
        if (one == std::string::npos || one == 0) continue;
        const std::string name = trimmed(line.substr(0, one));
        const std::string skill = trimmed(line.substr(one + 1, line.find('#', one + 1) - one - 1));
        const auto at = std::ranges::find(kSkills, skill);
        if (at != kSkills.end() && readable(name, 20)) out[static_cast<std::size_t>(at - kSkills.begin())] = name;
    }
    return out;
}

std::vector<std::string> parse_failed_orders(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line) && out.size() < 256;) {   // "The place is still standing!  # bomb"
        const std::string said = trimmed(line.substr(0, line.find('#')));
        if (said.empty()) continue;
        out.push_back(said == "NULL" || !readable(said, 100) ? std::string() : said);
    }
    return out;
}

}  // namespace goc::data
