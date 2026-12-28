// The Easter Eggs of New Custom Game. Not in the original as a collection: it brings together what the
// 1998 files hide (core/rules/characters.h, data/xtx/unused_tables.h), and lets a player earn it.
//
// Seven secrets are found by playing: four gang leaders, the men of the Hall of Fame, a crew of legendary hoods and
// the money cheat. The register of the forty hoods fills as they join the player's gang. All of it is one line of
// the settings file, beside no save: it holds for every game after.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/entity/entity.h"
#include "core/rules/characters.h"
#include "game/hof.h"

namespace goc::core {
class World;
}

namespace goc::game {

struct AppAssets;
class Settings;

enum class Secret : std::uint8_t { Lucky, Diamonds, Joker, Bones, Historical, Crew, Hanson, kCount };
inline constexpr std::size_t kSecrets = static_cast<std::size_t>(Secret::kCount);
inline constexpr std::int64_t kMillion = 1'000'000;
inline constexpr int kFiresWanted = 25;
inline constexpr int kHallPlace = 5;   // week one already enters it lower down

struct SecretText {
    const char* title;   // what the player did
    const char* hint;    // before it is found: nothing of who or what
    const char* how;     // the condition
    const char* gives;   // what it unlocks
};
const SecretText& secret_text(Secret s);
// The four that are a gang leader; 0 for the others. And the other way round.
core::CharacterId secret_leader(Secret s);
std::optional<Secret> secret_of(core::CharacterId leader);   // Historical for each of its eleven

// A few lines of history about one of them, in this project's own words. "" for the hoods without a story.
const char* character_story(core::CharacterId who);
const char* secret_story(Secret s);

struct Discoveries {
    std::uint32_t found = 0, told = 0;   // a bit for each secret; told: the player has read the paper about it
    std::uint64_t hoods = 0;             // a bit for each record of the forty
    int fires = 0;                       // arson orders carried out, over all games
    std::uint32_t fire_game = 0;         // the game and the moment of the last one: a save that is played again
    std::uint64_t fire_tick = 0;         // does not count twice

    static Discoveries read(const Settings& s);
    void write(Settings& s) const;       // nothing, when the file has it already
    void keep(Settings& s) const;        // write, with what another copy of the game has found meanwhile

    bool has(Secret s) const { return (found >> static_cast<int>(s) & 1u) != 0; }
    bool met(std::size_t record) const { return (hoods >> record & 1u) != 0; }
    int hoods_met() const;
    int all() const;                     // of kDiscoveries
    bool may_lead(core::CharacterId who) const;
    bool may_join(core::CharacterId who) const { return has(Secret::Crew) && core::is_template(who); }
};
inline constexpr int kDiscoveries = static_cast<int>(kSecrets + core::kTemplates);

// Whether the goals count in this game: one player, the original's settings, no mod, no starting crew, no tutorial
// and no money cheat. The city, the leader, the bug fixes and the Easter Egg settings are the player's choice.
bool goals_count(const core::World& w, bool match);

// Looks at the game that is played and writes down what it unlocks.
class EggWatch {
public:
    void forget() { fires_seen_ = 0; }   // another world stands
    // Often: who is in the gang, and the arson orders that were carried out.
    void look(Settings& s, const core::World& w, const data::HoodsTable* hoods, bool match);
    // At the end of a week and of the game.
    static void look_at_week(Settings& s, const core::World& w, bool match);
    // The Hall of Fame, which also remembers what was done before there were Easter Eggs.
    static void look_at_hall(Settings& s, const std::vector<HofRecord>& rows);
    static void cheat_used(Settings& s);

private:
    int fires_seen_ = 0;
};

// What was found and has not been in the paper yet.
std::optional<Secret> secret_in_the_news(const Settings& s);
void secret_was_in_the_news(Settings& s, Secret what);

// Everything the game's files say about one of them. Null for a number without a person in these files.
struct Character {
    core::CharacterName name;
    const data::HoodRecord* record = nullptr;   // none for the men of the Hall of Fame: no skills
    core::Entity person;                        // his names and face
};
// `leads`: as the player's own leader. A woman whose record has a man's head then gets one of the women's.
std::optional<Character> character(const AppAssets& a, core::CharacterId who, bool leads);

}  // namespace goc::game
