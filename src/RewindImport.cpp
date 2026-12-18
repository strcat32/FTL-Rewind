#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cstdio>

// Importing the player's progress. FTL's own folder (Windows: Documents\My Games\FasterThanLight\; Linux:
// ~/.local/share/FasterThanLight/) is only read: what it holds is listed, and the set the player picks is copied into a new profile
// of Rewind's.
//   - FTL's: ae_prof.sav, its run continue.sav: they go on as they are (FTL: Rewind plays FTL's own files; a run
//     continued from FTL's save gets a seed of its own, RewindSeeds.cpp).
//   - FTL: Hyperspace's (prefix "hs": hs_prof.sav, hs_continue.sav, ...): only its ship unlocks, after a warning (runs
//     under Hyperspace and vanilla FTL aren't comparable): the new profile's ae_prof.sav is written from hs_prof.sav
//     (FromHyperspace), its run stays behind.
//   - Hyperspace mods' (hs_<mod>_..., Multiverse's for one): listed, not importable.
//   FTL's settings.ini (the screen, the sound, the controls) stays: every profile plays with the game's own (in the
//   game folder; on Linux in Rewind's folder).
// From the profile manager (IMPORT), and on the first start (a new Rewind folder) when there is something to import
// and FTL's own profile isn't offered (which plays FTL's folder itself: Profiles). FTL's folder can be another one
// (rewind.cfg "ftl_folder").
namespace Rewind
{
    namespace Import
    {
        struct Set
        {
            std::string kind;            // as listed
            std::string prefix;          // "" (FTL's), "hs" (Hyperspace's), "hs_<mod>"
            std::vector<std::string> files;
            std::string lastPlay;
            bool run = false;            // a run saved for Continue
            bool importable = false;
            std::string note;
        };

        static std::string FtlFolder()
        {
            std::string folder = Config("ftl_folder");
            if (!folder.empty())
            {
                if (!Files::IsAbsolute(folder)) folder = Files::CurrentFolder() + "/" + folder;
            }
            else
            {
                std::string games = Files::GamesFolder();
                if (games.empty()) return std::string();
                folder = games + "/FasterThanLight";
            }
            for (char &c : folder)
            {
                if (c == '\\') c = '/';
            }
            if (folder.back() != '/') folder += '/';
            return folder;
        }

        static bool Exists(const std::string &path) { return Files::Exists(path); }
        static uint64_t Written(const std::string &path) { return Files::Written(path); }
        static std::string When(uint64_t time) { return Files::When(time); }

        // A set: its files that are there (the profile first), the last play the newest of them.
        static Set Gather(const std::string &folder, const std::string &kind, const std::string &prefix, const std::vector<std::string> &names)
        {
            Set s;
            s.kind = kind;
            s.prefix = prefix;
            uint64_t newest = 0;
            for (const std::string &name : names)
            {
                if (!Exists(folder + name)) continue;
                s.files.push_back(name);
                uint64_t t = Written(folder + name);
                if (t > newest) newest = t;
                if (name.find("continue") != std::string::npos) s.run = true;
            }
            s.lastPlay = When(newest);
            return s;
        }

        // ---- Hyperspace's ship unlocks

        // hs_prof.sav is vanilla FTL's format 9 (RewindProfiles.cpp's ExportVanilla describes it) with Hyperspace's
        // own parts in it, per the version in hs_version.sav (absent: 0; Hyperspace 1.x writes 4), as its
        // AchievementTracker::LoadProfile / SaveProfile and ScoreKeeper::Save hooks read and write them:
        //   after the vanilla achievements: its ship unlocks (1: a list of names; 2 and on: names, quest ships, ship
        //     victories, custom ship victories), its own achievements (3 and on), its ship scores (1 and on), its meta
        //     variables (3 and on);
        //   then FTL's 12 ships' layouts A and C, and the rest as vanilla's;
        //   at the very end (4 and on): the 12 ships' layout B unlocked.
        // The new ae_prof.sav gets the ship unlocks only: the layouts A and C, and the ships' own achievements (vanilla
        // FTL unlocks layout B from two of a ship's three; their victories aren't taken). No scores, statistics, crew
        // records or other achievements.
        struct Reader
        {
            std::string data;
            size_t at = 0;
            bool bad = false;

            int I32()
            {
                if (at + 4 > data.size())
                {
                    bad = true;
                    at = data.size();
                    return 0;
                }
                uint32_t v = 0;
                for (int b = 0; b < 4; ++b) v |= (uint32_t)(uint8_t)data[at + b] << (8 * b);
                at += 4;
                return (int)v;
            }
            std::string Text()
            {
                int n = I32();
                if (n < 0 || at + (size_t)n > data.size())
                {
                    bad = true;
                    at = data.size();
                    return std::string();
                }
                std::string s = data.substr(at, (size_t)n);
                at += (size_t)n;
                return s;
            }
            int Count()   // a list's length (a sane one, or the file is bad)
            {
                int n = I32();
                if (n < 0 || n > 100000) bad = true;
                return bad ? 0 : n;
            }
            void Pairs()   // texts with a number each
            {
                for (int i = Count(); i > 0 && !bad; --i)
                {
                    Text();
                    I32();
                }
            }
            void Scores(int count)
            {
                for (int i = 0; i < count && !bad; ++i)
                {
                    Text();
                    Text();
                    for (int k = 0; k < 5; ++k) I32();
                }
            }
        };

        static bool ReadFile(const std::string &path, std::string &out)
        {
            std::ifstream in(path, std::ios::binary);
            if (!in) return false;
            out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            return true;
        }

        // The new ae_prof.sav's bytes from FTL's folder's hs_prof.sav; empty (and `error`) if it can't be read.
        static std::string FromHyperspace(const std::string &folder, std::string &error)
        {
            int version = 0;
            std::string versionFile;
            if (ReadFile(folder + "hs_version.sav", versionFile) && versionFile.size() >= 4)
            {
                Reader v;
                v.data = versionFile;
                version = v.I32();
            }
            Reader r;
            if (!ReadFile(folder + "hs_prof.sav", r.data))
            {
                error = "hs_prof.sav can't be read";
                return std::string();
            }
            if (version < 0 || version > 4)
            {
                error = "Hyperspace's format " + std::to_string(version) + " isn't known";
                return std::string();
            }
            if (r.I32() != 9)
            {
                error = "hs_prof.sav isn't in FTL's format 9";
                return std::string();
            }
            int opened = r.I32();
            struct Ach
            {
                std::string id;
                int difficulty;
            };
            std::vector<Ach> achievements;
            for (int i = r.Count(); i > 0 && !r.bad; --i)
            {
                Ach a;
                a.id = r.Text();
                a.difficulty = r.I32();
                if (a.id.find("_VICTORY") != std::string::npos)
                {
                    for (int k = 0; k < 3; ++k) r.I32();
                }
                achievements.push_back(a);
            }
            if (version >= 1)
            {
                for (int i = r.Count(); i > 0 && !r.bad; --i) r.Text();
            }
            if (version >= 2)
            {
                r.Pairs();
                r.Pairs();
                for (int i = r.Count(); i > 0 && !r.bad; --i)
                {
                    r.Text();
                    r.Pairs();
                }
            }
            if (version >= 3) r.Pairs();
            if (version >= 1)
            {
                for (int i = r.Count(); i > 0 && !r.bad; --i)
                {
                    r.Text();
                    r.Scores(r.Count());
                }
            }
            if (version >= 3) r.Pairs();
            const int SHIPS = 12;
            int layoutA[SHIPS], layoutC[SHIPS], layoutB[SHIPS] = {};
            for (int ship = 0; ship < SHIPS; ++ship)
            {
                layoutA[ship] = r.I32() ? 1 : 0;
                layoutC[ship] = r.I32() ? 1 : 0;
            }
            // (The rest only to check the file is read as written, and for the log: Hyperspace's layout B.)
            r.Scores(r.Count());
            r.Scores(r.Count());
            for (int i = 0; i < 4 + 4 + 2; ++i) r.I32();
            for (int i = 0; i < 5 && !r.bad; ++i)
            {
                r.I32();
                r.Text();
                r.Text();
                r.I32();
            }
            if (version >= 4)
            {
                for (int ship = 0; ship < SHIPS; ++ship) layoutB[ship] = r.I32() ? 1 : 0;
            }
            if (r.bad || r.at != r.data.size())
            {
                error = "hs_prof.sav isn't as Hyperspace (format " + std::to_string(version) + ") writes it";
                return std::string();
            }

            // The ships' own achievements, as FTL knows them (achievements.xml's <ship>).
            AchievementTracker *tracker = G_->GetAchievementTracker();
            if (!tracker || tracker->achievements.empty())
            {
                error = "the game's achievements aren't there";
                return std::string();
            }
            std::vector<Ach> kept;
            std::string keptIds;
            for (const Ach &a : achievements)
            {
                for (CAchievement *known : tracker->achievements)
                {
                    if (!known || known->name_id != a.id || known->ship.empty() || a.id.find("_VICTORY") != std::string::npos) continue;
                    kept.push_back(a);
                    keptIds += (keptIds.empty() ? "" : " ") + a.id;
                    break;
                }
            }

            std::string out;
            auto i32 = [&out](int v) {
                for (int b = 0; b < 4; ++b) out += (char)((uint32_t)v >> (8 * b) & 0xff);
            };
            i32(9);
            i32(opened);
            i32((int)kept.size());
            for (const Ach &a : kept)
            {
                i32((int)a.id.size());
                out += a.id;
                i32(a.difficulty);
            }
            std::string a, b, c;
            for (int ship = 0; ship < SHIPS; ++ship)
            {
                i32(layoutA[ship]);
                i32(layoutC[ship]);
                a += (char)('0' + layoutA[ship]);
                b += (char)('0' + layoutB[ship]);
                c += (char)('0' + layoutC[ship]);
            }
            i32(0);   // top scores
            i32(0);   // the ships' bests
            for (int i = 0; i < 4 + 4 + 2; ++i) i32(0);   // statistics, games played, victories
            for (int i = 0; i < 5; ++i)   // crew records: none
            {
                i32(0);
                i32(0);
                i32(0);
                i32(0);
            }
            Log("Import: Hyperspace's hs_prof.sav (format %d, %u bytes): layout A %s, layout C %s; layout B (Hyperspace's) %s; "
                "%u of %u achievements kept (the ships'): %s", version, (unsigned)r.data.size(), a.c_str(), c.c_str(),
                version >= 4 ? b.c_str() : "not saved", (unsigned)kept.size(), (unsigned)achievements.size(), keptIds.empty() ? "none" : keptIds.c_str());
            return out;
        }

        static std::vector<Set> Find()
        {
            std::vector<Set> sets;
            std::string folder = FtlFolder();
            if (folder.empty()) return sets;
            if (Exists(folder + "ae_prof.sav"))
            {
                Set s = Gather(folder, "FTL", "", {"ae_prof.sav", "continue.sav"});
                s.importable = true;
                sets.push_back(s);
            }
            if (Exists(folder + "hs_prof.sav"))
            {
                Set s = Gather(folder, "Hyperspace", "hs", {"hs_prof.sav", "hs_prof_backup.sav", "hs_version.sav", "hs_continue.sav"});
                s.importable = true;
                s.note = "Only its ship unlocks come along: Hyperspace's runs aren't vanilla FTL's.";
                sets.push_back(s);
            }
            // Hyperspace mods' (hs_<mod>_prof.sav): listed, not importable.
            for (const Files::Entry &e : Files::List(folder, "hs_*_prof.sav"))
            {
                const std::string &name = e.name;
                if (e.folder || name.size() <= 12 || name.compare(name.size() - 9, 9, "_prof.sav") != 0 || name == "hs_prof.sav") continue;
                std::string prefix = name.substr(0, name.size() - 9);
                if (prefix.find("_prof") != std::string::npos) continue;   // (hs_prof_backup.sav and the like)
                Set s = Gather(folder, "Hyperspace mod \"" + prefix.substr(3) + "\"", prefix,
                               {prefix + "_prof.sav", prefix + "_version.sav", prefix + "_continue.sav"});
                s.note = "Mods' progress can't be imported: FTL: Rewind plays FTL's own files.";
                sets.push_back(s);
            }
            return sets;
        }

        static bool AnyImportable()
        {
            for (const Set &s : Find())
            {
                if (s.importable) return true;
            }
            return false;
        }

        // The set into a new profile: its files copied (Hyperspace's: ae_prof.sav written from hs_prof.sav, its run
        // left behind), nothing of FTL's folder written. Empty (and `error`) if Hyperspace's profile can't be read.
        static std::string Copy(const Set &s, const std::string &name, std::string &error)
        {
            std::string from = FtlFolder();
            std::string profile;
            if (s.prefix == "hs")
            {
                profile = FromHyperspace(from, error);
                if (profile.empty())
                {
                    Log("Import: Hyperspace's progress NOT imported: %s", error.c_str());
                    return std::string();
                }
            }
            std::string id = Profiles::Create(name);
            if (id.empty())
            {
                error = "the new profile's folder can't be made";
                return std::string();
            }
            std::string to = Profiles::Folder(id);
            int copied = 0, files = 0;
            if (s.prefix == "hs")
            {
                ++files;
                std::ofstream out(to + "ae_prof.sav", std::ios::binary);
                out.write(profile.data(), (std::streamsize)profile.size());
                out.close();
                if (out) ++copied;
                else Log("Import: ae_prof.sav NOT written");
            }
            for (const std::string &file : s.files)
            {
                if (s.prefix == "hs") continue;   // (its progress is the ae_prof.sav above)
                ++files;
                if (Files::CopyNew(from + file, to + file)) ++copied;
                else Log("Import: %s NOT copied (%lu)", file.c_str(), Files::LastError());
            }
            Log("Import: %s's progress into \"%s\": %d of %d files", s.kind.c_str(), name.c_str(), copied, files);
            return id;
        }

        struct Window : Windows::Window
        {
            std::vector<Set> sets;
            Windows::List list;
            Windows::Button cancel, import;
            std::function<void()> imported;
            bool welcome = false;

            Window()
            {
                sets = Find();
                list.name = "set";
                list.rowHeight = 46.f;
                cancel.name = "cancel";
                import.name = "import";
                import.label = "IMPORT";
                for (size_t i = 0; i < sets.size(); ++i)
                {
                    if (list.picked < 0 && sets[i].importable) list.picked = (int)i;
                }
                list.count = (int)sets.size();
                std::string all;
                for (const Set &s : sets)
                {
                    all += (all.empty() ? "" : "; ") + s.kind + " (" + s.lastPlay + ", " + std::to_string(s.files.size()) + " files" +
                           (s.run ? ", a run" : "") + (s.importable ? "" : ", not importable") + ")";
                }
                Log("Import: in %s: %s", FtlFolder().c_str(), all.empty() ? "nothing" : all.c_str());
            }

            std::string Name() const override { return "import"; }

            void Render() override
            {
                const float w = 900.f, h = 430.f, x = (1280.f - w) / 2.f, y = 150.f;
                const float lx = x + 30.f, lw = w - 60.f;
                Style::Dialog(x, y, w, h, welcome ? "WELCOME" : "IMPORT");
                const GL_Color soft(0.7f, 0.73f, 0.77f, 1.f), white(1.f, 1.f, 1.f, 1.f), grey(0.55f, 0.57f, 0.6f, 1.f);
                CSurface::GL_SetColor(soft);
                std::string first = sets.empty() ? "Nothing to import was found in FTL's folder:"
                                  : welcome ? "Welcome to FTL: Rewind. Your progress can go into a profile of Rewind's, to play on with it."
                                            : "Your progress, to copy into a new profile of Rewind's:";
                const std::string whole = FtlFolder();
                std::string folder = whole;
                while (folder.size() > 8 && (float)freetype::easy_measureWidth(10, "In " + folder + " (only read: it stays as it is).") > lw)
                {
                    folder = "..." + folder.substr(4);
                }
                freetype::easy_print(10, lx, y + 22.f, first);
                freetype::easy_print(10, lx, y + 38.f, "In " + folder + " (only read: it stays as it is).");
                if (folder != whole) Windows::Tip(Style::Box(lx, y + 35.f, lw, 16.f), whole);
                list.Render(lx, y + 60.f, lw, 46.f * 5 + 8.f, [&](int index, float rx, float ry, float rw, float rh) {
                    const Set &s = sets[index];
                    CSurface::GL_SetColor(s.importable ? white : grey);
                    Windows::PrintFit(12, rx + 10.f, ry + 6.f, s.kind == "FTL" ? std::string("FTL (vanilla)") : s.kind, 310.f);
                    freetype::easy_print(10, rx + 330.f, ry + 8.f, "last played " + s.lastPlay);
                    freetype::easy_print(10, rx + 560.f, ry + 8.f, s.run ? "a run in progress" : "no run in progress");
                    CSurface::GL_SetColor(s.importable && s.note.empty() ? soft : GL_Color(1.f, 0.8f, 0.45f, 1.f));
                    Windows::PrintFit(10, rx + 10.f, ry + 26.f, !s.note.empty() ? s.note : std::string("Copied into a new profile, as it is."), rw - 20.f);
                    (void)rh;
                });
                const Set *picked = list.picked >= 0 && list.picked < (int)sets.size() ? &sets[list.picked] : nullptr;
                cancel.label = welcome ? "START FRESH" : "CANCEL";
                cancel.Render(x + w - 30.f - 160.f - 12.f - 170.f, y + h - 64.f, 170.f, 34.f);
                import.enabled = picked && picked->importable;
                import.Render(x + w - 30.f - 160.f, y + h - 64.f, 160.f, 34.f);
                CSurface::GL_SetColor(white);
            }

            void Import()
            {
                if (list.picked < 0 || list.picked >= (int)sets.size() || !sets[list.picked].importable) return;
                Set s = sets[list.picked];
                std::function<void()> done = imported;
                Close();
                auto ask = [s, done]() {
                    Windows::ShowPrompt("IMPORT", "The new profile's name:", s.kind + " progress", 32, [s, done](const std::string &name) {   // ("FTL progress")
                        if (name.empty()) return;
                        std::string error, id = Copy(s, name, error);
                        if (id.empty())
                        {
                            Windows::ShowNotice("NOT IMPORTED", s.kind + "'s progress can't be imported: " + error + ".", {"OK"});
                            return;
                        }
                        if (done) done();
                        std::string text = "\"" + name + "\" has " + s.kind + "'s progress. The game starts again to play it.";
                        if (s.prefix == "hs") text = "\"" + name + "\" has Hyperspace's ship unlocks. The game starts again to play it.";
                        else if (!s.note.empty()) text += " " + s.note;
                        Windows::ShowNotice("IMPORTED", text, {"SWITCH", "LATER"}, [id](int choice) {
                            if (choice == 0) Profiles::Switch(id);
                        });
                    });
                };
                if (s.prefix != "hs")
                {
                    ask();
                    return;
                }
                // Hyperspace's: what comes along, and why, before anything happens.
                Windows::ShowNotice("IMPORT FROM HYPERSPACE",
                                    "Runs under Hyperspace and under vanilla FTL aren't comparable: some game mechanics differ.\n\n"
                                    "So only the ship unlocks come along: the ships' layouts A and C, and the ships' own "
                                    "achievements, which unlock layout B. Scores, statistics, the other achievements and the run "
                                    "in progress stay behind.\n\nImport the ship unlocks?",
                                    {"IMPORT", "CANCEL"}, [ask](int choice) {
                                        if (choice == 0) ask();
                                    });
            }

            void Click(int x, int y) override
            {
                if (list.Click(x, y) >= 0) return;
                if (import.Hit(x, y)) Import();
                else if (cancel.Hit(x, y)) Close();
            }

            void Wheel(int steps) override { list.Wheel(steps); }

            void Key(int key) override
            {
                if (key == 27) Close();
                else if (key == 13 || key == 271) Import();
                else list.Key(key);
            }
        };

        void Open(std::function<void()> imported)
        {
            Window *w = new Window();
            w->imported = imported;
            Windows::Open(w);
        }

        // The first start (a new Rewind folder), once. It plays FTL's own profile (Profiles): the welcome says what
        // Rewind does, and asks whether to play on with that profile (Enter's, yellow) or to open the profile manager
        // (NEW makes one of Rewind's, SWITCH plays it). Where FTL's own profile isn't offered, the first start made a
        // profile of Rewind's: the player's progress offered, when there is some.
        static void Welcome()
        {
            Windows::ShowNotice("WELCOME TO FTL: REWIND",
                                "Every run you play is recorded from now on, to watch again and rewind.\n\n"
                                "Play on with your FTL profile (backed up first), or make a new one in the profile manager.",
                                {"PLAY WITH MY FTL PROFILE", "PROFILE MANAGER"}, [](int choice) {
                                    Log("Profiles: welcome: %s", choice == 1 ? "the profile manager" : "FTL's own profile played on");
                                    if (choice == 1) Profiles::OpenManager();
                                });
            Log("Profiles: welcome on the first start, playing FTL's own profile (%s)", Profiles::FtlsFolder().c_str());
        }

        void OfferOnce()
        {
            static bool offered = false;
            if (offered || Verify::CommandLine()) return;
            offered = true;
            Log("Profiles: playing \"%s\": %s; layouts: %s", Profiles::ActiveName().c_str(), Player::ProfileSummary().c_str(),
                Player::Layouts().c_str());
            if (!Profiles::FirstStart()) return;
            if (Profiles::PlaysFtls())
            {
                Welcome();
                return;
            }
            if (!AnyImportable()) return;
            Window *w = new Window();
            w->welcome = true;
            Windows::Open(w);
            Log("Import: offered on the first start");
        }
    }
}
