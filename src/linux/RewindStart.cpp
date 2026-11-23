#include "Global.h"
#include "Rewind.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/stat.h>

// Whether the game's executable is Steam's FTL.amd64 (1.6.13) byte for byte: its file's CRC-32 (zlib's). (A file that
// can't be read, which the running game's should never be, is taken by its size alone.)
static bool KnownGameFile()
{
    int file = open("/proc/self/exe", O_RDONLY);
    if (file < 0) return true;
    unsigned char buffer[1 << 16];
    uLong sum = crc32(0L, Z_NULL, 0);
    ssize_t got;
    while ((got = read(file, buffer, sizeof(buffer))) != 0)
    {
        if (got < 0 && errno == EINTR) continue;
        if (got < 0) break;
        sum = crc32(sum, buffer, (uInt)got);
    }
    close(file);
    return got < 0 || (uint32_t)sum == 0xd0f2700cu;
}

// Linux: FTL's launch script preloads FTLRewind.so into FTL.amd64 (LD_PRELOAD), and this starts FTL: Rewind as DllMain
// does on Windows (RewindBase.cpp). It must run after every hook has registered: hooks register as their files'
// static objects are made, in link order, so this file is linked last (CMakeLists.txt). (Hyperspace's main.cpp.)
__attribute__((constructor)) static void RewindStart()
{
    // Programs the game starts must not load Rewind too: SDL shows its error boxes with zenity, and a zenity with
    // Rewind preloaded fails and starts another, without end.
    unsetenv("LD_PRELOAD");
    // Steam's FTL.amd64 (1.6.13) only, by its size and its CRC-32: another build's functions, memory and rules aren't
    // Rewind's.
    struct stat exe;
    if (stat("/proc/self/exe", &exe) != 0 || exe.st_size != 72443660 || !KnownGameFile())
    {
        // (No apostrophe: the text goes into a shell command in single quotes.)
        const char *text = "FTL: Rewind does not know this FTL (FTL.amd64), so it cannot start. It runs with the Linux FTL "
                           "1.6.13 from Steam: install FTL: Rewind again from that (INSTALL.md says how).";
        std::fprintf(stderr, "%s\n", text);
        std::string box = std::string("zenity --error --title='FTL: Rewind' --text='") + text + "' 2>/dev/null || "
                          "xmessage -center '" + text + "' 2>/dev/null";
        if (std::system(box.c_str())) {}
        std::_Exit(1);
    }
    // The hook runtime: it finds FTL's functions by their signatures and puts every hook in place. A signature it
    // can't find is written into zhl.log, and the game stops.
    std::remove("zhl.log.bak");
    std::rename("zhl.log", "zhl.log.bak");
    ZHL::SetLogPath("zhl.log");
    ZHL::Init();
    Rewind::NoControllers();
}
