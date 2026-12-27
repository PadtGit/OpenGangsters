#include "game/mods.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iterator>
#include <map>
#include <system_error>
#include <utility>

#include "core/rules/mod_tables.h"
#include "data/xtx/data_file.h"
#include "data/xtx/xtx.h"

namespace goc::game {
namespace fs = std::filesystem;
namespace {

// The original's largest table is 40 KB; a save holds every file.
constexpr std::uintmax_t kMaxFile = 256 * 1024, kMaxTogether = 2 * 1024 * 1024;
constexpr std::size_t kMaxNotes = 20;

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// A name in the narrow code page, empty when it has none.
std::string leaf_name(const fs::path& p) {
    try {
        return p.filename().string();
    } catch (const std::exception&) {
        return {};
    }
}

// A plain folder name: it cannot lead anywhere but into the mods folder.
bool plain_name(const std::string& name) {
    if (name.empty() || name.size() > 64 || name.front() == ' ' || name.back() == ' ' || name.back() == '.')
        return false;
    if (std::any_of(name.begin(), name.end(), [](unsigned char c) {
            return c < 32 || std::string_view("<>:\"/\\|?*").find(static_cast<char>(c)) != std::string_view::npos;
        }))
        return false;
    const std::string stem = lower(name.substr(0, name.find('.')));
    if (stem == "con" || stem == "prn" || stem == "aux" || stem == "nul") return false;
    return !(stem.size() == 4 && (stem.starts_with("com") || stem.starts_with("lpt")) && stem[3] >= '0' &&
             stem[3] <= '9');
}

// The file of the game that `leaf` is, -1 for none, and the rank of its spelling: of two, the lower is read.
int kind_of(const std::string& leaf, int& rank) {
    const std::string l = lower(leaf);
    const auto kinds = core::mod_file_kinds();
    for (std::size_t i = 0; i < kinds.size(); ++i) {
        const std::string name = lower(kinds[i].name);
        const std::string stem = name.substr(0, name.rfind('.'));
        rank = 0;
        if (l == name) return static_cast<int>(i);
        rank = 1;
        if (name.ends_with(".txt") && l == stem + ".xtx") return static_cast<int>(i);
        if (name.ends_with(".dat") && l == stem + ".txt") return static_cast<int>(i);
    }
    return -1;
}

struct Found {
    fs::path path;
    std::string shown;   // "Data\Constants.txt", inside the mod
    int level = 0;       // 0 the mod's folder, 1 Data, 2 Data\Names
    int rank = 0;
};

struct Scan {
    ModInfo info;
    std::vector<core::ModFile> files;

    void note(std::string text) {
        if (info.notes.size() < kMaxNotes) info.notes.push_back(std::move(text));
        else if (info.notes.size() == kMaxNotes) info.notes.push_back("... and more.");
    }
    void fail(std::string text) {
        if (info.problem.empty()) info.problem = std::move(text);
    }
};

// The entries of one folder of the mod, sorted, so that notes and problems are the same on every PC.
void walk(const fs::path& dir, const std::string& shown, int level, std::map<int, Found>& found, Scan& s) {
    std::error_code ec;
    std::vector<fs::path> entries;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        entries.push_back(it->path());
        if (entries.size() > 500) return s.fail("The folder holds too many files for a mod.");
    }
    if (ec) return s.fail("The folder cannot be read.");
    std::sort(entries.begin(), entries.end());
    for (const fs::path& p : entries) {
        const std::string leaf = leaf_name(p);
        if (leaf.empty()) {
            s.note("A file with a name the game cannot read is left alone.");
            continue;
        }
        const std::string here = shown + leaf;
        const fs::file_status st = fs::symlink_status(p, ec);
        if (ec) {
            s.note(here + ": cannot be read");
        } else if (st.type() == fs::file_type::directory) {
            if (level == 0 && lower(leaf) == "data") walk(p, here + "\\", 1, found, s);
            else if (level == 1 && lower(leaf) == "names") walk(p, here + "\\", 2, found, s);
            else s.note(here + ": a folder the game does not look into");
        } else if (st.type() != fs::file_type::regular) {
            s.note(here + ": a link, which is not followed");
        } else {
            Found f{p, here, level, 0};
            const int kind = kind_of(leaf, f.rank);
            if (kind < 0 && lower(leaf).starts_with("readme")) continue;   // New Mod writes one
            if (kind < 0 || (level == 2 && std::string_view(core::mod_file_kinds()[static_cast<std::size_t>(kind)].name) !=
                                               "Names.dat")) {
                s.note(here + ": not used by the game");
                continue;
            }
            const auto [at, fresh] = found.try_emplace(kind, f);
            if (fresh) continue;
            if (at->second.level != f.level) {
                s.fail(at->second.shown + " and " + f.shown + " are the same file of the game: keep one of them.");
                continue;
            }
            const Found& left = f.rank < at->second.rank ? at->second : f;
            s.note(left.shown + ": not used, the other spelling of the file wins");
            if (f.rank < at->second.rank) at->second = f;
        }
    }
}

std::optional<std::string> read_file(const fs::path& path, std::uintmax_t size) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return std::nullopt;
    std::string text(static_cast<std::size_t>(size), '\0');
    if (size > 0) f.read(text.data(), static_cast<std::streamsize>(size));
    if (static_cast<std::uintmax_t>(f.gcount()) != size) return std::nullopt;
    return text;
}

// What of a mod a ready-made map does not take: its own file holds those (World::load reads them).
void map_notes(Scan& s, const std::map<int, Found>& found) {
    const auto kinds = core::mod_file_kinds();
    constexpr int kShown = 4;   // the page has room for two lines
    std::string new_city;
    int city_only = 0;
    bool businesses = false, constants = false;
    for (const auto& [i, f] : found) {
        const core::ModFileKind& k = kinds[static_cast<std::size_t>(i)];
        if (k.new_city_only && ++city_only <= kShown) new_city += (new_city.empty() ? "" : ", ") + std::string(k.shown);
        businesses = businesses || std::string_view(k.shown).ends_with("economics");
        constants = constants || std::string_view(k.shown) == "Constants";
    }
    if (city_only > kShown) new_city += " and " + std::to_string(city_only - kShown) + " more";
    if (city_only > 0)
        s.info.map_notes.push_back("Only a new city takes these, a ready-made map has its own: " + new_city + ".");
    if (businesses)
        s.info.map_notes.push_back("On a ready-made map the economics files change names, texts and the police at "
                                   "businesses, not prices or profits.");
    if (constants)
        s.info.map_notes.push_back("On a ready-made map the people are there already: Constants' numbers of them only "
                                   "say how far they are filled up again.");
}

Scan scan(const fs::path& mod, const std::string& name) {
    Scan s;
    s.info.name = name;
    std::map<int, Found> found;
    walk(mod, "", 0, found, s);
    std::uintmax_t together = 0;
    for (const auto& [i, f] : found) {
        const core::ModFileKind& kind = core::mod_file_kinds()[static_cast<std::size_t>(i)];
        s.info.files.emplace_back(kind.shown);
        std::error_code ec;
        const std::uintmax_t size = fs::file_size(f.path, ec);
        if (ec) {
            s.fail(f.shown + " cannot be read.");
            continue;
        }
        together += size;
        if (size > kMaxFile || together > kMaxTogether) {
            s.fail(f.shown + (size > kMaxFile ? " is larger than 256 KB." : ": the files are larger than 2 MB "
                                                                            "together."));
            continue;
        }
        std::optional<std::string> text = read_file(f.path, size);
        if (!text) {
            s.fail(f.shown + " cannot be read.");
            continue;
        }
        if (lower(f.shown).ends_with(".xtx")) {
            const auto plain = data::xtx_decode(std::vector<std::uint8_t>(text->begin(), text->end()));
            text->assign(plain.begin(), plain.end());
        }
        s.files.push_back({kind.name, std::move(*text)});
    }
    if (found.empty()) s.fail("The folder holds none of the game's files.");
    core::ModTables tables;
    std::string why;
    if (s.info.problem.empty() && !core::read_mod_tables(s.files, tables, &why)) s.fail(why);
    map_notes(s, found);
    return s;
}

}  // namespace

std::vector<ModInfo> list_mods(const fs::path& folder) {
    std::vector<ModInfo> out;
    std::error_code ec;
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code is;
        if (!it->is_directory(is)) continue;
        std::string name = leaf_name(it->path());
        // A folder load_mod would not open is listed all the same, with the reason.
        if (name.empty()) {
            for (const wchar_t c : it->path().filename().wstring()) name += c < 128 ? static_cast<char>(c) : '?';
            out.push_back({name, {}, {}, {}, "Windows here cannot show the folder's name: give it a plain one."});
        } else if (!plain_name(name)) {
            out.push_back({name, {}, {}, {}, name.size() > 64 ? "The folder's name is longer than 64 letters."
                                                              : "The folder's name cannot be used: give it another."});
        } else {
            out.push_back(scan(it->path(), name).info);
        }
    }
    std::sort(out.begin(), out.end(), [](const ModInfo& a, const ModInfo& b) { return lower(a.name) < lower(b.name); });
    return out;
}

std::optional<std::vector<core::ModFile>> load_mod(const fs::path& folder, const std::string& name,
                                                   std::string* problem) {
    std::error_code ec;
    if (!plain_name(name) || !fs::is_directory(folder / name, ec)) {
        if (problem) *problem = "There is no mod folder called \"" + name + "\".";
        return std::nullopt;
    }
    Scan s = scan(folder / name, name);
    if (!s.info.problem.empty()) {
        if (problem) *problem = s.info.problem;
        return std::nullopt;
    }
    return std::move(s.files);
}

bool make_mod(const fs::path& folder, const std::string& name, const fs::path& game_root, std::string* problem) {
    const auto fail = [problem](std::string why) {
        if (problem) *problem = std::move(why);
        return false;
    };
    if (!plain_name(name)) return fail("\"" + name + "\" cannot be the name of a folder.");
    const fs::path mod = folder / name;
    std::error_code ec;
    if (fs::symlink_status(mod, ec).type() != fs::file_type::not_found)
        return fail("There is a folder or file called \"" + name + "\" already.");

    // Every table first, so that a game folder that lacks one leaves nothing half made. Names.dat is left
    // out: it is packed, and a copy of it would only make each save larger.
    std::vector<std::pair<std::string, std::string>> files;
    for (const core::ModFileKind& kind : core::mod_file_kinds()) {
        const std::string leaf = kind.name;
        if (leaf == "Names.dat") continue;
        const data::DataFile f = data::read_data_file(game_root, "Data\\" + leaf);
        if (!f.ok()) return fail("The game's Data\\" + leaf + " cannot be read.");
        files.emplace_back(leaf, leaf.starts_with("Street.") ? f.text : core::mod_text_clean(f.text));
    }
    files.emplace_back("readme.txt",
                       "A mod for New Custom Game. These are the game's own tables as plain text.\r\n\r\n"
                       "Change what you like and delete the files you left as they were. Lines that start with #\r\n"
                       "are notes. Keep the number of rows and columns: the game checks them before it starts.\r\n"
                       "Columns in crime, economics and illegal economics are split by tabs.\r\n");

    fs::create_directories(folder, ec);
    ec.clear();
    if (!fs::create_directory(mod, ec) || ec) return fail("The folder \"" + name + "\" cannot be made.");
    for (const auto& [leaf, text] : files) {
        std::ofstream f(mod / leaf, std::ios::binary);
        f.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!f) return fail("\"" + name + "\\" + leaf + "\" cannot be written.");
    }
    return true;
}

}  // namespace goc::game
