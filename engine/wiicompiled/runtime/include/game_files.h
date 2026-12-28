#pragma once

#include <cstddef>
#include <filesystem>
#include <string>

// The files taken from the user's disc, compared with the disc's own list (sys/fst.bin).
namespace GameFiles {

struct Disc {
    std::string id; // "RZZP8P", empty when sys/boot.bin cannot be read
    int revision = 0;
};
Disc ReadDisc(const std::filesystem::path& root);

struct Report {
    bool readable = false; // the list itself is there and makes sense
    size_t files = 0, missing = 0, wrongSize = 0;
    std::string first; // the first file that is missing or has another size
};
// Names and sizes only, the contents are not read.
Report Check(const std::filesystem::path& root);

} // namespace GameFiles
