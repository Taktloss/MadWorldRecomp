#include "game_files.h"

#include <iostream>

// game_files_tests FOLDER: prints what the menu would show
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const auto disc = GameFiles::ReadDisc(argv[1]);
    const auto report = GameFiles::Check(argv[1]);
    std::cout << disc.id << ' ' << disc.revision << ' ' << report.readable << ' ' << report.files << ' ' << report.missing << ' '
              << report.wrongSize << ' ' << report.first << '\n';
}
