#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cstdio>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#endif

// Importing the player's progress. FTL's own folder (Documents\My Games\
// FasterThanLight\) is only read: what it holds is listed, and the set the player picks is copied into a new profile
// of Rewind's.
//   - FTL's: ae_prof.sav, its run continue.sav: they go on as they are (FTL: Rewind plays FTL's own files; a run
//     continued from FTL's save gets a seed of its own, RewindSeeds.cpp).
//   - FTL: Hyperspace's (prefix "hs": hs_prof.sav, hs_continue.sav, ...) and its mods' (hs_<mod>_..., Multiverse's
//     for one): listed, not importable: Hyperspace writes its own formats, which FTL doesn't read.
//   FTL's settings.ini (the screen, the sound, the controls) goes with FTL's.
// From the profile manager (IMPORT), and on the first start (a new Rewind folder) when there is something to import.
// FTL's folder can be another one (rewind.cfg "ftl_folder").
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
#ifdef _WIN32
            std::string folder = Config("ftl_folder");
            if (!folder.empty())
            {
                if (!(folder.size() > 1 && folder[1] == ':'))
                {
                    char cwd[MAX_PATH] = {};
                    GetCurrentDirectoryA(MAX_PATH, cwd);
                    folder = std::string(cwd) + "/" + folder;
                }
            }
            else
            {
                char documents[MAX_PATH] = {};
                if (SHGetFolderPathA(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, documents) != S_OK) return std::string();
                folder = std::string(documents) + "/My Games/FasterThanLight";
            }
            for (char &c : folder)
            {
                if (c == '\\') c = '/';
            }
            if (folder.back() != '/') folder += '/';
            return folder;
#else
            return std::string();
#endif
        }

        static bool Exists(const std::string &path)
        {
#ifdef _WIN32
            return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
#else
            return false;
#endif
        }

        static FILETIME Written(const std::string &path)
        {
            FILETIME time = {0, 0};
#ifdef _WIN32
            WIN32_FILE_ATTRIBUTE_DATA data;
            if (GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &data)) time = data.ftLastWriteTime;
#endif
            return time;
        }

        static std::string When(FILETIME time)
        {
#ifdef _WIN32
            FILETIME local;
            SYSTEMTIME t;
            if ((time.dwHighDateTime == 0 && time.dwLowDateTime == 0) || !FileTimeToLocalFileTime(&time, &local) || !FileTimeToSystemTime(&local, &t)) return "?";
            char text[32];
            std::snprintf(text, sizeof(text), "%04d-%02d-%02d %02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
            return text;
#else
            return "?";
#endif
        }

        // A set: its files that are there (the profile first), the last play the newest of them.
        static Set Gather(const std::string &folder, const std::string &kind, const std::string &prefix, const std::vector<std::string> &names)
        {
            Set s;
            s.kind = kind;
            s.prefix = prefix;
            FILETIME newest = {0, 0};
            for (const std::string &name : names)
            {
                if (!Exists(folder + name)) continue;
                s.files.push_back(name);
                FILETIME t = Written(folder + name);
                if (CompareFileTime(&t, &newest) > 0) newest = t;
                if (name.find("continue") != std::string::npos) s.run = true;
            }
            s.lastPlay = When(newest);
            if (prefix.empty() && Exists(folder + "settings.ini")) s.files.push_back("settings.ini");
            return s;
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
                s.note = "Hyperspace's progress can't be imported: FTL: Rewind plays FTL's own files.";
                sets.push_back(s);
            }
#ifdef _WIN32
            // Hyperspace mods' (hs_<mod>_prof.sav): listed, not importable.
            WIN32_FIND_DATAA found;
            HANDLE search = FindFirstFileA((folder + "hs_*_prof.sav").c_str(), &found);
            if (search != INVALID_HANDLE_VALUE)
            {
                do
                {
                    std::string name = found.cFileName;
                    if (name.size() <= 12 || name.compare(name.size() - 9, 9, "_prof.sav") != 0 || name == "hs_prof.sav") continue;
                    std::string prefix = name.substr(0, name.size() - 9);
                    if (prefix.find("_prof") != std::string::npos) continue;   // (hs_prof_backup.sav and the like)
                    Set s = Gather(folder, "Hyperspace mod \"" + prefix.substr(3) + "\"", prefix,
                                   {prefix + "_prof.sav", prefix + "_version.sav", prefix + "_continue.sav"});
                    s.note = "Mods' progress can't be imported: FTL: Rewind plays FTL's own files.";
                    sets.push_back(s);
                } while (FindNextFileA(search, &found));
                FindClose(search);
            }
#endif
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

        // The set into a new profile: its files copied, nothing of FTL's folder written.
        static std::string Copy(const Set &s, const std::string &name)
        {
            std::string id = Profiles::Create(name);
            std::string from = FtlFolder(), to = Profiles::Folder(id);
            int copied = 0;
#ifdef _WIN32
            for (const std::string &file : s.files)
            {
                if (CopyFileA((from + file).c_str(), (to + file).c_str(), TRUE)) ++copied;
                else Log("Import: %s NOT copied (%lu)", file.c_str(), (unsigned long)GetLastError());
            }
#endif
            Log("Import: %s's progress into \"%s\": %d of %u files", s.kind.c_str(), name.c_str(), copied, (unsigned)s.files.size());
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
                std::string folder = FtlFolder();
                while (folder.size() > 8 && (float)freetype::easy_measureWidth(10, "In " + folder + " (only read: it stays as it is).") > lw)
                {
                    folder = "..." + folder.substr(4);
                }
                freetype::easy_print(10, lx, y + 22.f, first);
                freetype::easy_print(10, lx, y + 38.f, "In " + folder + " (only read: it stays as it is).");
                list.Render(lx, y + 60.f, lw, 46.f * 5 + 8.f, [&](int index, float rx, float ry, float rw, float rh) {
                    const Set &s = sets[index];
                    CSurface::GL_SetColor(s.importable ? white : grey);
                    freetype::easy_print(12, rx + 10.f, ry + 6.f, s.kind == "FTL" ? std::string("FTL (vanilla)") : s.kind);
                    freetype::easy_print(10, rx + 330.f, ry + 8.f, "last played " + s.lastPlay);
                    freetype::easy_print(10, rx + 560.f, ry + 8.f, s.run ? "a run in progress" : "no run in progress");
                    CSurface::GL_SetColor(s.importable && s.note.empty() ? soft : GL_Color(1.f, 0.8f, 0.45f, 1.f));
                    freetype::easy_print(10, rx + 10.f, ry + 26.f, !s.note.empty() ? s.note : "Copied into a new profile, as it is.");
                    (void)rw;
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
                Windows::ShowPrompt("IMPORT", "The new profile's name:", s.kind + " progress", 32, [s, done](const std::string &name) {   // ("FTL progress")
                    if (name.empty()) return;
                    std::string id = Copy(s, name);
                    if (done) done();
                    std::string text = "\"" + name + "\" has " + s.kind + "'s progress. The game starts again to play it.";
                    if (!s.note.empty()) text += " " + s.note;
                    Windows::ShowNotice("IMPORTED", text, {"SWITCH", "LATER"}, [id](int choice) {
                        if (choice == 0) Profiles::Switch(id);
                    });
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

        // The first start (a new Rewind folder): the player's progress offered, once, when there is some.
        void OfferOnce()
        {
            static bool offered = false;
            if (offered) return;
            offered = true;
            Log("Profiles: playing \"%s\": %s; layouts: %s", Profiles::ActiveName().c_str(), Player::ProfileSummary().c_str(),
                Player::Layouts().c_str());
            if (!Profiles::FirstStart() || !AnyImportable()) return;
            Window *w = new Window();
            w->welcome = true;
            Windows::Open(w);
            Log("Import: offered on the first start");
        }
    }
}
