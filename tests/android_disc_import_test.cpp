// Runs the Android disc import on a computer, to compare it with the developer build's files.
//   android_disc_import_test audio <original/extracted> <output root>
//   android_disc_import_test iso <game.iso> <output root>
#include "../src/platform/android/disc_import.h"

#include <fcntl.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <exception>

int main(int argc, char** argv)
{
    if (argc != 4) { std::fprintf(stderr, "usage: %s audio|iso <input> <output>\n", argv[0]); return 2; }
    try {
        const DisneyImport::Progress quiet = [](int, double) {};
        if (std::strcmp(argv[1], "iso") == 0) {
            const int fd = ::open(argv[2], O_RDONLY);
            if (fd < 0) { std::perror(argv[2]); return 1; }
            DisneyImport::importDisc(fd, argv[3], quiet);
            ::close(fd);
        } else {
            DisneyImport::installAudio(argv[2], argv[3], quiet);
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
    return 0;
}
