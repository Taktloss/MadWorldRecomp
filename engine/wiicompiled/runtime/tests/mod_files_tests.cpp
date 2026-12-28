// Mod folders and ZIP files without the game. The ZIP files come from tools/tests/test_mod_files.py.
#include "mod_files.h"

#include <cstdio>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;

int g_failed = 0;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("line %d: %s\n", __LINE__, #condition); \
            ++g_failed; \
        } \
    } while (false)

std::string Content(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

const ModFiles::Mod* Find(const std::vector<ModFiles::Mod>& mods, const std::string& id) {
    for (const auto& mod : mods) if (mod.id == id) return &mod;
    return nullptr;
}

int main(int count, char** arguments) {
    using namespace ModFiles;
    CHECK(JsonText(R"({"a": {"name": "wrong"}, "name": "R\u00f6t \"x\"", "version": 2})", "name") == "R\xC3\xB6t \"x\"");
    CHECK(!JsonText(R"({"name": 3})", "name"));
    CHECK(!JsonText(R"({"other": "name"})", "name"));
    CHECK(!JsonText(R"({"name": "never ends)", "name"));
    CHECK(!JsonText("", "name"));
    if (count < 2) return 2;
    const fs::path root = arguments[1];
    CHECK(Scan(root / "missing", {}, {}).empty());

    auto mods = Scan(root, {}, {"b_folder"});
    const Mod* good = Find(mods, "good.zip");
    CHECK(good && good->problem.empty() && good->textures && good->files && good->title == "Good mod" && good->author == "Someone");
    if (good) {
        CHECK(Content(good->path / "files" / "big.bin") == std::string(300000, 'x'));
        CHECK(Content(good->path / "files" / "stored.txt") == "stored");
        CHECK(good->contents.size() == 3);
    }
    const Mod* inner = Find(mods, "inner_folder.zip");
    CHECK(inner && inner->problem.empty() && inner->files);
    for (const char* bad : {"escape.zip", "absolute.zip", "damaged.zip", "no_zip.zip", "empty_mod", "wrong_sum.zip"}) {
        const Mod* mod = Find(mods, bad);
        CHECK(mod && !mod->problem.empty() && !mod->enabled);
        if (!mod || mod->problem.empty()) std::printf("  %s\n", bad);
    }
    // Names from before UTF-8 (byte 81 is an umlaut in DOS), and a folder where a file belongs
    const Mod* old = Find(mods, "old_names.zip");
    CHECK(old && old->problem.empty() && old->contents == std::vector<std::string>{"t:gr\xC3\xBCn"});
    const Mod* folder = Find(mods, "json_folder");
    CHECK(folder && folder->problem.empty() && folder->files && folder->title == "json_folder");
    CHECK(!fs::exists(root.parent_path() / "outside.txt") && !fs::exists(root / "outside.txt"));
    CHECK(Find(mods, "b_folder") && !Find(mods, "b_folder")->enabled);

    // Order: named ones first, then by name. The upper one hides the lower one.
    mods = Scan(root, {"good.zip", "b_folder"}, {});
    CHECK(mods.size() > 2 && mods[0].id == "good.zip" && mods[1].id == "b_folder");
    const auto conflict = FindConflict(mods, 1);
    CHECK(conflict && conflict->count == 1 && conflict->with == 0); // tex1 as PNG here, DDS there, other case
    CHECK(!FindConflict(mods, 0));
    mods[0].enabled = false;
    CHECK(!FindConflict(mods, 1));
    std::printf(g_failed ? "%d failed\n" : "mod files: OK\n", g_failed);
    return g_failed != 0;
}
