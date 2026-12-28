#pragma once

// The mods folder in the running program: which mods are on, in which order, and what they replace.
// It lies next to Config.toml or where WIICOMPILED_MODS points.

#include "mod_files.h"

namespace Mods {

std::filesystem::path Root();
const std::vector<ModFiles::Mod>& List();   // the upper one wins
std::vector<std::filesystem::path> FileRoots(); // of the enabled mods, highest priority first; for the start of the game
void ApplyTextures();                       // when the renderer is ready
// Textures change at once, files of the disc with the next start of the game.
void SetEnabled(size_t index, bool enabled);
void MoveUp(size_t index);
void Reload();                              // reads changed textures again; before the game starts also finds new mods
bool FilesNeedRestart(size_t index);

} // namespace Mods
