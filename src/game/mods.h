// Mod folders, the data files a custom game may bring along.
//
// A mod is a folder in `mods`, beside the player's `saves` folder. It holds any of the game's data files, under
// the game's names and without regard to case: the packed "Constants.xtx" or the same as plain text in
// "Constants.txt" (the .txt wins, as in the game), in the folder itself or in its "Data" folder, and "Names.dat"
// there or in "Data\Names". Only the files a game is made from count (core/rules/mod_tables.h); anything else is
// named in the notes and left alone. The files' text goes into CustomGame::files and so into the save: a game
// does not need the folder again. Nothing outside the mod's folder is read or written; links are not followed.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "core/rules/custom_rules.h"

namespace goc::game {

struct ModInfo {
    std::string name;                  // the folder's name
    std::vector<std::string> files;    // the game's files it holds, as the game names them, in a fixed order
    std::vector<std::string> notes;    // plain words: files the game does not use
    std::vector<std::string> map_notes;   // plain words: what of it a ready-made map does not take
    std::string problem;               // plain words: why it cannot be used, empty when it can
};

// The mods in a folder, by name. A folder that is not there holds none.
std::vector<ModInfo> list_mods(const std::filesystem::path& folder);

// One mod's files as text for CustomGame::files, or nothing and the problem.
std::optional<std::vector<core::ModFile>> load_mod(const std::filesystem::path& folder, const std::string& name,
                                                   std::string* problem = nullptr);

// A new mod to start from: a folder with the original's own tables as plain text. False and the problem when it
// cannot be made; a folder that is there is never written into.
bool make_mod(const std::filesystem::path& folder, const std::string& name, const std::filesystem::path& game_root,
              std::string* problem = nullptr);

}  // namespace goc::game
