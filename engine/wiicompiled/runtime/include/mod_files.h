#pragma once

// What lies in the mods folder, without anything of the renderer or the game, so that it can be tested alone.
//
// A mod is a folder mods/NAME or a file mods/NAME.zip:
//   textures/     replaces textures, names as for Dolphin (tex1_...), DDS or PNG
//   files/        replaces files of the disc at the same place
//   riivolution/  a Riivolution pack
//   mod.json      optional: {"name": "...", "version": "...", "author": "...", "description": "..."}

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ModFiles {

struct Mod {
    std::string id;             // name of the folder or ZIP, what the settings remember
    std::filesystem::path path; // folder with the contents, for a ZIP the unpacked copy
    std::string title, version, author, description;
    bool textures = false, files = false;
    bool enabled = true;
    std::vector<std::string> contents; // what it replaces, sorted
    std::string problem;               // why it cannot be used, empty when fine
};

// Unpacks new ZIP files to mods/.unpacked. Mods in "order" come first, the rest follows by name. The first one wins.
std::vector<Mod> Scan(const std::filesystem::path& root, const std::vector<std::string>& order, const std::vector<std::string>& off);

// The mod that hides something of mods[index], and how many things all mods above hide. Only switched on mods count.
struct Conflict {
    size_t count = 0;
    size_t with = 0;
};
std::optional<Conflict> FindConflict(const std::vector<Mod>& mods, size_t index);

std::optional<std::string> JsonText(std::string_view json, std::string_view key); // a text in the outermost object

// Returns an error message, empty when everything was unpacked.
std::string UnpackZip(const std::filesystem::path& zip, const std::filesystem::path& target);

} // namespace ModFiles
