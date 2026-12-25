#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <emmintrin.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#include <execinfo.h>
#include <fcntl.h>
#include <link.h>
#include <malloc.h>
#include <new>
#include <pthread.h>
#include <sys/mman.h>
#include <unistd.h>
extern "C" void *__libc_malloc(size_t);              // glibc's own allocator, under the names it always keeps
extern "C" void __libc_free(void *);
extern "C" void *__libc_realloc(void *, size_t);
extern "C" void *__libc_calloc(size_t, size_t);
#define __cdecl                                       // (Win32's calling convention: amd64 has one)
#endif

// The game's memory in an arena of our own, so that a moment of the game can be snapshotted and restored.
//
// - The arena: one address range, reserved at start-up with write watch on and committed as it fills. Every
//   allocation the main thread makes through FTLGame.exe's and FTL: Rewind's malloc, calloc, realloc and _strdup
//   lands there, unless FTL's platform layer (SIL: graphics, sound, input, files, and the C libraries it uses) makes
//   it: SIL's memory and global variables stay out of snapshots, and so do other threads'. So do those of the
//   libraries in FTL: Rewind's module (zlib, the C and C++ runtimes' own, winpthreads): their variables aren't in snapshots
//   either, and after a restore they would point at blocks the arena hands out again (the C runtime's list of what
//   runs at exit, a thread's exception state, a mutex's insides).
//   Rewind's operator new is its own (src/Start.cpp), and stays in the arena.
//   The allocator keeps its bookkeeping inside the arena, so a copy of the arena is a copy of the heap with its
//   bookkeeping.
// - A snapshot is the arena (the pages written since the last snapshot are copied into a shadow of it) and the game's
//   global variables: FTL's C++ globals (the map below) and FTL: Rewind's (src/Start.cpp and End.cpp mark them). A
//   restore copies back the pages written since the snapshot, and the globals.
// - The machinery's own state is in pages of its own, which a restore leaves alone.
//
// The arena is on unless rewind.cfg says "arena off": it starts when FTL: Rewind loads, before FTL allocates
// anything. Like the C runtime's heap without it, the arena hands out its
// memory zeroed: FTL leaves fields unset, and what drawing left there differs from session to session.
// A freed block waits for 1,024 more frees (HELD_DEFAULT; rewind.cfg "arena_held", up to HELD) before it is handed out
// again (Retire). Windows' heap doesn't hand a freed block straight out again either, so code that still writes into
// an object it freed a moment ago writes into dead memory there, while a heap that reuses the block at once gives the
// write to the next object of that size: the hangar's new ship would get garbage in its rooms, a garbage collector
// would meet broken objects. "arena_poison on" finds such writes (see Machinery).
//
// Keyframes (instant seek): while a demo is watched, its game's memory every so often, in memory only (the
// demo file stays input only). Every keyframe after the first keeps what changed since the one before: a chain. What a
// keyframe keeps of a page is the XOR of its contents then and at the keyframe before (old ^ new), which is zero but
// for the fields that changed, and is kept as runs of the bytes that aren't zero (Encode): a fifth of the page, on
// average. XORed into the page as it is at one of the two keyframes, it gives the other: the chain goes both ways. The
// shadow holds the position's keyframe, where the game's memory is (or went on from). Going back to a keyframe undoes
// the ones between, going ahead to one does them again (GoTo); the player runs the rest of the way. Those ahead of the
// position stay while the play is theirs: as it reaches one, in the same state, the position moves on to it
// (TakeKeyframe). The global variables (and the early blocks snapshots hold) go the same way, as pages after the
// arena's, against a shadow of their own. Keyframes far from the position thin out (two merged into one: the XOR of the
// two, page by page) to stay within the budget ("keyframe_mb" in rewind.cfg, 512 by default; "keyframes off"). Their
// records are kept in blocks of 64 KB, each its own piece of the address space, never in one large piece (FTL is a
// 32-bit program: a long run leaves no large free stretch of addresses). Should memory run out all the same, the
// keyframes go and stay off until the next playback (a seek back then starts the demo over), and the log says so:
// never a crash.
// What the game keeps of FTL's platform layer (SIL) lies outside the arena, and a restore doesn't bring it back: the
// graphics of the shapes FTL draws (GL_Primitive's) and the texts its text cache has drawn (freetype). While keyframes
// are kept, a shape's graphics aren't freed (a restore may bring the shape back; once no keyframe can, they are:
// ShapeMade), nor an image FTL unloads (the next enemy ship's load unloads the last one's: a restore brings back
// ResourceControl's entries for them), nor a block of the C runtime's heap the game frees (FreeCrt); a restore empties
// the text cache (its texts freed first, as its own ageing frees them; after it, the entries it brought back are
// forgotten).
//
// On Linux (FTL.amd64, with FTLRewind.so preloaded) the same, but for:
// - FTLRewind.so is preloaded (LD_PRELOAD), so Install runs before FTL's start-up code: there are no early blocks.
// - glibc's allocator under its own names (__libc_malloc and the rest) is the C runtime's.
// - The pages written since a moment are the kernel's soft-dirty bits (/proc/self/pagemap, cleared through
//   /proc/self/clear_refs): there is no write watch. Without them (a kernel built without, or "arena_soft_dirty off"
//   in rewind.cfg), the pages where the arena differs from its shadow, compared: that is all the machinery asks
//   (Written).
// - Blocks are 16-byte aligned, as glibc's are on amd64 (GRAIN), and the arena may grow to 1 GB.
// - FTLRewind.so has the C++ library inside (-static-libstdc++), as dbghelp.dll has: its strings are allocated and
//   freed through the arena, never by the system's libstdc++.so behind its back.
namespace Rewind
{
    namespace Memory
    {
        static const size_t PAGE = 4096;
        static const size_t COMMIT_STEP = 1 << 20;

        // ---- The system's memory: Windows' VirtualAlloc, Linux's mmap.
        // Pages: committed and zeroed. Reserve: addresses for the arena and its shadow, committed as they fill
        // (CommitPages), given back (Decommit: they read as zeros again); the arena's watched (Written).
#ifdef _WIN32
        static const size_t ARENA_MOST = (size_t)384 << 20;   // (the arena's size, at most: Install)
        static const uint32_t GRAIN = 8;                       // (the blocks' alignment: the C runtime's)

        static void *Pages(size_t bytes) { return VirtualAlloc(nullptr, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); }
        static void FreePages(void *p, size_t) { VirtualFree(p, 0, MEM_RELEASE); }
        static void *Reserve(size_t bytes, bool watched)
        {
            return VirtualAlloc(nullptr, bytes, MEM_RESERVE | (watched ? MEM_WRITE_WATCH : 0), PAGE_READWRITE);
        }
        static void Unreserve(void *p, size_t) { VirtualFree(p, 0, MEM_RELEASE); }
        static bool CommitPages(void *p, size_t bytes) { return VirtualAlloc(p, bytes, MEM_COMMIT, PAGE_READWRITE) != nullptr; }
        static void Decommit(void *p, size_t bytes) { VirtualFree(p, bytes, MEM_DECOMMIT); }

        typedef LONG ThreadId;
        static inline ThreadId CurrentThread() { return (LONG)GetCurrentThreadId(); }
        static inline bool TakeLock(volatile ThreadId *owner, ThreadId me) { return InterlockedCompareExchange(owner, me, 0) == 0; }
        static inline void DropLock(volatile ThreadId *owner) { InterlockedExchange(owner, 0); }
        static inline void Pause() { YieldProcessor(); }
#else
        static const size_t ARENA_MOST = (size_t)1 << 30;
        static const uint32_t GRAIN = 16;

        static void *Pages(size_t bytes)
        {
            void *p = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            return p == MAP_FAILED ? nullptr : p;
        }
        static void FreePages(void *p, size_t bytes) { munmap(p, bytes); }
        // Addresses only (MAP_NORESERVE: a page takes memory once it is written), between two inaccessible pages: the
        // kernel never merges the range with a mapping beside it (one it merges with reads as all written to the
        // soft-dirty bits), nor in huge pages (one write, 512 pages written).
        static void *Reserve(size_t bytes, bool watched)
        {
            uint8_t *p = (uint8_t *)mmap(nullptr, bytes + 2 * PAGE, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
            if (p == MAP_FAILED) return nullptr;
            if (mprotect(p + PAGE, bytes, PROT_READ | PROT_WRITE) != 0)
            {
                munmap(p, bytes + 2 * PAGE);
                return nullptr;
            }
            if (watched) madvise(p + PAGE, bytes, MADV_NOHUGEPAGE);
            return p + PAGE;
        }
        static void Unreserve(void *p, size_t bytes) { munmap((uint8_t *)p - PAGE, bytes + 2 * PAGE); }
        static bool CommitPages(void *, size_t) { return true; }
        static void Decommit(void *p, size_t bytes) { madvise(p, bytes, MADV_DONTNEED); }

        typedef uintptr_t ThreadId;
        static inline ThreadId CurrentThread() { return (uintptr_t)pthread_self(); }
        static inline bool TakeLock(volatile ThreadId *owner, ThreadId me) { return __sync_bool_compare_and_swap(owner, (ThreadId)0, me); }
        static inline void DropLock(volatile ThreadId *owner) { __atomic_store_n(owner, (ThreadId)0, __ATOMIC_RELEASE); }
        static inline void Pause() { _mm_pause(); }

        static const size_t PAGEMAP_BATCH = 4096;               // pagemap entries read at a time
        static const uint64_t SOFT_DIRTY = 1ull << 55;
#endif

        // ---- The allocator: boundary-tagged chunks, exact small bins, power-of-two large bins, and a wilderness.
        // A chunk: [prevSize][head] then the payload. head = size | PINUSE (the previous chunk is in use) | CINUSE (this
        // one is). A free chunk keeps its bin links in its payload, and its size again in the next chunk's prevSize.
        // Sizes are GRAIN's multiples, and a chunk starts 8 bytes before a GRAIN boundary: its payload is aligned.
        static const uint32_t PINUSE = 1, CINUSE = 2, FLAGS = 7;
        static const int SMALL_BINS = 64;
        static const int LARGE_BINS = 32;
        static const uint32_t MIN_CHUNK = 2 * GRAIN;           // (the header and the two links: 16 bytes, 32 on amd64)
        static const uint32_t LARGE_MIN = SMALL_BINS * GRAIN;

        struct Chunk
        {
            uint32_t prevSize;
            uint32_t head;
            Chunk *fd;
            Chunk *bk;
        };

        static const uint32_t HELD = 16384;              // freed blocks waiting to be handed out again, at most
        static const uint32_t HELD_DEFAULT = 1024;       // ... and by default (rewind.cfg "arena_held")
        static const uint32_t HELD_MAX_SIZE = 64 * 1024; // (larger ones go back at once)

        struct Heap                     // at the start of the arena
        {
            Chunk small[SMALL_BINS];    // bin sentinels (only fd and bk are used)
            Chunk large[LARGE_BINS];
            uint32_t smallMap[2];       // a bit per bin that holds chunks
            uint32_t largeMap;
            uint8_t *top;               // the wilderness: from here to the end of the committed part
            uint8_t *committed;
            uint64_t allocations;
            uint64_t inUse;
            void *held[HELD];           // the newest frees, oldest at heldNext once it is full (in the arena: snapshots
            uint32_t heldNext, heldCount;   // and restores keep it with the blocks)
        };

        static inline uint32_t Size(const Chunk *c) { return c->head & ~FLAGS; }
        static inline Chunk *ChunkAt(uint8_t *p) { return (Chunk *)p; }
        static inline Chunk *After(Chunk *c, uint32_t size) { return (Chunk *)((uint8_t *)c + size); }
        static inline void *Payload(Chunk *c) { return (uint8_t *)c + 8; }
        static inline Chunk *Owner(void *p) { return (Chunk *)((uint8_t *)p - 8); }
        static inline uint32_t ChunkFor(size_t n)
        {
            size_t size = (n + 8 + GRAIN - 1) & ~(size_t)(GRAIN - 1);
            return size < MIN_CHUNK ? MIN_CHUNK : (uint32_t)size;
        }
        static inline int LargeIndex(uint32_t size) { return 31 - __builtin_clz(size); }

        static void Insert(Heap *h, Chunk *c)
        {
            uint32_t size = Size(c);
            Chunk *bin;
            if (size < LARGE_MIN)
            {
                int i = size / GRAIN;
                bin = &h->small[i];
                h->smallMap[i >> 5] |= 1u << (i & 31);
            }
            else
            {
                int i = LargeIndex(size);
                bin = &h->large[i];
                h->largeMap |= 1u << i;
            }
            c->fd = bin->fd;
            c->bk = bin;
            bin->fd->bk = c;
            bin->fd = c;
        }

        static void Unlink(Heap *h, Chunk *c)
        {
            c->fd->bk = c->bk;
            c->bk->fd = c->fd;
            uint32_t size = Size(c);
            if (size < LARGE_MIN)
            {
                int i = size / GRAIN;
                if (h->small[i].fd == &h->small[i]) h->smallMap[i >> 5] &= ~(1u << (i & 31));
            }
            else
            {
                int i = LargeIndex(size);
                if (h->large[i].fd == &h->large[i]) h->largeMap &= ~(1u << i);
            }
        }

        // The first chunk of the smallest non-empty small bin from `from` on.
        static Chunk *SmallFrom(Heap *h, int from)
        {
            for (int word = from >> 5; word < 2; ++word)
            {
                uint32_t bits = h->smallMap[word];
                if (word == (from >> 5)) bits &= ~0u << (from & 31);
                if (bits) return h->small[(word << 5) + __builtin_ctz(bits)].fd;
            }
            return nullptr;
        }

        // First fit in the size's own large bin, else any chunk of a larger bin (all of them are big enough).
        static Chunk *LargeFor(Heap *h, uint32_t size)
        {
            int i = LargeIndex(LARGE_MIN);
            if (size >= LARGE_MIN)
            {
                i = LargeIndex(size);
                Chunk *bin = &h->large[i];
                for (Chunk *c = bin->fd; c != bin; c = c->fd)
                {
                    if (Size(c) >= size) return c;
                }
                ++i;
            }
            uint32_t bits = i < 32 ? h->largeMap & (~0u << i) : 0;
            return bits ? h->large[__builtin_ctz(bits)].fd : nullptr;
        }

        struct Machinery;
        static Machinery *M = nullptr;
        static bool Commit(Heap *h);

        // Carves `size` bytes off the wilderness, committing more of the arena as needed.
        static Chunk *FromTop(Heap *h, uint32_t size)
        {
            while ((size_t)(h->committed - h->top) < size + MIN_CHUNK)
            {
                if (!Commit(h)) return nullptr;
            }
            Chunk *c = ChunkAt(h->top);
            uint32_t pinuse = c->head & PINUSE;
            h->top += size;
            ChunkAt(h->top)->head = (uint32_t)(h->committed - h->top) | PINUSE;
            c->head = size | pinuse | CINUSE;
            return c;
        }

        // Marks `c` free with `size`, its size repeated in the next chunk, whose PINUSE goes off.
        static void MarkFree(Chunk *c, uint32_t size)
        {
            c->head = size | PINUSE;            // no two free chunks are neighbours: the previous one is in use
            Chunk *next = After(c, size);
            next->prevSize = size;
            next->head &= ~PINUSE;
        }

        static void *ArenaAlloc(Heap *h, size_t n)
        {
            if (n > 0x7ff00000) return nullptr;
            uint32_t size = ChunkFor(n);
            Chunk *c = size < LARGE_MIN ? SmallFrom(h, size / GRAIN) : nullptr;
            if (!c) c = LargeFor(h, size);
            if (c)
            {
                Unlink(h, c);
                uint32_t have = Size(c);
                if (have - size >= MIN_CHUNK)
                {
                    c->head = size | PINUSE | CINUSE;
                    Chunk *rest = After(c, size);
                    MarkFree(rest, have - size);
                    Insert(h, rest);
                }
                else
                {
                    c->head = have | PINUSE | CINUSE;
                    After(c, have)->head |= PINUSE;
                }
            }
            else
            {
                c = FromTop(h, size);
                if (!c) return nullptr;
            }
            ++h->allocations;
            h->inUse += Size(c);
            return Payload(c);
        }

        static void ArenaFree(Heap *h, void *p)
        {
            Chunk *c = Owner(p);
            uint32_t size = Size(c);
            h->inUse -= size;
            if (!(c->head & PINUSE))
            {
                Chunk *prev = (Chunk *)((uint8_t *)c - c->prevSize);
                Unlink(h, prev);
                size += Size(prev);
                c = prev;
            }
            Chunk *next = After(c, size);
            if ((uint8_t *)next == h->top)
            {
                h->top = (uint8_t *)c;
                c->head = (uint32_t)(h->committed - h->top) | PINUSE;
                return;
            }
            if (!(next->head & CINUSE))
            {
                Unlink(h, next);
                size += Size(next);
            }
            MarkFree(c, size);
            Insert(h, c);
        }

        // How many newer frees a freed block waits behind: HELD_DEFAULT, or up to HELD (rewind.cfg "arena_held"; set as
        // the arena starts, so a restore brings back the same). 16,384 keeps the game on cold memory: ticks 20% slower
        // and keyframes 2.6 times larger (20 MB against 7.7 for two seconds of play, 12 ms to take against 4); 256
        // gains nothing more. Where memory lies doesn't change the game: a run's states are the same with either.
        static uint32_t g_heldLimit = HELD_DEFAULT;

        // A block the game freed: it waits behind the HELD newer frees (see the top), the oldest one waiting goes.
        static void Retire(Heap *h, void *p)
        {
            if (Size(Owner(p)) > HELD_MAX_SIZE)
            {
                ArenaFree(h, p);
                return;
            }
            const uint32_t held = g_heldLimit;
            void *oldest = h->heldCount >= held ? h->held[h->heldNext] : nullptr;
            h->held[h->heldNext] = p;
            h->heldNext = (h->heldNext + 1) % held;
            if (h->heldCount < held) ++h->heldCount;
            if (oldest) ArenaFree(h, oldest);
        }

        static void *ArenaRealloc(Heap *h, void *p, size_t n)
        {
            if (n > 0x7ff00000) return nullptr;
            Chunk *c = Owner(p);
            uint32_t size = ChunkFor(n);
            uint32_t have = Size(c);
            if (size <= have)
            {
                if (have - size >= MIN_CHUNK)
                {
                    // Give the tail back: as a chunk in use of its own, then freed (which merges it forward).
                    c->head = size | (c->head & PINUSE) | CINUSE;
                    Chunk *rest = After(c, size);
                    rest->head = (have - size) | PINUSE | CINUSE;
                    ArenaFree(h, Payload(rest));
                }
                return p;
            }
            Chunk *next = After(c, have);
            if ((uint8_t *)next == h->top)
            {
                bool room = true;
                while (room && (size_t)(h->committed - h->top) < size - have + MIN_CHUNK) room = Commit(h);
                if (room)
                {
                    h->top += size - have;
                    ChunkAt(h->top)->head = (uint32_t)(h->committed - h->top) | PINUSE;
                    c->head = size | (c->head & PINUSE) | CINUSE;
                    h->inUse += size - have;
                    return p;
                }
            }
            else if (!(next->head & CINUSE) && have + Size(next) >= size)
            {
                uint32_t total = have + Size(next);
                Unlink(h, next);
                if (total - size >= MIN_CHUNK)
                {
                    c->head = size | (c->head & PINUSE) | CINUSE;
                    Chunk *rest = After(c, size);
                    MarkFree(rest, total - size);
                    Insert(h, rest);
                    h->inUse += size - have;
                }
                else
                {
                    c->head = total | (c->head & PINUSE) | CINUSE;
                    After(c, total)->head |= PINUSE;
                    h->inUse += total - have;
                }
                return p;
            }
            void *q = ArenaAlloc(h, n);
            if (!q) return nullptr;
            std::memcpy(q, p, have - 8);
            Retire(h, p);
            return q;
        }

        // ---- The machinery, in pages of its own.
        struct Range
        {
            uint8_t *begin;
            uint8_t *end;
        };

        // A block of the C runtime's heap that was there before dbghelp.dll loaded: FTL's static constructors run
        // first, so some of the game's objects (ShipObject::shipInfoList's array, for one) live there.
        struct Block
        {
            uint8_t *at;
            size_t size;
        };

        // A keyframe's records, one per page that changed since the keyframe before, ascending: the page's number and
        // the record's length in bytes (4 bytes each), then the runs of bytes of the page's XOR (then ^ now) that aren't
        // zero: for each, a byte (the zero bytes before it in the high nibble, its length less one in the low; 15 in
        // either: the rest follows, 7 bits to a byte), then its bytes. The global variables' pages are numbered from
        // GLOBAL_PAGES on. A record never spans two blocks.
        // (Measured on a recorded run: a third of the XOR's words that aren't zero have one byte that isn't.
        // Runs of bytes keep a changed page in 20% of its size on average, runs of words took 30%; zlib, far slower,
        // did a quarter better than runs of bytes at most.)
        struct KeyBlock
        {
            KeyBlock *next;
            uint32_t used;           // bytes
        };
        static const size_t KEY_BLOCK = 64 * 1024;      // (Windows' granularity: VirtualAlloc wastes no addresses)
        static const uint32_t KEY_BLOCK_BYTES = (uint32_t)(KEY_BLOCK - sizeof(KeyBlock) - 16);   // (Apply reads past a record)
        static const uint32_t SPARE_BLOCKS = 64;        // freed blocks kept for the next ones, at most
        static const uint32_t MAX_RECORD = 4608;        // (runs and gaps alternate: at most 18 bytes for 17 of the page)
        static const uint32_t GLOBAL_PAGES = 1u << 20;  // (past any page of the arena)

        struct Keyframe
        {
            uint32_t tick;
            size_t top;              // the arena's committed size then
            KeyBlock *first, *last;  // its records
            uint32_t blocks;
            uint32_t count;          // pages
            uint64_t bytes;          // the records' bytes
            uint64_t state;          // the game's state hash then (Hash::Now)
        };
        // (The budget decides, as a rule: 192 MB held 85 to 100 of them over a recorded run's 12,700 ticks, 2 MB each on
        // average, the older, merged ones larger. This many leaves room for a larger budget and for quiet stretches.)
        static const int MAX_KEYFRAMES = 1000;

        struct Machinery
        {
            volatile ThreadId lockOwner;       // the thread that holds the lock (0: none), and how often it took it
            int lockDepth;
            ThreadId mainThread;
            uint8_t *arena;
            size_t reserved;
            const uint8_t *platformBegin;      // SIL's code, and the C libraries it uses, in FTLGame.exe
            const uint8_t *platformEnd;
            const uint8_t *libraryBegin;       // dbghelp.dll's libraries' code (ForArena)
            const uint8_t *libraryEnd;
            void *(__cdecl *crtMalloc)(size_t);
            void(__cdecl *crtFree)(void *);
            void *(__cdecl *crtRealloc)(void *, size_t);
            void *(__cdecl *crtCalloc)(size_t, size_t);
            size_t(__cdecl *crtMsize)(void *);
            uint64_t crtAllocations;
            bool arenaFull;
            bool exiting;                      // the game is quitting: the arena is no longer freed into
            bool wentBack;                     // a keyframe's restore has run (GoTo): the exit list is out of step
            char note[512];                    // what Install found, for the log once it works

            Range globals[32];
            int globalCount;
            size_t globalBytes;
            Block *early;                      // the C runtime's blocks from before us, by address; never freed again
            uint32_t earlyCount;
            uint8_t *earlyHeld;                // per block: reachable from the game's memory, so in snapshots
            uint64_t *earlyHeader;             // and its heap header then (EarlyIntact)
            uint32_t earlyChanged;             // held blocks a keyframe's restore left alone: freed since, reused
            uint32_t *earlyStack;
            size_t earlyBytes;
            uint32_t earlyHeldCount;
            uint8_t *shadow;
            size_t shadowCommitted;
            void **dirty;
            size_t dirtyCapacity;

            bool earlyHeldDone;               // HoldEarly has run (once a session)
            bool keyframesOff;
            bool keyframesStopped;             // memory ran out: none until the next playback
            uint32_t primitivesKept;           // shapes' graphics not freed while keyframes were kept
            uint32_t imagesKept;               // images FTL would have unloaded while keyframes were kept
            uint32_t crtKept;                  // C runtime blocks the game freed while keyframes were kept (FreeCrt)
            uint64_t crtKeptBytes;
#ifdef REWIND_LAZY_IMAGES
            uint32_t outside;                  // OutsideArena's depth: the game allocates in the C runtime's heap
            uint64_t outsideAllocations;
            uint32_t leftOut;                  // ranges of the game's globals the snapshots leave out (LeaveOut)
            size_t leftOutBytes;
#endif
            // "arena_poison on" (to find a use after free): freed memory is filled with 0xEE and held back from reuse
            // for a while (the newest POISON_HELD frees), so code that still reads it reads the pattern and fails
            // where it reads, not later where the memory went to something else.
            bool poison;
            void **held;
            uint32_t heldNext, heldCount;
            struct Freed
            {
                const void *by;                // who freed it (the return address of free)
                uint32_t first;                // its first word then (an object's: its class's vtable)
                uint32_t tick;
            } *freed;
            uint32_t writtenReported;
            uint32_t watchSize, watchOffset, watchNext, watchHits;   // "arena_watch_size", "arena_watch_offset"
            Keyframe keys[MAX_KEYFRAMES];      // oldest first
            int keyCount;
            size_t keyBytes, keyBudget;
            uint32_t keyframesTaken, keyframesMerged, backs;
            double keyMs, backMs, maxKeyMs, maxBackMs;
            uint64_t keyPagesTaken, keyBytesTaken;   // what keyframes took: pages, and their records' bytes
            KeyBlock *spare;                   // freed blocks for the next ones
            uint32_t spareCount;
            uint8_t *globalShadow;             // the global variables and the early blocks at the newest keyframe,
            uint8_t *globalNow;                // and as they are now (TakeKeyframe): globalPages each
            uint32_t globalPages;
            uint8_t xorBytes[PAGE + 16];       // Encode's (it reads past the end)
            uint8_t record[MAX_RECORD];
            uint8_t merged[PAGE];              // Merge's, and a page of zeros
            uint8_t zeros[PAGE];
            uint32_t touched[ARENA_MOST / PAGE / 32];   // GoTo's: the arena's pages it changed in the shadow
            int keyAt;                         // the position: the keyframe the shadow holds (those after it: ahead)
            uint32_t apart[ARENA_MOST / PAGE / 32];   // pages where the arena may differ from the shadow, unwritten
            uint32_t inserted, aheads, movedOn, movedOnSame, movedOnLarger, aheadDropped, mergedAhead;
            uint32_t spacing;                  // the prepared chain's (Prepare), which thinning keeps if it can (0: none)
            uint64_t apartPages;
            // The game set aside (SetAside): its records are its pages against the position's keyframe then (those above
            // that one's top: as they are), and the stretch of the shapes made since that keyframe.
            Keyframe aside;
            bool asideOn;
            uint32_t asideStretch;
            // The shapes made while keyframes are kept (ShapeMade), by their graphics' id (SIL's, SHAPE_ID in FTL's
            // GL_Primitive): where each is in the arena, and in which stretch it was made. A stretch begins at each
            // keyframe of the play as it is (TakeKeyframe) and at each restore (GoTo): what was made in the current one
            // is in no keyframe.
            struct Shape
            {
                int32_t id;                    // 0: an empty slot, SHAPE_GONE: one that was taken
                uint32_t at;                   // its offset in the arena
                uint32_t stretch;              // 0: kept for a keyframe (KeepGraphics)
            } *shapes;
            uint32_t shapeLive, shapeUsed, shapeStretch;
            bool shapesFull;
            uint32_t shapesFreedBack, shapesFreedEnd;
            void **heldSorted;                 // the allocator's held blocks, sorted (FreeShapesLeft)
            uint8_t shapeCopy[0x40];           // a shape for its graphics alone: freed through FTL's GL_DestroyPrimitive
#ifndef _WIN32
            int pagemap, clearRefs;            // /proc/self/pagemap and clear_refs (Written)
            bool softDirty;                    // their soft-dirty bits work (else: the pages compared)
            uint64_t pageFlags[PAGEMAP_BATCH];
            uint32_t exitListings;             // FTL's and ours on the exit list (ListExit)
#endif
        };

        static Heap *TheHeap() { return (Heap *)M->arena; }

        static bool Commit(Heap *h)
        {
            uint8_t *end = M->arena + M->reserved;
            if (h->committed >= end) return false;
            size_t step = (size_t)(end - h->committed) < COMMIT_STEP ? (size_t)(end - h->committed) : COMMIT_STEP;
            if (!CommitPages(h->committed, step)) return false;
            h->committed += step;
            Chunk *top = ChunkAt(h->top);
            top->head = (uint32_t)(h->committed - h->top) | (top->head & PINUSE);
            return true;
        }

        struct Lock
        {
            // (Taken on every allocation and free, by the game's thread nearly always: a critical section's calls
            // into ntdll would be 4.5% of a seek's time. A spin lock, recursive as a critical section is.)
            Lock()
            {
                const ThreadId me = CurrentThread();
                if (M->lockOwner == me)
                {
                    ++M->lockDepth;
                    return;
                }
                while (!TakeLock(&M->lockOwner, me)) Pause();
                M->lockDepth = 1;
            }
            ~Lock()
            {
                if (--M->lockDepth == 0) DropLock(&M->lockOwner);
            }
        };

        static inline bool InArena(const void *p)
        {
            return (const uint8_t *)p >= M->arena && (const uint8_t *)p < M->arena + M->reserved;
        }

        static inline bool ForArena(const void *caller)
        {
            const uint8_t *c = (const uint8_t *)caller;
            if (CurrentThread() != M->mainThread || (c >= M->platformBegin && c < M->platformEnd)) return false;
#ifdef REWIND_LAZY_IMAGES
            if (M->outside) return false;
#endif
            if (c < M->libraryBegin || c >= M->libraryEnd) return true;
            return false;
        }

#ifdef REWIND_LAZY_IMAGES
        // A block the game allocates while OutsideArena is set (not the platform layer's, nor the libraries'): in the C
        // runtime's heap, zeroed as the arena's are (FTL leaves fields of its objects unset: GL_Texture's u and v).
        static inline bool GameOutside(const void *caller)
        {
            const uint8_t *c = (const uint8_t *)caller;
            return M->outside && CurrentThread() == M->mainThread && !(c >= M->platformBegin && c < M->platformEnd) &&
                   (c < M->libraryBegin || c >= M->libraryEnd);
        }
#endif

        // The early block that holds `p`, or -1.
        static int Early(const void *p)
        {
            if (!M->earlyCount || p < M->early[0].at || p >= M->early[M->earlyCount - 1].at + M->early[M->earlyCount - 1].size)
                return -1;
            int low = 0, high = (int)M->earlyCount - 1;
            while (low <= high)
            {
                int mid = (low + high) / 2;
                const Block &b = M->early[mid];
                if (p < b.at) high = mid - 1;
                else if ((const uint8_t *)p >= b.at + b.size) low = mid + 1;
                else return mid;
            }
            return -1;
        }

        // A block the arena couldn't give: the C runtime's heap gives it, zeroed as the arena's are. What is in it lies
        // outside the snapshots, so keyframes stop (KeyframesOn) once one is handed out; a request the C runtime can't
        // meet either (absurdly large: the caller gets none) leaves them on.
        static void *CrtFallback(size_t n)
        {
            void *q = M->crtMalloc(n ? n : 1);
            if (!q) return nullptr;
            std::memset(q, 0, n);
            ++M->crtAllocations;
            M->arenaFull = true;
            return q;
        }

        static void *AllocFor(const void *caller, size_t n)
        {
            if (ForArena(caller))
            {
                Lock lock;
                void *p = ArenaAlloc(TheHeap(), n ? n : 1);
                if (p)
                {
                    std::memset(p, 0, Size(Owner(p)) - 8);   // (all of it: a realloc in place reaches the rest)
                    return p;
                }
                return CrtFallback(n);
            }
            ++M->crtAllocations;
#ifdef REWIND_LAZY_IMAGES
            if (GameOutside(caller))
            {
                ++M->outsideAllocations;
                void *p = M->crtMalloc(n ? n : 1);
                if (p) std::memset(p, 0, n ? n : 1);
                return p;
            }
#endif
            return M->crtMalloc(n);
        }

        static void *__cdecl Malloc(size_t n) { return AllocFor(__builtin_return_address(0), n); }

        static const uint32_t POISON_HELD = 1 << 18;

        // A block of the C runtime's heap (the platform layer made it: a file's or an image's data, say) that the game
        // frees while keyframes are kept isn't freed: a restore may bring back what points to it, and the game would
        // free it again (a crash in the C runtime's heap, loading an image after a seek back). It stays
        // until the game ends; the log counts them. (The platform layer's own frees go on as they are.)
        static void FreeCrt(void *p, const void *caller)
        {
            if (M->keyCount && ForArena(caller))
            {
                ++M->crtKept;
                M->crtKeptBytes += M->crtMsize(p);
                return;
            }
            M->crtFree(p);
        }

        // With "arena_poison on", "arena_watch_size <n>" and "arena_watch_offset <k>" (a diagnosis): a freed block of n
        // bytes gets a hardware watchpoint at offset k (the main thread's debug registers, four at a time), and a write
        // there while it waits is logged with the writer's place and stack: what still uses the freed object. The
        // registers are set through an exception of our own, whose handler changes the thread's context. (Windows only.)
#ifdef _WIN32
        static const DWORD WATCH_ARM = 0xE0524501, WATCH_DISARM = 0xE0524502;

        static std::string Where(DWORD address)
        {
            HMODULE module = nullptr;
            if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                    (LPCSTR)(uintptr_t)address, &module))
                return std::string();
            char path[MAX_PATH] = "?";
            GetModuleFileNameA(module, path, MAX_PATH);
            const char *name = std::strrchr(path, '\\') ? std::strrchr(path, '\\') + 1 : path;
            char text[MAX_PATH + 16];
            std::snprintf(text, sizeof(text), "%s+%lx", name, (unsigned long)(address - (DWORD)(uintptr_t)module));
            return text;
        }

        static LONG CALLBACK OnWatch(EXCEPTION_POINTERS *e)
        {
            DWORD code = e->ExceptionRecord->ExceptionCode;
            CONTEXT *c = e->ContextRecord;
            DWORD *dr[4] = {&c->Dr0, &c->Dr1, &c->Dr2, &c->Dr3};
            if (code == WATCH_ARM || code == WATCH_DISARM)
            {
                DWORD at = (DWORD)e->ExceptionRecord->ExceptionInformation[0];
                if (code == WATCH_ARM)
                {
                    int s = M->watchNext++ % 4;
                    *dr[s] = at;
                    // L bit; RW 01 (writes) and LEN 11 (four bytes): 1101.
                    c->Dr7 = (c->Dr7 & ~(0xFu << (16 + s * 4))) | (1u << (s * 2)) | (0xDu << (16 + s * 4));
                }
                else
                {
                    for (int s = 0; s < 4; ++s)
                    {
                        if (*dr[s] == at) c->Dr7 &= ~(1u << (s * 2));
                    }
                }
                c->ContextFlags |= CONTEXT_DEBUG_REGISTERS;
                return EXCEPTION_CONTINUE_EXECUTION;
            }
            if (code != EXCEPTION_SINGLE_STEP || !(c->Dr6 & 0xF)) return EXCEPTION_CONTINUE_SEARCH;
            for (int s = 0; s < 4; ++s)
            {
                if (!(c->Dr6 & (1u << s))) continue;
                c->Dr7 &= ~(1u << (s * 2));
                if (M->watchHits++ >= 20) continue;
                std::string frames, stack;
                DWORD ebp = c->Ebp;
                for (int i = 0; i < 24 && ebp > 0x10000; ++i)
                {
                    MEMORY_BASIC_INFORMATION info;
                    if (!VirtualQuery((void *)(uintptr_t)ebp, &info, sizeof(info)) || info.State != MEM_COMMIT) break;
                    const DWORD *frame = (const DWORD *)(uintptr_t)ebp;
                    frames += " " + Where(frame[1]);
                    if (frame[0] <= ebp) break;
                    ebp = frame[0];
                }
                int found = 0;
                for (DWORD at = c->Esp; found < 32 && at < c->Esp + 8192; at += 4)
                {
                    std::string w = Where(*(const DWORD *)(uintptr_t)at);
                    if (!w.empty() && (w.find("FTLGame") == 0 || w.find("FTLRewind") == 0))
                    {
                        stack += " " + w;
                        ++found;
                    }
                }
                Log("Memory: WATCH: the freed block's word at %08lx written (now %08lx) by %s, tick %u; frames%s; stack%s",
                    (unsigned long)*dr[s], (unsigned long)*(const DWORD *)(uintptr_t)*dr[s], Where(c->Eip).c_str(),
                    Tick::Count(), frames.c_str(), stack.c_str());
            }
            c->Dr6 = 0;
            c->ContextFlags |= CONTEXT_DEBUG_REGISTERS;
            return EXCEPTION_CONTINUE_EXECUTION;
        }

        static void Watch(DWORD code, const void *at)
        {
            ULONG_PTR arg = (ULONG_PTR)at;
            RaiseException(code, 0, 1, &arg);
        }
#else
        static const int WATCH_ARM = 1, WATCH_DISARM = 2;
        static void Watch(int, const void *) {}

#endif

        static void __cdecl Free(void *p)
        {
            if (!p) return;
            if (InArena(p))
            {
                if (M->exiting) return;   // the destructors that run at exit meet what restores left; Windows frees it all
                Lock lock;
                if (M->poison && M->held)
                {
                    uint32_t n = Size(Owner(p)) - 8;
                    Machinery::Freed was = {__builtin_return_address(0), n >= 4 ? *(const uint32_t *)p : 0, Tick::Count()};
                    std::memset(p, 0xEE, n);
                    if (M->watchSize && n == M->watchSize && CurrentThread() == M->mainThread) Watch(WATCH_ARM, (const uint8_t *)p + M->watchOffset);
                    void *oldest = M->heldCount == POISON_HELD ? M->held[M->heldNext] : nullptr;
                    Machinery::Freed oldestWas = M->freed[M->heldNext];
                    M->held[M->heldNext] = p;
                    M->freed[M->heldNext] = was;
                    M->heldNext = (M->heldNext + 1) % POISON_HELD;
                    if (M->heldCount < POISON_HELD) ++M->heldCount;
                    if (!oldest) return;
                    // Written to since it was freed: what wrote it still used the object.
                    uint32_t size = Size(Owner(oldest)) - 8, at = 0;
                    while (at < size && ((const uint8_t *)oldest)[at] == 0xEE) ++at;
                    uint32_t word = at < size && at + 4 <= size ? *(const uint32_t *)((const uint8_t *)oldest + (at & ~3u)) : 0;
                    if (M->watchSize && size == M->watchSize && CurrentThread() == M->mainThread)
                        Watch(WATCH_DISARM, (const uint8_t *)oldest + M->watchOffset);
                    ArenaFree(TheHeap(), oldest);
                    if (at < size && M->writtenReported < 40)
                    {
                        ++M->writtenReported;
                        Log("Memory: a freed block was written to: %u bytes at %p, freed by %p at tick %u (its first word %08x), "
                            "written at offset %u (the word there now %08x), seen at tick %u",
                            size, oldest, oldestWas.by, oldestWas.tick, oldestWas.first, at, word, Tick::Count());
                    }
                    return;
                }
                Retire(TheHeap(), p);
                return;
            }
            if (Early(p) >= 0) return;   // kept: a snapshot may bring back what points to it
            if (p == M->shapeCopy) return;   // (FreeGraphics': not a block of anyone's)
            FreeCrt(p, __builtin_return_address(0));
        }

        static void *__cdecl Calloc(size_t count, size_t size)
        {
            const void *caller = __builtin_return_address(0);
            if (size && count > (size_t)-1 / size) return nullptr;
            if (!ForArena(caller)) return M->crtCalloc(count, size);
            size_t n = count * size;
            void *p = AllocFor(caller, n);
            if (p) std::memset(p, 0, n);
            return p;
        }

        static void *__cdecl Realloc(void *p, size_t n)
        {
            const void *caller = __builtin_return_address(0);
            if (!p) return AllocFor(caller, n);
            if (n == 0)
            {
                Free(p);
                return nullptr;
            }
            if (InArena(p))
            {
                Lock lock;
                size_t old = Size(Owner(p)) - 8;
                if (M->poison)
                {
                    // (Always moved, the old block held back as a freed one is: what still points into it shows.)
                    void *moved = ArenaAlloc(TheHeap(), n);
                    if (moved) std::memset(moved, 0, Size(Owner(moved)) - 8);
                    else if (!(moved = CrtFallback(n))) return nullptr;
                    std::memcpy(moved, p, old < n ? old : n);
                    Free(p);
                    return moved;
                }
                void *q = ArenaRealloc(TheHeap(), p, n);   // stays in the arena, whoever asks
                if (q && n > old) std::memset((uint8_t *)q + old, 0, n - old);
                if (!q && (q = CrtFallback(n)) != nullptr)
                {
                    // (The arena full: moved to the C runtime's heap, as AllocFor's block would be.)
                    std::memcpy(q, p, old < n ? old : n);
                    Free(p);
                }
                return q;
            }
            bool early = Early(p) >= 0;
            if (!ForArena(caller) && !early) return M->crtRealloc(p, n);
            // A C runtime block the game grows moves into the arena; an early block is copied and kept.
            size_t old = M->crtMsize(p);
            void *q = ForArena(caller) ? AllocFor(caller, n) : M->crtMalloc(n);
            if (q)
            {
                std::memcpy(q, p, old < n ? old : n);
                if (!early) FreeCrt(p, caller);
            }
            return q;
        }

        static char *__cdecl Strdup(const char *s)
        {
            size_t n = std::strlen(s) + 1;
            char *p = (char *)AllocFor(__builtin_return_address(0), n);
            if (p) std::memcpy(p, s, n);
            return p;
        }

        // ---- Start-up (when dbghelp.dll loads, before any other static constructor of it)
        // rewind.cfg's "<key> <value>" for a key, read before Rewind's own configuration is (Config).
        static bool ConfigSays(const char *key, const char *value)
        {
            FILE *f = std::fopen("rewind.cfg", "r");
            if (!f) return false;
            char line[256], k[64], v[64];
            bool says = false;
            while (!says && std::fgets(line, sizeof(line), f)) says = std::sscanf(line, "%63s %63s", k, v) == 2 && !std::strcmp(k, key) && !std::strcmp(v, value);
            std::fclose(f);
            return says;
        }

        static size_t ConfigNumber(const char *key, size_t otherwise)
        {
            FILE *f = std::fopen("rewind.cfg", "r");
            if (!f) return otherwise;
            char line[256], k[64];
            unsigned long v;
            size_t found = otherwise;
            while (std::fgets(line, sizeof(line), f))
            {
                if (std::sscanf(line, "%63s %lu", k, &v) == 2 && !std::strcmp(k, key)) found = v;
            }
            std::fclose(f);
            return found;
        }

        static void Note(const char *format, ...)
        {
            size_t used = std::strlen(M->note);
            va_list args;
            va_start(args, format);
            vsnprintf(M->note + used, sizeof(M->note) - used, format, args);
            va_end(args);
        }

        // The memory map. FTL's part, for this copy's FTL build (tools/exe-map.py finds it in the executable): its platform
        // code (SIL, the C libraries it uses: what it allocates stays outside the arena) and its global variables, as
        // offsets from the executable's base (FTL.amd64: addresses as linked, it isn't position-independent).
        struct GameRange
        {
            uint32_t begin, end;
        };
#if defined(FTL_1_6_9)
        static const GameRange PLATFORM_CODE = {0x221030, 0x31eb90};
        static const GameRange GAME_GLOBALS[] = {{0x428004, 0x42801c}, {0x428580, 0x428588}, {0x429e80, 0x429ee0},
                                                 {0x429efc, 0x429f00}, {0x4c5020, 0x4c73b8}, {0x4c73c0, 0x4ccba0}};
#elif defined(FTL_1_6_14)
        static const GameRange PLATFORM_CODE = {0x2487b0, 0x351be0};
        static const GameRange GAME_GLOBALS[] = {{0x473fe0, 0x473ff8}, {0x474570, 0x474578}, {0x475e80, 0x475ee0},
                                                 {0x475efc, 0x475f00}, {0x513020, 0x5153b8}, {0x5153c0, 0x51ac80}};
#elif defined(FTL_1_6_22)
        static const GameRange PLATFORM_CODE = {0x250f30, 0x36c360};
        static const GameRange GAME_GLOBALS[] = {{0x490fe0, 0x490ff8}, {0x491570, 0x491578}, {0x492e80, 0x492ee0},
                                                 {0x492efc, 0x492f00}, {0x533020, 0x5353b8}, {0x5353c0, 0x53aba0}};
#elif defined(FTL_1_6_12)
        // (Epic's FTLGame.exe: 1.6.9's code, nearly, without symbols: tools/exe-map.py --via 1.6.9's)
        static const GameRange PLATFORM_CODE = {0x2227d0, 0x320f80};
        static const GameRange GAME_GLOBALS[] = {{0x42a004, 0x42a01c}, {0x42a580, 0x42a588}, {0x42be80, 0x42bee0},
                                                 {0x42befc, 0x42bf00}, {0x4c7020, 0x4c93b8}, {0x4c93c0, 0x4cec40}};
#elif defined(FTL_1_6_13) && defined(_WIN32)
        // (GOG's FTLGame.exe: 1.6.14's code, 16 bytes earlier, and its variables where 1.6.14 has them)
        static const GameRange PLATFORM_CODE = {0x2487a0, 0x351bd0};
        static const GameRange GAME_GLOBALS[] = {{0x473fe0, 0x473ff8}, {0x474570, 0x474578}, {0x475e80, 0x475ee0},
                                                 {0x475efc, 0x475f00}, {0x513020, 0x5153b8}, {0x5153c0, 0x51ac80}};
#elif defined(FTL_1_6_13)
        // (FTL.amd64: SDL, SIL, zlib, the Steam wrapper; the variables of FTL's own compile units, by its DWARF.)
        static const GameRange PLATFORM_CODE = {0x655190, 0x70fa70};
        static const GameRange GAME_GLOBALS[] = {{0xa30ba0, 0xa35d31}, {0xa37280, 0xa485e0}};
#endif

        // The end of the module's code section that holds this function (its libraries' code ends there).
        static uint8_t *CodeEnd(void *module, void *function)
        {
#ifdef _WIN32
            uint8_t *base = (uint8_t *)module;
            const IMAGE_NT_HEADERS32 *nt = (const IMAGE_NT_HEADERS32 *)(base + ((const IMAGE_DOS_HEADER *)base)->e_lfanew);
            const IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
            for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++s)
            {
                uint8_t *begin = base + s->VirtualAddress, *end = begin + s->Misc.VirtualSize;
                if ((uint8_t *)function >= begin && (uint8_t *)function < end) return end;
            }
#else
            const link_map *map = (const link_map *)module;
            const ElfW(Ehdr) *header = (const ElfW(Ehdr) *)RewindSelf();
            const ElfW(Phdr) *ph = (const ElfW(Phdr) *)((const uint8_t *)header + header->e_phoff);
            for (int i = 0; i < header->e_phnum; ++i)
            {
                if (ph[i].p_type != PT_LOAD || !(ph[i].p_flags & PF_X)) continue;
                uint8_t *begin = (uint8_t *)map->l_addr + ph[i].p_vaddr, *end = begin + ph[i].p_memsz;
                if ((uint8_t *)function >= begin && (uint8_t *)function < end) return end;
            }
#endif
            return nullptr;
        }

        // The map in place: FTL's part, and FTL: Rewind's own: its variables (Start.cpp's markers to End.cpp's, in the
        // initialized and the zero-initialized part) and its libraries' code (after End.cpp's RewindCodeEnd).
        static bool LoadMap()
        {
#ifdef _WIN32
            uint8_t *exe = (uint8_t *)GetModuleHandleA(nullptr);
#else
            const link_map *game = (const link_map *)GameModule();
            if (!game || !RewindModule()) return false;
            uint8_t *exe = (uint8_t *)game->l_addr;
#endif
            M->platformBegin = exe + PLATFORM_CODE.begin;
            M->platformEnd = exe + PLATFORM_CODE.end;
            for (const GameRange &g : GAME_GLOBALS)
            {
                M->globals[M->globalCount++] = Range{exe + g.begin, exe + g.end};
                M->globalBytes += g.end - g.begin;
            }
            const Range own[2] = {{(uint8_t *)RewindDataBegin, (uint8_t *)RewindDataEnd},
                                  {(uint8_t *)RewindBssBegin, (uint8_t *)RewindBssEnd}};
            for (const Range &r : own)
            {
                if (r.end <= r.begin) return false;   // (not laid out as Start.cpp and End.cpp expect)
                M->globals[M->globalCount++] = r;
                M->globalBytes += r.end - r.begin;
            }
            M->libraryBegin = (uint8_t *)&RewindCodeEnd;
            M->libraryEnd = CodeEnd(RewindModule(), (void *)&RewindCodeEnd);
            return M->libraryEnd != nullptr;
        }

        // ---- Without the arena: every allocation zero-filled
        // FTL leaves some fields of its objects unset (the enemy ship's fireSpreader.count, for one), so they hold what
        // the heap held there before: memory that drawing and everything else used, different in every session. Zeroed,
        // they read the same in every session, recorded or played back, drawn or not. (calloc zeroes already; FTL's and
        // FTL: Rewind's operator new allocate with malloc.)
        static char g_zeroNote[128] = "";
#ifdef _WIN32
        static void *(__cdecl *g_crtMalloc)(size_t) = nullptr;
        static void *(__cdecl *g_crtRealloc)(void *, size_t) = nullptr;
        static size_t(__cdecl *g_crtMsize)(void *) = nullptr;

        static void *__cdecl ZeroMalloc(size_t n)
        {
            void *p = g_crtMalloc(n);
            if (p) std::memset(p, 0, n);
            return p;
        }

        static void *__cdecl ZeroRealloc(void *p, size_t n)
        {
            size_t old = p ? g_crtMsize(p) : 0;
            void *q = g_crtRealloc(p, n);
            if (q && n > old) std::memset((uint8_t *)q + old, 0, n - old);
            return q;
        }

        static void InstallZeroFill()
        {
            HMODULE crt = GetModuleHandleA("msvcrt.dll");
            g_crtMalloc = (void *(__cdecl *)(size_t))GetProcAddress(crt, "malloc");
            g_crtRealloc = (void *(__cdecl *)(void *, size_t))GetProcAddress(crt, "realloc");
            g_crtMsize = (size_t(__cdecl *)(void *))GetProcAddress(crt, "_msize");
            if (!g_crtMalloc || !g_crtRealloc || !g_crtMsize) return;
            const HMODULE modules[2] = {GetModuleHandleA(nullptr), (HMODULE)RewindSelf()};
            const char *names[2] = {"FTLGame.exe", "dbghelp.dll"};
            for (int i = 0; i < 2; ++i)
            {
                bool m = PatchImport(modules[i], "msvcrt.dll", "malloc", (void *)&ZeroMalloc);
                bool r = PatchImport(modules[i], "msvcrt.dll", "realloc", (void *)&ZeroRealloc);
                size_t used = std::strlen(g_zeroNote);
                std::snprintf(g_zeroNote + used, sizeof(g_zeroNote) - used, "%s%s%s%s;", used ? " " : "", names[i],
                              m ? " malloc" : "", r ? " realloc" : "");
            }
        }
#else
        // FTL.amd64's malloc and realloc (its operator new allocates with malloc too) and FTLRewind.so's point at these;
        // they allocate with glibc's own (__libc_malloc: never these again). The whole usable block is zeroed, so that
        // a block that grows in place later has nothing of the heap's in it either.
        static void *ZeroMalloc(size_t n)
        {
            void *p = __libc_malloc(n);
            if (p) std::memset(p, 0, malloc_usable_size(p));
            return p;
        }

        static void *ZeroRealloc(void *p, size_t n)
        {
            size_t old = p ? malloc_usable_size(p) : 0;
            void *q = __libc_realloc(p, n);
            if (q)
            {
                size_t now = malloc_usable_size(q);
                if (now > old) std::memset((uint8_t *)q + old, 0, now - old);
            }
            return q;
        }

        static void InstallZeroFill()
        {
            void *modules[2] = {GameModule(), RewindModule()};
            const char *names[2] = {"FTL.amd64", "FTLRewind.so"};
            for (int i = 0; i < 2; ++i)
            {
                bool m = PatchImport(modules[i], "libc.so.6", "malloc", (void *)&ZeroMalloc);
                bool r = PatchImport(modules[i], "libc.so.6", "realloc", (void *)&ZeroRealloc);
                size_t used = std::strlen(g_zeroNote);
                std::snprintf(g_zeroNote + used, sizeof(g_zeroNote) - used, "%s%s%s%s;", used ? " " : "", names[i],
                              m ? " malloc" : "", r ? " realloc" : "");
            }
        }
#endif

        // ---- The pages written
        // Written(bytes): the arena's pages (below `bytes`) written since the watch last started, into M->dirty, in
        // order; the watch starts afresh. ResetWatch(bytes): it starts afresh. (Only the arena below `bytes` counts:
        // what lies above it is given back, fresh pages, when the watch starts again.)
#if defined(_WIN32) && !defined(REWIND_PAGE_COMPARE)
        static size_t Written(size_t bytes)
        {
            ULONG_PTR count = M->dirtyCapacity;
            DWORD granularity = 0;
            if (GetWriteWatch(WRITE_WATCH_FLAG_RESET, M->arena, bytes, M->dirty, &count, &granularity) != 0) return 0;
            return count;
        }

        static void ResetWatch(size_t bytes) { ResetWriteWatch(M->arena, bytes); }
#elif defined(_WIN32)
        // REWIND_PAGE_COMPARE (the web player's build: a browser has no write watch to give): the pages where the arena
        // differs from its shadow, compared, as on Linux without soft-dirty bits (below, where the reasoning is). The
        // shadow's part that isn't committed can't be read: every page there counts as written.
        static size_t Written(size_t bytes)
        {
            const size_t compared = std::min(bytes, M->shadowCommitted);
            size_t n = 0;
            for (size_t at = 0; at < bytes; at += PAGE)
            {
                if (at >= compared || std::memcmp(M->arena + at, M->shadow + at, PAGE) != 0) M->dirty[n++] = M->arena + at;
            }
            return n;
        }

        static void ResetWatch(size_t) {}
#else
        // The kernel's soft-dirty bits: a page's is set as it is written, and they are cleared for the whole process at
        // once (/proc/self/clear_refs; the next write to any page of the process then faults once, to set it again).
        // Without them, the pages where the arena differs from its shadow: the machinery asks Written for the pages
        // where the two may differ (where they don't, what it does with a page changes nothing), and wherever no page
        // was written since the watch started, they are the same (or set apart: MoveOn).
        static void ClearSoftDirty()
        {
            if (M->softDirty && write(M->clearRefs, "4", 1) != 1) M->softDirty = false;
        }

        // The soft-dirty bits of `count` pages from the arena's page `first`, into M->pageFlags.
        static bool PageFlags(size_t first, size_t count)
        {
            const off_t at = (off_t)(((uintptr_t)M->arena / PAGE + first) * sizeof(uint64_t));
            const size_t bytes = count * sizeof(uint64_t);
            return pread(M->pagemap, M->pageFlags, bytes, at) == (ssize_t)bytes;
        }

        static size_t Differing(size_t bytes)
        {
            size_t n = 0;
            for (size_t at = 0; at < bytes; at += PAGE)
            {
                if (std::memcmp(M->arena + at, M->shadow + at, PAGE) != 0) M->dirty[n++] = M->arena + at;
            }
            return n;
        }

        static size_t Written(size_t bytes)
        {
            if (!M->softDirty) return Differing(bytes);
            const size_t pages = bytes / PAGE;
            size_t n = 0;
            for (size_t first = 0; first < pages; first += PAGEMAP_BATCH)
            {
                const size_t count = std::min(pages - first, PAGEMAP_BATCH);
                if (!PageFlags(first, count))
                {
                    M->softDirty = false;
                    Log("Memory: /proc/self/pagemap couldn't be read; the arena's written pages are found by comparison from now on");
                    return Differing(bytes);
                }
                for (size_t i = 0; i < count; ++i)
                {
                    if (M->pageFlags[i] & SOFT_DIRTY) M->dirty[n++] = M->arena + (first + i) * PAGE;
                }
            }
            ClearSoftDirty();
            return n;
        }

        static void ResetWatch(size_t) { ClearSoftDirty(); }

        // Whether the soft-dirty bits work, on the arena's first two pages: after a clear, the first written and the
        // second not; after another, neither.
        static bool SoftDirtyWorks()
        {
            M->pagemap = open("/proc/self/pagemap", O_RDONLY | O_CLOEXEC);
            M->clearRefs = open("/proc/self/clear_refs", O_WRONLY | O_CLOEXEC);
            if (M->pagemap < 0 || M->clearRefs < 0) return false;
            M->softDirty = true;
            ClearSoftDirty();
            *(volatile uint8_t *)M->arena = 0;
            const bool written = M->softDirty && PageFlags(0, 2) && (M->pageFlags[0] & SOFT_DIRTY) && !(M->pageFlags[1] & SOFT_DIRTY);
            ClearSoftDirty();
            const bool cleared = M->softDirty && PageFlags(0, 1) && !(M->pageFlags[0] & SOFT_DIRTY);
            M->softDirty = written && cleared;
            return M->softDirty;
        }
#endif

#ifndef _WIN32
        // ---- The exit list
        // A function-local static is built where it is first used, and the C library lists its destructor then
        // (__cxa_atexit) in a list of its own, which no snapshot holds. A restore to before that takes the object back
        // to nothing, its guard with it: the game builds it again when it next needs it, and lists it again, or never,
        // and at exit the destructor ran on nothing (FTL's Settings::GetHotkeyName's key names: a string at 0, a crash).
        // So the listings that FTL.amd64's code and ours make (where the arena's allocations come from: ForArena) go to
        // the arena as well, onto g_exitList (a global variable of ours: the snapshots hold it); the C library lists
        // ListedExit with a copy. At exit a listing runs only while the list has it, and takes it off: the C library's
        // latest for an object runs (at its place), the older ones find it gone.
        struct ExitListing
        {
            void (*fn)(void *);
            void *arg;
            void *dso;
            ExitListing *next;
        };
        static ExitListing *g_exitList;   // (in the arena)
        static int (*g_cxaAtexit)(void (*)(void *), void *, void *);

        static void ListedExit(void *p)
        {
            const ExitListing *copy = (const ExitListing *)p;   // (the C runtime's)
            for (ExitListing **at = &g_exitList; *at; at = &(*at)->next)
            {
                const ExitListing *l = *at;
                if (l->fn != copy->fn || l->arg != copy->arg || l->dso != copy->dso) continue;
                *at = l->next;
                copy->fn(copy->arg);
                return;
            }
        }

        static int ListExit(void (*fn)(void *), void *arg, void *dso)
        {
            if (ForArena(__builtin_return_address(0)))
            {
                ExitListing *copy = (ExitListing *)M->crtMalloc(sizeof(ExitListing)), *l = nullptr;
                if (copy)
                {
                    Lock lock;
                    l = (ExitListing *)ArenaAlloc(TheHeap(), sizeof(ExitListing));
                }
                if (l)
                {
                    *copy = ExitListing{fn, arg, dso, nullptr};
                    *l = ExitListing{fn, arg, dso, g_exitList};
                    const int result = g_cxaAtexit(&ListedExit, copy, dso);
                    if (result == 0)
                    {
                        g_exitList = l;
                        ++M->exitListings;
                    }
                    return result;   // (else the two stay: a few bytes, and only if the C library is out of memory)
                }
                M->crtFree(copy);
            }
            return g_cxaAtexit(fn, arg, dso);
        }
#endif

        static void Install()
        {
            bool off = ConfigSays("arena", "off");
            if (off)
            {
                InstallZeroFill();
                return;
            }
            M = (Machinery *)Pages(sizeof(Machinery));
            if (!M)
            {
                InstallZeroFill();
                return;
            }
            M->shapeStretch = 1;   // (0 is the kept shapes')
            M->keyframesOff = ConfigSays("keyframes", "off");
            M->poison = ConfigSays("arena_poison", "on");
            if (M->poison)
            {
                M->keyframesOff = true;   // (a diagnosis: restores would bring back what is held)
                M->held = (void **)Pages(POISON_HELD * sizeof(void *));
                M->freed = (Machinery::Freed *)Pages(POISON_HELD * sizeof(Machinery::Freed));
                if (!M->freed) M->held = nullptr;
#ifdef _WIN32
                M->watchSize = (uint32_t)ConfigNumber("arena_watch_size", 0);
                M->watchOffset = (uint32_t)ConfigNumber("arena_watch_offset", 0) & ~3u;
                if (M->watchSize) AddVectoredExceptionHandler(1, OnWatch);
#endif
            }
            // (512 MB: with a demo prepared as it opens, an hour's keyframes 8,300 ticks apart, about 3 s to seek
            // anywhere at worst; 192 gave 23,000 and 9 s. With 376 MB held the address space still had 2 GB free.)
            M->keyBudget = ConfigNumber("keyframe_mb", 512) << 20;
            g_heldLimit = (uint32_t)std::min<uint64_t>(std::max<uint64_t>(ConfigNumber("arena_held", HELD_DEFAULT), 1), HELD);
            M->lockOwner = 0;
            M->lockDepth = 0;
            M->mainThread = CurrentThread();
            if (!LoadMap())
            {
                Note("the memory map didn't fit (Start.cpp's and End.cpp's markers); the arena stays off");
                InstallZeroFill();
                return;
            }
#ifdef _WIN32
            HMODULE crt = GetModuleHandleA("msvcrt.dll");
            M->crtMalloc = (void *(__cdecl *)(size_t))GetProcAddress(crt, "malloc");
            M->crtFree = (void(__cdecl *)(void *))GetProcAddress(crt, "free");
            M->crtRealloc = (void *(__cdecl *)(void *, size_t))GetProcAddress(crt, "realloc");
            M->crtCalloc = (void *(__cdecl *)(size_t, size_t))GetProcAddress(crt, "calloc");
            M->crtMsize = (size_t(__cdecl *)(void *))GetProcAddress(crt, "_msize");
#else
            M->crtMalloc = &__libc_malloc;
            M->crtFree = &__libc_free;
            M->crtRealloc = &__libc_realloc;
            M->crtCalloc = &__libc_calloc;
            M->crtMsize = &malloc_usable_size;
#endif

            // The arena and its shadow, 384 MB each if the address space allows (FTL is large-address aware; on Linux
            // 1 GB, of addresses only). The game needs far less (a demo of two hours: 70 MB at most), and the addresses
            // they reserve are kept from the rest of the process: from the keyframes (merging two needs room for both),
            // from FTL's graphics. (A full arena isn't fatal: the C runtime takes over, and the keyframes stop.)
            static const size_t SIZES[] = {ARENA_MOST, (size_t)256 << 20};
            for (size_t size : SIZES)
            {
#if defined(_WIN32) && defined(REWIND_PAGE_COMPARE)
                M->arena = (uint8_t *)Reserve(size, false);   // (compared with its shadow: Written)
#else
                M->arena = (uint8_t *)Reserve(size, true);
#endif
                if (!M->arena) continue;
                M->shadow = (uint8_t *)Reserve(size, false);
                if (M->shadow)
                {
                    M->reserved = size;
                    break;
                }
                Unreserve(M->arena, size);
                M->arena = nullptr;
            }
            M->dirtyCapacity = M->reserved / PAGE;
            M->dirty = (void **)Pages(M->dirtyCapacity * sizeof(void *));
            if (!M->arena || !M->dirty || !CommitPages(M->arena, COMMIT_STEP))
            {
                Note("couldn't reserve the arena; it stays off");
                M->arena = nullptr;
                M->reserved = 0;
                InstallZeroFill();
                return;
            }

#ifdef _WIN32
            // The C runtime's blocks so far, by address (they are never freed again; see Free).
            const uint32_t EARLY_CAPACITY = 1 << 16;
            HANDLE crtHeap = (HANDLE)((intptr_t(__cdecl *)())GetProcAddress(crt, "_get_heap_handle"))();
            M->early = (Block *)Pages(EARLY_CAPACITY * sizeof(Block));
            PROCESS_HEAP_ENTRY entry = {};
            if (M->early && crtHeap && HeapLock(crtHeap))
            {
                while (M->earlyCount < EARLY_CAPACITY && HeapWalk(crtHeap, &entry))
                {
                    if (entry.wFlags & PROCESS_HEAP_ENTRY_BUSY) M->early[M->earlyCount++] = Block{(uint8_t *)entry.lpData, entry.cbData};
                }
                HeapUnlock(crtHeap);
            }
            std::sort(M->early, M->early + M->earlyCount, [](const Block &a, const Block &b) { return a.at < b.at; });
            Note("%u C runtime blocks from before us; ", M->earlyCount);
#else
            // (Preloaded, FTLRewind.so starts before FTL's start-up code: no blocks are from before us.)
            Note(SoftDirtyWorks() ? "written pages: the kernel's soft-dirty bits; "
                                  : "written pages: compared with the shadow (the kernel's soft-dirty bits don't work); ");
            if (M->softDirty && ConfigSays("arena_soft_dirty", "off"))
            {
                M->softDirty = false;
                Note("(soft-dirty bits off in rewind.cfg); ");
            }
#endif
            M->earlyHeld = (uint8_t *)Pages(M->earlyCount + 1);
            M->earlyStack = (uint32_t *)Pages((M->earlyCount + 1) * sizeof(uint32_t));

            // (The first chunk 8 bytes before a GRAIN boundary: see Chunk.)
            Heap *h = TheHeap();
            for (Chunk &bin : h->small) bin.fd = bin.bk = &bin;
            for (Chunk &bin : h->large) bin.fd = bin.bk = &bin;
            h->committed = M->arena + COMMIT_STEP;
            h->top = M->arena + ((sizeof(Heap) + 15) & ~(size_t)15) + (GRAIN - 8);
            ChunkAt(h->top)->head = (uint32_t)(h->committed - h->top) | PINUSE;

#ifdef _WIN32
            static const char *const NAMES[] = {"malloc", "free", "calloc", "realloc", "_strdup"};
            static const char *const CRT = "msvcrt.dll", *const REWIND = "dbghelp.dll";
            void *const modules[2] = {GetModuleHandleA(nullptr), RewindSelf()};
            const char *const moduleNames[2] = {"FTLGame.exe", "dbghelp.dll"};
#else
            static const char *const NAMES[] = {"malloc", "free", "calloc", "realloc", "strdup"};
            static const char *const CRT = "libc.so.6", *const REWIND = "FTLRewind.so";
            void *const modules[2] = {GameModule(), RewindModule()};
            const char *const moduleNames[2] = {"FTL.amd64", "FTLRewind.so"};
#endif
            void *const REPLACEMENTS[] = {(void *)&Malloc, (void *)&Free, (void *)&Calloc, (void *)&Realloc, (void *)&Strdup};
#ifndef _WIN32
            g_cxaAtexit = (int (*)(void (*)(void *), void *, void *))dlsym(RTLD_DEFAULT, "__cxa_atexit");
#endif
            for (int m = 0; m < 2; ++m)
            {
                Note("%s:", moduleNames[m]);
                for (int i = 0; i < 5; ++i)
                {
                    if (PatchImport(modules[m], CRT, NAMES[i], REPLACEMENTS[i])) Note(" %s", NAMES[i]);
                }
#ifndef _WIN32
                if (g_cxaAtexit && PatchImport(modules[m], CRT, "__cxa_atexit", (void *)&ListExit)) Note(" __cxa_atexit");
#endif
                Note("; ");
            }
            const uint8_t *self = (const uint8_t *)RewindSelf();
            Note("arena %u MB at %p, %d global ranges (%u KB); %s's libraries allocate outside it (their code at +%x to +%x)",
                 (unsigned)(M->reserved >> 20), M->arena, M->globalCount, (unsigned)(M->globalBytes >> 10), REWIND,
                 (unsigned)(M->libraryBegin - self), (unsigned)(M->libraryEnd - self));
        }

        struct Installer
        {
            Installer()
            {
                if (RewindGameBuild() == REWIND_GAME_BUILD) Install();   // (the copy for the game that runs)
            }
        };
        static Installer g_installer __attribute__((init_priority(101)));

        // FTL: Rewind is dbghelp.dll, which FTLGame.exe imports (src/Start.cpp), so Install comes before FTL's own
        // start-up code (its static constructors); DllMain says so. Loaded any other way, after FTL's start-up code,
        // what that allocated stays in the C runtime's heap: the early blocks.
#ifdef _WIN32
        static bool g_withTheGame = false;
        void LoadedWithTheGame(bool with) { g_withTheGame = with; }
#endif

        // The memory as it stands, in a line for the log: the arena, its shadow, the keyframes, the process's addresses.
        static std::string MemoryReport()
        {
#ifndef _WIN32
            // (Linux: of 64-bit addresses there are plenty. The process's resident memory, and what the system has.)
            unsigned long size = 0, resident = 0;
            unsigned long long available = 0;
            if (FILE *f = std::fopen("/proc/self/statm", "r"))
            {
                if (std::fscanf(f, "%lu %lu", &size, &resident) != 2) resident = 0;
                std::fclose(f);
            }
            if (FILE *f = std::fopen("/proc/meminfo", "r"))
            {
                char line[128];
                while (std::fgets(line, sizeof(line), f) && std::sscanf(line, "MemAvailable: %llu kB", &available) != 1) {}
                std::fclose(f);
            }
            Heap *heap = TheHeap();
            char report[400];
            std::snprintf(report, sizeof(report), "arena %.0f MB committed, %.0f MB in use; shadow %.0f MB; keyframes %.0f MB (%d); kept %u shapes' "
                          "graphics, %u images, %.0f MB (%u C runtime blocks); the process's memory %.0f MB; the system's memory free %.0f MB",
                          (heap->committed - M->arena) / 1048576.0, heap->inUse / 1048576.0, M->shadowCommitted / 1048576.0,
                          M->keyBytes / 1048576.0, M->keyCount, M->primitivesKept, M->imagesKept, M->crtKeptBytes / 1048576.0, M->crtKept,
                          resident * (double)PAGE / 1048576.0, available / 1024.0);
            return report;
#else
            size_t free = 0, largest = 0;
            MEMORY_BASIC_INFORMATION info;
            for (const uint8_t *p = (const uint8_t *)0x10000; VirtualQuery(p, &info, sizeof(info)) == sizeof(info);
                 p = (const uint8_t *)info.BaseAddress + info.RegionSize)
            {
                if (info.State == MEM_FREE)
                {
                    free += info.RegionSize;
                    if (info.RegionSize > largest) largest = info.RegionSize;
                }
                if ((uintptr_t)info.BaseAddress + info.RegionSize < (uintptr_t)info.BaseAddress) break;
            }
            MEMORYSTATUSEX status;
            status.dwLength = sizeof(status);
            GlobalMemoryStatusEx(&status);
            Heap *h = TheHeap();
            char text[520];
            std::snprintf(text, sizeof(text), "arena %.0f MB committed, %.0f MB in use; shadow %.0f MB; keyframes %.0f MB (%d); kept %u shapes' "
                          "graphics, %u images, %.0f MB (%u C runtime blocks); addresses free %.0f MB, the largest piece %.0f MB; the system's "
                          "memory free %.0f MB",
                          (h->committed - M->arena) / 1048576.0, h->inUse / 1048576.0, M->shadowCommitted / 1048576.0,
                          M->keyBytes / 1048576.0, M->keyCount, M->primitivesKept, M->imagesKept, M->crtKeptBytes / 1048576.0, M->crtKept,
                          free / 1048576.0, largest / 1048576.0, status.ullAvailPageFile / 1048576.0);
#ifdef REWIND_LAZY_IMAGES
            const size_t used = std::strlen(text);
            std::snprintf(text + used, sizeof(text) - used, "; the image table's %llu allocations outside the arena, %zu bytes of globals left out",
                          (unsigned long long)M->outsideAllocations, M->leftOutBytes);
#endif
            return text;
#endif
        }

        // ---- Snapshots
        static bool CommitShadow(size_t bytes)
        {
            if (bytes <= M->shadowCommitted) return true;
            if (!CommitPages(M->shadow + M->shadowCommitted, bytes - M->shadowCommitted)) return false;
            M->shadowCommitted = bytes;
            return true;
        }

        static void ScanForEarly(const uint8_t *from, const uint8_t *to, uint32_t &top)
        {
            const Block &last = M->early[M->earlyCount - 1];
            const uint8_t *low = M->early[0].at, *high = last.at + last.size;
            const size_t WORD = sizeof(void *);
            for (const uint8_t *p = (const uint8_t *)(((uintptr_t)from + WORD - 1) & ~(uintptr_t)(WORD - 1)); p + WORD <= to; p += WORD)
            {
                const uint8_t *value = *(const uint8_t *const *)p;
                if (value < low || value >= high) continue;
                int i = Early(value);
                if (i < 0 || M->earlyHeld[i]) continue;
                M->earlyHeld[i] = 1;
                M->earlyStack[top++] = (uint32_t)i;
            }
        }

        // The early blocks the game's global variables reach (through other early blocks too), which snapshots then
        // hold. A conservative scan: whatever looks like a pointer into one counts.
        // The early blocks the C runtime and the sound library keep for themselves (their tables of open files and
        // streams, their buffers): the ones their own variables point at, and what those point at. The game's
        // memory may hold a number that only looks like a pointer into one, and a restore of the C runtime's file
        // table, files opened since, would break its file output. Marked as held already, so the scan passes them by;
        // unmarked again at the end. (Windows: on Linux no blocks are from before us.)
#ifdef _WIN32
        static uint32_t ExcludeLibraryBlocks(uint32_t *stack)
        {
            uint32_t excluded = 0, top = 0;
            for (const char *name : {"msvcrt.dll", "bass.dll", "bassmix.dll"})
            {
                const uint8_t *base = (const uint8_t *)GetModuleHandleA(name);
                if (!base) continue;
                const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(base + ((const IMAGE_DOS_HEADER *)base)->e_lfanew);
                const IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);
                for (int s = 0; s < nt->FileHeader.NumberOfSections; ++s, ++section)
                {
                    if (!(section->Characteristics & IMAGE_SCN_MEM_WRITE)) continue;
                    const uint8_t *from = base + section->VirtualAddress, *to = from + section->Misc.VirtualSize;
                    for (const uint8_t *p = from; p + 4 <= to; p += 4)
                    {
                        const uint8_t *value = *(const uint8_t *const *)p;
                        int i = Early(value);
                        if (i < 0 || M->earlyHeld[i]) continue;
                        M->earlyHeld[i] = 2;
                        stack[top++] = (uint32_t)i;
                    }
                }
            }
            while (top)
            {
                const Block &b = M->early[stack[--top]];
                ++excluded;
                for (const uint8_t *p = b.at; p + 4 <= b.at + b.size; p += 4)
                {
                    int i = Early(*(const uint8_t *const *)p);
                    if (i < 0 || M->earlyHeld[i]) continue;
                    M->earlyHeld[i] = 2;
                    stack[top++] = (uint32_t)i;
                }
            }
            return excluded;
        }
#else
        static uint32_t ExcludeLibraryBlocks(uint32_t *) { return 0; }
#endif

        static void HoldEarly()
        {
            if (!M->earlyCount) return;
            uint32_t excluded = ExcludeLibraryBlocks(M->earlyStack);
            uint32_t top = 0;
            // From the game's global variables (FTL's static objects are there), not from the arena: the game's heap
            // objects point at the platform layer's early objects too (its fonts, its tables of resources), and a
            // restore of those breaks the platform layer (a crash loading an image after a seek back).
            for (int i = 0; i < M->globalCount; ++i) ScanForEarly(M->globals[i].begin, M->globals[i].end, top);
            while (top)
            {
                const Block &b = M->early[M->earlyStack[--top]];
                ScanForEarly(b.at, b.at + b.size, top);
            }
            for (uint32_t i = 0; i < M->earlyCount; ++i)
            {
                if (M->earlyHeld[i] == 2) M->earlyHeld[i] = 0;   // (the libraries' own: not held)
            }
            M->earlyHeader = (uint64_t *)Pages((M->earlyCount + 1) * sizeof(uint64_t));
            for (uint32_t i = 0; i < M->earlyCount; ++i)
            {
                if (!M->earlyHeld[i]) continue;
                M->earlyBytes += M->early[i].size;
                ++M->earlyHeldCount;
                if (M->earlyHeader) std::memcpy(&M->earlyHeader[i], M->early[i].at - 8, 8);
            }
            Log("Memory: snapshots hold %u of the %u early C runtime blocks (%.1f KB); %u are the C runtime's and the sound library's own",
                M->earlyHeldCount, M->earlyCount, M->earlyBytes / 1024.0, excluded);
        }

        // A held early block still the one it was: its heap header (the 8 bytes before it) as it was when it was held.
        // The game's frees of early blocks never free them (Free), but the C runtime's own and other modules' frees
        // don't come through Rewind: a block freed so and handed out again belongs to something else now, and a
        // restore writing the block's old contents over it breaks the C runtime's file buffers (a crash in the log's
        // fprintf after a seek back to the first keyframe). A changed one is left alone.
        static bool EarlyIntact(uint32_t i)
        {
            return !M->earlyHeader || std::memcmp(&M->earlyHeader[i], M->early[i].at - 8, 8) == 0;
        }

        // ---- Keyframes

        static inline uint32_t Word(const uint8_t *p)
        {
            uint32_t v;
            std::memcpy(&v, p, 4);
            return v;
        }

        static inline uint8_t *PutNumber(uint8_t *out, uint32_t v)
        {
            for (; v >= 0x80; v >>= 7) *out++ = (uint8_t)(v | 0x80);
            *out++ = (uint8_t)v;
            return out;
        }

        static inline uint32_t GetNumber(const uint8_t *&p)
        {
            uint32_t v = 0;
            for (int shift = 0;; shift += 7)
            {
                uint8_t b = *p++;
                v |= (uint32_t)(b & 0x7f) << shift;
                if (!(b & 0x80)) return v;
            }
        }

        // The record of page `page` (see KeyBlock) for two contents of it: its length in bytes, 0 if they are the same.
        // (At memory speed: the XOR sixteen bytes at a time, a bit for each byte that isn't zero, then the runs from the
        // bits, a word of them at a time.)
        static uint32_t Encode(uint32_t page, const uint8_t *now, const uint8_t *then, uint8_t *record)
        {
            uint8_t *x = M->xorBytes;
            uint32_t bits[PAGE / 32 + 1], any = 0;
            const __m128i zero = _mm_setzero_si128();
            for (uint32_t w = 0; w < PAGE / 32; ++w)
            {
                const size_t at = (size_t)w * 32;
                __m128i low = _mm_xor_si128(_mm_loadu_si128((const __m128i *)(now + at)), _mm_loadu_si128((const __m128i *)(then + at)));
                __m128i high = _mm_xor_si128(_mm_loadu_si128((const __m128i *)(now + at + 16)), _mm_loadu_si128((const __m128i *)(then + at + 16)));
                _mm_storeu_si128((__m128i *)(x + at), low);
                _mm_storeu_si128((__m128i *)(x + at + 16), high);
                uint32_t zeros = (uint32_t)_mm_movemask_epi8(_mm_cmpeq_epi8(low, zero)) | (uint32_t)_mm_movemask_epi8(_mm_cmpeq_epi8(high, zero)) << 16;
                bits[w] = ~zeros;
                any |= ~zeros;
            }
            if (!any) return 0;
            bits[PAGE / 32] = 0;   // (a run ends at the page's end)
            uint8_t *out = record + 8;
            uint32_t done = 0, w = 0, b = bits[0];   // b: the bits of word w not looked at yet
            for (;;)
            {
                while (!b && ++w < PAGE / 32) b = bits[w];
                if (w >= PAGE / 32) break;
                const uint32_t from = w * 32 + __builtin_ctz(b);
                uint32_t clear = ~bits[w] & (~0u << (from & 31));
                while (!clear) clear = ~bits[++w];
                const uint32_t to = w * 32 + __builtin_ctz(clear), skip = from - done, length = to - from;
                b = bits[w] & (~0u << (to & 31));
                if (skip < 15 && length < 16) *out++ = (uint8_t)(skip << 4 | (length - 1));
                else
                {
                    *out++ = (uint8_t)(std::min(skip, 15u) << 4 | std::min(length - 1, 15u));
                    if (skip >= 15) out = PutNumber(out, skip - 15);
                    if (length >= 16) out = PutNumber(out, length - 16);
                }
                for (uint32_t i = 0; i < length; i += 16) _mm_storeu_si128((__m128i *)(out + i), _mm_loadu_si128((const __m128i *)(x + from + i)));
                out += length;
                done = to;
            }
            const uint32_t n = (uint32_t)(out - record);
            std::memcpy(record, &page, 4);
            std::memcpy(record + 4, &n, 4);
            return n;
        }

        static const uint8_t RUN_MASK[32] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};

        // A record XORed into the page it is for: the page as at one of its two keyframes becomes as at the other.
        // (Sixteen bytes at a time, the last ones of a run masked: a record's block has room to read past its end. Near
        // the page's end, byte by byte.)
        static void Apply(const uint8_t *record, uint8_t *page)
        {
            uint8_t *to = page;
            const uint8_t *const last = page + PAGE - 16;
            for (const uint8_t *p = record + 8, *end = record + Word(record + 4); p < end;)
            {
                uint32_t run = *p++, skip = run >> 4, length = (run & 15) + 1;
                if (skip == 15) skip += GetNumber(p);
                if (length == 16) length += GetNumber(p);
                to += skip;
                while (length && to <= last)
                {
                    const uint32_t n = length < 16 ? length : 16;
                    const __m128i bytes = _mm_and_si128(_mm_loadu_si128((const __m128i *)p), _mm_loadu_si128((const __m128i *)(RUN_MASK + 16 - n)));
                    _mm_storeu_si128((__m128i *)to, _mm_xor_si128(_mm_loadu_si128((const __m128i *)to), bytes));
                    to += n;
                    p += n;
                    length -= n;
                }
                for (; length; --length) *to++ ^= *p++;
            }
        }

        static KeyBlock *NewBlock()
        {
            KeyBlock *b = M->spare;
            if (b)
            {
                M->spare = b->next;
                --M->spareCount;
            }
            else b = (KeyBlock *)Pages(KEY_BLOCK);
            if (b)
            {
                b->next = nullptr;
                b->used = 0;
            }
            return b;
        }

        static void FreeBlocks(KeyBlock *b)
        {
            while (b)
            {
                KeyBlock *next = b->next;
                if (M->spareCount < SPARE_BLOCKS)
                {
                    b->next = M->spare;
                    M->spare = b;
                    ++M->spareCount;
                }
                else FreePages(b, KEY_BLOCK);
                b = next;
            }
        }

        static void FreeSpare()
        {
            while (M->spare)
            {
                KeyBlock *next = M->spare->next;
                FreePages(M->spare, KEY_BLOCK);
                M->spare = next;
            }
            M->spareCount = 0;
        }

        // A record added at the end of a keyframe's (in a new block if it doesn't fit). False if memory ran out.
        static bool Put(Keyframe &k, const uint8_t *record)
        {
            const uint32_t n = Word(record + 4);
            if (!k.last || k.last->used + n > KEY_BLOCK_BYTES)
            {
                KeyBlock *b = NewBlock();
                if (!b) return false;
                if (k.last) k.last->next = b;
                else k.first = b;
                k.last = b;
                ++k.blocks;
            }
            std::memcpy((uint8_t *)(k.last + 1) + k.last->used, record, n);
            k.last->used += n;
            ++k.count;
            k.bytes += n;
            return true;
        }

        // A keyframe's records, in order.
        struct Records
        {
            const KeyBlock *block;
            uint32_t at;
            explicit Records(const Keyframe &k) : block(k.first), at(0) {}
            const uint8_t *Next()
            {
                while (block && at >= block->used)
                {
                    block = block->next;
                    at = 0;
                }
                if (!block) return nullptr;
                const uint8_t *record = (const uint8_t *)(block + 1) + at;
                at += Word(record + 4);
                return record;
            }
        };

        // Where a record's page is: in the arena (and the same page in its shadow), or the global variables' shadow.
        static uint8_t *GlobalPage(uint32_t page) { return M->globalShadow + (size_t)(page - GLOBAL_PAGES) * PAGE; }

        // The global variables' shadow and its partner, once the early blocks snapshots hold are known (HoldEarly):
        // the global variables, then those blocks, in whole pages.
        static bool HoldGlobalShadow()
        {
            if (M->globalShadow) return true;
            M->globalPages = (uint32_t)((M->globalBytes + M->earlyBytes + PAGE - 1) / PAGE);
            M->globalShadow = (uint8_t *)Pages((size_t)M->globalPages * PAGE);
            M->globalNow = (uint8_t *)Pages((size_t)M->globalPages * PAGE);
            if (M->globalShadow && M->globalNow) return true;
            if (M->globalShadow) FreePages(M->globalShadow, (size_t)M->globalPages * PAGE);
            if (M->globalNow) FreePages(M->globalNow, (size_t)M->globalPages * PAGE);
            M->globalShadow = M->globalNow = nullptr;
            return false;
        }

        static void CopyGlobalsTo(uint8_t *copy, bool restore)
        {
            for (int i = 0; i < M->globalCount; ++i)
            {
                size_t n = M->globals[i].end - M->globals[i].begin;
                if (restore) std::memcpy(M->globals[i].begin, copy, n);
                else std::memcpy(copy, M->globals[i].begin, n);
                copy += n;
            }
        }

        static void CopyEarlyTo(uint8_t *copy, bool restore)
        {
            for (uint32_t i = 0; copy && i < M->earlyCount; ++i)
            {
                if (!M->earlyHeld[i]) continue;
                if (!restore) std::memcpy(copy, M->early[i].at, M->early[i].size);
                else if (EarlyIntact(i)) std::memcpy(M->early[i].at, copy, M->early[i].size);
                else if (M->earlyChanged++ < 10)
                {
                    Log("Memory: an early C runtime block (%u bytes at %p) changed hands since it was held: the restore leaves it alone",
                        (unsigned)M->early[i].size, M->early[i].at);
                }
                copy += M->early[i].size;
            }
        }

        // (What a keyframe holds: its blocks, as they are, the part of the last one not used yet too.)
        static size_t KeyframeBytes(const Keyframe &k) { return (size_t)k.blocks * KEY_BLOCK; }

        static void Release(Keyframe &k)
        {
            M->keyBytes -= KeyframeBytes(k);
            FreeBlocks(k.first);
            k = Keyframe{};
        }

        static inline void Mark(uint32_t *bits, uint32_t page) { bits[page >> 5] |= 1u << (page & 31); }

        static uint32_t BitWords() { return (uint32_t)(M->reserved / PAGE / 32); }

        // The pages below `committed` where the arena may differ from its shadow, in order, into M->dirty: those
        // written since the last time, and those set apart (MoveOn). The watch starts afresh, and none are apart after:
        // the caller makes the two the same there.
        static size_t Unsynced(size_t committed)
        {
            const size_t written = Written(committed);
            for (size_t i = 0; i < written; ++i) Mark(M->apart, (uint32_t)(((uint8_t *)M->dirty[i] - M->arena) / PAGE));
            const uint32_t below = (uint32_t)(committed / PAGE);
            size_t n = 0;
            for (uint32_t w = 0; w < BitWords(); ++w)
            {
                for (uint32_t bits = M->apart[w]; bits; bits &= bits - 1)
                {
                    const uint32_t page = w * 32 + __builtin_ctz(bits);
                    if (page < below) M->dirty[n++] = M->arena + (size_t)page * PAGE;
                }
                M->apart[w] = 0;
            }
            return n;
        }

        static void ClearApart() { std::memset(M->apart, 0, sizeof(M->apart)); }

        static void FreeShapesLeft();
        static void FreeNewShapes();

        static void AsideGone()
        {
            if (!M->asideOn) return;
            FreeBlocks(M->aside.first);
            M->aside = Keyframe{};
            M->asideOn = false;
        }

        // No keyframes at all (DropKeyframes, StopKeyframes).
        static void ReleaseAll()
        {
            for (int i = 0; i < M->keyCount; ++i) Release(M->keys[i]);
            M->keyCount = 0;
            M->keyAt = 0;
            M->keyBytes = 0;
            M->spacing = 0;
            ClearApart();
            AsideGone();
            FreeSpare();
            FreeShapesLeft();   // (no keyframe holds a shape now)
        }

        // Memory ran out for a keyframe: all of them go, and no more are taken until the next playback.
        static void StopKeyframes(const char *what)
        {
            ReleaseAll();
            M->keyframesStopped = true;
            Log("Memory: no memory for %s; the keyframes go, and stay off for this playback (%s)", what, MemoryReport().c_str());
        }

        // The keyframes ahead of the position go (the play left them, or is about to), and what the shadow keeps for
        // them above the position's top: fresh pages again, as the arena's are there.
        static void DropAheadNow(const char *why)
        {
            if (M->keyAt + 1 >= M->keyCount) return;
            const int gone = M->keyCount - M->keyAt - 1;
            for (int i = M->keyAt + 1; i < M->keyCount; ++i) Release(M->keys[i]);
            M->keyCount = M->keyAt + 1;
            const size_t top = M->keys[M->keyAt].top;
            if (M->shadowCommitted > top)
            {
                Decommit(M->shadow + top, M->shadowCommitted - top);
                M->shadowCommitted = top;
            }
            ++M->aheadDropped;
            Log("Memory: the %d keyframes ahead of the one at tick %u go (%s)", gone, M->keys[M->keyAt].tick, why);
        }

        // Records of several keyframes, page by page, into `out`: a page that only one has keeps its record, a page that
        // more have gets the XOR of theirs (none, if they cancel out). One from `limit` on (not the global variables')
        // is dropped, and XORed into the shadow if `toShadow`. False if memory ran out (out holds nothing then).
        static bool Combine(Records *in, int n, uint32_t limit, bool toShadow, Keyframe &out)
        {
            const uint8_t *head[3];
            for (int s = 0; s < n; ++s) head[s] = in[s].Next();
            bool ok = true;
            for (;;)
            {
                uint32_t page = ~0u;
                int with = 0, only = -1;
                for (int s = 0; s < n; ++s)
                {
                    if (head[s] && Word(head[s]) < page) page = Word(head[s]);
                }
                if (page == ~0u || !ok) break;
                for (int s = 0; s < n; ++s)
                {
                    if (head[s] && Word(head[s]) == page)
                    {
                        ++with;
                        only = s;
                    }
                }
                const uint8_t *record = nullptr;
                if (with == 1) record = head[only];
                else
                {
                    std::memset(M->merged, 0, PAGE);
                    for (int s = 0; s < n; ++s)
                    {
                        if (head[s] && Word(head[s]) == page) Apply(head[s], M->merged);
                    }
                    if (Encode(page, M->merged, M->zeros, M->record)) record = M->record;
                }
                if (record && page >= limit && page < GLOBAL_PAGES)
                {
                    if (toShadow) Apply(record, M->shadow + (size_t)page * PAGE);
                    record = nullptr;
                }
                if (record) ok = Put(out, record);
                for (int s = 0; s < n; ++s)
                {
                    if (head[s] && Word(head[s]) == page) head[s] = in[s].Next();
                }
            }
            if (ok) return true;
            FreeBlocks(out.first);
            out = Keyframe{};
            return false;
        }

        // Keyframe k's records replaced by `records` (Combine's).
        static void Replace(Keyframe &k, const Keyframe &records)
        {
            M->keyBytes -= KeyframeBytes(k);
            FreeBlocks(k.first);
            k.first = records.first;
            k.last = records.last;
            k.blocks = records.blocks;
            k.count = records.count;
            k.bytes = records.bytes;
            M->keyBytes += KeyframeBytes(k);
        }

        // Keyframe i (not the first, not the newest, not the position's) goes: its records join the next one's, which
        // then reaches back to the one before it. A page the arena grew by between those two is in neither's records:
        // behind the position it goes (going back there gives it up); ahead, the shadow keeps it as at the next one.
        static bool Merge(int i)
        {
            Keyframe merged = {};
            Records in[2] = {Records(M->keys[i]), Records(M->keys[i + 1])};
            if (!Combine(in, 2, (uint32_t)(M->keys[i - 1].top / PAGE), i > M->keyAt, merged)) return false;
            Replace(M->keys[i + 1], merged);
            Release(M->keys[i]);
            for (int j = i; j + 1 < M->keyCount; ++j) M->keys[j] = M->keys[j + 1];
            --M->keyCount;
            if (i < M->keyAt) --M->keyAt;
            else ++M->mergedAhead;
            ++M->keyframesMerged;
            return true;
        }

        // Within the budget: the keyframe to go is the one whose neighbours are closest, those far from the position
        // first, behind or ahead alike (dense where the watching player is, sparse further away: seeks go a little back
        // or on far more often than far). The first, the newest (where the watching player had got to) and the
        // position's stay. With a prepared spacing (Prepare: the demo run through as it opened), one goes only if its
        // neighbours stay that close (one taken for a look, say); if none can, the one whose neighbours are closest,
        // the farthest from the position of those: the chain gets sparser evenly, not toward one end.
        // While the game is set aside (the demo runs ahead of a pause), the player is at that one's keyframe: it stays.
        static void Thin()
        {
            const uint32_t now = M->asideOn ? M->aside.tick : M->keys[M->keyAt].tick;
            while (M->keyCount > 2 && (M->keyCount >= MAX_KEYFRAMES || M->keyBytes > M->keyBudget))
            {
                int pick = -1, even = -1;
                double best = 1e300;
                uint32_t closest = ~0u, evenAway = 0;
                for (int i = 1; i + 1 < M->keyCount; ++i)
                {
                    if (i == M->keyAt || (M->asideOn && M->keys[i].tick == M->aside.tick)) continue;
                    const uint32_t span = M->keys[i + 1].tick - M->keys[i - 1].tick, tick = M->keys[i].tick;
                    const uint32_t away = now > tick ? now - tick : tick - now;
                    if (span < closest || (span == closest && away > evenAway))
                    {
                        closest = span;
                        evenAway = away;
                        even = i;
                    }
                    if (M->spacing && span > M->spacing) continue;
                    const double score = span / (double)(away + 1200);
                    if (score < best)
                    {
                        best = score;
                        pick = i;
                    }
                }
                if (pick < 0) pick = even;
                if (pick < 0) return;
                if (!Merge(pick))
                {
                    StopKeyframes("merging two keyframes");
                    return;
                }
            }
        }

        bool Keyframes()
        {
            return Active() && !M->keyframesOff && !M->keyframesStopped && !M->arenaFull;
        }

        // The play reached the next keyframe ahead, in the same state (MoveOn's caller): the position moves on to it
        // without a copy. Its state is the one an earlier pass had there: the same game, but the arena's bytes may differ
        // where the passes allocated differently (drawing does, at another speed) and Rewind's own variables do. The
        // shadow becomes that state (the next one's records XORed in, and the pages it holds above the position's top
        // for it already); the pages where the arena differs from it are set apart (Unsynced takes them). The play's
        // arena may be larger than the keyframe's (its drawing took it past another commit step): the pages above the
        // keyframe's top are compared too, written or not (a fresh page's zeros may not be the shadow's there), and
        // the shadow is committed that far (the caller).
        static void MoveOn(size_t committed)
        {
            const Keyframe &next = M->keys[M->keyAt + 1];
            const size_t before = M->keys[M->keyAt].top, end = std::max((size_t)next.top, committed);
            // (The pages that may have come apart or together since: those written, the record's, those above. The
            // others stay as they were, apart or not.)
            const size_t written = Written(committed);
            for (size_t i = 0; i < written; ++i) Mark(M->touched, (uint32_t)(((uint8_t *)M->dirty[i] - M->arena) / PAGE));
            Records records(next);
            for (const uint8_t *record = records.Next(); record; record = records.Next())
            {
                const uint32_t page = Word(record);
                if (page >= GLOBAL_PAGES)
                {
                    Apply(record, GlobalPage(page));
                    continue;
                }
                Apply(record, M->shadow + (size_t)page * PAGE);
                Mark(M->touched, page);
            }
            for (size_t at = before; at < end; at += PAGE) Mark(M->touched, (uint32_t)(at / PAGE));
            uint32_t differ = 0;
            for (uint32_t w = 0; w < BitWords(); ++w)
            {
                for (uint32_t bits = M->touched[w]; bits; bits &= bits - 1)
                {
                    const uint32_t bit = __builtin_ctz(bits), page = w * 32 + bit;
                    if (std::memcmp(M->arena + (size_t)page * PAGE, M->shadow + (size_t)page * PAGE, PAGE) == 0) M->apart[w] &= ~(1u << bit);
                    else
                    {
                        M->apart[w] |= 1u << bit;
                        ++differ;
                    }
                }
                M->touched[w] = 0;
            }
            ++M->keyAt;
            ++M->movedOn;
            if (!differ) ++M->movedOnSame;
            if (committed > next.top) ++M->movedOnLarger;
            M->apartPages += differ;
        }

        // A keyframe of the arena and the global variables now, at `tick` (between ticks), after the position's. With
        // keyframes ahead of the position (a seek went back, or ahead to one), the play may be the one they were taken
        // in:
        // - at the next one's tick, in its state (the game's state hash, and the arena at least as large: the play's
        //   drawing may have taken it past another commit step), the position moves on to it (MoveOn) and none is
        //   taken; in another state, the play left them: they go, and one is taken;
        // - before it, none is taken (they serve the stretch), unless one is needed `here` (a look's, REWIND's): it goes
        //   in between, and the next one's records become the XOR of its own and the new one's;
        // - past it (no keyframe was asked for at its tick), the play can't be checked: they go.
        void TakeKeyframe(uint32_t tick, bool here)
        {
            if (!Keyframes() || (M->keyCount && tick <= M->keys[M->keyAt].tick) || M->keyCount >= MAX_KEYFRAMES) return;
            if (M->keyAt + 1 < M->keyCount && tick < M->keys[M->keyAt + 1].tick && !here) return;
            Lock lock;
            double started = RealMs();
            if (!M->earlyHeldDone)
            {
                HoldEarly();   // (which of them snapshots hold, and how much that is: before the shadow is held)
                M->earlyHeldDone = true;
            }
            if (!HoldGlobalShadow())
            {
                StopKeyframes("the global variables' shadow");
                return;
            }
            const uint64_t state = Hash::Now();
            // (After the hash, which allocates in the arena: should that commit another step, the keyframe's top has
            // it, and a restore doesn't decommit pages the heap's header counts as committed.)
            size_t committed = TheHeap()->committed - M->arena;
            if (M->keyAt + 1 < M->keyCount)
            {
                const Keyframe &next = M->keys[M->keyAt + 1];
                if (tick == next.tick && state == next.state && committed >= next.top)
                {
                    if (!CommitShadow(committed))
                    {
                        StopKeyframes("the arena's shadow");
                        return;
                    }
                    MoveOn(committed);
                    double ms = RealMs() - started;
                    M->keyMs += ms;
                    if (ms > M->maxKeyMs) M->maxKeyMs = ms;
                    return;
                }
                if (tick >= next.tick)
                {
                    char why[96];
                    if (tick > next.tick) std::snprintf(why, sizeof(why), "the play passed tick %u unchecked", next.tick);
                    else std::snprintf(why, sizeof(why), "at tick %u the play's %s differs (%zu KB, then %zu KB)", tick,
                                       state != next.state ? "state" : "arena's size", committed >> 10, (size_t)next.top >> 10);
                    DropAheadNow(why);
                }
                else if (committed > next.top) DropAheadNow("the arena is larger than at the next one");
            }
            if (!CommitShadow(committed))   // (after those ahead may have gone, and their part of the shadow)
            {
                StopKeyframes("the arena's shadow");
                return;
            }
            const bool insert = M->keyAt + 1 < M->keyCount;
            Keyframe k = {};
            k.tick = tick;
            k.top = committed;
            k.state = state;
            Keyframe above = {};   // (inserted: what the next one holds above the position's top, against the arena now)
            bool ok = true;
            if (!M->keyCount)
            {
                std::memcpy(M->shadow, M->arena, committed);
                if (M->shadowCommitted > committed)
                {
                    Decommit(M->shadow + committed, M->shadowCommitted - committed);
                    M->shadowCommitted = committed;
                }
                ResetWatch(committed);
                ClearApart();
            }
            else
            {
                // A record for each page that changed (one the arena grew by since has none: going back gives it up),
                // and the shadow as the arena is now. (Above the position's top it is fresh, as the arena's pages are
                // there, but where keyframes ahead keep theirs.)
                const size_t before = M->keys[M->keyAt].top;
                const size_t n = Unsynced(committed);
                for (size_t i = 0; i < n && ok; ++i)
                {
                    const size_t at = (uint8_t *)M->dirty[i] - M->arena;
                    if (at < before)
                    {
                        if (!Encode((uint32_t)(at / PAGE), M->arena + at, M->shadow + at, M->record)) continue;
                        ok = Put(k, M->record);
                    }
                    else if (insert) continue;
                    std::memcpy(M->shadow + at, M->arena + at, PAGE);
                }
                for (size_t at = before; insert && ok && at < committed; at += PAGE)
                {
                    if (Encode((uint32_t)(at / PAGE), M->arena + at, M->shadow + at, M->record)) ok = Put(above, M->record);
                    std::memcpy(M->shadow + at, M->arena + at, PAGE);
                }
            }
            // The global variables and the early blocks: against their shadow, page by page; then theirs.
            CopyGlobalsTo(M->globalNow, false);
            CopyEarlyTo(M->globalNow + M->globalBytes, false);
            for (uint32_t p = 0; M->keyCount && ok && p < M->globalPages; ++p)
            {
                const size_t at = (size_t)p * PAGE;
                if (Encode(GLOBAL_PAGES + p, M->globalNow + at, M->globalShadow + at, M->record)) ok = Put(k, M->record);
            }
            std::swap(M->globalNow, M->globalShadow);
            Keyframe next = {};
            if (ok && insert)
            {
                Records in[3] = {Records(k), Records(above), Records(M->keys[M->keyAt + 1])};
                ok = Combine(in, 3, ~0u, false, next);
            }
            FreeBlocks(above.first);
            if (!ok)
            {
                // (The pages written since the last keyframe are no longer known: the shadow can't be kept up.)
                FreeBlocks(k.first);
                StopKeyframes("a keyframe's pages");
                return;
            }
            M->keyPagesTaken += k.count;
            M->keyBytesTaken += k.bytes;
            if (insert)
            {
                Replace(M->keys[M->keyAt + 1], next);
                for (int j = M->keyCount; j > M->keyAt + 1; --j) M->keys[j] = M->keys[j - 1];
                ++M->inserted;
            }
            const int at = M->keyCount ? M->keyAt + 1 : 0;
            M->keys[at] = k;
            ++M->keyCount;
            M->keyAt = at;
            M->keyBytes += KeyframeBytes(k);
            Thin();
            double ms = RealMs() - started;
            M->keyMs += ms;
            if (ms > M->maxKeyMs) M->maxKeyMs = ms;
            ++M->keyframesTaken;
            ++M->shapeStretch;   // (the shapes made so far are in this keyframe)
        }

        uint32_t KeyframeAtOrBefore(uint32_t tick)
        {
            if (!Keyframes()) return NO_KEYFRAME;
            for (int i = M->keyCount - 1; i >= 0; --i)
            {
                if (M->keys[i].tick <= tick) return M->keys[i].tick;
            }
            return NO_KEYFRAME;
        }

        uint32_t Position() { return Keyframes() && M->keyCount ? M->keys[M->keyAt].tick : NO_KEYFRAME; }

        uint32_t NextAhead() { return Keyframes() && M->keyAt + 1 < M->keyCount ? M->keys[M->keyAt + 1].tick : NO_KEYFRAME; }

        // What GoTo(key) applies: the records of the keyframes between the position's and it, back or ahead (the seek's
        // plan weighs it: Player).
        size_t UndoBytes(uint32_t key)
        {
            if (!Keyframes()) return 0;
            int j = M->keyCount - 1;
            while (j >= 0 && M->keys[j].tick > key) --j;
            size_t bytes = 0;
            for (int i = j + 1; i <= M->keyAt; ++i) bytes += KeyframeBytes(M->keys[i]);
            for (int i = M->keyAt + 1; i <= j; ++i) bytes += KeyframeBytes(M->keys[i]);
            return bytes;
        }

        // The arena no larger than `top` again: what it grew by since comes back as fresh pages (zeros, as the
        // allocator expects of them). Its shadow keeps its pages there: those of keyframes ahead.
        static void ShrinkArena(size_t top, size_t &committed)
        {
            if (committed <= top) return;
            Decommit(M->arena + top, committed - top);
            committed = top;
        }

        // To the newest keyframe at or before `tick`, back or ahead: first to the position's (what the arena differs by
        // from it comes back from the shadow), then the keyframes between the two undone, or done again, in the
        // shadow: each record XORed into its page (the order doesn't matter: XOR's). Going back, those undone stay, as
        // keyframes ahead: the shadow keeps the pages they hold above the new position's top as at the first of them
        // that holds each (a page the arena grew by at a keyframe is in no record: its contents then are those). Going
        // ahead, the arena's pages up to the keyframe's top come from the shadow. The arena's pages the shadow changed
        // come from it after, once each.
        bool GoTo(uint32_t tick)
        {
            if (!Keyframes()) return false;
            int j = M->keyCount - 1;
            while (j >= 0 && M->keys[j].tick > tick) --j;
            if (j < 0) return false;
            Lock lock;
            double started = RealMs();
            const int from = M->keyAt;
            const size_t top = M->keys[from].top, to = M->keys[j].top;
            size_t committed = TheHeap()->committed - M->arena;
            // (Ahead, the arena's pages up to the keyframe's top, before anything changes: memory may be short.)
            if (to > committed && !CommitPages(M->arena + committed, to - committed))
            {
                Log("Memory: no memory to go ahead to the keyframe at tick %u (%s)", M->keys[j].tick, MemoryReport().c_str());
                return false;
            }
            if (to > committed) committed = to;
            // The text cache's texts freed while its entries are those it has now: three of its ageings free all of
            // them (drawing marks again those it uses, and nothing is drawn here). Its entries as the restore brings
            // them back are forgotten after it (their texts were freed, then or since).
            for (int i = 0; i < 3; ++i) freetype::ageCache();
            M->wentBack = true;
            FreeNewShapes();   // (before the pages are put back: freeing them writes to the arena, as the game's frees do)
            const size_t n = Unsynced(committed);
            for (size_t i = 0; i < n; ++i)
            {
                const size_t at = (uint8_t *)M->dirty[i] - M->arena;
                if (at < top) std::memcpy(M->arena + at, M->shadow + at, PAGE);
            }
            ShrinkArena(std::max(top, to), committed);
            const int low = std::min(from, j) + 1, high = std::max(from, j);
            for (int i = low; i <= high; ++i)
            {
                Records records(M->keys[i]);
                for (const uint8_t *record = records.Next(); record; record = records.Next())
                {
                    const uint32_t page = Word(record);
                    if (page >= GLOBAL_PAGES)
                    {
                        Apply(record, GlobalPage(page));
                        continue;
                    }
                    Apply(record, M->shadow + (size_t)page * PAGE);
                    Mark(M->touched, page);
                }
            }
            for (size_t at = top; at < to; at += PAGE) Mark(M->touched, (uint32_t)(at / PAGE));
            ShrinkArena(to, committed);
            const uint32_t below = (uint32_t)(to / PAGE);
            for (uint32_t w = 0; w < BitWords(); ++w)
            {
                for (uint32_t bits = M->touched[w]; bits; bits &= bits - 1)
                {
                    const uint32_t page = w * 32 + __builtin_ctz(bits);
                    if (page < below) std::memcpy(M->arena + (size_t)page * PAGE, M->shadow + (size_t)page * PAGE, PAGE);
                }
                M->touched[w] = 0;
            }
            M->keyAt = j;
            CopyGlobalsTo(M->globalShadow, true);
            CopyEarlyTo(M->globalShadow + M->globalBytes, true);
            ResetWatch(to);
            freetype::clearCache();   // (after the watch starts again: its writes are the arena's since the keyframe)
            ++M->shapeStretch;
            double ms = RealMs() - started;
            if (j > from) ++M->aheads;
            M->backMs += ms;
            if (ms > M->maxBackMs) M->maxBackMs = ms;
            ++M->backs;
            return true;
        }

        // The chain about to be made by running the demo through (the player's pass as a demo opens): a keyframe every
        // `spacing` ticks, which thinning keeps if it can (0: as usual).
        void Prepare(uint32_t spacing)
        {
            if (M) M->spacing = spacing;
        }

        void KeyframeUse(size_t &bytes, size_t &budget)
        {
            bytes = M && Keyframes() ? M->keyBytes : 0;
            budget = M ? M->keyBudget : 0;
        }

        void DropAhead(const char *why)
        {
            if (!M || !Keyframes() || !M->keyCount) return;
            Lock lock;
            DropAheadNow(why);
        }

        void DropKeyframes()
        {
            if (!M) return;
            Lock lock;
            ReleaseAll();
            M->keyframesStopped = false;
        }

        // Going back to the position needs only the shadow (GoTo): the keyframes before it, and its own records (the way
        // back to the one before it), are of no use to a play that only ever comes back to where it is. They go; the
        // position's keyframe stays, as the first (the export's poll, RewindHindsight.cpp: a keyframe, FTL's save, back).
        void KeepOnlyPosition()
        {
            if (!M || !Keyframes() || !M->keyCount) return;
            Lock lock;
            DropAheadNow("only the position's kept");
            for (int i = 0; i < M->keyAt; ++i) Release(M->keys[i]);
            Keyframe kept = M->keys[M->keyAt];
            M->keyBytes -= KeyframeBytes(kept);
            FreeBlocks(kept.first);
            kept.first = kept.last = nullptr;
            kept.blocks = kept.count = 0;
            kept.bytes = 0;
            M->keys[0] = kept;
            M->keyCount = 1;
            M->keyAt = 0;
        }

        std::string KeyframeSummary()
        {
            if (!M || !Active() || M->keyframesOff) return "keyframes off";
            uint32_t widest = 0;
            for (int i = 1; i < M->keyCount; ++i) widest = std::max(widest, M->keys[i].tick - M->keys[i - 1].tick);
            char text[1280];
            std::snprintf(text, sizeof(text), "%d keyframes, %d of them ahead, %u ticks apart at most (%.0f MB; %u taken, %u of them in between, %.2f ms on average, at most %.1f, their %llu pages kept in %.1f%% of their size; %u merged, %u of them ahead; "
                          "%u restores, %u of them ahead, %.1f ms on average, at most %.1f; the play went on through %u kept keyframes, %u of them byte for byte, %u in a larger arena, %llu pages apart in all; those ahead dropped %u times)%s%s; "
                          "%u shapes' graphics kept, %u freed at restores and %u when keyframes went, %u C runtime blocks (%.1f MB); %s",
                          M->keyCount, M->keyCount ? M->keyCount - M->keyAt - 1 : 0, widest, M->keyBytes / 1048576.0, M->keyframesTaken, M->inserted,
                          M->keyframesTaken ? M->keyMs / M->keyframesTaken : 0.0, M->maxKeyMs, (unsigned long long)M->keyPagesTaken,
                          M->keyPagesTaken ? 100.0 * M->keyBytesTaken / ((double)M->keyPagesTaken * PAGE) : 0.0, M->keyframesMerged, M->mergedAhead,
                          M->backs, M->aheads, M->backs ? M->backMs / M->backs : 0.0, M->maxBackMs, M->movedOn, M->movedOnSame, M->movedOnLarger,
                          (unsigned long long)M->apartPages, M->aheadDropped,
                          M->keyframesStopped ? "; STOPPED, memory ran out" : "", M->arenaFull ? "; THE ARENA RAN FULL" : "",
                          M->primitivesKept, M->shapesFreedBack, M->shapesFreedEnd, M->crtKept, M->crtKeptBytes / 1048576.0,
                          MemoryReport().c_str());
            return text;
        }

        std::string Report() { return M && Active() ? MemoryReport() : std::string("no arena"); }

        // An image FTL unloads stays loaded while keyframes are kept (ResourceControl::UnloadImage below): a restore
        // brings back ResourceControl's entry for it, and the platform layer would have freed what the entry points to.
        // (The next load finds it loaded; a restore that forgets it leaves it to the end of the game.)
        bool KeepImage()
        {
            if (!M || !Keyframes() || !M->keyCount) return false;
            ++M->imagesKept;
            return true;
        }

        // A shape's graphics not freed (GL_DestroyPrimitive below) if a restore may bring the shape back: if it was
        // there at the position's keyframe, which the shadow holds (the same graphics at its place there: FTL's
        // GL_Primitive keeps their id, SHAPE_ID). One made since then is in no keyframe, nor will it be: its graphics go.
        // (Those of keyframes ahead were kept when the play they were taken in let their shapes go, if it did.)
        static void NoteShape(int32_t id, uint32_t at, uint32_t stretch);
        static const uint32_t SHAPE_SIZE = sizeof(GL_Primitive), SHAPE_ID = offsetof(GL_Primitive, id);   // (Win32: 0x28, 0x24)
        static_assert(SHAPE_SIZE <= sizeof(Machinery::shapeCopy) && sizeof(GL_Primitive::id) == 4, "FTL's GL_Primitive");

        bool KeepGraphics(const void *shape)
        {
            if (!M || !Keyframes() || !M->keyCount || !InArena(shape)) return false;
            const size_t at = (const uint8_t *)shape - M->arena;
            if (at + SHAPE_ID + 4 > M->keys[M->keyAt].top) return false;
            if (std::memcmp(M->shadow + at + SHAPE_ID, (const uint8_t *)shape + SHAPE_ID, 4) != 0) return false;
            ++M->primitivesKept;
            NoteShape(*(const int32_t *)((const uint8_t *)shape + SHAPE_ID), (uint32_t)at, 0);   // (freed once no keyframe is)
            return true;
        }

        // ---- The shapes' graphics no keyframe will bring back
        // FTL's shapes (GL_Primitive, in the arena) hold graphics of SIL's, outside it (an id, SHAPE_ID). A restore takes
        // the shapes made after its keyframe out of the arena, never their graphics; nor is a shape's freed while a
        // keyframe holds it (KeepGraphics). So every shape made while keyframes are kept is noted (ShapeMade, the
        // creators' hooks below), and its graphics freed when no keyframe can bring it back: at a restore, those made
        // since the position's keyframe (no keyframe holds them: those ahead are an earlier pass's, whose own shapes'
        // graphics are still there), and when the keyframes go, all that aren't in the game now. (Freed through FTL's
        // GL_DestroyPrimitive, of a copy that holds the id alone: Free leaves the copy be.)
        static const uint32_t SHAPES = 1 << 17;   // slots: 1.5 MB (three quarters may be used, half by live ones)
        static const int32_t SHAPE_GONE = -1;

        static uint32_t ShapeSlot(int32_t id) { return ((uint32_t)id * 2654435761u) & (SHAPES - 1); }

        static Machinery::Shape *FindShape(int32_t id)
        {
            if (!M->shapes || id <= 0) return nullptr;
            for (uint32_t i = ShapeSlot(id);; i = (i + 1) & (SHAPES - 1))
            {
                Machinery::Shape &s = M->shapes[i];
                if (s.id == id) return &s;
                if (s.id == 0) return nullptr;
            }
        }

        static void ForgetShape(int32_t id)
        {
            Machinery::Shape *s = FindShape(id);
            if (!s) return;
            s->id = SHAPE_GONE;
            --M->shapeLive;
        }

        // The slots again without the taken ones (they slow the search down).
        static void RehashShapes()
        {
            Machinery::Shape *old = (Machinery::Shape *)Pages(SHAPES * sizeof(Machinery::Shape));
            if (!old) return;
            std::memcpy(old, M->shapes, SHAPES * sizeof(Machinery::Shape));
            std::memset(M->shapes, 0, SHAPES * sizeof(Machinery::Shape));
            M->shapeLive = M->shapeUsed = 0;
            for (uint32_t i = 0; i < SHAPES; ++i)
            {
                if (old[i].id <= 0) continue;
                uint32_t j = ShapeSlot(old[i].id);
                while (M->shapes[j].id) j = (j + 1) & (SHAPES - 1);
                M->shapes[j] = old[i];
                ++M->shapeLive;
                ++M->shapeUsed;
            }
            FreePages(old, SHAPES * sizeof(Machinery::Shape));
        }

        static void NoteShape(int32_t id, uint32_t at, uint32_t stretch)
        {
            if (id <= 0 || M->shapesFull) return;
            if (Machinery::Shape *s = FindShape(id))
            {
                s->at = at;
                s->stretch = stretch;
                return;
            }
            if (!M->shapes)
            {
                M->shapes = (Machinery::Shape *)Pages(SHAPES * sizeof(Machinery::Shape));
                if (!M->shapes)
                {
                    M->shapesFull = true;
                    return;
                }
            }
            if (M->shapeUsed + 1 > SHAPES / 4 * 3) RehashShapes();
            if (M->shapeUsed + 1 > SHAPES / 4 * 3 || M->shapeLive + 1 > SHAPES / 2)
            {
                M->shapesFull = true;
                Log("Memory: %u shapes noted, no room for more: those made from now on keep their graphics after a restore", M->shapeLive);
                return;
            }
            uint32_t i = ShapeSlot(id);
            while (M->shapes[i].id > 0) i = (i + 1) & (SHAPES - 1);
            if (M->shapes[i].id == 0) ++M->shapeUsed;
            M->shapes[i] = {id, at, stretch};
            ++M->shapeLive;
        }

        // A shape's graphics freed, the shape itself gone already (or about to go with a restore).
        static void FreeGraphics(int32_t id)
        {
            std::memset(M->shapeCopy, 0, sizeof(M->shapeCopy));
            std::memcpy(M->shapeCopy + SHAPE_ID, &id, sizeof(id));
            CSurface::GL_DestroyPrimitive((GL_Primitive *)M->shapeCopy);   // (its hook forgets the id)
        }

        // At a restore (GoTo): the shapes made since the position's keyframe.
        static void FreeNewShapes()
        {
            if (!M->shapes || !M->shapeLive) return;
            for (uint32_t i = 0; i < SHAPES; ++i)
            {
                const Machinery::Shape s = M->shapes[i];
                if (s.id <= 0 || s.stretch != M->shapeStretch) continue;
                FreeGraphics(s.id);
                ++M->shapesFreedBack;
            }
        }

        static bool HeldBlock(const void *p, uint32_t held)
        {
            void **end = M->heldSorted + held;
            void **at = std::lower_bound(M->heldSorted, end, (void *)p);
            return at != end && *at == p;
        }

        // As the keyframes go (ReleaseAll): every shape noted that isn't in the game now. One in the game is a block in
        // use, not one the allocator holds back after a free, with the id still at its place; the game frees it later
        // as it does any (no keyframe keeps it then).
        static void FreeShapesLeft()
        {
            if (!M->shapes || M->exiting) return;
            const size_t committed = TheHeap()->committed - M->arena;
            uint32_t held = 0;
            if (!M->heldSorted) M->heldSorted = (void **)Pages(HELD * sizeof(void *));
            if (M->heldSorted)
            {
                held = TheHeap()->heldCount;
                std::memcpy(M->heldSorted, TheHeap()->held, held * sizeof(void *));
                std::sort(M->heldSorted, M->heldSorted + held);
            }
            for (uint32_t i = 0; i < SHAPES; ++i)
            {
                const Machinery::Shape s = M->shapes[i];
                if (s.id <= 0) continue;
                uint8_t *p = M->arena + s.at;
                bool live = s.at >= 8 && s.at + SHAPE_SIZE <= committed && std::memcmp(p + SHAPE_ID, &s.id, sizeof(s.id)) == 0 &&
                            (Owner(p)->head & CINUSE) && (M->heldSorted ? !HeldBlock(p, held) : true);
                if (live) continue;
                FreeGraphics(s.id);
                ++M->shapesFreedEnd;
            }
            std::memset(M->shapes, 0, SHAPES * sizeof(Machinery::Shape));
            M->shapeLive = M->shapeUsed = 0;
            M->shapesFull = false;
        }

        // ---- The game set aside
        // While the viewer has paused, the demo runs on ahead, unseen (Player), and the game comes back as it was. Not to the
        // pause's keyframe: what the viewer did since (a look, its windows, a tooltip under the mouse) would go. So the
        // game is kept as it stands, apart from the chain: a record for each page that differs from the position's
        // keyframe, as that keyframe's own would be. Back to it: to that keyframe, then its records.

        // The shapes made between its keyframe and it: they are in the game again (`back`), as made since the position's
        // keyframe; or they never will be, and their graphics go.
        static void AsideShapes(bool back)
        {
            for (uint32_t i = 0; M->shapes && i < SHAPES; ++i)
            {
                Machinery::Shape &s = M->shapes[i];
                if (s.id <= 0 || s.stretch != M->asideStretch) continue;
                if (back)
                {
                    s.stretch = M->shapeStretch;
                    continue;
                }
                FreeGraphics(s.id);
                ++M->shapesFreedBack;
            }
        }

        // The game as it is between two ticks, set aside, with the position's keyframe to go back to it through; false:
        // it isn't (no keyframe, no memory), and nothing changed.
        bool SetAside()
        {
            if (!Keyframes() || !M->keyCount || !M->globalShadow || M->asideOn) return false;
            Lock lock;
            // (The text cache's texts would be freed before the game is back here, GoTo: its entries go now.)
            for (int i = 0; i < 3; ++i) freetype::ageCache();
            freetype::clearCache();
            const size_t before = M->keys[M->keyAt].top, committed = TheHeap()->committed - M->arena;
            Keyframe k = {};
            k.tick = M->keys[M->keyAt].tick;
            k.top = committed;
            bool ok = true;
            // (The watch starts afresh as the pages are asked for: they are noted as apart again, for the next to ask.)
            const size_t n = Unsynced(committed);
            for (size_t i = 0; i < n; ++i)
            {
                const size_t at = (uint8_t *)M->dirty[i] - M->arena;
                Mark(M->apart, (uint32_t)(at / PAGE));
                if (ok && at < before && Encode((uint32_t)(at / PAGE), M->arena + at, M->shadow + at, M->record)) ok = Put(k, M->record);
            }
            for (size_t at = before; ok && at < committed; at += PAGE)
            {
                if (Encode((uint32_t)(at / PAGE), M->arena + at, M->zeros, M->record)) ok = Put(k, M->record);
            }
            CopyGlobalsTo(M->globalNow, false);
            CopyEarlyTo(M->globalNow + M->globalBytes, false);
            for (uint32_t p = 0; ok && p < M->globalPages; ++p)
            {
                const size_t at = (size_t)p * PAGE;
                if (Encode(GLOBAL_PAGES + p, M->globalNow + at, M->globalShadow + at, M->record)) ok = Put(k, M->record);
            }
            if (!ok)
            {
                FreeBlocks(k.first);
                Log("Memory: no memory to set the game aside at tick %u (%s)", k.tick, MemoryReport().c_str());
                return false;
            }
            M->aside = k;
            M->asideOn = true;
            M->asideStretch = M->shapeStretch;
            ++M->shapeStretch;   // (the next restore frees the shapes of the stretch under way: not these)
            return true;
        }

        // The game never left (no way ahead): on as it is.
        void DropAside()
        {
            if (!M || !M->asideOn) return;
            Lock lock;
            AsideShapes(true);
            AsideGone();
        }

        // Back to the game set aside. 2: it is as it was, byte for byte; 1: only as at its keyframe (memory is short);
        // 0: there is no way back (the keyframes went).
        int BackFromAside()
        {
            if (!M || !M->asideOn) return 0;
            const uint32_t tick = M->aside.tick;
            const bool there = GoTo(tick) && M->keys[M->keyAt].tick == tick;
            Lock lock;
            if (!there)
            {
                AsideShapes(false);
                AsideGone();
                return 0;
            }
            const size_t base = M->keys[M->keyAt].top, top = M->aside.top;
            size_t committed = TheHeap()->committed - M->arena;
            // (The restore's end wrote to the arena again, the text cache forgotten: its pages as the keyframe's once more.)
            const size_t n = Unsynced(committed);
            for (size_t i = 0; i < n; ++i)
            {
                const size_t at = (uint8_t *)M->dirty[i] - M->arena;
                if (at < base) std::memcpy(M->arena + at, M->shadow + at, PAGE);
            }
            ShrinkArena(base, committed);
            if (top > base && !CommitPages(M->arena + base, top - base))
            {
                Log("Memory: no memory to bring back the game set aside at tick %u: as at its keyframe (%s)", tick, MemoryReport().c_str());
                freetype::clearCache();
                AsideShapes(false);
                AsideGone();
                return 1;
            }
            std::memcpy(M->globalNow, M->globalShadow, (size_t)M->globalPages * PAGE);
            Records records(M->aside);
            for (const uint8_t *record = records.Next(); record; record = records.Next())
            {
                const uint32_t page = Word(record);
                Apply(record, page >= GLOBAL_PAGES ? M->globalNow + (size_t)(page - GLOBAL_PAGES) * PAGE : M->arena + (size_t)page * PAGE);
            }
            CopyGlobalsTo(M->globalNow, true);
            CopyEarlyTo(M->globalNow + M->globalBytes, true);
            AsideShapes(true);
            AsideGone();
            return 2;
        }

        void ShapeMade(const void *shape)
        {
            if (!M || !shape || !Keyframes() || !M->keyCount || !InArena(shape) || CurrentThread() != M->mainThread) return;
            const uint8_t *p = (const uint8_t *)shape;
            NoteShape(*(const int32_t *)(p + SHAPE_ID), (uint32_t)(p - M->arena), M->shapeStretch);
        }

        void ShapeGone(const void *shape)
        {
            if (!M || !M->shapes || !shape) return;
            ForgetShape(*(const int32_t *)((const uint8_t *)shape + SHAPE_ID));
        }

        // ---- The log
        bool Active() { return M && M->arena && M->reserved; }

        size_t InUseBytes() { return Active() ? (size_t)TheHeap()->inUse : 0; }

        size_t BlockBytes(const void *p)
        {
            if (!Active() || !InArena(p)) return 0;
            return Size(Owner((void *)p)) - 8;
        }

        void Exit(int code)
        {
            if (!Active()) return;
            M->exiting = true;
#ifdef _WIN32
            if (!M->wentBack) return;
            Log("Memory: the game ends here (exit code %d): a restore took its memory back, so the exit list can't run", code);
            std::fflush(nullptr);
            TerminateProcess(GetCurrentProcess(), (UINT)code);
#else
            (void)code;
#endif
        }

        void AddGameRange(void *begin, size_t bytes, const char *what)
        {
            if (!Active()) return;
            Lock lock;
            for (int i = 0; i < M->globalCount; ++i)
            {
                if (M->globals[i].begin == (uint8_t *)begin) return;   // (listed already)
            }
            bool taken = M->globalShadow != nullptr;   // (snapshots were taken: their copies have their size)
            if (taken || M->globalCount >= 32)
            {
                Log("Memory: %s (%zu bytes at %p) NOT in the snapshots: %s", what, bytes, begin,
                    M->globalCount >= 32 ? "no room for another range" : "snapshots were taken already");
                return;
            }
            M->globals[M->globalCount++] = Range{(uint8_t *)begin, (uint8_t *)begin + bytes};
            M->globalBytes += bytes;
            Log("Memory: %s (%zu bytes at %p) in the snapshots too", what, bytes, begin);
        }

#ifdef REWIND_LAZY_IMAGES
        void LeaveOut(void *begin, size_t bytes, const char *what)
        {
            if (!Active()) return;
            Lock lock;
            bool taken = M->globalShadow != nullptr;
            if (taken)
            {
                Log("Memory: %s (%zu bytes at %p) NOT left out of the snapshots: snapshots were taken already", what, bytes, begin);
                return;
            }
            uint8_t *b = (uint8_t *)begin, *e = b + bytes;
            size_t cut = 0;
            for (int i = 0; i < M->globalCount; ++i)
            {
                Range r = M->globals[i];
                if (e <= r.begin || b >= r.end) continue;
                const bool before = r.begin < b, after = e < r.end;
                if (before && after && M->globalCount >= 32)
                {
                    Log("Memory: %s (%zu bytes at %p) NOT left out of the snapshots: no room for another range", what, bytes, begin);
                    return;
                }
                const size_t inside = (size_t)(std::min(e, r.end) - std::max(b, r.begin));
                cut += inside;
                M->globalBytes -= inside;
                if (before && after)
                {
                    // (Split in two: the part after goes in as a range of its own, after the others.)
                    M->globals[i].end = b;
                    M->globals[M->globalCount++] = Range{e, r.end};
                }
                else if (before) M->globals[i].end = b;
                else if (after) M->globals[i].begin = e;
                else
                {
                    M->globals[i--] = M->globals[--M->globalCount];   // (all of it: the last range takes its place)
                }
            }
            ++M->leftOut;
            M->leftOutBytes += cut;
            Log("Memory: %s (%zu bytes at %p) left out of the snapshots (%zu bytes of their ranges)", what, bytes, begin, cut);
        }

        void OutsideArena::Begin()
        {
            if (M) ++M->outside;
        }

        void OutsideArena::End()
        {
            if (M) --M->outside;
        }

        uint64_t OutsideAllocations() { return M ? M->outsideAllocations : 0; }

#endif

        void LogStart()
        {
#ifdef _WIN32
            Log("Memory: FTL: Rewind (dbghelp.dll, for FTL %s) loaded %s", REWIND_FTL_VERSION,
                g_withTheGame ? "with the game, before FTL's start-up code" : "after FTL's start-up code");
#else
            Log("Memory: FTLRewind.so preloaded, before FTL's start-up code");
#endif
            if (g_zeroNote[0]) Log("Memory: allocations zero-filled (%s)", g_zeroNote);
            if (!M) return;
            Log("Memory: %s", M->note);
            if (!Active()) return;
#ifndef _WIN32
            ShipInfo *shipInfo = Global_ShipObject_ShipInfoList ? *Global_ShipObject_ShipInfoList : nullptr;
            Log("Memory: FTL's ShipInfo array at %p is %s the arena", (void *)shipInfo, InArena(shipInfo) ? "in" : "NOT in");
#else
            // What the C runtime's heap held when we arrived: everything allocated before dbghelp.dll loaded.
            HANDLE heap = (HANDLE)((intptr_t(__cdecl *)())GetProcAddress(GetModuleHandleA("msvcrt.dll"), "_get_heap_handle"))();
            PROCESS_HEAP_ENTRY entry = {};
            size_t blocks = 0, bytes = 0;
            if (HeapLock(heap))
            {
                while (HeapWalk(heap, &entry))
                {
                    if (!(entry.wFlags & PROCESS_HEAP_ENTRY_BUSY)) continue;
                    ++blocks;
                    bytes += entry.cbData;
                }
                HeapUnlock(heap);
            }
            ShipInfo *shipInfo = Global_ShipObject_ShipInfoList ? *Global_ShipObject_ShipInfoList : nullptr;
            Log("Memory: the C runtime's heap holds %u blocks (%.1f MB); FTL's ShipInfo array at %p is %s the arena",
                (unsigned)blocks, bytes / 1048576.0, (void *)shipInfo, InArena(shipInfo) ? "in" : "NOT in");
#endif
        }

    }
}

// A shape's graphics (SIL's, outside the arena) aren't freed if a keyframe holds the shape: a restore would bring it
// back (FTL's GL_Primitive, in the arena), and drawing it would draw what is freed. The shape itself goes as
// GL_DestroyPrimitive frees it; the graphics kept stay until the game ends (Memory::KeepGraphics: few, those of the
// shapes there at a keyframe that went while a demo was watched).
HOOK_METHOD_PRIORITY(ResourceControl, UnloadImage, -9000, (const std::string &name) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::UnloadImage -> Begin (RewindMemory.cpp)\n")
    if (Rewind::Memory::KeepImage()) return;
#ifdef REWIND_LAZY_IMAGES
    Rewind::Memory::OutsideArena outside;   // (the image table, outside the arena: RewindImages.cpp)
#endif
    super(name);
}

HOOK_STATIC_PRIORITY(CSurface, GL_DestroyPrimitive, -9000, (GL_Primitive *primitive) -> void)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_DestroyPrimitive -> Begin (RewindMemory.cpp)\n")
    if (primitive && Rewind::Memory::KeepGraphics(primitive))
    {
        operator delete(primitive);
        return;
    }
    Rewind::Memory::ShapeGone(primitive);
    super(primitive);
}

// Every shape FTL makes, noted while keyframes are kept (Memory::ShapeMade): its graphics are freed once no keyframe
// can bring it back.
static GL_Primitive *Made(GL_Primitive *shape)
{
    Rewind::Memory::ShapeMade(shape);
    return shape;
}

HOOK_STATIC_PRIORITY(CSurface, GL_CreateRectPrimitive, -9000, (float x, float y, float w, float h, GL_Color color) -> GL_Primitive *)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_CreateRectPrimitive -> Begin (RewindMemory.cpp)\n")
    return Made(super(x, y, w, h, color));
}

HOOK_STATIC_PRIORITY(CSurface, GL_CreateMultiRectPrimitive, -9000, (std::vector<Globals::Rect> &vec, GL_Color color) -> GL_Primitive *)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_CreateMultiRectPrimitive -> Begin (RewindMemory.cpp)\n")
    return Made(super(vec, color));
}

HOOK_STATIC_PRIORITY(CSurface, GL_CreateRectOutlinePrimitive, -9000, (int x, int y, int w, int h, GL_Color color, float lineWidth) -> GL_Primitive *)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_CreateRectOutlinePrimitive -> Begin (RewindMemory.cpp)\n")
    return Made(super(x, y, w, h, color, lineWidth));
}

HOOK_STATIC_PRIORITY(CSurface, GL_CreateMultiLinePrimitive, -9000, (std::vector<GL_Line> &vec, GL_Color color, float thickness) -> GL_Primitive *)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_CreateMultiLinePrimitive -> Begin (RewindMemory.cpp)\n")
    return Made(super(vec, color, thickness));
}

HOOK_STATIC_PRIORITY(CSurface, GL_CreateTrianglePrimitive, -9000, (Point p1, Point p2, Point p3, GL_Color color) -> GL_Primitive *)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_CreateTrianglePrimitive -> Begin (RewindMemory.cpp)\n")
    return Made(super(p1, p2, p3, color));
}

HOOK_STATIC_PRIORITY(CSurface, GL_CreateMultiTrianglePrimitive, -9000, (std::vector<Pointf> *points, GL_Color color) -> GL_Primitive *)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_CreateMultiTrianglePrimitive -> Begin (RewindMemory.cpp)\n")
    return Made(super(points, color));
}

HOOK_STATIC_PRIORITY(CSurface, GL_CreateCirclePrimitive, -9000, (int x, int y, float radius, GL_Color color) -> GL_Primitive *)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_CreateCirclePrimitive -> Begin (RewindMemory.cpp)\n")
    return Made(super(x, y, radius, color));
}

HOOK_STATIC_PRIORITY(CSurface, GL_CreatePiePartialPrimitive, -9000,
                     (int x, int y, float radius, float deg1, float deg2, float thickness, GL_Color color) -> GL_Primitive *)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_CreatePiePartialPrimitive -> Begin (RewindMemory.cpp)\n")
    return Made(super(x, y, radius, deg1, deg2, thickness, color));
}

HOOK_STATIC_PRIORITY(CSurface, GL_CreateImagePrimitive, -9000,
                     (GL_Texture *tex, float x, float y, float size_x, float size_y, float rotate, GL_Color color) -> GL_Primitive *)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_CreateImagePrimitive -> Begin (RewindMemory.cpp)\n")
    return Made(super(tex, x, y, size_x, size_y, rotate, color));
}

HOOK_STATIC_PRIORITY(CSurface, GL_CreateMultiImagePrimitive, -9000, (GL_Texture *tex, std::vector<GL_TexVertex> *vec, GL_Color color) -> GL_Primitive *)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_CreateMultiImagePrimitive -> Begin (RewindMemory.cpp)\n")
    return Made(super(tex, vec, color));
}

HOOK_STATIC_PRIORITY(CSurface, GL_CreateMultiImageColorPrimitive, -9000, (GL_Texture *tex, std::vector<GL_ColorTexVertex> *vertices) -> GL_Primitive *)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_CreateMultiImageColorPrimitive -> Begin (RewindMemory.cpp)\n")
    return Made(super(tex, vertices));
}

HOOK_STATIC_PRIORITY(CSurface, GL_CreateImagePartialPrimitive, -9000,
                     (GL_Texture *tex, float x, float y, float size_x, float size_y, float start_x, float end_x, float start_y,
                      float end_y, float alpha, GL_Color color, bool mirror) -> GL_Primitive *)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_CreateImagePartialPrimitive -> Begin (RewindMemory.cpp)\n")
    return Made(super(tex, x, y, size_x, size_y, start_x, end_x, start_y, end_y, alpha, color, mirror));
}

#ifdef FTL_1_6_22
HOOK_STATIC_PRIORITY(CSurface, GL_CreatePixelImagePrimitive, -9000,
                     (GL_Texture *tex, float x, float y, float size_x, float size_y, float rotate, GL_Color color, bool unk,
                      bool unk2) -> GL_Primitive *)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_CreatePixelImagePrimitive -> Begin (RewindMemory.cpp)\n")
    return Made(super(tex, x, y, size_x, size_y, rotate, color, unk, unk2));
}
#else
HOOK_STATIC_PRIORITY(CSurface, GL_CreatePixelImagePrimitive, -9000,
                     (GL_Texture *tex, float x, float y, float size_x, float size_y, float rotate, GL_Color color, bool unk) -> GL_Primitive *)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CSurface::GL_CreatePixelImagePrimitive -> Begin (RewindMemory.cpp)\n")
    return Made(super(tex, x, y, size_x, size_y, rotate, color, unk));
}
#endif
