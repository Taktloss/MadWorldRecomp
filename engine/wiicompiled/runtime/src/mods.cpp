#include "mods.h"

#include "runtime_config.h"

#include <dolphin/gx.h>
#include <aurora/texture.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <optional>
#include <utility>

namespace fs = std::filesystem;

namespace Mods {
namespace ModsDetail {

std::vector<ModFiles::Mod> g_mods;
std::vector<aurora::texture::ReplacementGroup> g_textures;
std::once_flag g_scanned;
bool g_texturesReady = false;
std::optional<std::vector<std::string>> g_filesInUse; // set once the game has started, highest priority first

void Scan() { g_mods = ModFiles::Scan(Root(), RuntimeConfigFile::ModOrder(), RuntimeConfigFile::DisabledMods()); }

std::vector<ModFiles::Mod>& All() {
    std::call_once(g_scanned, Scan);
    return g_mods;
}

std::vector<std::string> ActiveFileMods() {
    std::vector<std::string> ids;
    for (const auto& mod : All()) {
        if (mod.enabled && mod.files) ids.push_back(mod.id);
    }
    return ids;
}

void UnloadTextures() {
    for (auto& group : g_textures) aurora::texture::unregister_replacements(group);
    g_textures.clear();
}

void LoadTextures() {
    if (!g_texturesReady) return;
    UnloadTextures();
    for (size_t i = 0; i < g_mods.size(); ++i) {
        const auto& mod = g_mods[i];
        if (!mod.enabled || !mod.textures) continue;
        const auto start = std::chrono::steady_clock::now();
        // Above the plain texture_replacements folder, an upper mod above a lower one
        g_textures.push_back(aurora::texture::load_replacement_directory(mod.path / "textures", {.priority = static_cast<int32_t>(g_mods.size() - i)}));
        std::fprintf(stderr, "[mods] %s: %zu textures in %.0f ms\n", mod.id.c_str(), g_textures.back().registrations.size(),
                     std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
}

// Keep what was said about mods that are not there right now
std::vector<std::string> WithMissing(std::vector<std::string> names, const std::vector<std::string>& before) {
    for (const std::string& name : before) {
        if (std::none_of(g_mods.begin(), g_mods.end(), [&](const auto& mod) { return mod.id == name; })) names.push_back(name);
    }
    return names;
}

} // namespace ModsDetail

using namespace ModsDetail;

fs::path Root() {
#ifdef _WIN32
    // getenv delivers the old code page there, a folder with an umlaut would not be valid UTF-8
    if (const wchar_t* folder = _wgetenv(L"WIICOMPILED_MODS")) return folder;
#else
    if (const char* folder = std::getenv("WIICOMPILED_MODS")) return RuntimeConfigFile::PathFromUtf8(folder);
#endif
    return RuntimeConfigFile::ResolveConfigPath().parent_path() / "mods";
}

const std::vector<ModFiles::Mod>& List() { return All(); }

std::vector<fs::path> FileRoots() {
    std::vector<fs::path> roots;
    std::error_code error;
    for (const auto& mod : All()) {
        if (!mod.enabled || !mod.files) continue;
        roots.push_back(fs::is_directory(mod.path / "riivolution", error) ? mod.path : mod.path / "files");
        std::fprintf(stderr, "[mods] %s: files of the disc replaced\n", mod.id.c_str());
    }
    g_filesInUse = ActiveFileMods();
    return roots;
}

void ApplyTextures() {
    All();
    if (std::exchange(g_texturesReady, true)) return;
    LoadTextures();
}

void SetEnabled(size_t index, bool enabled) {
    if (index >= All().size() || g_mods[index].enabled == enabled || !g_mods[index].problem.empty()) return;
    g_mods[index].enabled = enabled;
    if (g_mods[index].textures) LoadTextures();
    std::vector<std::string> off;
    for (const auto& mod : g_mods) {
        if (!mod.enabled && mod.problem.empty()) off.push_back(mod.id);
    }
    RuntimeConfigFile::SetDisabledMods(WithMissing(std::move(off), RuntimeConfigFile::DisabledMods()));
}

void MoveUp(size_t index) {
    if (index == 0 || index >= All().size()) return;
    std::swap(g_mods[index - 1], g_mods[index]);
    LoadTextures();
    std::vector<std::string> order;
    for (const auto& mod : g_mods) order.push_back(mod.id);
    RuntimeConfigFile::SetModOrder(WithMissing(std::move(order), RuntimeConfigFile::ModOrder()));
}

void Reload() {
    All();
    // The running game reads from the folders of the mods, so they stay as they are then.
    if (!g_filesInUse) {
        UnloadTextures();
        Scan();
    }
    LoadTextures();
}

bool FilesNeedRestart(size_t index) {
    if (!g_filesInUse || index >= All().size() || !g_mods[index].files) return false;
    const std::string& id = g_mods[index].id;
    const auto active = ActiveFileMods();
    const auto place = [&](const std::vector<std::string>& ids) { return std::find(ids.begin(), ids.end(), id) - ids.begin(); };
    const bool was = place(*g_filesInUse) != static_cast<std::ptrdiff_t>(g_filesInUse->size()), is = place(active) != static_cast<std::ptrdiff_t>(active.size());
    return was != is || (is && place(active) != place(*g_filesInUse));
}

} // namespace Mods
