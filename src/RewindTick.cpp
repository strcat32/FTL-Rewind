#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

// The fixed tick. Vanilla FTL advances its world by each frame's measured time, so the simulation differs with the
// frame rate. Here every CApp::OnLoop is one tick of exactly 1/60 s (FTL's SpeedFactor 16/60), and ticks are paced to
// real time: none, one or several per drawn frame. Drawing is kept from changing the game's random numbers.
namespace Rewind
{
    namespace Tick
    {
        static const double TICK_MS = 1000.0 / RATE;
        static const int MAX_CATCH_UP = 8;           // ticks after one slow frame; beyond that the game falls behind
        static const double FAST_BUDGET_MS = 30.0;   // a fast frame's time for ticks
        // A seek's frame (Player::SeekScreen: its box redrawn ten times a second): more of it for ticks, less for the
        // frame itself (the platform's own loop, and the swap, which waits for the screen where vsync is on).
        static double SeekBudgetMs()
        {
            static double ms = -1.0;
            if (ms < 0.0)
            {
                std::string value = Config("seek_frame_ms");
                ms = value.empty() ? 90.0 : std::max(10.0, std::atof(value.c_str()));
            }
            return ms;
        }

        static int g_fixed = -1;
        static uint32_t g_count = 0;
        static bool g_inTick = false;
        static bool g_inRender = false;
        static bool g_fast = false;
        static bool g_headless = false;
        static int g_frameCap = 0;
        static int g_drawEvery = 0;
        static bool g_renderIsolation = true;
        static double g_lastFrameMs = -1.0;
        static double g_accumulated = 0.0;           // real time not yet run as ticks, in [-TICK_MS/2, TICK_MS/2)
        static double g_rate = 1.0;                  // game time per real time (watching a demo: its speed, 0 paused)
        static bool g_slowed = false;                // the rate lowered during this frame's ticks: the rest not run
        static int g_steps = 0;                      // single ticks asked for while paused
        static int g_frameSteps = 0;                 // of those, this frame's
        static double g_lastRenderEndMs = -1.0;
        static unsigned int g_skippedRenders = 0;
        static double g_lastSeekFrameMs = -1e9;

        // The floating point state the game's logic runs with, the same on every computer: FTL's own. Its WinMain sets
        // it through SIL's fpu_configure: rounding to nearest, all exceptions masked, flush-to-zero and
        // denormals-are-zero (MXCSR 9fc0). Anything that changes it later (a driver, a library) is undone each tick.
        static const unsigned int MXCSR = 0x9FC0;
        static const unsigned int MXCSR_CONTROL = 0xFFC0;    // without the sticky exception flags
        static const unsigned short FPU_CONTROL = 0x037F;    // x87: extended precision, exceptions masked
        static int g_fpuRestored = 0;

        bool Fixed()
        {
            if (g_fixed < 0) g_fixed = Config("tick") == "vanilla" ? 0 : 1;
            return g_fixed == 1;
        }

        uint32_t Count() { return g_count; }

        Keep Kept()
        {
            return Keep{g_fast, g_headless, g_renderIsolation, g_inRender, g_frameCap, g_drawEvery, g_steps, g_frameSteps,
                        g_lastFrameMs, g_accumulated, g_rate, g_lastRenderEndMs, g_skippedRenders};
        }

        void PutBack(const Keep &k)
        {
            g_fast = k.fast;
            g_headless = k.headless;
            g_renderIsolation = k.renderIsolation;
            g_inRender = k.inRender;
            g_frameCap = k.frameCap;
            g_drawEvery = k.drawEvery;
            g_steps = k.steps;
            g_frameSteps = k.frameSteps;
            g_lastFrameMs = k.lastFrameMs;
            g_accumulated = k.accumulated;
            g_rate = k.rate;
            g_lastRenderEndMs = k.lastRenderEndMs;
            g_skippedRenders = k.skippedRenders;
        }

        void SetRate(double rate)
        {
            // (Lowered after a tick, a fast forward's end: the frame's other ticks, due at the higher rate, not run.)
            if (rate > 0.0 && rate < g_rate) g_slowed = true;
            g_rate = rate;
            if (rate == 0.0) g_accumulated = 0.0;
        }

        void Step() { ++g_steps; }
        bool InTick() { return g_inTick; }
        bool InRender() { return g_inRender; }
        bool Fast() { return g_fast; }
        void SetHeadless(bool on) { g_headless = on; }

        void SetFast(bool on)
        {
            g_fast = on;
            g_lastFrameMs = -1.0;
            g_accumulated = 0.0;
        }

        // Ticks due this frame in real time. Rounding (not flooring) keeps the ticks' phase in the middle of a frame:
        // at 60 frames a second, jitter of up to 8 ms still gives exactly one tick per frame. The remainder carries
        // over, so the long-run rate is exactly 60 a second.
        static int TicksDue(double now)
        {
            if (g_lastFrameMs < 0.0)
            {
                // (The first frame after a seek or a fast stretch: one tick; paused, none, or a seek that lands paused
                // would show the tick after the one asked for, and a step of a frame back would land where it began.)
                g_lastFrameMs = now;
                return g_rate > 0.0 ? 1 : 0;
            }
            g_accumulated += (now - g_lastFrameMs) * g_rate;
            g_lastFrameMs = now;
            int due = (int)std::floor(g_accumulated / TICK_MS + 0.5);
            g_accumulated -= due * TICK_MS;
            int catchUp = (int)(MAX_CATCH_UP * (g_rate > 1.0 ? g_rate : 1.0));
            if (due > catchUp)
            {
                due = catchUp;
                g_accumulated = 0.0;
            }
            due += g_steps;
            g_frameSteps = g_steps;
            g_steps = 0;
            return due;
        }

        // (Inline assembly rather than _mm_getcsr: that needs SSE switched on for the whole file.)
        static unsigned short FpuControl()
        {
            unsigned short control = 0;
#if defined(__GNUC__) && (defined(__i386__) || defined(__x86_64__))
            __asm__ __volatile__("fnstcw %0" : "=m"(control));
#endif
            return control;
        }

        static void SetFpuControl(unsigned short control)
        {
#if defined(__GNUC__) && (defined(__i386__) || defined(__x86_64__))
            __asm__ __volatile__("fldcw %0" : : "m"(control));
#endif
        }

        static unsigned int GetMxcsr()
        {
            unsigned int mxcsr = 0;
#if defined(__GNUC__) && (defined(__i386__) || defined(__x86_64__))
            __asm__ __volatile__("stmxcsr %0" : "=m"(mxcsr));
#endif
            return mxcsr;
        }

        static void SetMxcsr(unsigned int mxcsr)
        {
#if defined(__GNUC__) && (defined(__i386__) || defined(__x86_64__))
            __asm__ __volatile__("ldmxcsr %0" : : "m"(mxcsr));
#endif
        }

        void EnforceFpu()
        {
            unsigned int mxcsr = GetMxcsr();
            unsigned short control = FpuControl();
            if ((mxcsr & MXCSR_CONTROL) == MXCSR && control == FPU_CONTROL) return;
            if (++g_fpuRestored <= 5)
            {
                Log("Tick %u: floating point state was MXCSR %08x, x87 control word %04x; set to %08x, %04x", g_count,
                    mxcsr, control, MXCSR, FPU_CONTROL);
            }
            SetMxcsr(MXCSR);
            SetFpuControl(FPU_CONTROL);
        }

        static void BeginTick()
        {
            EnforceFpu();
        }

        // A watched demo paused, its player looking around (Player::Look): the game's loop once a frame, paused FTL's
        // way, for what its screens and tooltips do meanwhile (the tooltips' delay, the screens' hover): no tick of
        // the demo's, nothing of its input. The look's keyframe undoes it all before the demo goes on. FTL's pause is
        // on for the loop only: drawn, the game shows its own (PAUSED only where the recorded game was paused).
        template <class F> static void LookLoop(F tick)
        {
            CApp *app = G_->GetCApp();
            if (!app || app->menu.bOpen || !app->gui) return;
            bool paused = app->gui->bPaused;
            app->gui->bPaused = true;
            BeginTick();
            g_inTick = true;
            tick();
            Player::LookHover();   // (while the ship jumps: the loop stopped before the windows' hover)
            g_inTick = false;
            if (app->gui) app->gui->bPaused = paused;
        }

        // Runs the frame's ticks; `tick` is one CApp::OnLoop.
        template <class F> static void RunFrame(F tick)
        {
            Player::HeldKeys();   // (a step on or back while Left or Right is held: a seek, which this frame begins)
            double frameStart = RealMs();
            bool fastFrame = g_fast;   // (a fast frame ends by its budget, even if fast mode ends during it)
            int due = fastFrame ? (g_drawEvery > 0 ? g_drawEvery : INT_MAX) : TicksDue(frameStart);
            int ran = 0;
            double budget = fastFrame && Player::SeekScreen() ? SeekBudgetMs() : FAST_BUDGET_MS;
            g_slowed = false;
            while (ran < due)
            {
                // The game is closing (its window closed, Save and Quit): no tick after that. FTL has saved the run, or
                // saves it after the frame: a recording ends with the last tick before the save, and its playback, which
                // goes to the main menu there, runs the same ticks.
                CApp *app = G_->GetCApp();
                if (app && !app->Running) break;
                // A frozen idle stretch in a seek (Input's FREEZE): its ticks at once, up to the next event or the seek's
                // target. Nothing would run in them, the game's loop or Rewind's own (no hashes, markers or keyframes
                // inside an idle stretch): an idle hour is gone through in no time.
                if (fastFrame && Input::Frozen())
                {
                    uint32_t until = std::min(Input::NextEventTick(), Player::SeekingTo()), now = Input::RunTick();
                    if (until != Input::NO_ACTION && until > now + 1) g_count += until - now - 1;
                }
                BeginTick();
                if (g_count == 0) CarryOver::Capture();   // start-up is over
                if (!Player::BeforeTick())
                {
                    // (A seek back or ahead to a keyframe at its own tick: its state is the target's, before the tick.
                    // The seek lands there, and no tick runs in this frame.)
                    Player::AfterTick();
                    break;
                }
                Input::BeforeTick();
                g_inTick = true;
                // (A frozen idle stretch, Input's FREEZE: the tick counts, the game's loop stands still.)
                if (!Input::Frozen())
                {
                    tick();
                    RenderLogic::AfterTick();
                    UiLogic::AfterTick();
                }
                g_inTick = false;
                ++g_count;
                ++ran;
                Index::AfterTick();
                Input::AfterTick();
                Recorder::AfterTick();
                Player::AfterTick();
                Verify::AfterTick();
                // Paused during this frame (a watched demo): no tick after this one, but the single steps.
                if (!fastFrame && g_rate == 0.0 && ran >= g_frameSteps) break;
                if (!fastFrame && g_slowed) break;   // (slowed down: the next frame's ticks at the new rate)
                bool budgetSpent = g_drawEvery == 0 && RealMs() - frameStart >= budget;
                if (fastFrame && (!g_fast || budgetSpent || Input::PlaybackEnded())) break;
            }
            if (ran == 0)
            {
                Player::PausedFrame();
                if (Player::Looking()) LookLoop(tick);
            }
        }

        static void WaitForFrameCap()
        {
            if (g_frameCap <= 0) return;
            double frameMs = 1000.0 / g_frameCap;
            double now = RealMs();
            if (g_lastRenderEndMs >= 0.0)
            {
                double until = g_lastRenderEndMs + frameMs;
                while (now < until)
                {
#ifdef _WIN32
                    if (until - now > 1.5) Sleep(1);
#endif
                    now = RealMs();
                }
            }
            g_lastRenderEndMs = now;
        }

        // Drawing; `draw` is CApp::OnRender. It can't change the game's random numbers: their state is put back after.
        template <class F> static void Render(F draw)
        {
            // (A new run's start saved and loaded again for its demo: those ticks aren't drawn, the window keeps the
            // game as it was.)
            if (Recorder::Reloading() || Input::Reloading()) return;
            // While running fast without drawing, a frame is still drawn now and then, so the window stays alive: one
            // in 30; while a watched demo seeks, ten a second (the seek's box, not the game: Player::SeekScreen).
            if (g_fast && g_headless && g_drawEvery == 0)
            {
                if (Player::SeekScreen())
                {
                    if (RealMs() - g_lastSeekFrameMs < 100.0) return;
                    g_lastSeekFrameMs = RealMs();
                }
                else if ((++g_skippedRenders % 30) != 0) return;
            }
            Random::State saved = Random::Get();
            UiLogic::BeforeDraw();
            g_inRender = true;
            draw();
            g_inRender = false;
            UiLogic::AfterDraw();
            if (g_renderIsolation) Random::Set(saved);
            WaitForFrameCap();
        }
    }
}

HOOK_METHOD_PRIORITY(CApp, OnLoop, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnLoop -> Begin (RewindTick.cpp)\n")
    if (!Rewind::Tick::Fixed())
    {
        super();
        return;
    }
    Rewind::Tick::RunFrame([this]() { super(); });
}

// After FTL's own timing: the step is always one tick's.
HOOK_METHOD_PRIORITY(CFPS, OnLoop, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CFPS::OnLoop -> Begin (RewindTick.cpp)\n")
    super();
    if (Rewind::Tick::Fixed()) SpeedFactor = Rewind::Tick::SPEED_FACTOR;
}

HOOK_METHOD_PRIORITY(CApp, OnRender, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnRender -> Begin (RewindTick.cpp)\n")
    if (!Rewind::Tick::Fixed())
    {
        super();
        return;
    }
    Rewind::Tick::Render([this]() { super(); });
}
