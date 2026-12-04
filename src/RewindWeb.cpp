#include "Global.h"
#include "Rewind.h"

#include <cstdio>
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
            }
            return g_demo;
        }

        static bool Watching() { return !Demo().empty(); }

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

        // A demo watched in the page is all the game shows: REWIND and CLIP aren't there, and neither Escape nor FTL's
        // menu button leads out of it (to the main menu, where the game could be played, or to FTL's pause menu).
        bool ViewOnly() { return Watching(); }

        // "rewind-web: setting <key> <value>" (a key is a word; the value the rest of the line).
        void SettingChanged(const std::string &key, const std::string &value)
        {
            if (!Watching()) return;
            Tell(("setting " + key + " " + value).c_str());
        }

        // After each frame: at the main menu, a moment after it opened, the demo opens (once); then, as the run's start
        // loads, how far it has got, and "open" once the demo is there to watch.
        static bool g_told = false;
        static void AfterFrame()
        {
            if (!Watching() || g_told) return;
            if (g_opened)
            {
                float at = Player::StartingRun();
                if (at < 0.f)
                {
                    g_told = true;
                    Tell("open");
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
            // (As the demo list does: a demo of other rules, such as another ftl.dat's modded data/ files, isn't
            // opened, and the page says why. Modded images, sound or translations play FTL's own demos.)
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
                if (!problem.empty())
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
        void SettingChanged(const std::string &, const std::string &) {}
    }
}
#endif
