#include "Global.h"
#include "Rewind.h"

#include <cstdio>
#include <ctime>
#include <random>

#ifdef _WIN32
#include <windows.h>
#else
#include <cstring>
#include <link.h>
#include <time.h>
#include <unistd.h>
#endif

// Every random number generator the game's logic uses, with its state in our hands:
// - FTL's own random32()/srandom32(): a 64-bit LCG (Knuth's MMIX constants) that returns the state's top 31 bits.
// - The C runtime's rand()/srand() (msvcrt's LCG), which FTL uses beside it, and stores are seeded with
//   (RewindSeeds.cpp). FTLGame.exe's and dbghelp.dll's imports of them are pointed at ours.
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

        uint32_t FreshSeed()
        {
            return (uint32_t)Entropy();
        }

        // The clock's ticks, the process and a count of the calls mixed (SplitMix64's finalizer).
        uint64_t Entropy()
        {
            static uint64_t calls = 0;
            uint64_t x = (uint64_t)std::time(nullptr) + 0x9E3779B97F4A7C15ULL * ++calls;
#ifdef _WIN32
            LARGE_INTEGER counter;
            QueryPerformanceCounter(&counter);
            x ^= (uint64_t)counter.QuadPart << 7 ^ (uint64_t)GetCurrentProcessId() << 41;
#else
            timespec now = {};
            clock_gettime(CLOCK_MONOTONIC, &now);
            x ^= ((uint64_t)now.tv_sec * 1000000000ULL + (uint64_t)now.tv_nsec) << 7 ^ (uint64_t)getpid() << 41;
#endif
            x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
            x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
            return x ^ (x >> 31);
        }

#ifdef _WIN32
        static int __cdecl Rand()
        {
            return NextCrt();
        }
        static void __cdecl Srand(unsigned int seed) { SeedCrt(seed); }
#else
        // Linux: rand() is msvcrt's generator too, so FTL.amd64 draws what FTLGame.exe draws. Its code was compiled
        // with glibc's RAND_MAX (2147483647), Windows' with msvcrt's (32767), and one place divides a draw by it:
        // ProjectileFactory::Update's spread, sqrt(Get() / RAND_MAX) when Globals::RNG (rand) is on. (It is on only in
        // a run loaded from a save of version 9 or older, vanilla's; a new run turns it off, and saves keep that.)
        // FTLGame.exe divides the draw as a float by 32767.f, or random32's by 2^31 (cvtsi2ss, divss, sqrtss: 1.6.9 at
        // 0x40d27d). FTL.amd64 multiplies either by 2^-31 (0x451e46): random32's alike, exactly, but rand's would be
        // 2^16 times too small, and no draw scaled for it gives Windows' fraction below 2^-8 (draws under 128) exactly.
        // So FTL.amd64's branch after its call of rand (0x4522e5: movss 0x10(%rsp),%xmm0; mov %eax,%r14d; jmp
        // 0x451e26, 14 bytes) jumps to RewindSpreadDraw instead: the same steps as from 0x451e26 (sincosf, through
        // FTL.amd64's own import of it; the draw into r14d and xmm3, the two loads), Windows' division where FTL.amd64
        // multiplies, and back at the sqrtss (0x451e4e). Every byte of both stretches checked at start-up.
        static bool g_spreadPatched = false;
        static bool g_spreadSeen = false;
        static const uintptr_t SPREAD_CALL = 0x4522e0, SPREAD_AFTER = 0x4522e5, SPREAD_FROM = 0x451e26;

        extern "C" void RewindSpreadDraw();
        asm(R"(
            .text
            .p2align 4
            .globl RewindSpreadDraw
            .hidden RewindSpreadDraw
            .type RewindSpreadDraw, @function
        RewindSpreadDraw:
            movss 0x10(%rsp), %xmm0
            mov %eax, %r14d
            lea 0x38(%rsp), %rsi
            lea 0x3c(%rsp), %rdi
            mov $0x4082b0, %eax
            call *%rax
            cvtsi2ss %r14d, %xmm3
            movss 0x38(%rsp), %xmm4
            movss 0x3c(%rsp), %xmm1
            divss .LRewindSpreadDivisor(%rip), %xmm3
            jmp *.LRewindSpreadBack(%rip)
            .size RewindSpreadDraw, .-RewindSpreadDraw
            .pushsection .rodata
            .p2align 3
        .LRewindSpreadBack:
            .quad 0x451e4e
        .LRewindSpreadDivisor:
            .long 0x46fffe00
            .popsection
        )");

        static void PatchSpreadDraw()
        {
            // FTL.amd64 1.6.13: call rand@plt; the branch back to the spread's steps; those steps up to its sqrtss.
            static const uint8_t CALL[] = {0xE8, 0xEB, 0x5D, 0xFB, 0xFF};
            static const uint8_t AFTER[] = {0xF3, 0x0F, 0x10, 0x44, 0x24, 0x10, 0x41, 0x89, 0xC6, 0xE9, 0x33, 0xFB, 0xFF, 0xFF};
            static const uint8_t STEPS[] = {0x48, 0x8D, 0x74, 0x24, 0x38, 0x48, 0x8D, 0x7C, 0x24, 0x3C, 0xE8, 0x7B, 0x64, 0xFB, 0xFF,
                                            0xF3, 0x41, 0x0F, 0x2A, 0xDE, 0xF3, 0x0F, 0x10, 0x64, 0x24, 0x38, 0xF3, 0x0F, 0x10, 0x4C,
                                            0x24, 0x3C, 0xF3, 0x0F, 0x59, 0x1D, 0x3E, 0xD3, 0x31, 0x00, 0xF3, 0x0F, 0x51, 0xC3};
            static const uint32_t TWO_TO_MINUS_31 = 0x30000000u;
            if (!GameCodeIs(SPREAD_CALL, CALL, sizeof(CALL)) || !GameCodeIs(SPREAD_FROM, STEPS, sizeof(STEPS)) ||
                !GameCodeIs(0x76f18c, &TWO_TO_MINUS_31, 4))
                return;
            // jmp *0(%rip), then RewindSpreadDraw's address.
            uint8_t jump[14] = {0xFF, 0x25, 0, 0, 0, 0};
            const uint64_t to = (uint64_t)(uintptr_t)&RewindSpreadDraw;
            std::memcpy(jump + 6, &to, 8);
            g_spreadPatched = WriteGameCode(SPREAD_AFTER, AFTER, jump, sizeof(jump));
        }

        static int Rand()
        {
            int value = NextCrt();
            if (!g_spreadSeen && g_spreadPatched && (uintptr_t)__builtin_return_address(0) == SPREAD_AFTER)
            {
                g_spreadSeen = true;
                Log("Random: the spread's draw divided as Windows' (first at tick %u)", Tick::Count());
            }
            return value;
        }
        static void Srand(unsigned int seed) { SeedCrt(seed); }
#endif

        void InstallImports()
        {
#ifdef _WIN32
            void *modules[2] = {GetModuleHandleA(nullptr), RewindSelf()};
            const char *names[2] = {"FTLGame.exe", "dbghelp.dll"};
            for (int i = 0; i < 2; ++i)
            {
                bool r = PatchImport(modules[i], "msvcrt.dll", "rand", (void *)&Rand);
                bool s = PatchImport(modules[i], "msvcrt.dll", "srand", (void *)&Srand);
                Log("Random: %s's rand %s, srand %s", names[i], r ? "ours" : "not imported", s ? "ours" : "not imported");
            }
#else
            PatchSpreadDraw();
            void *modules[2] = {GameModule(), RewindModule()};
            const char *names[2] = {"FTL.amd64", "FTLRewind.so"};
            for (int i = 0; i < 2; ++i)
            {
                bool r = PatchImport(modules[i], "libc.so.6", "rand", (void *)&Rand);
                bool s = PatchImport(modules[i], "libc.so.6", "srand", (void *)&Srand);
                Log("Random: %s's rand %s, srand %s", names[i], r ? "ours" : "not imported", s ? "ours" : "not imported");
            }
            Log("Random: the spread's draw (RAND_MAX) %s", g_spreadPatched ? "divided as Windows'" : "NOT found: this FTL.amd64 isn't Steam's 1.6.13");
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
