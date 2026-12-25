#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif

// The fixed tick. Vanilla FTL advances its world by each frame's measured time, so the simulation differs with the
// frame rate. Here every CApp::OnLoop is one tick of exactly 1/60 s (FTL's SpeedFactor 16/60), and ticks are paced to
// real time: none, one or several per drawn frame. Drawing is kept from changing the game's random numbers, and keeps
// vanilla's time per frame for what it moves itself (RealStep).
namespace Rewind
{
    namespace Tick
    {
        static const double TICK_MS = 1000.0 / RATE;
        static const int MAX_CATCH_UP = 8;           // ticks after one slow frame; beyond that the game falls behind
        static const double FAST_BUDGET_MS = 30.0;   // a fast frame's time for ticks
        // ... and a frame's above normal speed (the speed keys, a watched demo's speeds) on a computer too slow for all the
        // ticks such a speed asks for: three times what the frame before took besides its ticks (drawing), so the game has
        // most of the time and is still drawn often. Without an end each frame that took too long owed the next one more
        // ticks, which then took longer still, up to 256 at 32x, and the game was drawn a few times a second.
        static double QuickBudgetMs(double drawing)
        {
            return std::max(25.0, std::min(3.0 * drawing, 100.0));
        }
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
        static double g_lastSleepMs = 0.0;           // ... by a clock the computer's sleep doesn't stop (SleepMs)
        static double g_ticksEndMs = 0.0;            // when the last frame's ticks were done (its drawing comes after)
        static double g_accumulated = 0.0;           // real time not yet run as ticks, in [-TICK_MS/2, TICK_MS/2)
        static double g_rate = 1.0;                  // game time per real time (watching a demo: its speed, 0 paused)

        // Text sizes while a seek's ticks run unseen. FTL's logic measures the same few texts tick after tick (the
        // equipment boxes' places: Equipment::SetPosition, about 9% of a seek's time): a size once measured is
        // remembered for as long as the game stays fast and unseen, and forgotten after (the fonts and the language can
        // only change in between). The size depends on nothing but the font, the place, the width and the text; the
        // table is Rewind's own memory, outside the game's (a restore leaves it alone).
        struct Measured
        {
            bool used = false;
            uint32_t hash = 0;
            int font = 0, length = 0;
            float x = 0.f, y = 0.f;
            std::string text;
            Pointf size;
        };
        static const uint32_t MEASURED = 1024;       // places (one text each: a newer one takes an older one's)
        static const size_t MEASURED_TEXT = 512;     // longer texts are measured every time
        static Measured *g_measured = nullptr;
        static bool g_measuredAny = false;
        static uint32_t g_measureAsked = 0, g_measureKnown = 0;

        static void ForgetSizes()
        {
            if (!g_measuredAny) return;
            for (uint32_t i = 0; i < MEASURED; ++i)
            {
                g_measured[i].used = false;
                g_measured[i].text.clear();
            }
            g_measuredAny = false;
            g_measureAsked = g_measureKnown = 0;
        }

        bool Unseen() { return g_fast && g_headless && g_fixed > 0; }

        // While the ticks run fast and unseen. (Any other time forgets them: every drawn frame measures texts, so
        // none outlives a frame in which the language or a font could change.)
        bool RememberSizes()
        {
            if (Unseen()) return true;
            ForgetSizes();
            return false;
        }

        void ForgetTextSizes() { ForgetSizes(); }

        // The size remembered for this text (true), or the place to remember it in (false; nullptr: not this one).
        bool SizeKnown(int font, float x, float y, int length, const std::string &text, Pointf &size, void *&place)
        {
            place = nullptr;
            if (text.size() > MEASURED_TEXT) return false;
            if (!g_measured) g_measured = new Measured[MEASURED];
            uint32_t hash = 2166136261u;
            auto add = [&hash](const void *data, size_t n) {
                const unsigned char *p = (const unsigned char *)data;
                for (size_t i = 0; i < n; ++i) hash = (hash ^ p[i]) * 16777619u;
            };
            add(&font, sizeof font);
            add(&x, sizeof x);
            add(&y, sizeof y);
            add(&length, sizeof length);
            add(text.data(), text.size());
            Measured &m = g_measured[hash % MEASURED];
            ++g_measureAsked;
            if (m.used && m.hash == hash && m.font == font && m.length == length && std::memcmp(&m.x, &x, sizeof x) == 0 &&
                std::memcmp(&m.y, &y, sizeof y) == 0 && m.text == text)
            {
                ++g_measureKnown;
                size = m.size;
                return true;
            }
            m.used = false;
            m.hash = hash;
            m.font = font;
            m.length = length;
            m.x = x;
            m.y = y;
            m.text = text;
            place = &m;
            return false;
        }

        void SizeMeasured(void *place, const Pointf &size)
        {
            Measured *m = (Measured *)place;
            m->size = size;
            m->used = true;
            g_measuredAny = true;
        }
        static bool g_slowed = false;                // the rate lowered during this frame's ticks: the rest not run
        static int g_steps = 0;                      // single ticks asked for while paused
        static int g_frameSteps = 0;                 // of those, this frame's
        static double g_lastRenderEndMs = -1.0;
        static unsigned int g_skippedRenders = 0;
        static double g_lastSeekFrameMs = -1e9;
        static double g_lastDrawMs = -1.0;           // real time of the last draw (its step: RealStep)
        static double g_lastLookMs = -1.0;           // of the last paused look's loop
        static bool g_inLook = false;                // inside a paused look's loop
        static bool g_hoverSinceDraw = false;        // a hover began in a tick since the last draw (NoteHover)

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
        void Pass(uint32_t ticks) { g_count += ticks; }

        Keep Kept()
        {
            return Keep{g_fast, g_headless, g_renderIsolation, g_inRender, g_hoverSinceDraw, g_frameCap, g_drawEvery,
                        g_steps, g_frameSteps, g_lastFrameMs, g_accumulated, g_rate, g_lastRenderEndMs, g_lastDrawMs,
                        g_lastLookMs, g_skippedRenders};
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
            g_hoverSinceDraw = k.hoverSinceDraw;
            g_lastDrawMs = k.lastDrawMs;
            g_lastLookMs = k.lastLookMs;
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
        void SetHeadless(bool on)
        {
            g_headless = on;
            if (!on) ForgetSizes();
        }

        void SetFast(bool on)
        {
            g_fast = on;
            if (!on) ForgetSizes();
            g_lastFrameMs = -1.0;
            g_accumulated = 0.0;
        }

        // Real time the game ran no ticks for (more than a frame can catch up on), in ticks.
        static void Lost(double ticks)
        {
            if (ticks >= 1.0) Input::NoteLost((uint32_t)std::min(ticks, 2e9));
        }

        // A clock that goes on while the computer is asleep, in ms. (RealMs' may stand still then: Linux's does.)
        static double SleepMs()
        {
#if defined(REWIND_WEB)
            return 0.0;
#elif defined(_WIN32)
            return (double)GetTickCount64();
#else
            timespec now{};
            clock_gettime(CLOCK_BOOTTIME, &now);
            return (double)now.tv_sec * 1000.0 + (double)now.tv_nsec / 1e6;
#endif
        }

        // The frame's time, and the real time since the one before, the computer's sleep in between with it. (A second
        // and more of it: the two clocks differ by some milliseconds.)
        static void FrameAt(double now)
        {
            g_lastFrameMs = now;
            g_lastSleepMs = SleepMs();
        }

        static double SinceFrame(double now)
        {
            const double passed = now - g_lastFrameMs, slept = SleepMs() - g_lastSleepMs - passed;
            return slept >= 1000.0 ? passed + slept : passed;
        }

        void ClockFromHere()
        {
            if (g_fast) return;
            FrameAt(RealMs());
            g_accumulated = 0.0;
            g_slowed = true;   // (the frame's other ticks, due for the time before: not run)
        }

        void Settle()
        {
            if (g_fast || g_lastFrameMs < 0.0) return;
            const double now = RealMs(), ticks = std::floor(SinceFrame(now) / TICK_MS);
            if (ticks <= MAX_CATCH_UP) return;   // (an ordinary frame's: its ticks run)
            FrameAt(now);
            g_accumulated = 0.0;
            Lost(ticks);
            Input::PlaceLost();
        }

        // Ticks due this frame in real time. Rounding (not flooring) keeps the ticks' phase in the middle of a frame:
        // at 60 frames a second, jitter of up to 8 ms still gives exactly one tick per frame. The remainder carries
        // over, so the long-run rate is exactly 60 a second. (`least`: as many as normal speed has, of them.)
        static int TicksDue(double now, int &least)
        {
            least = 1;
            if (g_lastFrameMs < 0.0)
            {
                // (The first frame after a seek or a fast stretch: one tick; paused, none, or a seek that lands paused
                // would show the tick after the one asked for, and a step of a frame back would land where it began.)
                FrameAt(now);
                return g_rate > 0.0 ? 1 : 0;
            }
            const double passed = SinceFrame(now);
            g_accumulated += passed * g_rate;
            FrameAt(now);
            int catchUp = (int)(MAX_CATCH_UP * (g_rate > 1.0 ? g_rate : 1.0));
            const double owed = std::floor(g_accumulated / TICK_MS + 0.5);
            int due = owed > catchUp ? catchUp : (int)owed;
            g_accumulated -= due * TICK_MS;
            if (owed > catchUp)
            {
                g_accumulated = 0.0;
                // (Real time, not the speed keys': they run more ticks than it has, so it has fewer to make up for.)
                Lost(std::floor(passed / TICK_MS + 0.5) - catchUp);
            }
            least = (int)std::min((double)due, std::max(1.0, std::floor(passed / TICK_MS + 0.5)));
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

        // Time for what FTL does once a frame. Vanilla runs its loop and then draws, once each a frame, and its drawing
        // moves things too, by the frame's step (CFPS::OnLoop: the real time since the frame before): the pulses and
        // animations (the title's glow, PAUSED, a system's ion and hack marks, the jump button, the main menu's Into
        // the Breach mech). Here a frame has none, one or several ticks of 1/60 s: with a tick's step a draw would move
        // them by 1/60 s whatever the frame rate, too fast above 60 frames a second (with the frame limit off, or vsync
        // on a faster screen), too slow below. So a draw, and a paused look's loop (once a frame, as vanilla's), get
        // vanilla's step for the real time since the one before: 16 per second, at most 0.5 (FTL 1.6.9's CFPS::OnLoop;
        // its speedLevel is a debugging speed-up, 0). Fast frames (a seek, a test's) keep the tick's: their draws are
        // few or counted, and a test's pictures don't depend on the computer's speed. rewind.cfg "draw_step tick" is
        // the control: the tick's step everywhere, and the hover beep (NoteHover) as it was.
        static bool DrawStepReal()
        {
            static int real = -1;
            if (real < 0) real = Config("draw_step") == "tick" ? 0 : 1;
            return real == 1;
        }

        static float RealStep(double &last)
        {
            double now = RealMs();
            float step = last < 0.0 ? SPEED_FACTOR : (float)((now - last) / 1000.0 * 16.0);
            last = now;
            return DrawStepReal() ? std::max(0.f, std::min(0.5f, step)) : SPEED_FACTOR;
        }

        // CApp::OnLoop's step: a tick's, or a paused look's loop's own.
        static float LoopStep() { return g_inLook ? RealStep(g_lastLookMs) : SPEED_FACTOR; }

        // FTL's hover beep (MouseControl::OnRender): a draw sounds it when the mouse has come onto a button or a box,
        // or onto another (newHover; MouseControl::Reset at the start of each CApp::OnLoop clears it). Vanilla draws
        // once per loop, so once per hover. Here a draw sees whether a hover began in any tick since the draw before:
        // once at any frame rate, where every draw in the tick would sound it again (at 200 frames a second three or
        // four at once: louder) and a frame of two ticks could miss it. A watched demo's paused frames run no tick: a
        // hover of the last tick would sound again at each of their draws.
        static void NoteHover()
        {
            if (G_->GetMouseControl()->newHover) g_hoverSinceDraw = true;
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
            g_inLook = true;
            tick();
            g_inLook = false;
            Player::LookHover();   // (while the ship jumps: the loop stopped before the windows' hover)
            NoteHover();
            g_inTick = false;
            if (app->gui) app->gui->bPaused = paused;
        }

        // Runs the frame's ticks; `tick` is one CApp::OnLoop.
        template <class F> static void RunFrame(F tick)
        {
            Player::AheadFrame(); // (the demo ran ahead of a pause, and is stopped: the game back as it was there)
            Player::HeldKeys();   // (a step on or back while Left or Right is held: a seek, which this frame begins)
            Speed::Frame();       // (the player's speed keys, while playing)
            double frameStart = RealMs();
            bool fastFrame = g_fast;   // (a fast frame ends by its budget, even if fast mode ends during it)
            int least = 0;
            int due = fastFrame ? (g_drawEvery > 0 ? g_drawEvery : INT_MAX) : TicksDue(frameStart, least);
            Input::PlaceLost();
            // (The run over, its demo's name and comment asked for: the demo stands still until the window closes.)
            if (!fastFrame && Browser::RunOverOpen()) due = 0;
            int ran = 0;
            double budget = fastFrame && Player::SeekScreen() ? SeekBudgetMs() : FAST_BUDGET_MS;
            const double quickBudget = QuickBudgetMs(frameStart - g_ticksEndMs);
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
                    Faster::BeforeTick();
                    tick();
                    Faster::AfterTick();
                    RenderLogic::AfterTick();
                    UiLogic::AfterTick();
                    if (!fastFrame) NoteHover();   // (a seek's ticks: no beep left for the first draw after it)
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
                if (!fastFrame && Browser::RunOverOpen()) break;   // (the run just ended: as above)
                if (!fastFrame && g_rate > 1.0 && ran >= least && RealMs() - frameStart >= quickBudget) break;
                // (The time is looked at after every eighth tick: in a browser asking for it takes a hundredth of a tick.)
                bool budgetSpent = fastFrame && g_drawEvery == 0 && ran % 8 == 0 && RealMs() - frameStart >= budget;
                if (fastFrame && (!g_fast || budgetSpent || Input::PlaybackEnded())) break;
            }
            g_ticksEndMs = RealMs();
            if (ran == 0)
            {
                Player::PausedFrame();
                if (Player::Looking()) LookLoop(tick);
                Player::StillFrame();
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
            // game as it was. So it does while a watched demo runs ahead of a pause.)
            if (Recorder::Reloading() || Input::Reloading() || Player::Ahead()) return;
            // While running fast without drawing, a frame is still drawn now and then, so the window stays alive: one
            // in 30; while a watched demo seeks, ten a second (the seek's box, not the game: Player::SeekScreen).
            if (g_fast && g_headless && g_drawEvery == 0)
            {
                // (One of the player's own skips while it is quick: nothing is drawn, the window keeps the frame it
                // had. The game as the skip passes it would flash by: a ship in mid-jump, a box half answered.)
                if (Player::SkipUnseen()) return;
                if (Player::SeekScreen())
                {
                    if (RealMs() - g_lastSeekFrameMs < 100.0) return;
                    g_lastSeekFrameMs = RealMs();
                }
                else if ((++g_skippedRenders % 30) != 0) return;
            }
            Random::State saved = Random::Get();
            // (The draw's own step and hover, RealStep and NoteHover; the tick's put back after.)
            CFPS *fps = G_->GetCFPS();
            MouseControl *mouse = G_->GetMouseControl();
            const float tickStep = fps->SpeedFactor;
            const float drawStep = RealStep(g_lastDrawMs);
            const bool tickHover = mouse->newHover;
            if (!g_fast) fps->SpeedFactor = drawStep;
            if (DrawStepReal()) mouse->newHover = g_hoverSinceDraw;
            g_hoverSinceDraw = false;
            UiLogic::BeforeDraw();
            g_inRender = true;
            draw();
            g_inRender = false;
            UiLogic::AfterDraw();
            mouse->newHover = tickHover;
            fps->SpeedFactor = tickStep;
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

// After FTL's own timing: the step is one tick's (a paused look's loop: its own, LoopStep).
HOOK_METHOD_PRIORITY(CFPS, OnLoop, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CFPS::OnLoop -> Begin (RewindTick.cpp)\n")
    super();
    if (Rewind::Tick::Fixed()) SpeedFactor = Rewind::Tick::LoopStep();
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

// A text's size, while a seek's ticks run unseen: the one measured before (Tick's RememberSizes).
HOOK_STATIC(freetype, easy_measurePrintLines, (int fontSize, float x, float y, int line_length, const std::string &text) -> Pointf)
{
    LOG_HOOK("HOOK_STATIC -> freetype::easy_measurePrintLines -> Begin (RewindTick.cpp)\n")
    if (!Rewind::Tick::RememberSizes()) return super(fontSize, x, y, line_length, text);
    Pointf size;
    void *place = nullptr;
    if (Rewind::Tick::SizeKnown(fontSize, x, y, line_length, text, size, place)) return size;
    size = super(fontSize, x, y, line_length, text);
    if (place) Rewind::Tick::SizeMeasured(place, size);
    return size;
}
