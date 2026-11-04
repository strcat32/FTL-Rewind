#include "Global.h"
#include "Rewind.h"

#include <cstdio>
#include <ctime>
#include <random>

#ifdef _WIN32
#include <windows.h>
#endif

// Every random number generator the game's logic uses, with its state in our hands:
// - FTL's own random32()/srandom32(): a 64-bit LCG (Knuth's MMIX constants) that returns the state's top 31 bits.
// - The C runtime's rand()/srand() (msvcrt's LCG), which FTL uses beside it, and stores are seeded with
//   (RewindSeeds.cpp). FTLGame.exe's and FTLRewind.dll's imports of them are pointed at ours.
// - The engine for new runs' seeds (Global::seededRng, RewindSeeds.cpp).
// FTL seeds the first two from the clock as it starts (CApp::OnInit), and what it creates then keeps the numbers it
// drew: a crew member and the name it took, AI timers, the boss ship. We seed them with a constant there instead, so
// every process starts the same.
namespace Rewind
{
    namespace Random
    {
        static uint64_t g_r32 = 0;
        static uint32_t g_crt = 1;
        static uint64_t g_draws = 0;

        State Get() { return State{g_r32, g_crt}; }
        void Set(const State &state) { g_r32 = state.r32; g_crt = state.crt; }
        uint64_t Draws() { return g_draws; }

        static inline void Counted()
        {
            ++g_draws;
        }

        // Other threads (if any draw at all) get a state of their own: they must not move the game's.
        static uint64_t g_otherR32 = 0;
        static uint32_t g_otherCrt = 1;

        static bool g_startingUp = false;           // inside CApp::OnInit
        static constexpr unsigned int STARTUP_SEED = 1;

        unsigned int Next32()
        {
            uint64_t &state = MainThread() ? g_r32 : g_otherR32;
            state = state * 6364136223846793005ULL + 1;
            Counted();
            return (unsigned int)(state >> 33);
        }

        void Seed32(unsigned int seed) { (MainThread() ? g_r32 : g_otherR32) = g_startingUp ? STARTUP_SEED : seed; }

        int NextCrt()
        {
            uint32_t &state = MainThread() ? g_crt : g_otherCrt;
            state = state * 214013u + 2531011u;
            Counted();
            return (int)((state >> 16) & 0x7fff);
        }

        void SeedCrt(unsigned int seed) { (MainThread() ? g_crt : g_otherCrt) = g_startingUp ? STARTUP_SEED : seed; }

        void SeedAll(uint32_t seed)
        {
            // Where the start-up left them: the same in every process, unless something drew between ticks.
            const uint64_t r32 = g_r32;
            const uint32_t crt = g_crt;
            // Separate streams from one seed (SplitMix64).
            uint64_t x = seed;
            auto next = [&x]() {
                uint64_t z = (x += 0x9E3779B97F4A7C15ULL);
                z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
                z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
                return z ^ (z >> 31);
            };
            g_r32 = next();
            g_crt = (uint32_t)next();
            Global::seededRng = std::mt19937((uint32_t)next());
            Log("Random: all generators seeded from %u (random32 was at %016llx, rand at %08x)", seed,
                (unsigned long long)r32, crt);
        }

        // The clock's ticks and the process mixed (SplitMix64's finalizer).
        uint32_t FreshSeed()
        {
            uint64_t x = (uint64_t)std::time(nullptr);
#ifdef _WIN32
            LARGE_INTEGER counter;
            QueryPerformanceCounter(&counter);
            x ^= (uint64_t)counter.QuadPart << 7 ^ (uint64_t)GetCurrentProcessId() << 41;
#endif
            x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
            x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
            return (uint32_t)(x ^ (x >> 31));
        }

#ifdef _WIN32
        static int __cdecl Rand()
        {
            return NextCrt();
        }
        static void __cdecl Srand(unsigned int seed) { SeedCrt(seed); }
#endif

        void InstallImports()
        {
#ifdef _WIN32
            const char *modules[2] = {nullptr, "FTLRewind.dll"};
            for (const char *name : modules)
            {
                HMODULE module = GetModuleHandleA(name);
                bool r = PatchImport((void *)module, "msvcrt.dll", "rand", (void *)&Rand);
                bool s = PatchImport((void *)module, "msvcrt.dll", "srand", (void *)&Srand);
                Log("Random: %s's rand %s, srand %s", name ? name : "FTLGame.exe", r ? "ours" : "not imported",
                    s ? "ours" : "not imported");
            }
#endif
        }
    }
}

// Outermost, so every number comes from our state: a crew name takes one draw from ours for every name FTL tries.
HOOK_GLOBAL_PRIORITY(random32, -9000, () -> unsigned int)
{
    LOG_HOOK("HOOK_GLOBAL_PRIORITY -> random32 -> Begin (RewindRandom.cpp)\n")
    return Rewind::Random::Next32();
}

HOOK_GLOBAL_PRIORITY(srandom32, -9000, (unsigned int seed) -> void)
{
    LOG_HOOK("HOOK_GLOBAL_PRIORITY -> srandom32 -> Begin (RewindRandom.cpp)\n")
    Rewind::Random::Seed32(seed);
}

HOOK_METHOD_PRIORITY(CApp, OnInit, -9000, () -> bool)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnInit -> Begin (RewindRandom.cpp)\n")
    Rewind::Random::g_startingUp = true;
    bool ok = super();
    Rewind::Random::g_startingUp = false;
    return ok;
}
