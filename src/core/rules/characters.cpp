#include "core/rules/characters.h"

#include <cstddef>

#include "core/entity/entity.h"

namespace goc::core {

const data::HoodRecord* character_record(CharacterId who, const data::HoodsTable* hoods) {
    return is_template(who) && hoods && who <= hoods->size() ? &hoods->record(who - 1u) : nullptr;
}

std::optional<CharacterName> record_name(const data::HoodRecord& r, const data::NamesDat* names) {
    if (!names || r.ethnic >= names->groups().size()) return std::nullopt;
    const data::NameGroup& g = names->groups()[r.ethnic];
    const auto& pool = r.gender ? g.female : g.male;
    if (r.first_idx >= pool.size() || r.second_idx >= g.surname.size() || r.nick_idx >= names->nicknames().size())
        return std::nullopt;
    return CharacterName{pool[r.first_idx], names->nicknames()[r.nick_idx], g.surname[r.second_idx]};
}

bool same_man(const data::HoodRecord& a, const data::HoodRecord& b) {
    return a.ethnic == b.ethnic && a.first_idx == b.first_idx && a.second_idx == b.second_idx && a.head == b.head;
}

bool is_of_record(const Entity& e, const data::HoodRecord& r) {
    return e.ethnic == r.ethnic && e.first_name == r.first_idx && e.second_name == r.second_idx &&
           (e.face_bits & 0x3Fu) == r.head;
}

std::uint32_t face_bits_of(const data::HoodRecord& r) {
    return (r.head & 0x3Fu) | ((r.hair & 3u) << 6) | ((r.eyes & 7u) << 8) | ((r.nose & 1u) << 11) |
           ((r.mouth & 7u) << 12);
}

void give_record_skills(Entity& e, const data::HoodRecord& r) {
    e.intelligence = r.intelligence;
    e.organisation = r.skills[data::HoodsTable::kOrganisation];
    e.business = r.skills[data::HoodsTable::kBusiness];
    e.firearms = r.skills[data::HoodsTable::kFirearms];
    e.intimidation = r.skills[data::HoodsTable::kIntimidation];
    e.stealth = r.skills[data::HoodsTable::kStealth];
    static constexpr std::size_t kAux[5] = {5, 3, 8, 6, 4};   // Arson Fists Driving Expl Knives
    for (std::size_t k = 0; k < 5; ++k) e.skills_aux[k] = r.skills[kAux[k]];
}

void give_record_identity(Entity& e, const data::HoodRecord& r) {
    e.gender = r.gender ? 2 : 1;
    e.ethnic = r.ethnic;
    e.first_name = r.first_idx;
    e.second_name = r.second_idx;
    e.nick_name = r.nick_idx;
    e.face_bits = face_bits_of(r);
}

}  // namespace goc::core
