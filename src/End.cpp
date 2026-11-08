// The last of FTL: Rewind's own objects in the link (CMakeLists.txt): its variables end here, and its libraries'
// code (zlib, the C++ and C runtimes) comes after this function. See src/Start.cpp.
#include "Prelude.h"

extern "C"
{
    __attribute__((used)) char RewindDataEnd[16] = {1};
    __attribute__((used)) char RewindBssEnd[16];

    __attribute__((used, noinline)) void RewindCodeEnd()
    {
        asm volatile("");
    }
}
