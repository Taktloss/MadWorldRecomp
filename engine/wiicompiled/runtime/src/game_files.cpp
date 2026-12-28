#include "game_files.h"

#include <cstdint>
#include <fstream>
#include <iterator>
#include <vector>

namespace GameFiles {
namespace {
std::vector<uint8_t> ReadAll(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}
uint32_t Word(const std::vector<uint8_t>& data, size_t at) {
    return uint32_t{data[at]} << 24 | uint32_t{data[at + 1]} << 16 | uint32_t{data[at + 2]} << 8 | data[at + 3];
}
} // namespace

Disc ReadDisc(const std::filesystem::path& root) {
    std::ifstream file(root / "sys" / "boot.bin", std::ios::binary);
    char head[8]{};
    if (!file.read(head, sizeof(head))) return {};
    return {std::string(head, 6), static_cast<uint8_t>(head[7])};
}

Report Check(const std::filesystem::path& root) {
    constexpr size_t kEntry = 12;
    Report report;
    const std::vector<uint8_t> list = ReadAll(root / "sys" / "fst.bin");
    if (list.size() < kEntry) return report;
    const size_t count = Word(list, 8), names = count * kEntry;
    if (count == 0 || count > list.size() / kEntry) return report;
    struct Folder { size_t end; std::filesystem::path path; };
    std::vector<Folder> open{{count, root / "files"}};
    for (size_t i = 1; i < count; ++i) {
        while (open.size() > 1 && i >= open.back().end) open.pop_back();
        const size_t at = i * kEntry, name = names + (Word(list, at) & 0xFFFFFF);
        size_t end = name;
        while (end < list.size() && list[end] != 0) ++end;
        if (name >= list.size() || end == list.size() || end == name) return {};
        const std::filesystem::path path = open.back().path / std::string(list.begin() + static_cast<ptrdiff_t>(name), list.begin() + static_cast<ptrdiff_t>(end));
        const uint32_t size = Word(list, at + 8); // for a folder: the entry after its last one
        if (list[at] != 0) {
            open.push_back({size, path});
            continue;
        }
        ++report.files;
        std::error_code error;
        const auto found = std::filesystem::file_size(path, error);
        if (!error && found == size) continue;
        ++(error ? report.missing : report.wrongSize);
        if (report.first.empty()) report.first = path.lexically_relative(root).generic_string();
    }
    report.readable = true;
    return report;
}

} // namespace GameFiles
