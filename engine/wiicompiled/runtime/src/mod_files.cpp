#include "mod_files.h"

#include <zlib.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <system_error>

namespace fs = std::filesystem;

namespace ModFiles {
namespace {

std::string Utf8(const fs::path& path) {
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

fs::path FromUtf8(std::string_view text) { return fs::path(std::u8string(text.begin(), text.end())); }

char Lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

std::string LowerText(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), Lower);
    return text;
}

// Names inside a ZIP come from strangers: nothing may land outside the folder of the mod.
bool SafeName(std::string_view name) {
    if (name.empty() || name.front() == '/' || name.find_first_of(std::string_view("\\:\0", 3)) != std::string_view::npos) return false;
    for (size_t start = 0; start <= name.size();) {
        const size_t end = std::min(name.find('/', start), name.size());
        const std::string_view part = name.substr(start, end - start);
        if (part == ".." || part == "." || (part.empty() && end != name.size())) return false;
        start = end + 1;
    }
    return true;
}

uint32_t Little(const std::string& data, size_t at, int bytes) {
    uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) value |= static_cast<uint32_t>(static_cast<unsigned char>(data[at + static_cast<size_t>(i)])) << (8 * i);
    return value;
}

void ReadContents(Mod& mod) {
    std::error_code error;
    for (const char* part : {"textures", "files"}) {
        const fs::path base = mod.path / part;
        for (fs::recursive_directory_iterator it(base, fs::directory_options::skip_permission_denied, error), end; !error && it != end; it.increment(error)) {
            std::error_code inner;
            if (!it->is_regular_file(inner)) continue;
            // A texture is known by its name, whatever folder it lies in and whether it is a DDS or a PNG.
            const std::string name = part[0] == 't' ? Utf8(it->path().stem()) : Utf8(it->path().lexically_relative(base));
            mod.contents.push_back(part[0] + (":" + LowerText(name)));
        }
        error.clear();
    }
    std::sort(mod.contents.begin(), mod.contents.end());
    mod.contents.erase(std::unique(mod.contents.begin(), mod.contents.end()), mod.contents.end());
}

void Describe(Mod& mod) {
    std::error_code error;
    // Many ZIP files hold a single folder with everything inside.
    const auto looksRight = [&](const fs::path& path) {
        return fs::is_directory(path / "textures", error) || fs::is_directory(path / "files", error) || fs::is_directory(path / "riivolution", error);
    };
    if (!looksRight(mod.path)) {
        for (const auto& entry : fs::directory_iterator(mod.path, error)) {
            if (entry.is_directory(error) && looksRight(entry.path())) {
                mod.path = entry.path();
                break;
            }
        }
    }
    mod.textures = fs::is_directory(mod.path / "textures", error);
    mod.files = fs::is_directory(mod.path / "files", error) || fs::is_directory(mod.path / "riivolution", error);
    if (std::ifstream in(mod.path / "mod.json", std::ios::binary); in) {
        const std::string json{std::istreambuf_iterator<char>(in), {}};
        const auto read = [&](const char* key, std::string& to) {
            if (auto text = JsonText(json, key)) to = std::move(*text);
        };
        read("name", mod.title);
        read("version", mod.version);
        read("author", mod.author);
        read("description", mod.description);
    }
    if (mod.title.empty()) mod.title = mod.id;
    ReadContents(mod);
}

// The unpacked copy stays as long as the ZIP does not change.
std::string Unpacked(const fs::path& zip, const fs::path& folder) {
    std::error_code error;
    const std::string stamp = std::to_string(fs::file_size(zip, error)) + " " + std::to_string(static_cast<int64_t>(fs::last_write_time(zip, error).time_since_epoch().count()));
    const fs::path mark = folder / ".stamp";
    if (std::ifstream in(mark); in) {
        if (std::string found{std::istreambuf_iterator<char>(in), {}}; found == stamp) return {};
    }
    fs::remove_all(folder, error);
    if (std::string problem = UnpackZip(zip, folder); !problem.empty()) {
        fs::remove_all(folder, error);
        return problem;
    }
    std::ofstream(mark) << stamp;
    return {};
}

} // namespace

std::optional<std::string> JsonText(std::string_view json, std::string_view key) {
    int depth = 0;
    bool afterColon = false;
    std::string name;
    for (size_t i = 0; i < json.size(); ++i) {
        const char c = json[i];
        if (c == '{' || c == '[') {
            ++depth;
            afterColon = false;
        } else if (c == '}' || c == ']') {
            --depth;
        } else if (c == ',') {
            afterColon = false;
        } else if (c == ':') {
            afterColon = true;
        } else if (c == '"') {
            std::string text;
            for (++i; i < json.size() && json[i] != '"'; ++i) {
                if (json[i] != '\\') {
                    text += json[i];
                    continue;
                }
                if (++i >= json.size()) return std::nullopt;
                switch (json[i]) {
                case 'n': text += '\n'; break;
                case 't': text += ' '; break;
                case 'r': case 'b': case 'f': break;
                case 'u': {
                    unsigned code = 0;
                    for (int digit = 0; digit < 4; ++digit) {
                        if (++i >= json.size()) return std::nullopt;
                        const char d = Lower(json[i]);
                        if (!((d >= '0' && d <= '9') || (d >= 'a' && d <= 'f'))) return std::nullopt;
                        code = code * 16 + static_cast<unsigned>(d <= '9' ? d - '0' : d - 'a' + 10);
                    }
                    // The menu font ends at U+00FF, so the pairs for rarer characters are not worth the trouble.
                    if (code < 0x80) text += static_cast<char>(code);
                    else if (code < 0x800) (text += static_cast<char>(0xC0 | code >> 6)) += static_cast<char>(0x80 | (code & 0x3F));
                    else text += '?';
                    break;
                }
                default: text += json[i];
                }
            }
            if (i >= json.size()) return std::nullopt; // the text never ends
            if (depth != 1) continue;
            if (!afterColon) name = std::move(text);
            else if (name == key) return text;
        }
    }
    return std::nullopt;
}

std::string UnpackZip(const fs::path& zip, const fs::path& target) {
    constexpr uint64_t kMaxZip = 2ull << 30, kMaxUnpacked = 16ull << 30;
    std::error_code error;
    const uint64_t size = fs::file_size(zip, error);
    if (error) return "The ZIP file cannot be read.";
    if (size > kMaxZip) return "The ZIP file is larger than 2 GB, please unpack it by hand.";
    std::ifstream in(zip, std::ios::binary);
    std::string tail(static_cast<size_t>(std::min<uint64_t>(size, 65557)), '\0');
    in.seekg(static_cast<std::streamoff>(size - tail.size()));
    in.read(tail.data(), static_cast<std::streamsize>(tail.size()));
    const size_t end = tail.rfind("PK\5\6");
    const std::string damaged = "The ZIP file is damaged.";
    if (!in || end == std::string::npos || tail.size() - end < 22) return damaged;
    const uint32_t count = Little(tail, end + 10, 2), listSize = Little(tail, end + 12, 4), listAt = Little(tail, end + 16, 4);
    if (listAt == UINT32_MAX || uint64_t{listAt} + listSize > size) return damaged;
    std::string list(listSize, '\0');
    in.seekg(listAt);
    in.read(list.data(), static_cast<std::streamsize>(listSize));
    if (!in) return damaged;

    uint64_t total = 0;
    std::vector<char> packed(1 << 16), plain(1 << 16);
    for (size_t at = 0, i = 0; i < count; ++i) {
        if (at + 46 > list.size() || list.compare(at, 4, "PK\1\2") != 0) return damaged;
        const uint32_t flags = Little(list, at + 8, 2), method = Little(list, at + 10, 2), crc = Little(list, at + 16, 4);
        const uint32_t packedSize = Little(list, at + 20, 4), plainSize = Little(list, at + 24, 4), nameSize = Little(list, at + 28, 2);
        const uint32_t extra = Little(list, at + 30, 2) + Little(list, at + 32, 2), local = Little(list, at + 42, 4);
        if (at + 46 + nameSize > list.size()) return damaged;
        std::string name = list.substr(at + 46, nameSize);
        at += 46 + nameSize + extra;
        std::replace(name.begin(), name.end(), '\\', '/'); // some Windows programs write them
        if (!SafeName(name)) return "The ZIP file contains a file name that is not allowed.";
        if (name.back() == '/') continue;
        if ((flags & 1) != 0) return "The ZIP file has a password.";
        if (method != 0 && method != 8) return "The ZIP file uses a compression that is not supported.";
        if ((total += plainSize) > kMaxUnpacked) return "The ZIP file is too large.";

        std::string head(30, '\0');
        in.seekg(local);
        in.read(head.data(), 30);
        if (!in || head.compare(0, 4, "PK\3\4") != 0) return damaged;
        in.seekg(static_cast<std::streamoff>(uint64_t{local} + 30 + Little(head, 26, 2) + Little(head, 28, 2)));

        const fs::path file = target / FromUtf8(name);
        fs::create_directories(file.parent_path(), error);
        std::ofstream out(file, std::ios::binary);
        if (!out) return "The mod cannot be unpacked: no right to write or no space.";
        z_stream stream{};
        if (method == 8 && inflateInit2(&stream, -MAX_WBITS) != Z_OK) return damaged;
        uint64_t left = packedSize, written = 0;
        uLong sum = crc32(0, nullptr, 0);
        bool good = true, done = method == 0 ? packedSize == 0 : false;
        const auto write = [&](const char* data, size_t length) {
            written += length;
            if (written > plainSize) { good = false; return; } // more than announced: a ZIP bomb or damage
            sum = crc32(sum, reinterpret_cast<const Bytef*>(data), static_cast<uInt>(length));
            out.write(data, static_cast<std::streamsize>(length));
        };
        while (good && !done) {
            const size_t part = static_cast<size_t>(std::min<uint64_t>(left, packed.size()));
            in.read(packed.data(), static_cast<std::streamsize>(part));
            if (part == 0 || !in) { good = false; break; }
            left -= part;
            if (method == 0) {
                write(packed.data(), part);
                done = left == 0;
                continue;
            }
            stream.next_in = reinterpret_cast<Bytef*>(packed.data());
            stream.avail_in = static_cast<uInt>(part);
            while (good && !done && stream.avail_in != 0) {
                stream.next_out = reinterpret_cast<Bytef*>(plain.data());
                stream.avail_out = static_cast<uInt>(plain.size());
                const int result = inflate(&stream, Z_NO_FLUSH);
                if (result != Z_OK && result != Z_STREAM_END) { good = false; break; }
                write(plain.data(), plain.size() - stream.avail_out);
                done = result == Z_STREAM_END;
            }
            // Output that did not fit into the last block
            while (good && !done && stream.avail_out == 0) {
                stream.next_out = reinterpret_cast<Bytef*>(plain.data());
                stream.avail_out = static_cast<uInt>(plain.size());
                const int result = inflate(&stream, Z_NO_FLUSH);
                if (result == Z_BUF_ERROR) break;
                if (result != Z_OK && result != Z_STREAM_END) { good = false; break; }
                write(plain.data(), plain.size() - stream.avail_out);
                done = result == Z_STREAM_END;
            }
        }
        if (method == 8) inflateEnd(&stream);
        if (!good || written != plainSize || sum != crc) return damaged;
        out.close();
        if (!out) return "The mod cannot be unpacked: no right to write or no space.";
    }
    return {};
}

std::vector<Mod> Scan(const fs::path& root, const std::vector<std::string>& order, const std::vector<std::string>& off) {
    std::vector<Mod> mods;
    std::error_code error;
    std::vector<fs::path> entries;
    for (fs::directory_iterator it(root, error), end; !error && it != end; it.increment(error)) entries.push_back(it->path());
    for (const fs::path& entry : entries) {
        std::error_code inner;
        Mod mod;
        mod.id = Utf8(entry.filename());
        // "/" separates the names in the settings and cannot be in a file name
        if (mod.id.starts_with('.')) continue;
        if (fs::is_directory(entry, inner)) {
            mod.path = entry;
        } else if (LowerText(Utf8(entry.extension())) == ".zip") {
            mod.path = root / ".unpacked" / entry.filename();
            mod.problem = Unpacked(entry, mod.path);
        } else {
            continue;
        }
        Describe(mod);
        if (mod.problem.empty() && !mod.textures && !mod.files) {
            mod.problem = "There is neither textures nor files nor riivolution in it.";
        }
        mod.enabled = mod.problem.empty() && std::find(off.begin(), off.end(), mod.id) == off.end();
        mods.push_back(std::move(mod));
    }
    const auto place = [&](const Mod& mod) { return std::find(order.begin(), order.end(), mod.id) - order.begin(); };
    std::sort(mods.begin(), mods.end(), [&](const Mod& a, const Mod& b) {
        if (place(a) != place(b)) return place(a) < place(b);
        const std::string x = LowerText(a.id), y = LowerText(b.id);
        return x != y ? x < y : a.id < b.id;
    });
    return mods;
}

std::optional<Conflict> FindConflict(const std::vector<Mod>& mods, size_t index) {
    if (index >= mods.size() || !mods[index].enabled) return std::nullopt;
    Conflict result{0, mods.size()};
    std::vector<std::string> hidden;
    for (size_t other = 0; other < index; ++other) {
        if (!mods[other].enabled) continue;
        std::vector<std::string> both, sum;
        std::set_intersection(mods[index].contents.begin(), mods[index].contents.end(), mods[other].contents.begin(), mods[other].contents.end(), std::back_inserter(both));
        if (!both.empty() && result.with == mods.size()) result.with = other;
        std::set_union(hidden.begin(), hidden.end(), both.begin(), both.end(), std::back_inserter(sum));
        hidden = std::move(sum);
    }
    result.count = hidden.size();
    return result.count != 0 ? std::optional(result) : std::nullopt;
}

} // namespace ModFiles
