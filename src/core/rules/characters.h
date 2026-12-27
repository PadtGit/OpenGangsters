// The people the original names in its files, for the Easter Eggs of New Custom Game. Not in the
// original as leaders: there the forty of Hoods.xtx are hoods for hire, and the eleven of DefaultHST.xtx only
// fill the Hall of Fame. A custom game can have one of them lead the player's gang, and up to three of the
// forty start in it. All that they are comes from those files and Names.dat; whom the player may pick is the
// game's business (game/easter_eggs.h).
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "core/rules/custom_rules.h"
#include "data/names/names_dat.h"
#include "data/xtx/gen_tables.h"

namespace goc::core {

struct Entity;

// 1 to 40 are the records of Hoods.xtx, 101 to 111 the entries of DefaultHST.xtx, both in the file's order.
inline constexpr std::size_t kTemplates = 40, kHistorical = 11;
inline constexpr CharacterId kLucky = 1, kDiamonds = 2, kJoker = 21, kBones = 39, kFirstHistorical = 101;
constexpr CharacterId template_id(std::size_t record) { return static_cast<CharacterId>(record + 1); }
constexpr bool is_template(CharacterId who) { return who >= 1 && who <= kTemplates; }
constexpr bool is_historical(CharacterId who) {
    return who >= kFirstHistorical && who < kFirstHistorical + kHistorical;
}

// The record of one of the forty, or null: not one of them, or no table.
const data::HoodRecord* character_record(CharacterId who, const data::HoodsTable* hoods);

struct CharacterName {
    std::string first, nick, last;
    std::string full() const { return first + " \"" + nick + "\" " + last; }
};
std::optional<CharacterName> record_name(const data::HoodRecord& r, const data::NamesDat* names);

// One of the eleven, as DefaultHST.xtx has him. The file gives him a name and a face, and no skills.
struct HistoricalPerson {
    std::string first, nick, last;
    bool female = false;
    int ethnic = 0;
    std::uint32_t face = 0;
};

// Two records that name and show the same man, whatever his skills; and a person who is a record's man.
bool same_man(const data::HoodRecord& a, const data::HoodRecord& b);
bool is_of_record(const Entity& e, const data::HoodRecord& r);
// The record's face as a person carries it (0x6A24C0: bits 0-5 head, 6-7 hair, 8-10 eyes, 11 nose, 12-14 mouth).
std::uint32_t face_bits_of(const data::HoodRecord& r);
// The intelligence and the ten skills of a record (0x6A24C0), and who he is: gender, names and face.
void give_record_skills(Entity& e, const data::HoodRecord& r);
void give_record_identity(Entity& e, const data::HoodRecord& r);

}  // namespace goc::core
