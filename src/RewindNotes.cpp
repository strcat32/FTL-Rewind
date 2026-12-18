#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

// Demo notes: while a run is recorded (or played on from a demo with REWIND: the fragment's), a key opens a line to type in, as a chat's, where the note shows when
// the demo is watched; Enter keeps the note, with its moment: the tick its line opened. Nothing typed there reaches
// the game (Rewind's windows take it), so it can't change the run; the game goes on meanwhile (pausing first is the
// player's choice, and recorded as any pause). The note is a LOGS entry (Index::AddNote), its text also in META "notes" for the browser's search.
// The player of a demo shows each note when its moment comes, and marks it on the time line.
//
// The key is one of Rewind's own controls (RewindControls.cpp: "Playing: write a demo note", on the REWIND page of
// FTL's Options > Controls), F11 by default. Before 0.70 it was added to FTL's own controls (settings.ini's
// rewind_note, on FTL's second page): a key set there is taken over once (the hooks below).
namespace Rewind
{
    namespace Notes
    {
        void Area(float height, float &x, float &y, float &width)
        {
            // Over the controls of a demo's player (Player::Render's place for them, over the weapons).
            x = 12.f;
            width = 640.f;
            y = 572.f - 30.f - height;
        }

        // A line to type the note in, as a chat's: where the note shows when the demo is watched. A long note goes on
        // in the next line, the box growing upwards. Enter keeps it, Escape doesn't.
        struct NoteLine : Windows::Window
        {
            uint32_t tick;
            Windows::TextEdit text;

            explicit NoteLine(uint32_t at) : tick(at)
            {
                text.name = "note";
                text.max = 300;
                text.framed = false;
                text.multiline = true;
                text.newlines = false;
                text.counted = false;   // (under the hint instead)
            }

            std::string Name() const override { return "note"; }
            Windows::TextEdit *Focus() override { return &text; }

            void Render() override
            {
                const std::string hint = "Enter keeps it, Esc doesn't";
                const float hintW = (float)freetype::easy_measureWidth(10, hint), line = Style::LineHeight(12);
                float x, y, w;
                Area(0.f, x, y, w);
                const float room = w - 46.f - hintW - 20.f;
                text.Wrap(room - 20.f);   // (as it draws itself)
                const float lines = (float)std::max<size_t>(1, text.lines.size()), h = 32.f + line * (lines - 1.f), field = 12.f + line * lines;
                Area(h, x, y, w);
                CSurface::GL_DrawRect(x, y, w, h, GL_Color(0.f, 0.f, 0.f, 0.8f));
                CSurface::GL_DrawRect(x, y, 3.f, h, GL_Color(0.55f, 0.85f, 1.f, 1.f));
                CSurface::GL_SetColor(GL_Color(0.55f, 0.85f, 1.f, 1.f));
                freetype::easy_print(10, x + 12.f, y + 11.f, "NOTE");
                CSurface::GL_SetColor(GL_Color(0.6f, 0.62f, 0.66f, 1.f));
                freetype::easy_printRightAlign(10, x + w - 10.f, y + 11.f, hint);
                if (lines > 1.f && text.text.size() * 10 >= text.max * 8)
                    freetype::easy_printRightAlign(10, x + w - 10.f, y + 25.f, std::to_string(text.text.size()) + " / " + std::to_string(text.max));
                text.Render(x + 46.f, y + std::floor((h - field) / 2.f), room, field, true);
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

        bool Key(int key)
        {
            if ((Input::GetMode() != Input::Mode::Record && !Input::TakenOver()) || Windows::IsOpen()) return false;
            if (Controls::Find(Controls::PLAY, key) != Controls::PLAY_NOTE) return false;
            CApp *app = G_->GetCApp();
            CommandGui *gui = app->gui;
            // A run going on, and none of FTL's own text fields in use (the console, a crew member's name).
            if (app->menu.bOpen || !app->world || !app->world->bStartedGame || !gui || gui->inputBox.bOpen || gui->shipScreens.bOpen)
            {
                return false;
            }
            Player::ShowNote(std::string());   // (the note before, if it still shows: its place is the line's now)
            Windows::Open(new NoteLine(Input::RunTick()));
            return true;
        }
    }
}

// Before 0.70 the note's key was one of FTL's controls, kept in FTL's settings.ini (rewind_note). While FTL reads its
// settings the control is in FTL's list once more, last on the second page as it was, so FTL reads its key; then
// Rewind takes the key as its own and the control leaves FTL's list (Controls::TakeNoteKey). FTL's next save writes
// the file without it.
static bool g_readingSettings = false;

HOOK_STATIC_PRIORITY(Settings, ResetHotkeys, -9000, () -> void)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> Settings::ResetHotkeys -> Begin (RewindNotes.cpp)\n")
    super();
    if (!g_readingSettings) return;
    HotkeyDesc note;
    note.name = "rewind_note";
    note.key = 0;
    G_->GetSettings()->hotkeys[1].push_back(note);
}

HOOK_STATIC_PRIORITY(Settings, LoadSettings, -9000, () -> void)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> Settings::LoadSettings -> Begin (RewindNotes.cpp)\n")
    g_readingSettings = true;
    super();
    g_readingSettings = false;
    Rewind::Controls::TakeNoteKey();
}
