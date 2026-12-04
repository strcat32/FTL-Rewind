#include "Global.h"
#include "Rewind.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

// Demo notes: while a run is recorded (or played on from a demo with REWIND: the fragment's), a key opens a line to type in, as a chat's, where the note shows when
// the demo is watched; Enter keeps the note, with its moment: the tick its line opened. Nothing typed there reaches
// the game (Rewind's windows take it), so it can't change the run; the game goes on meanwhile (pausing first is the
// player's choice, and recorded as any pause). The note is a LOGS entry (Index::AddNote), its text also in META "notes" for the browser's search.
// The player of a demo shows each note when its moment comes, and marks it on the time line.
//
// The key is one of FTL's controls (Options > Controls: "Write a demo note"), added to FTL's hotkeys
// (Settings::ResetHotkeys), on the controls' second page, where FTL places it: last in the second column. By default
// it is F11 (else F10 or F12: one FTL's own controls don't have). The player's own controls are never changed: where
// one of them has the note's key (their settings.ini, as FTL reads it), the note's key is unbound instead
// (Settings::LoadSettings), and Options > Controls binds it to another; nor does the note take a key another control
// has meanwhile (Key).
namespace Rewind
{
    namespace Notes
    {
        static const char *const HOTKEY = "rewind_note";

        void Area(float height, float &x, float &y, float &width)
        {
            // Over the controls of a demo's player (Player::Render's place for them, over the weapons).
            x = 12.f;
            width = 640.f;
            y = 572.f - 30.f - height;
        }

        // A line to type the note in, as a chat's: where the note shows when the demo is watched. Enter keeps it,
        // Escape doesn't.
        struct NoteLine : Windows::Window
        {
            uint32_t tick;
            Windows::TextEdit text;

            explicit NoteLine(uint32_t at) : tick(at)
            {
                text.name = "note";
                text.max = 300;
                text.framed = false;
            }

            std::string Name() const override { return "note"; }
            Windows::TextEdit *Focus() override { return &text; }

            void Render() override
            {
                const float h = 32.f;
                float x, y, w;
                Area(h, x, y, w);
                const std::string hint = "Enter keeps it, Esc doesn't";
                float hintW = (float)freetype::easy_measureWidth(10, hint);
                CSurface::GL_DrawRect(x, y, w, h, GL_Color(0.f, 0.f, 0.f, 0.8f));
                CSurface::GL_DrawRect(x, y, 3.f, h, GL_Color(0.55f, 0.85f, 1.f, 1.f));
                CSurface::GL_SetColor(GL_Color(0.55f, 0.85f, 1.f, 1.f));
                freetype::easy_print(10, x + 12.f, y + 11.f, "NOTE");
                CSurface::GL_SetColor(GL_Color(0.6f, 0.62f, 0.66f, 1.f));
                freetype::easy_printRightAlign(10, x + w - 10.f, y + 11.f, hint);
                text.Render(x + 46.f, y, w - 46.f - hintW - 20.f, h, true);
                CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            }

            void Key(int key) override
            {
                if (key == 27)
                {
                    Log("Notes: none (Escape)");
                    Close();
                    return;
                }
                if (key != 13 && key != 271) return;
                std::string note = text.Get();
                if (!note.empty())
                {
                    // (REWIND's play: a note of the fragment, kept if it is.)
                    if (Input::TakenOver()) Input::NoteTaken(tick, note);
                    else Index::AddNote(tick, note);
                    Player::ShowNote(note);   // (where a watcher of the demo sees it, a while)
                }
                Log("Notes: %s", note.empty() ? "an empty note, not kept" : ("at tick " + std::to_string(tick) + ": \"" + note + "\"").c_str());
                Close();
            }
        };

        // Another of FTL's controls with the key: the player's, which keeps it.
        static const HotkeyDesc *OtherWith(int key)
        {
            for (const auto &page : G_->GetSettings()->hotkeys)
            {
                for (const HotkeyDesc &hotkey : page)
                {
                    if (hotkey.key == key && hotkey.name != HOTKEY) return &hotkey;
                }
            }
            return nullptr;
        }

        // After FTL has read the player's settings: the note's key unbound if one of their controls has it.
        void Unclash()
        {
            for (auto &page : G_->GetSettings()->hotkeys)
            {
                for (HotkeyDesc &hotkey : page)
                {
                    if (hotkey.name != HOTKEY || hotkey.key <= 0) continue;
                    const HotkeyDesc *other = OtherWith(hotkey.key);
                    if (!other) return;
                    Log("Notes: the demo note key %d is the player's \"%s\" too: the note's key is unbound (Options > Controls binds another)",
                        hotkey.key, other->name.c_str());
                    hotkey.key = 0;
                    return;
                }
            }
        }

        bool Key(int key)
        {
            if ((Input::GetMode() != Input::Mode::Record && !Input::TakenOver()) || Windows::IsOpen()) return false;
            int bound = (int)Settings::GetHotkey(HOTKEY);
            if (bound <= 0 || key != bound || OtherWith(bound)) return false;
            CApp *app = G_->GetCApp();
            CommandGui *gui = app->gui;
            // A run going on, and none of FTL's own text fields in use (the console, a crew member's name).
            if (app->menu.bOpen || !app->world || !app->world->bStartedGame || !gui || gui->inputBox.bOpen || gui->shipScreens.bOpen)
            {
                return false;
            }
            Windows::Open(new NoteLine(Input::RunTick()));
            return true;
        }
    }
}

// FTL's controls get Rewind's key: after FTL's own, its key from the settings file if it has one.
HOOK_STATIC_PRIORITY(Settings, ResetHotkeys, -9000, () -> void)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> Settings::ResetHotkeys -> Begin (RewindNotes.cpp)\n")
    super();
    SettingValues *settings = G_->GetSettings();
    HotkeyDesc note;
    note.name = Rewind::Notes::HOTKEY;
    note.key = 0;
    bool found = false;
    for (auto &page : settings->hotkeys)
    {
        for (auto it = page.begin(); it != page.end() && !found; ++it)
        {
            if (it->name != note.name) continue;
            note = *it;
            page.erase(it);
            found = true;
            break;
        }
    }
    if (!found)
    {
        // (The first of F11, F10, F12 that no other control has.)
        for (int candidate : {292, 291, 293})
        {
            bool used = false;
            for (const auto &page : settings->hotkeys)
            {
                for (const HotkeyDesc &key : page) used = used || key.key == candidate;
            }
            if (used) continue;
            note.key = candidate;
            break;
        }
    }
    // On the second page (doors, teleporter, hacking, weapons).
    settings->hotkeys[1].push_back(note);
    Rewind::Log("Notes: the demo note key is %d (%s)", note.key, found ? "as set" : "by default");
}

// The player's settings read (their controls among them): Rewind's key gives way to theirs.
HOOK_STATIC_PRIORITY(Settings, LoadSettings, -9000, () -> void)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> Settings::LoadSettings -> Begin (RewindNotes.cpp)\n")
    super();
    Rewind::Notes::Unclash();
}
