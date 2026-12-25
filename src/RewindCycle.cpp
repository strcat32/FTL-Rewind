#include "Global.h"
#include "Rewind.h"
#include "RewindSeeds.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>

// Run codes (the demo server's; docs/demo-format.md, "Cycle codes"). A cycle is 28 wins in a row, one with each
// ship; a weekly tournament is the same map and ships for everyone. Before a run the player asks the server for its
// code, which names the run: the ship (its layout too), the seed, the difficulty, Advanced Edition, and whether
// pausing is allowed. In the hangar, RUN CODE (CYCLE CODE until 0.57) takes the code and sets the run up as it says, the seed in the
// hangar's seed box (RewindSeeds.cpp). If the run starts as the code says, its demo keeps the code (META cycle_code,
// as the server writes it) and the server checks the demo against it; if the hangar was changed since, START asks
// first, and the run it then starts has no code. While a code's run is played, FTL's menu (Escape) shows the code and
// its rules at the top; the run itself looks as FTL's does. FTL's Restart keeps the run the code's: the same seed,
// ship and settings, in the same demo.
//
// The code, version 1 (a cycle run): 13 characters of Crockford's base32, shown as XXXX-XXXX-XXXXX: 65 bits, 8 bytes
// from the most significant bit, then a 0 bit. Byte 0: the version in bits 7-5 (001), no pause (bit 4), the
// difficulty (bits 3-2: 0 easy, 1 normal, 2 hard), Advanced Edition (bit 1), 0. Byte 1: the ship, 0-27 in the order of
// SHIPS. Bytes 2-5: the seed, big-endian. Bytes 6-7: the low 16 bits of the CRC-32C of bytes 0-5, big-endian (against
// typing errors).
// Version 2 (a tournament run): 20 characters, XXXXX-XXXXX-XXXXX-XXXXX: 100 bits, 12 bytes, then four 0 bits. Bytes
// 0-5 as version 1's, with the version 010. Bytes 6-9: the token, big-endian: the server's, for the one player who
// asked for the code (Rewind only carries it). Bytes 10-11: the low 16 bits of the CRC-32C of bytes 0-9.
namespace Rewind
{
    namespace Cycle
    {
        // The code's ships: FTL's ship (as its hangar numbers them) and layout, the blueprint, the name.
        struct Ship
        {
            int id, layout;
            const char *blueprint, *name;
        };
        static const Ship SHIPS[] = {
            {0, 0, "PLAYER_SHIP_HARD", "Kestrel A"},        {0, 1, "PLAYER_SHIP_HARD_2", "Kestrel B"},
            {0, 2, "PLAYER_SHIP_HARD_3", "Kestrel C"},      {3, 0, "PLAYER_SHIP_CIRCLE", "Engi A"},
            {3, 1, "PLAYER_SHIP_CIRCLE_2", "Engi B"},       {3, 2, "PLAYER_SHIP_CIRCLE_3", "Engi C"},
            {4, 0, "PLAYER_SHIP_FED", "Federation A"},      {4, 1, "PLAYER_SHIP_FED_2", "Federation B"},
            {4, 2, "PLAYER_SHIP_FED_3", "Federation C"},    {7, 0, "PLAYER_SHIP_ENERGY", "Zoltan A"},
            {7, 1, "PLAYER_SHIP_ENERGY_2", "Zoltan B"},     {7, 2, "PLAYER_SHIP_ENERGY_3", "Zoltan C"},
            {2, 0, "PLAYER_SHIP_MANTIS", "Mantis A"},       {2, 1, "PLAYER_SHIP_MANTIS_2", "Mantis B"},
            {2, 2, "PLAYER_SHIP_MANTIS_3", "Mantis C"},     {5, 0, "PLAYER_SHIP_JELLY", "Slug A"},
            {5, 1, "PLAYER_SHIP_JELLY_2", "Slug B"},        {5, 2, "PLAYER_SHIP_JELLY_3", "Slug C"},
            {6, 0, "PLAYER_SHIP_ROCK", "Rock A"},           {6, 1, "PLAYER_SHIP_ROCK_2", "Rock B"},
            {6, 2, "PLAYER_SHIP_ROCK_3", "Rock C"},         {1, 0, "PLAYER_SHIP_STEALTH", "Stealth A"},
            {1, 1, "PLAYER_SHIP_STEALTH_2", "Stealth B"},   {1, 2, "PLAYER_SHIP_STEALTH_3", "Stealth C"},
            {9, 0, "PLAYER_SHIP_ANAEROBIC", "Lanius A"},    {9, 1, "PLAYER_SHIP_ANAEROBIC_2", "Lanius B"},
            {8, 0, "PLAYER_SHIP_CRYSTAL", "Crystal A"},     {8, 1, "PLAYER_SHIP_CRYSTAL_2", "Crystal B"}};
        static const int SHIP_COUNT = (int)(sizeof(SHIPS) / sizeof(SHIPS[0]));
        static const char DIGITS[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";   // (Crockford's: no I, L, O, U)
        static const char *const DIFFICULTIES[] = {"Easy", "Normal", "Hard"};

        // Left of the hangar's difficulty, START and seed box (under the seed box, UNLOCKS DISABLED shows once there
        // is a seed); what it set under it.
        static const float BUTTON_X = 812.f, BUTTON_Y = 14.f, BUTTON_W = 156.f, BUTTON_H = 30.f;
        static Style::Box g_button;
        static Code g_code;
        static std::string g_text;               // the code, as the server writes it
        static bool g_set = false;               // the hangar was set up from g_code
        static bool g_pauseOff = false;          // ...and the player switched pausing off for its run
        static bool g_armed = false;             // the run began as g_code says (until its demo takes it)
        static bool g_armedPauseOff = false;
        static bool g_startNext = false;         // PLAY AGAIN set the hangar up: its run starts (HangarTick)

        // A code as the log has it. A tournament run's (20 characters) holds the token the server gave one player:
        // its first five characters only (the version, the difficulty, the ship, the seed's top), the rest as stars.
        // The log goes into reports that players post. A cycle run's has nothing personal and is logged whole.
        static std::string InLog(const std::string &text)
        {
            size_t characters = 0;
            for (char ch : text) characters += ch != '-';
            if (characters != 20) return text;
            std::string shown = text;
            size_t kept = 0;
            for (char &ch : shown)
            {
                if (ch == '-') continue;
                if (kept++ >= 5) ch = '*';
            }
            return shown;
        }

        bool Decode(const std::string &typed, Code &code, std::string &text, std::string &problem)
        {
            std::string s;
            for (char c : typed)
            {
                c = (char)std::toupper((unsigned char)c);
                if (c == '-' || std::isspace((unsigned char)c)) continue;
                s += c == 'O' ? '0' : c == 'I' || c == 'L' ? '1' : c;
            }
            if (s.size() != 13 && s.size() != 20)
            {
                problem = "A code has 13 letters and digits (a cycle run's: XXXX-XXXX-XXXXX) or 20 (a tournament run's: "
                          "XXXXX-XXXXX-XXXXX-XXXXX); this one has " + std::to_string(s.size()) + ".";
                return false;
            }
            // (Version 1: 8 bytes in 13 characters; version 2: 12 bytes in 20. The bits after them are padding.)
            const int version = s.size() == 13 ? 1 : 2, chars = (int)s.size(), bytes = version == 1 ? 8 : 12, bits = bytes * 8;
            uint8_t b[12] = {};
            for (int i = 0; i < chars; ++i)
            {
                const char *at = s[i] ? std::strchr(DIGITS, s[i]) : nullptr;
                if (!at)
                {
                    problem = std::string("\"") + s[i] + "\" isn't in codes: a typing error?";
                    return false;
                }
                int v = (int)(at - DIGITS);
                for (int k = 0; k < 5; ++k)
                {
                    int bit = i * 5 + k;
                    if (bit < bits && (v >> (4 - k) & 1)) b[bit / 8] |= (uint8_t)(0x80 >> bit % 8);
                }
            }
            if (b[0] >> 5 != version)
            {
                problem = b[0] >> 5 == 1 || b[0] >> 5 == 2 ? "This code doesn't check out: a typing error?"
                                                           : "This code is of a version this build of Rewind doesn't know: a newer one does.";
                return false;
            }
            if ((b[0] & 1) || (b[0] >> 2 & 3) > 2 || b[1] >= SHIP_COUNT ||
                (uint16_t)(b[bytes - 2] << 8 | b[bytes - 1]) != (Demo::Crc32c(b, (size_t)bytes - 2, 0) & 0xFFFF))
            {
                problem = "This code doesn't check out: a typing error?";
                return false;
            }
            code.version = version;
            code.noPause = (b[0] & 0x10) != 0;
            code.difficulty = b[0] >> 2 & 3;
            code.advanced = (b[0] & 2) != 0;
            code.ship = b[1];
            code.seed = (uint32_t)b[2] << 24 | (uint32_t)b[3] << 16 | (uint32_t)b[4] << 8 | b[5];
            code.token = version == 2 ? (uint32_t)b[6] << 24 | (uint32_t)b[7] << 16 | (uint32_t)b[8] << 8 | b[9] : 0;
            // (Written again from its bytes: as the server wrote it, whatever the padding bits were typed as.)
            text.clear();
            for (int i = 0; i < chars; ++i)
            {
                int v = 0;
                for (int k = 0; k < 5; ++k)
                {
                    int bit = i * 5 + k;
                    v = v << 1 | (bit < bits ? b[bit / 8] >> (7 - bit % 8) & 1 : 0);
                }
                text += DIGITS[v];
                if (version == 1 ? i == 3 || i == 7 : i == 4 || i == 9 || i == 14) text += '-';
            }
            return true;
        }

        // What a code's run is called: a cycle's (version 1) or the weekly tournament's (version 2).
        static std::string Kind(const Code &code, bool capital = false)
        {
            return code.version == 2 ? (capital ? "Tournament run" : "tournament run") : (capital ? "Cycle run" : "cycle run");
        }

        std::string ShipBlueprint(int ship) { return ship >= 0 && ship < SHIP_COUNT ? SHIPS[ship].blueprint : ""; }

        std::string Describe(const Code &code)
        {
            return std::string(SHIPS[code.ship].name) + ", " + DIFFICULTIES[code.difficulty] + ", " + (code.advanced ? "AE" : "no AE") +
                   ", seed " + std::to_string(code.seed) + ", " + (code.noPause ? "no pause" : "pausing allowed");
        }

        // What of the hangar isn't as the code says ("" if all is).
        static std::string Differs(ShipBuilder &hangar, const Code &code)
        {
            SettingValues *settings = G_->GetSettings();
            if (!hangar.currentShip || hangar.currentShip->myBlueprint.blueprintName != SHIPS[code.ship].blueprint) return "ship";
            if (settings->difficulty != code.difficulty) return "difficulty";
            if (settings->bDlcEnabled != code.advanced) return "Advanced Edition";
            if (!SeedInputBox::seedInput || SeedInputBox::seedInput->GetText() != std::to_string(code.seed)) return "seed";
            return "";
        }

        static bool Unlocked(const Code &code)
        {
            return G_->GetScoreKeeper()->GetShipUnlocked(SHIPS[code.ship].id, SHIPS[code.ship].layout);
        }

        // The run as its window says it: "Hard - Kestrel B - Seed 123456789".
        static std::string Bold(const Code &code)
        {
            return std::string(DIFFICULTIES[code.difficulty]) + " - " + SHIPS[code.ship].name + " - Seed " + std::to_string(code.seed) +
                   (code.advanced ? "" : " - AE off");
        }

        // (The run starts with it all the same, but the profile doesn't get it: nothing here unlocks, and nothing unlocks
        // in a run with a typed seed: RewindSeeds.cpp.)
        static std::string LockedNote(const Code &code)
        {
            return std::string("This profile hasn't unlocked the ") + SHIPS[code.ship].name + ": the run is with it all the same, and it stays locked.";
        }

        // The hangar set up as the code says: its ship (as FTL's RANDOM SHIP picks one: a ship the profile hasn't
        // unlocked too, which only the profile's unlocks keep from the hangar), difficulty, Advanced Edition (as their
        // buttons set them) and the seed in the seed box.
        static bool Apply(const Code &code, std::string &problem)
        {
            ShipBuilder &hangar = G_->GetCApp()->menu.shipBuilder;
            const Ship &ship = SHIPS[code.ship];
            if (!hangar.currentShip || hangar.currentShip->myBlueprint.blueprintName != ship.blueprint)
            {
                if (hangar.currentShip) hangar.currentShip->destructor2();
                hangar.currentShipId = ship.id;
                hangar.SwitchShip(ship.id, ship.layout);
            }
            SettingValues *settings = G_->GetSettings();
            settings->difficulty = code.difficulty;
            hangar.easyButton.SetActive(code.difficulty != 0);   // (FTL's: the one chosen can't be clicked)
            hangar.normalButton.SetActive(code.difficulty != 1);
            hangar.hardButton.SetActive(code.difficulty != 2);
            settings->bDlcEnabled = code.advanced;
            if (hangar.currentShip) hangar.currentShip->CheckDlcEnabled();
            hangar.advancedOffButton.SetActive(code.advanced);
            hangar.advancedOnButton.SetActive(!code.advanced);
            SeedInputBox::seedInput->SetText(std::to_string(code.seed));
            // (The caret at its end: FTL's SetText leaves it where it was, perhaps past the new text's end.)
            SeedInputBox::seedInput->pos = SeedInputBox::seedInput->lastPos = (int)std::to_string(code.seed).size();
            SeedInputBox::seedInput->prompt = "";   // (as a click into the box leaves it)
            SeedInputBox::firstClick = false;
            std::string differs = Differs(hangar, code);
            if (!differs.empty())
            {
                problem = "The hangar didn't take the run's " + differs + ".";
                Log("Cycle: the hangar didn't take the run's %s (ship %s)", differs.c_str(),
                    hangar.currentShip ? hangar.currentShip->myBlueprint.blueprintName.c_str() : "none");
                return false;
            }
            return true;
        }

        static void Ask(const std::string &typed);

        // A key's name as the window says it ("Space", "P", "F5").
        static std::string KeyLabel(int key)
        {
            if (key == 32) return "Space";
            if (key == 13) return "Enter";
            if (key == 9) return "Tab";
            if (key > 32 && key < 127) return std::string(1, (char)std::toupper(key));
            if (key >= 282 && key <= 296) return "F" + std::to_string(key - 281);
            if (key >= 256 && key <= 265) return "Keypad " + std::to_string(key - 256);
            return "key " + std::to_string(key);
        }

        // The hangar set up as the code says (pausing off if the player asked for it): false if it couldn't be.
        static bool SetUp(const Code &code, const std::string &text, bool pauseOff)
        {
            std::string problem;
            if (!Apply(code, problem))
            {
                Log("Cycle: the code %s can't be set up: %s", InLog(text).c_str(), problem.c_str());
                Windows::ShowNotice("RUN CODE", problem, {"OK"});
                return false;
            }
            g_code = code;
            g_text = text;
            g_set = true;
            g_pauseOff = code.noPause && pauseOff;
            Log("Cycle: the code %s set up the hangar: %s", InLog(text).c_str(), Describe(code).c_str());
            if (code.noPause) Log("Cycle: pausing %s for the run", g_pauseOff ? "off" : "kept");
            return true;
        }

        // A code typed: the run it names, to start or not: "Tournament run:" or "Cycle run:", then the difficulty, the
        // ship and the seed in bold; for a no-pause cycle code a checkbox that disables the pause key. START RUN sets the hangar up as the code says and starts the run.
        static void Enter(const std::string &typed)
        {
            Code code;
            std::string text, problem;
            if (!Decode(typed, code, text, problem))
            {
                // (Not what was typed or pasted: the clipboard may have held anything. Its length says enough.)
                Log("Cycle: what was entered (%u characters) isn't a code: %s", (unsigned)typed.size(),
                    problem.compare(0, 1, "\"") == 0 ? "a character that isn't in codes" : problem.c_str());
                Windows::ShowNotice("RUN CODE", problem, {"TRY AGAIN", "CANCEL"}, [typed](int button) {
                    if (button == 0) Ask(typed);
                });
                return;
            }
            const std::string bold = Bold(code);
            std::string note;
            const bool locked = !Unlocked(code);
            if (locked)
            {
                Log("Cycle: the code %s is for the %s, which the profile hasn't unlocked: asked", InLog(text).c_str(), SHIPS[code.ship].name);
                note = LockedNote(code);
            }
            if (!Recorder::Enabled()) note += std::string(note.empty() ? "" : "\n") + "Rewind's recording is off (OPTIONS): this run would have no demo.";
            // (A cycle code's only: a tournament run without a pause just counts on the no-pause boards too.)
            std::string check = code.noPause && code.version == 1 ? "Disable the pause button (" + KeyLabel((int)Settings::GetHotkey("pause")) + ")" : "";
            Log("Cycle: the code %s: %s", InLog(text).c_str(), Describe(code).c_str());
            Windows::ShowRun("RUN CODE", code.version == 2 ? "Tournament run:" : "Cycle run:", bold, note, check,
                             [code, text, locked](bool start, bool checked) {
                                 if (!start)
                                 {
                                     Log("Cycle: the code %s not set up (%s)", InLog(text).c_str(), locked ? "the ship isn't unlocked" : "cancelled");
                                     return;
                                 }
                                 if (!SetUp(code, text, checked)) return;
                                 Log("Cycle: START RUN: the run of %s starts", InLog(text).c_str());
                                 G_->GetCApp()->menu.shipBuilder.Finish();   // (as START does)
                             });
        }

        static void Ask(const std::string &typed)
        {
            Windows::ShowPrompt("RUN CODE", "The run's code from ftlrewind.link (a cycle's or a tournament's):", typed, 32, Enter, true);
        }

        // What a demo's META says of its run, as a run to set up.
        static bool RunOf(const Library::Summary &demo, Code &run, std::string &problem)
        {
            const std::string ship = demo.Meta("ship"), seed = demo.Meta("run_seed"), difficulty = demo.Meta("difficulty");
            run = Code();
            run.ship = -1;
            for (int i = 0; i < SHIP_COUNT; ++i)
            {
                if (ship == SHIPS[i].blueprint) run.ship = i;
            }
            if (run.ship < 0) problem = "Its ship isn't one of FTL's own.";
            else if (seed.empty() || seed.size() > 10 || seed.find_first_not_of("0123456789") != std::string::npos ||
                     std::strtoull(seed.c_str(), nullptr, 10) > 0xFFFFFFFFull)
                problem = "This demo doesn't say its run's seed.";
            else if (difficulty != "0" && difficulty != "1" && difficulty != "2") problem = "This demo doesn't say its run's difficulty.";
            else
            {
                run.seed = (uint32_t)std::strtoull(seed.c_str(), nullptr, 10);
                run.difficulty = difficulty[0] - '0';
                run.advanced = demo.Meta("advanced_edition") != "0";
                return true;
            }
            return false;
        }

        std::string CantPlayAgain(const Library::Summary &demo)
        {
            Code run;
            std::string problem;
            return !demo.error.empty() ? demo.error : RunOf(demo, run, problem) ? std::string() : problem;
        }

        void PlayAgain(const Library::Summary &demo, std::function<void()> leave)
        {
            Code run;
            std::string problem;
            if (!RunOf(demo, run, problem)) return;
            std::string note = "It meets the same sectors, beacons and stores. The demo stays as it is.";
            if (!Unlocked(run)) note += "\n" + LockedNote(run);
            if (demo.otherData) note += "\nThe demo was recorded under other rules than the game plays now: the map may be another.";
            if (G_->GetCApp()->menu.SaveFileExists()) note += "\nYou have a saved run: this one takes its place.";
            if (!Recorder::Enabled()) note += "\nRewind's recording is off (OPTIONS): this run would have no demo.";
            std::string said = note;
            std::replace(said.begin(), said.end(), '\n', ' ');
            Log("Cycle: PLAY AGAIN for %s: %s. %s", demo.file.c_str(), Describe(run).c_str(), said.c_str());
            Windows::ShowRun("PLAY AGAIN", "A new run with this demo's ship and map:", Bold(run), note, "", [run, leave](bool start, bool) {
                if (!start) return;
                leave();
                // (As a player opens the hangar, sets it up and clicks START. A hangar that didn't take it stays open. Where a
                // saved run is given up for this one, its demo's window asks over the hangar first: HangarTick waits for it.)
                ShipBuilder &hangar = G_->GetCApp()->menu.shipBuilder;
                hangar.Open();
                std::string problem;
                if (!Apply(run, problem))
                {
                    Windows::ShowNotice("PLAY AGAIN", problem, {"OK"});
                    return;
                }
                g_startNext = true;
            });
        }

        void HangarTick()
        {
            if (!g_startNext || Windows::IsOpen()) return;
            g_startNext = false;
            ShipBuilder &hangar = G_->GetCApp()->menu.shipBuilder;
            if (!hangar.bOpen || Player::Watching() || Input::GetMode() != Input::Mode::Off) return;
            Log("Cycle: PLAY AGAIN: the run starts (seed %s)", SeedInputBox::seedInput ? SeedInputBox::seedInput->GetText().c_str() : "?");
            hangar.Finish();
        }

        // The hangar as a player uses it: no demo watched, nothing else of the hangar's open, the seed box there.
        static bool Visible()
        {
            CApp *app = G_->GetCApp();
            if (!app || !app->menu.bOpen || Player::Watching() || Input::GetMode() != Input::Mode::Off)
                return false;
            ShipBuilder &hangar = app->menu.shipBuilder;
            return hangar.bOpen && !hangar.introScreen.bOpen && !hangar.shipSelect.bOpen && !hangar.bRenaming &&
                   SeedInputBox::seedInput && SeedInputBox::seedsEnabled;
        }

        void HangarOpens()
        {
            g_set = false;   // (the hangar empties the seed box)
            g_armed = false;
            g_startNext = false;
        }

        void HangarOpened()
        {
            // (FTL's hangar keeps the last ship it showed. Not in a demo's own hangar: that is the demo's.)
            ShipBuilder &hangar = G_->GetCApp()->menu.shipBuilder;
            if (Input::GetMode() != Input::Mode::Off || Player::Watching() || hangar.currentShipId < 0 || hangar.currentShipId >= 10 ||
                G_->GetScoreKeeper()->GetShipUnlocked(hangar.currentShipId, hangar.currentType))
                return;
            Log("Cycle: the hangar opened on a ship the profile hasn't unlocked (%d, layout %d): the Kestrel A instead",
                hangar.currentShipId, hangar.currentType);
            if (hangar.currentShip) hangar.currentShip->destructor2();
            hangar.currentShipId = 0;
            hangar.SwitchShip(0, 0);
        }

        void RenderHangar()
        {
            if (!Visible())
            {
                g_button = Style::Box();
                return;
            }
            g_button = Style::Box(BUTTON_X, BUTTON_Y, BUTTON_W, BUTTON_H);
            bool hover = Windows::Hover(g_button) && !Windows::IsOpen();
            Style::Button(BUTTON_X, BUTTON_Y, BUTTON_W, BUTTON_H, "RUN CODE", 12,
                          hover ? Style::Look::Hover : g_set ? Style::Look::Pressed : Style::Look::Idle);
            if (g_set)
            {
                // What it set, while the hangar is still so (otherwise what changed: the run won't be the cycle's).
                std::string differs = Differs(G_->GetCApp()->menu.shipBuilder, g_code);
                std::string text = !differs.empty() ? "Not the " + Kind(g_code) + ": the " + differs + " changed"
                                   : Kind(g_code, true) + ": " + Describe(g_code) + (g_pauseOff ? " (pausing off)" : "") +
                                         (Unlocked(g_code) ? "" : "; the ship isn't unlocked");
                float w = (float)freetype::easy_measureWidth(10, text) + 12.f;
                Style::Label(BUTTON_X + BUTTON_W - w, BUTTON_Y + BUTTON_H + 4.f, 16.f, text, 10,
                             differs.empty() ? GL_Color(1.f, 0.84f, 0.3f, 1.f) : GL_Color(1.f, 0.45f, 0.35f, 1.f));
            }
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // START with a code set up and the hangar changed since: the run wouldn't be the code's. Asked first.
        static bool StartAsks(int x, int y)
        {
            if (!g_set) return false;
            ShipBuilder &hangar = G_->GetCApp()->menu.shipBuilder;
            const Globals::Rect &start = hangar.startButton.hitbox;
            if (!hangar.startButton.bActive || x < start.x || x >= start.x + start.w || y < start.y || y >= start.y + start.h) return false;
            std::string differs = Differs(hangar, g_code);
            if (differs.empty()) return false;
            Log("Cycle: START with the %s changed since the code %s was set up: asked", differs.c_str(), InLog(g_text).c_str());
            Windows::ShowNotice("RUN CODE",
                                "Since the code " + g_text + " was entered, the " + differs + " changed.\n\n"
                                "This run would NOT be the code's " + Kind(g_code) + ": its demo won't carry the code, and it "
                                "counts for nothing on ftlrewind.link.\n\n"
                                "Go back to enter the code again (RUN CODE), or start this run anyway?",
                                {"GO BACK", "START ANYWAY"}, [](int button) {
                                    if (button != 1)
                                    {
                                        Log("Cycle: not started (the hangar isn't as the code says)");
                                        return;
                                    }
                                    Log("Cycle: started anyway, without the code %s", InLog(g_text).c_str());
                                    g_set = false;
                                    G_->GetCApp()->menu.shipBuilder.Finish();   // (as START does)
                                });
            return true;
        }

        bool HangarClick(int x, int y)
        {
            if (Windows::IsOpen() || !Visible()) return false;
            if (StartAsks(x, y)) return true;
            if (!g_button.Contains(x, y)) return false;
            Ask(std::string());
            return true;
        }

        void RunBegins()
        {
            g_armed = false;
            if (!g_set) return;
            g_set = false;
            WorldManager *world = G_->GetWorld();
            ShipManager *ship = world && world->playerShip ? world->playerShip->shipManager : nullptr;
            SettingValues *settings = G_->GetSettings();
            const char *differs = !ship || ship->myBlueprint.blueprintName != SHIPS[g_code.ship].blueprint ? "ship"
                                  : settings->difficulty != g_code.difficulty                             ? "difficulty"
                                  : settings->bDlcEnabled != g_code.advanced                              ? "Advanced Edition"
                                  : !Global::isCustomSeed || Global::currentSeed != g_code.seed          ? "seed"
                                                                                                          : nullptr;
            g_armed = !differs;
            g_armedPauseOff = g_armed && g_pauseOff;
            if (g_armed)
            {
                Log("Cycle: the run is the %s of %s (%s)%s", Kind(g_code).c_str(), InLog(g_text).c_str(), Describe(g_code).c_str(),
                    g_armedPauseOff ? ", pausing off" : "");
            }
            else Log("Cycle: the run isn't set up as %s says (its %s): its demo won't have the code", InLog(g_text).c_str(), differs);
        }

        void DemoBegins()
        {
            if (!g_armed) return;
            Input::SetMeta("cycle_code", g_text);
            if (g_armedPauseOff) Input::SetMeta("pausing_off", "1");
            g_armed = false;   // (the demo's META has it from now on)
        }

        // FTL's Restart: a new run in the same demo, with the same ship and settings and, as the seed box still holds
        // the code's seed, on the same seed. Checked all the same: a run that isn't the code's must not carry the code.
        void Restarted()
        {
            if (Input::GetMode() != Input::Mode::Record) return;
            std::string typed = Input::GetMeta("cycle_code"), text, problem;
            Code code;
            if (typed.empty() || !Decode(typed, code, text, problem)) return;
            WorldManager *world = G_->GetWorld();
            ShipManager *ship = world && world->playerShip ? world->playerShip->shipManager : nullptr;
            SettingValues *settings = G_->GetSettings();
            const char *differs = !ship || ship->myBlueprint.blueprintName != SHIPS[code.ship].blueprint ? "ship"
                                  : settings->difficulty != code.difficulty                            ? "difficulty"
                                  : settings->bDlcEnabled != code.advanced                             ? "Advanced Edition"
                                  : !Global::isCustomSeed || Global::currentSeed != code.seed         ? "seed"
                                                                                                       : nullptr;
            if (!differs)
            {
                Log("Cycle: FTL's Restart: the new run is still the %s of %s (seed %u)", Kind(code).c_str(), InLog(text).c_str(), Global::currentSeed);
                return;
            }
            Log("Cycle: FTL's Restart: the new run isn't as %s says (its %s): the demo gives the code up", InLog(text).c_str(), differs);
            Input::SetMeta("cycle_code", "");
            Input::SetMeta("pausing_off", "");
        }

        // The run's code ("" if none): its demo's, or (before the demo begins, or without one) the hangar's.
        static std::string RunCode(bool &pauseOff)
        {
            CApp *app = G_->GetCApp();
            pauseOff = false;
            if (!app || app->menu.bOpen || !app->world || !app->world->bStartedGame || Player::Watching()) return "";
            if (Input::GetMode() == Input::Mode::Record)
            {
                pauseOff = Input::GetMeta("pausing_off") == "1";
                return Input::GetMeta("cycle_code");
            }
            pauseOff = g_armedPauseOff;
            return Input::GetMode() == Input::Mode::Off && g_armed ? g_text : "";
        }

        bool PausingOff()
        {
            bool off;
            Code code;
            std::string typed = RunCode(off), text, problem;
            return off && Decode(typed, code, text, problem) && code.noPause;
        }

        bool PauseKey(int key)
        {
            if (key != (int)Settings::GetHotkey("pause") || !PausingOff()) return false;
            // (Paused all the same, by the window's focus or else: the key still takes the pause away.)
            CommandGui *gui = G_->GetCApp()->gui;
            if (gui && gui->bPaused) return false;
            Log("Cycle: the pause key at tick %u: pausing is off for this run", Input::RunTick());
            return true;
        }

        // At the top of the screen, under the run's timer if it is shown (`top`: its bottom).
        // Only in FTL's menu (Escape): the run itself looks as FTL's does.
        void Render(float top)
        {
            CApp *app = G_->GetCApp();
            bool recording = Input::GetMode() == Input::Mode::Record, off;
            std::string typed = RunCode(off), text, problem;
            Code code;
            if (typed.empty() || !app->gui || !app->gui->menuBox.bOpen || !Decode(typed, code, text, problem)) return;
            bool paused = code.noPause && recording && Input::GetMeta("paused") == "1";
            std::string label = std::string(code.version == 2 ? "TOURNAMENT RUN " : "CYCLE RUN ") + text + ": " + Describe(code) +
                                (off ? " (pausing off)" : "") +
                                (!paused ? "" : code.version == 2 ? ". PAUSED: THIS RUN COUNTS FOR PAUSE ALLOWED ONLY"
                                                                   : ". PAUSED: THIS RUN FAILS ITS CYCLE");
            float w = (float)freetype::easy_measureWidth(10, label) + 12.f;
            // (Red for a paused cycle run, which fails its cycle; a paused tournament run broke no rule.)
            Style::Label(640.f - w / 2.f, top > 0.f ? top + 2.f : 1.f, 16.f, label, 10,
                         paused && code.version != 2 ? GL_Color(1.f, 0.45f, 0.35f, 1.f) : GL_Color(1.f, 0.84f, 0.3f, 1.f));
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }
    }
}
