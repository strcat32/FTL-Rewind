#include "Global.h"
#include "Rewind.h"

#include <cmath>
#include <cstdint>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#endif

// Math that gives the same results on every CPU. FTL's math library, linked into FTLGame.exe, computes
// sines, arc tangents and powers with x87 transcendental instructions, which may round differently on Intel and AMD
// processors. musl's portable C math (src/musl, SSE2 arithmetic only) takes their place:
// - in dbghelp.dll, by the linker: musl's definitions come before the C runtime's;
// - in FTLGame.exe, here at start-up: a jump at the start of each of FTL's routines (their first bytes checked
//   first), and its imports of msvcrt's tan and log10.
// FTL's float routines compute (float)f((double)x) on x87; the replacements do the same with musl's double routines.
namespace Rewind
{
    namespace Math
    {
#ifdef _WIN32
        static float __cdecl Sinf(float x) { return (float)sin((double)x); }
        static float __cdecl Cosf(float x) { return (float)cos((double)x); }
        static float __cdecl Tanf(float x) { return (float)tan((double)x); }
        static float __cdecl Acosf(float x) { return (float)acos((double)x); }
        static float __cdecl Asinf(float x) { return (float)asin((double)x); }
        static float __cdecl Atanf(float x) { return (float)atan((double)x); }
        static float __cdecl Atan2f(float y, float x) { return (float)atan2((double)y, (double)x); }
        static double __cdecl Pow(double x, double y) { return pow(x, y); }
        static double __cdecl Tan(double x) { return tan(x); }
        static double __cdecl Log10(double x) { return log10(x); }

        struct Routine
        {
            uint32_t address;          // in FTL at its preferred base (0x400000)
            const char *name;
            unsigned char bytes[8];    // its first bytes there
            void *replacement;
        };

        // (The same routines in each build of FTL, at other addresses.)
#if defined(FTL_1_6_22)
        static const uint32_t SINF = 0x762850, COSF = 0x761d30, TANF = 0x762870, ACOSF = 0x761cd0, ASINF = 0x761cf0,
                              ATANF = 0x761d20, ATAN2F = 0x761d10, POW = 0x762110;
#elif defined(FTL_1_6_14)
        static const uint32_t SINF = 0x7480f0, COSF = 0x7475d0, TANF = 0x748110, ACOSF = 0x747570, ASINF = 0x747590,
                              ATANF = 0x7475c0, ATAN2F = 0x7475b0, POW = 0x7479b0;
#elif defined(FTL_1_6_12)
        // (Epic's)
        static const uint32_t SINF = 0x717720, COSF = 0x716c20, TANF = 0x717740, ACOSF = 0x716bc0, ASINF = 0x716be0,
                              ATANF = 0x716c10, ATAN2F = 0x716c00, POW = 0x716ff0;
#elif defined(FTL_1_6_13)
        // (GOG's)
        static const uint32_t SINF = 0x7480e0, COSF = 0x7475c0, TANF = 0x748100, ACOSF = 0x747560, ASINF = 0x747580,
                              ATANF = 0x7475b0, ATAN2F = 0x7475a0, POW = 0x7479a0;
#else
        static const uint32_t SINF = 0x715330, COSF = 0x714830, TANF = 0x715350, ACOSF = 0x7147d0, ASINF = 0x7147f0,
                              ATANF = 0x714820, ATAN2F = 0x714810, POW = 0x714c00;
#endif
        static const Routine ROUTINES[] = {
            {SINF, "sinf", {0x83, 0xEC, 0x2C, 0xD9, 0x44, 0x24, 0x30, 0xDD}, (void *)&Sinf},
            {COSF, "cosf", {0x83, 0xEC, 0x2C, 0xD9, 0x44, 0x24, 0x30, 0xDD}, (void *)&Cosf},
            {TANF, "tanf", {0x83, 0xEC, 0x2C, 0xD9, 0x44, 0x24, 0x30, 0xDD}, (void *)&Tanf},
            {ACOSF, "acosf", {0xD9, 0x44, 0x24, 0x04, 0xD9, 0xC0, 0xD8, 0xC8}, (void *)&Acosf},
            {ASINF, "asinf", {0xD9, 0x44, 0x24, 0x04, 0xD9, 0xC0, 0xD8, 0xC8}, (void *)&Asinf},
            {ATANF, "atanf", {0xD9, 0x44, 0x24, 0x04, 0xD9, 0xE8, 0xD9, 0xF3}, (void *)&Atanf},
            {ATAN2F, "atan2f", {0xD9, 0x44, 0x24, 0x08, 0xD9, 0x44, 0x24, 0x04}, (void *)&Atan2f},
            {POW, "pow", {0x53, 0x83, 0xEC, 0x58, 0xDD, 0x44, 0x24, 0x60}, (void *)&Pow},
        };
        static const int ROUTINE_COUNT = sizeof(ROUTINES) / sizeof(ROUTINES[0]);

        static uint8_t *InGame(uint32_t address) { return (uint8_t *)GetModuleHandleA(nullptr) + (address - 0x400000); }

        // A jump to `to` over the routine's first five bytes.
        static bool Redirect(const Routine &routine)
        {
            uint8_t *at = InGame(routine.address);
            if (std::memcmp(at, routine.bytes, sizeof(routine.bytes)) != 0) return false;
            DWORD old;
            if (!VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old)) return false;
            int32_t offset = (int32_t)((uint8_t *)routine.replacement - (at + 5));
            at[0] = 0xE9;
            std::memcpy(at + 1, &offset, sizeof(offset));
            VirtualProtect(at, 5, old, &old);
            FlushInstructionCache(GetCurrentProcess(), at, 5);
            return true;
        }

#endif

#ifndef _WIN32
        // Linux: FTL.amd64 calls glibc's libm, which differs between glibc versions. Its imports go to musl's, the
        // same functions as Windows' replacements above, so that a float routine gives (float)f((double)x) on both.
        // (sincosf: GCC joined a sine and a cosine of one angle. expf, logf and powf are left: only the sound's
        // Vorbis decoder calls them. sqrtf and the rounding functions are exact everywhere.)
        static float Sinf(float x) { return (float)sin((double)x); }
        static float Cosf(float x) { return (float)cos((double)x); }
        static void Sincosf(float x, float *s, float *c)
        {
            *s = (float)sin((double)x);
            *c = (float)cos((double)x);
        }
        static float Tanf(float x) { return (float)tan((double)x); }
        static float Acosf(float x) { return (float)acos((double)x); }
        static float Asinf(float x) { return (float)asin((double)x); }
        static float Atanf(float x) { return (float)atan((double)x); }
        static float Atan2f(float y, float x) { return (float)atan2((double)y, (double)x); }
        static double Pow(double x, double y) { return pow(x, y); }
        static double Log10(double x) { return log10(x); }

        struct Import
        {
            const char *name;
            void *replacement;
        };
        static const Import IMPORTS[] = {
            {"sinf", (void *)&Sinf},     {"cosf", (void *)&Cosf},   {"sincosf", (void *)&Sincosf}, {"tanf", (void *)&Tanf},
            {"acosf", (void *)&Acosf},   {"asinf", (void *)&Asinf}, {"atanf", (void *)&Atanf},     {"atan2f", (void *)&Atan2f},
            {"pow", (void *)&Pow},       {"log10", (void *)&Log10},
        };
#endif

        void Install()
        {
#ifndef _WIN32
            char done[160] = "", missing[160] = "";
            for (const Import &import : IMPORTS)
            {
                char *list = PatchImport(GameModule(), "libm.so.6", import.name, import.replacement) ? done : missing;
                std::strncat(list, " ", sizeof(done) - std::strlen(list) - 1);
                std::strncat(list, import.name, sizeof(done) - std::strlen(list) - 1);
            }
            Log("Math: musl's in place of glibc's for FTL.amd64:%s%s%s", done, missing[0] ? "; not imported:" : "", missing);
#endif
#ifdef _WIN32
            char done[160] = "", skipped[160] = "";
            for (const Routine &routine : ROUTINES)
            {
                char *list = Redirect(routine) ? done : skipped;
                std::strncat(list, " ", sizeof(done) - std::strlen(list) - 1);
                std::strncat(list, routine.name, sizeof(done) - std::strlen(list) - 1);
            }
            bool tan = PatchImport(GetModuleHandleA(nullptr), "msvcrt.dll", "tan", (void *)&Tan);
            bool log10 = PatchImport(GetModuleHandleA(nullptr), "msvcrt.dll", "log10", (void *)&Log10);
            Log("Math: musl's in place of FTL's:%s%s%s; msvcrt's tan %s, log10 %s", done, skipped[0] ? "; NOT replaced (unknown code):" : "",
                skipped, tan ? "replaced" : "NOT replaced", log10 ? "replaced" : "NOT replaced");
#endif
        }
    }
}
