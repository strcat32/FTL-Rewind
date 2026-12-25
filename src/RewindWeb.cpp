#include "Global.h"
#include "Rewind.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

// The web player starts the game with "-watch <demo>": the demo opens for watching once the main menu is up (the
// page is a demo's, not the game's), and FTL's language chooser, which a first start without settings would open
// and wait in, is skipped for the main menu, as verify mode skips it.
#ifdef REWIND_WEB
namespace Rewind
{
    namespace Web
    {
        static bool g_parsed = false, g_opened = false;
        static std::string g_demo;
        static int g_menuFrames = 0;
        static uint32_t g_at = 0;                        // "-at": seconds of the time line to open at (0: the start)
        static uint32_t g_tick = 0;                      // "-tick": the demo's tick to open at (0: none)
        static bool g_play = false;                      // "-rewind on": ... and the viewer may play on from there (Player::AskPlay)
        static long long g_clock = 0;                    // "-now": the viewer's clock ahead of the web player's own, in seconds
        static bool g_pagePointer = false;               // "-pointer page": the page shows the viewer's own pointer
        static uint32_t g_toldAt = Input::NO_ACTION;     // the time last told to the page, in seconds
        static uint32_t g_toldTick = Input::NO_ACTION;   // ... and the demo's tick told with it

        // The demo after "-watch" on the command line (Windows' quoting: quotes group), or none.
        static const std::string &Demo()
        {
            if (g_parsed) return g_demo;
            g_parsed = true;
            std::vector<std::string> args;
            for (const char *p = GetCommandLineA(); p && *p;)
            {
                while (*p == ' ' || *p == '\t') ++p;
                if (!*p) break;
                std::string arg;
                bool quoted = false;
                for (; *p && (quoted || (*p != ' ' && *p != '\t')); ++p)
                {
                    if (*p == '"') quoted = !quoted;
                    else arg += *p;
                }
                args.push_back(arg);
            }
            for (size_t i = 1; i + 1 < args.size(); ++i)
            {
                if (args[i] == "-watch") g_demo = args[i + 1];
                // "-at <seconds>": the time line's time the demo opens at (a link to a moment of it)
                if (args[i] == "-at") g_at = (uint32_t)std::strtoul(args[i + 1].c_str(), nullptr, 10);
                // "-tick <tick>": the demo's tick it opens at (a link to a note's moment)
                if (args[i] == "-tick") g_tick = (uint32_t)std::strtoul(args[i + 1].c_str(), nullptr, 10);
                // "-rewind on": the link offers the play from there on, not only the view
                if (args[i] == "-rewind") g_play = args[i + 1] == "on";
                // "-pointer page": the page shows the viewer's own pointer itself, when it is told to (RewindCursor.cpp)
                if (args[i] == "-pointer") g_pagePointer = args[i + 1] == "page";
                // "-now <seconds since 1970>": the viewer's clock (the web player's own starts at a fixed date)
                if (args[i] == "-now")
                {
                    const long long theirs = std::strtoll(args[i + 1].c_str(), nullptr, 10);
                    if (theirs > 0) g_clock = theirs - (long long)std::time(nullptr);
                }
            }
            return g_demo;
        }

        static bool Watching() { return !Demo().empty(); }

        std::time_t Now()
        {
            Demo();
            return std::time(nullptr) + (std::time_t)g_clock;
        }

        // How far the start is, for the page's own loading bar, which it shows over the game until the demo is open:
        // the browser runs FTL's code slower than a PC does, translating it as it first runs, and FTL draws nothing
        // for seconds at a time (after its preload: its data, the world; then the demo opening). Told as debug
        // strings ("rewind-web: preload 0.420", "opening", "start 0.500" while the run's start loads, then "open" or
        // "not open"), which the web player reads.
        static void Tell(const char *what)
        {
            std::string text = std::string("rewind-web: ") + what;
            OutputDebugStringA(text.c_str());
        }

        // A demo watched in the page is all the game shows: CLIP isn't there, and neither Escape nor FTL's menu button
        // leads out of it (to the main menu, where the game could be played, or to FTL's pause menu). REWIND is there
        // (since 0.70): the viewer plays on from the demo, and a fragment kept is the page's to save for them.
        bool ViewOnly() { return Watching(); }

        // "rewind-web: fragment <file>": the page reads the file from the game's folder and gives it to the viewer.
        void FragmentKept(const std::string &file)
        {
            if (!Watching() || file.empty()) return;
            Log("Web: the fragment %s is the page's to save", file.c_str());
            Tell(("fragment " + file).c_str());
        }

        // "rewind-web: pointer on" and "pointer off": the viewer's own pointer, the dot, as the canvas's cursor (the
        // browser moves it, however busy the game is), or the canvas without one.
        bool ShowsPointer() { return Watching() && g_pagePointer; }
        void TellPointer(bool on) { Tell(on ? "pointer on" : "pointer off"); }

        // "rewind-web: setting <key> <value>" (a key is a word; the value the rest of the line).
        void SettingChanged(const std::string &key, const std::string &value)
        {
            if (!Watching()) return;
            Tell(("setting " + key + " " + value).c_str());
        }

        // After each frame: at the main menu, a moment after it opened, the demo opens (once); then, as the run's start
        // loads, how far it has got, and "open" once the demo is there to watch.
        static bool g_told = false;
        // Once the demo is open: where the time line is, told each time its second changes ("rewind-web: at 9138
        // 548280": the second, and the demo's tick), for the page's link to this moment. (The link names the tick: what
        // the time line counts has changed before.) While the viewer has paused, each time its tick changes: the link
        // is to what they see, a single tick on or back too.
        static bool g_isOpen = false;
        static void TellTime()
        {
            uint32_t now = Player::LineNow();
            if (now == Input::NO_ACTION) return;
            const uint32_t seconds = now / Tick::RATE, tick = Player::LineTick();
            if (seconds == g_toldAt && (tick == g_toldTick || !Player::PausedForViewer())) return;
            g_toldAt = seconds;
            g_toldTick = tick;
            char text[32];
            snprintf(text, sizeof(text), "at %u %u", seconds, tick);
            Tell(text);
        }

        // Out of step and playing on: "rewind-web: out of step <second>" (the time line's second it began at), and
        // "rewind-web: in step" once one of the demo's saves has put the game right. Told when it changes: the page
        // says so under the player where the rules differ (the game's own notice shows either way).
        static uint32_t g_toldStep = Input::NO_ACTION;
        static void TellStep()
        {
            const uint32_t since = Player::LineOutOfStep();
            const uint32_t second = since == Input::NO_ACTION ? since : since / Tick::RATE;
            if (second == g_toldStep) return;
            g_toldStep = second;
            if (second == Input::NO_ACTION)
            {
                Tell("in step");
                return;
            }
            char text[40];
            snprintf(text, sizeof(text), "out of step %u", second);
            Tell(text);
        }

        // "rewind-web: busy on" while the game runs ticks nobody sees (a seek), "busy off" after: the page's worker then
        // runs its frames one right after the other, instead of each at the screen's next picture (6% of a seek was
        // waiting for one).
        static bool g_toldBusy = false;
        static void TellBusy()
        {
            const bool busy = Player::Quiet();
            if (busy == g_toldBusy) return;
            g_toldBusy = busy;
            Tell(busy ? "busy on" : "busy off");
        }

        Keep Kept() { return Keep{g_toldAt, g_toldTick, g_toldStep, g_toldBusy, g_play}; }
        void PutBack(const Keep &keep)
        {
            g_toldAt = keep.second;
            g_toldTick = keep.tick;
            g_toldStep = keep.step;
            g_toldBusy = keep.busy;
            g_play = keep.play;
        }

        static void AfterFrame()
        {
            if (!Watching()) return;
            if (g_isOpen)
            {
                TellTime();
                TellStep();
                TellBusy();
                if (g_play && Player::AskPlay()) g_play = false;
                // While the demo runs ahead of a pause nothing is drawn, and a drawn frame is where the page's worker takes
                // its turn ("rewind-web: turn": it hands over the viewer's input and fetches the sound) and where the web
                // player lets the game's other threads run (Sleep: FTL's window has one of its own, which takes the input).
                // So after each of these frames (30 ms) both are asked for: the input that ends the pass would wait until
                // the pass is over.
                if (Player::Ahead())
                {
                    Tell("turn");
                    Sleep(0);
                }
            }
            if (g_told) return;
            if (g_opened)
            {
                float at = Player::StartingRun();
                if (at < 0.f)
                {
                    g_told = true;
                    g_isOpen = true;
                    Tell("open");
                    if (g_play) Player::HoldForPlay();
                    if (g_tick)
                    {
                        Log("Web: the link's moment: tick %u", g_tick);
                        Player::SeekTo(g_tick);
                    }
                    else if (g_at)
                    {
                        Log("Web: the link's moment: %u s of the time line", g_at);
                        Player::SeekToLine(g_at * Tick::RATE);
                    }
                    return;
                }
                char text[32];
                snprintf(text, sizeof(text), "start %.3f", at);
                Tell(text);
                return;
            }
            CApp *app = G_->GetCApp();
            if (!app || !app->menu.bOpen || app->menu.shipBuilder.bOpen)
            {
                g_menuFrames = 0;
                return;
            }
            if (++g_menuFrames < 30) return;
            g_opened = true;
            Log("Web: watching %s", Demo().c_str());
            Tell("opening");
            // (As the demo list does: a demo of another game, or of a newer version, isn't opened, and the page says
            // why. Modded images, sound or translations play FTL's own demos.)
            // A demo of other rules in the game's data alone (data/'s files, a mod's: the viewer's ftl.dat's, the
            // demo's, or both) plays all the same (since 2026-12-20; before, it wasn't opened and the page stood at FTL's
            // main menu): the page has the viewer's one file, where the game has WATCH ANYWAY and other game files to
            // start again with. It plays under this file's rules (Player::OtherRules: nothing is tried again where
            // it goes out of step), and the page is told whose rules are modded ("other rules file|demo|both"), to
            // say so and offer another ftl.dat. Most small mods never matter to a run: it stays in step.
            std::vector<Rewind::Demo::Chunk> chunks;
            std::string error;
            if (Rewind::Demo::ReadStart(Demo(), chunks, error))
            {
                std::vector<std::pair<std::string, std::string>> head;
                for (const Rewind::Demo::Chunk &c : chunks)
                {
                    if (c.tag == "HEAD") Rewind::Demo::ParsePairs(c.data, head);
                }
                const std::string problem = head.empty() ? std::string() : Library::HeadProblem(head);
                if (!problem.empty() && Library::OtherData(head))
                {
                    const bool mine = Input::Rules(Input::Head()).find(" with ") != std::string::npos;
                    const bool theirs = Input::Rules(head).find(" with ") != std::string::npos;
                    Log("Web: %s is watched under other rules than its own: %s", Demo().c_str(), problem.c_str());
                    Tell(mine && theirs ? "other rules both" : mine ? "other rules file" : "other rules demo");
                    Player::OtherRules();
                }
                else if (!problem.empty())
                {
                    Log("Web: %s isn't opened: %s", Demo().c_str(), problem.c_str());
                    g_told = true;
                    Tell(("not open: " + problem).c_str());
                    return;
                }
            }
            if (!Player::Open(Demo()))
            {
                Log("Web: the demo didn't open (the lines before say why)");
                g_told = true;
                Tell("not open");
            }
        }

        // FTL's preload drew its bar at this point of it (0 to 1).
        static void Preloaded(float at)
        {
            if (!Watching()) return;
            char text[32];
            snprintf(text, sizeof(text), "preload %.3f", at < 0.f ? 0.f : at > 1.f ? 1.f : at);
            Tell(text);
        }
    }
}

// FTL's loading bar, drawn now and then while it preloads its data: as far as it shows, to the page too.
HOOK_METHOD_PRIORITY(ResourceControl, RenderLoadingBarFrame, -9500, (float initialProgress, float finalProgress) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::RenderLoadingBarFrame -> Begin (RewindWeb.cpp)\n")
    super(initialProgress, finalProgress);
    float part = preLoadProgress.second > 0 ? (float)preLoadProgress.first / (float)preLoadProgress.second : 0.f;
    Rewind::Web::Preloaded(initialProgress + (finalProgress - initialProgress) * part);
}

HOOK_METHOD_PRIORITY(CApp, OnLoop, -9500, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnLoop -> Begin (RewindWeb.cpp)\n")
    super();
    Rewind::Web::AfterFrame();
}

HOOK_METHOD_PRIORITY(LanguageChooser, Open, -9500, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> LanguageChooser::Open -> Begin (RewindWeb.cpp)\n")
    if (!Rewind::Web::Watching())
    {
        super();
        return;
    }
    Rewind::Log("Web: FTL's language chooser skipped (no language in its settings): the main menu");
    G_->GetCApp()->menu.Open();
}
#else
namespace Rewind
{
    namespace Web
    {
        bool ViewOnly() { return false; }
        std::time_t Now() { return std::time(nullptr); }
        void FragmentKept(const std::string &) {}
        void SettingChanged(const std::string &, const std::string &) {}
        Keep Kept() { return Keep(); }
        void PutBack(const Keep &) {}
    }
}
#endif
