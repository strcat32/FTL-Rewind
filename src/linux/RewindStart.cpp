#include "Global.h"
#include "Rewind.h"

#include <cstdio>
#include <cstdlib>

// Linux: FTL's launch script preloads FTLRewind.so into FTL.amd64 (LD_PRELOAD), and this starts FTL: Rewind as DllMain
// does on Windows (RewindBase.cpp). It must run after every hook has registered: hooks register as their files'
// static objects are made, in link order, so this file is linked last (CMakeLists.txt). (Hyperspace's main.cpp.)
__attribute__((constructor)) static void RewindStart()
{
    // Programs the game starts must not load Rewind too: SDL shows its error boxes with zenity, and a zenity with
    // Rewind preloaded fails and starts another, without end.
    unsetenv("LD_PRELOAD");
    // The hook runtime: it finds FTL's functions by their signatures and puts every hook in place. A signature it
    // can't find is written into zhl.log, and the game stops.
    std::remove("zhl.log.bak");
    std::rename("zhl.log", "zhl.log.bak");
    ZHL::SetLogPath("zhl.log");
    ZHL::Init();
    Rewind::NoControllers();
}
