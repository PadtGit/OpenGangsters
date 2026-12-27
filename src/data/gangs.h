// How many gangs a city can have. The original has four everywhere: in its files, its saves and its rules.
// Only a custom game can have more, up to eight.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>
#include <utility>

namespace goc {

inline constexpr int kGangs = 4;       // the original's
inline constexpr int kMaxGangs = 8;    // a custom game's most

// One value per gang. A normal game uses the first four; the rest keep their first value and are not saved. So no loop
// may walk the whole table by accident: first_gangs / all_gangs below say which entries are meant, and a build with
// GOC_PERGANG_AUDIT defined refuses a plain "for (x : table)".
#ifdef GOC_PERGANG_AUDIT
template <class T>
struct PerGang : std::array<T, kMaxGangs> {
    void begin() const = delete;
    void end() const = delete;
};
#else
template <class T>
using PerGang = std::array<T, kMaxGangs>;
#endif

template <class T>
constexpr PerGang<T> per_gang(const T& v) {   // every entry v
    return [&v]<std::size_t... I>(std::index_sequence<I...>) {
        return PerGang<T>{(static_cast<void>(I), v)...};
    }(std::make_index_sequence<kMaxGangs>{});
}

// Is this a gang's number? -1 and 15 stand for nobody.
template <class T>
constexpr bool is_gang(T g) {
    if constexpr (std::is_signed_v<T>)
        if (g < 0) return false;
    return static_cast<std::size_t>(g) < static_cast<std::size_t>(kMaxGangs);
}

// The number of gang slots a game walks: four in every normal game, also where fewer gangs play; more only in a custom
// game with more gangs. Compares with any kind of index: for (int g = 0; g < slots; ++g).
struct GangSlots {
    int n = kGangs;
    constexpr unsigned mask() const { return (1u << n) - 1u; }   // one bit per gang
    constexpr std::size_t size() const { return static_cast<std::size_t>(n); }
    template <class T>
    friend constexpr bool operator<(T g, GangSlots s) { return g < static_cast<T>(s.n); }
    template <class T>
    friend constexpr bool operator>=(T g, GangSlots s) { return g >= static_cast<T>(s.n); }
};

// The first entries of a per-gang array: the gangs the game has.
template <class T>
std::span<T> first_gangs(PerGang<T>& a, GangSlots s) { return {a.data(), s.size()}; }
template <class T>
std::span<const T> first_gangs(const PerGang<T>& a, GangSlots s) { return {a.data(), s.size()}; }

// Every entry, whether the game has that gang or not: to clear or to test the whole table.
template <class T>
std::span<T> all_gangs(PerGang<T>& a) { return {a.data(), a.size()}; }
template <class T>
std::span<const T> all_gangs(const PerGang<T>& a) { return {a.data(), a.size()}; }

// A gang's colour by its colour row, as a number in the original's palette: red, green, blue and orange (its table
// 0x7AF9FC). The original has no colours for more gangs. Their numbers are ones that no text uses, and
// present/views/gang_text.h gives them a colour.
inline constexpr std::array<std::uint8_t, kMaxGangs> kGangInk{188, 8, 227, 209, 16, 17, 18, 19};

// The section number a gang's authored or generated men carry (Entity::source_section): 6 to 9 for the original's
// four gangs, and numbers no section of its files has for the others.
template <class T>
constexpr std::uint8_t roster_section(T gang) {
    return static_cast<std::uint8_t>(gang < static_cast<T>(kGangs) ? 6 + gang : 0x40 + gang);
}

// Division that rounds down, as the original's shift by two does for its four gangs.
constexpr int floor_div(int a, int b) { return a / b - (a % b < 0 ? 1 : 0); }

}  // namespace goc
