#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <map>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
#endif

// Profiles. Rewind's folder (Documents\My Games\FTL-Rewind\; a development copy's
// "rewind_folder" in rewind.cfg, relative to the game folder) holds:
//   profiles.ini      the active profile, each profile's name and Rewind's own settings for it ("key value" lines,
//                     a profile's after its "[<folder>]")
//   profiles\<folder>\  a profile's folder: the game's own files only, in the game's formats and under its own
//                     names (ae_prof.sav, continue.sav), as in FTL's own folder
//   FTL's settings (settings.ini) are every profile's: on Windows in the game's folder (where FTL keeps them), on
//   Linux in Rewind's folder (the hooks on SIL's userdata_load_data and userdata_save_data at the end).
//   demos\<folder>\   a profile's demos
//   external\         demos from elsewhere (downloaded, a friend's), any profile's to watch; subfolders too
// A profile's folders are named after it (FolderName: as Windows allows). Renaming a profile renames them; the
// active one's at the next start, as the game has its folder open. Numbered folders get their names at the next
// start too.
// At start-up, before FTL reads anything, the active profile's folder becomes the game's user folder
// (the hook on FileHelper::getUserFolder below). If Rewind's folder can't be used, Rewind stops with a message instead.
//
// FTL's own profile ("FTL's own profile", profiles.ini's "ftl_own on"): the game plays in FTL's own folder
// (FtlFolder), as vanilla FTL does: the same ae_prof.sav and continue.sav, not a copy (IMPORT's is one). Rewind's own
// files for it (its mark, the playback's save, its demos) stay in Rewind's folder, under its id. The first start of a
// new Rewind folder plays it (Import::OfferOnce's welcome: play on with it, or the profile manager for a new one);
// an older Rewind folder gets it in its list. Before the game first plays it, FTL's folder's files are copied into
// backups\FTL <date>\ (Rewind stops if they can't be). It can't be renamed, deleted or exported; DUPLICATE copies its
// ae_prof.sav and continue.sav into a profile of Rewind's. FTL's settings (its controls) are the player's own: on
// Windows they are every profile's anyway, on Linux FTL's own settings.ini plays with it.
//
// The PROFILES window (from FTL's main menu) lists them: the name, the last play, the ships unlocked, a run in
// progress. NEW, RENAME, DUPLICATE (the profile's files; its demos stay with it), DELETE (the profile and its demos,
// to the Recycle Bin, asked first; not the active one), OPEN FOLDER, IMPORT (the player's progress from FTL's own
// folder, RewindImport.cpp), EXPORT (the active profile's progress as vanilla FTL writes it, into exports\ in Rewind's
// folder: ExportVanilla), and SWITCH: the game starts again with the
// picked profile (FTL reads its settings and profile only as it starts).
namespace Rewind
{
    namespace Profiles
    {
        struct Profile
        {
            std::string id, name;
            std::vector<std::pair<std::string, std::string>> settings;
        };

        static std::string g_root;                  // Rewind's folder, with '/' at the end
        static std::vector<Profile> g_profiles;
        static std::string g_active;
        static bool g_firstStart = false;           // Rewind's folder was new: its first profile made now
        static std::string g_userFolder;            // the game's user folder: the active profile's (with '/')
        static std::string g_ftlFolder;             // FTL's own folder (with '/'), where FTL's own profile plays; empty: not offered

        static uint32_t g_settingsChanges = 0;      // SetSetting's count (SettingsAfterRestore)

        static const char *const FTLS = "ftl_own";             // (the setting that marks FTL's own profile: "on")
        static const char *const FTLS_NAME = "FTL's own profile";

        bool FirstStart() { return g_firstStart; }

        std::string Root() { return g_root; }
        std::string ActiveId() { return g_active; }
        // (Rewind's own files of a profile: for FTL's own profile, not the game's folder: GameFolder.)
        std::string Folder(const std::string &id) { return g_root + "profiles/" + id + "/"; }
        std::string DemosFolder() { return g_root + "demos/" + g_active + "/"; }
        std::string FragmentsFolder() { return DemosFolder() + "fragments/"; }
        std::string DemosFolderOf(const std::string &id) { return g_root + "demos/" + id + "/"; }
        std::string ExternalFolder() { return g_root + "external/"; }

        // (In the profile's own folder, not its demos': a friend's demos copied in don't bring theirs along.)
        static std::string OwnerFile(const std::string &id) { return Folder(id) + "rewind_owner.txt"; }

        std::string OwnerOf(const std::string &id)
        {
            std::string owner;
            if (FILE *f = std::fopen(OwnerFile(id).c_str(), "rb"))
            {
                char text[32] = {};
                size_t n = std::fread(text, 1, 16, f);
                std::fclose(f);
                owner.assign(text, n);
            }
            return owner.size() == 16 && owner.find_first_not_of("0123456789abcdef") == std::string::npos ? owner : std::string();
        }

        std::string Owner()
        {
            // (Read once a game: the browser asks every frame.)
            static std::string known;
            if (!known.empty()) return known;
            const std::string path = OwnerFile(g_active), owner = OwnerOf(g_active);
            if (!owner.empty()) return known = owner;
            // (From the clock and the process: making a mark draws no seed.)
            char made[24];
            std::snprintf(made, sizeof(made), "%016llx", (unsigned long long)Random::Entropy());
            if (FILE *f = std::fopen(path.c_str(), "wb"))
            {
                std::fwrite(made, 1, 16, f);
                std::fclose(f);
            }
            Log("Profiles: the profile's mark for its runs saved for Continue: %s", made);
            return known = made;
        }

        static Profile *Find(const std::string &id)
        {
            for (Profile &p : g_profiles)
            {
                if (p.id == id) return &p;
            }
            return nullptr;
        }

        static std::string SettingOf(const Profile &p, const std::string &key)
        {
            for (const auto &s : p.settings)
            {
                if (s.first == key) return s.second;
            }
            return std::string();
        }

        static bool IsFtls(const Profile &p) { return SettingOf(p, FTLS) == "on"; }

        static Profile *FindFtls()
        {
            for (Profile &p : g_profiles)
            {
                if (IsFtls(p)) return &p;
            }
            return nullptr;
        }

        // Where the game keeps a profile's files: FTL's own folder for FTL's own profile, else its folder of Rewind's.
        static std::string GameFolder(const std::string &id)
        {
            const Profile *p = Find(id);
            return p && IsFtls(*p) ? g_ftlFolder : Folder(id);
        }

        bool PlaysFtls()
        {
            const Profile *p = Find(g_active);
            return p && IsFtls(*p) && !g_userFolder.empty();
        }

        std::string FtlsFolder() { return g_ftlFolder; }

        std::string ActiveName()
        {
            Profile *p = Find(g_active);
            return p ? p->name : std::string();
        }

        std::vector<std::pair<std::string, std::string>> All()
        {
            std::vector<std::pair<std::string, std::string>> list;
            for (const Profile &p : g_profiles) list.emplace_back(p.id, p.name);
            return list;
        }

        static std::string Lower(std::string text)
        {
            for (char &c : text) c = (char)std::tolower((unsigned char)c);
            return text;
        }

        static bool ValidId(const std::string &id);

        // (True if profiles.ini named a folder that isn't a profile's: such an entry is left out, see ValidId.)
        static bool Read()
        {
            g_profiles.clear();
            g_active.clear();
            bool rejected = false;
            // (A game that died while writing it before Rewind 0.6 may have left only the new one, under .tmp.)
            std::string path = g_root + "profiles.ini";
            if (!Files::Exists(path) && Files::Exists(path + ".tmp")) path += ".tmp";
            std::ifstream in(path);
            std::string line;
            Profile *current = nullptr;
            bool skipping = false;
            while (std::getline(in, line))
            {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty() || line[0] == '#') continue;
                if (line[0] == '[' && line.back() == ']')
                {
                    // A profile's id is its folders' name, and only a name FolderName could have made is one: the
                    // file may come from elsewhere, and "..\..\Documents" would make another folder the profile's (to
                    // rename, to play in, to delete). Such an entry, with its lines, is left out; so is a second
                    // entry of a name (in any case: one folder).
                    std::string id = line.substr(1, line.size() - 2);
                    bool twice = false;
                    for (const Profile &p : g_profiles) twice = twice || Lower(p.id) == Lower(id);
                    if (!ValidId(id) || twice)
                    {
                        Log("Profiles: profiles.ini names a profile folder of %u characters that %s: left out", (unsigned)id.size(),
                            twice ? "another entry has" : "isn't a profile folder's name");
                        rejected = true;
                        skipping = true;
                        current = nullptr;
                        continue;
                    }
                    skipping = false;
                    g_profiles.push_back(Profile{id, std::string(), {}});
                    current = &g_profiles.back();
                    continue;
                }
                if (skipping) continue;
                std::istringstream words(line);
                std::string key, value;
                words >> key;
                std::getline(words >> std::ws, value);
                if (!current)
                {
                    if (key == "active") g_active = value;
                }
                else if (key == "name") current->name = value;
                else current->settings.emplace_back(key, value);
            }
            if (!g_active.empty() && !ValidId(g_active))
            {
                Log("Profiles: profiles.ini's active profile isn't a profile folder's name: the first profile instead");
                g_active.clear();
                rejected = true;
            }
            return rejected;
        }

        static bool Write()
        {
            std::string path = g_root + "profiles.ini", temporary = path + ".tmp";
            {
                std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
                if (!out) return false;
                out << "# FTL: Rewind's profiles: the active one; each one's name and Rewind's settings for it\n";
                out << "active " << g_active << "\n";
                for (const Profile &p : g_profiles)
                {
                    out << "\n[" << p.id << "]\nname " << p.name << "\n";
                    for (const auto &s : p.settings) out << s.first << " " << s.second << "\n";
                }
                out.close();   // (its flush can fail: a full disk)
                if (out.fail()) return false;
            }
            return Files::Replace(temporary, path);
        }

        static bool MakeFolder(const std::string &path) { return Files::MakeFolder(path); }
        static bool IsFolder(const std::string &path) { return Files::IsFolder(path); }

        // Where a deleted profile goes.
#ifdef _WIN32
        static const char *const RECYCLE_BIN = "the Recycle Bin";
#else
        static const char *const RECYCLE_BIN = "the Trash";
#endif

        // A profile's folder name (in profiles\ and in demos\; also its id in profiles.ini), from its name, as Windows
        // allows one: ASCII only (FTL opens its files in the system's code page: ä, ö, ü and ß become ae, oe, ue and
        // ss, Ä, Ö and Ü Ae, Oe and Ue, any other character "_"), "_" for < > : " / \ | ? * and control characters,
        // no space or dot at either end, not a device's name (CON, PRN, AUX, NUL, COM1 to COM9, LPT1 to LPT9, with
        // or without an extension: "_" after it), at most 40 characters (the paths stay far below Windows' 260), and
        // not another profile's or another folder's there, in any case (" (2)", " (3)" after it). `self`: the
        // profile's own folder now, which doesn't count as taken.
        // The devices: CON, PRN, AUX, NUL, COM0 to COM9, LPT0 to LPT9 (Windows' list has the 0s; its names with a superscript digit
        // aren't ASCII and get "_" for it), and the console's CONIN$ and CONOUT$.
        // CleanName: the name as a folder's, without looking at what is taken (`most`: its longest).
        static std::string CleanName(const std::string &name, size_t most)
        {
            std::string base;
            for (size_t i = 0; i < name.size();)
            {
                unsigned char c = (unsigned char)name[i];
                if (c < 0x80)
                {
                    base += c < 32 || c == 127 || std::strchr("<>:\"/\\|?*", c) ? '_' : (char)c;
                    ++i;
                    continue;
                }
                static const struct { unsigned char second; const char *ascii; } UMLAUTS[] = {
                    {0xA4, "ae"}, {0xB6, "oe"}, {0xBC, "ue"}, {0x84, "Ae"}, {0x96, "Oe"}, {0x9C, "Ue"}, {0x9F, "ss"}};
                const char *ascii = nullptr;
                for (const auto &u : UMLAUTS)
                {
                    if (c == 0xC3 && i + 1 < name.size() && (unsigned char)name[i + 1] == u.second) ascii = u.ascii;
                }
                base += ascii ? ascii : "_";
                i += ascii ? 2 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
            }
            auto trim = [](std::string &text) {
                size_t first = text.find_first_not_of(" ."), last = text.find_last_not_of(" .");
                text = first == std::string::npos ? std::string() : text.substr(first, last - first + 1);
            };
            trim(base);
            if (base.size() > most)
            {
                base.resize(most);
                trim(base);
            }
            if (base.empty()) base = "Profile";
            std::string stem = Lower(base.substr(0, base.find('.')));
            stem.erase(stem.find_last_not_of(' ') + 1);
            bool device = stem == "con" || stem == "prn" || stem == "aux" || stem == "nul" || stem == "conin$" || stem == "conout$" ||
                          (stem.size() == 4 && (stem.compare(0, 3, "com") == 0 || stem.compare(0, 3, "lpt") == 0) && stem[3] >= '0' && stem[3] <= '9');
            if (device) base.insert(stem.size(), "_");   // (after the stem: "Aux. Team", "con.1" are devices too, whatever follows the dot)
            return base;
        }

        // A profile's id as profiles.ini may name it: a folder name as FolderName makes them (so no path: no "/",
        // "\", ":" or "..", no control character, nothing but ASCII, no device), with room for its " (2)".
        static bool ValidId(const std::string &id)
        {
            if (id.empty() || id.size() > 48 || id == "." || id == "..") return false;
            for (unsigned char c : id)
            {
                if (c < 32 || c >= 127 || std::strchr("<>:\"/\\|?*", c)) return false;
            }
            return CleanName(id, 48) == id;
        }

        static std::string FolderName(const std::string &name, const std::string &self)
        {
            const std::string base = CleanName(name, 40);
            auto taken = [&](const std::string &folder) {
                if (Lower(folder) == Lower(self)) return false;
                for (const Profile &p : g_profiles)
                {
                    if (Lower(p.id) == Lower(folder)) return true;
                }
                return IsFolder(g_root + "profiles/" + folder) || IsFolder(g_root + "demos/" + folder);
            };
            std::string folder = base;
            for (int n = 2; taken(folder); ++n) folder = base + " (" + std::to_string(n) + ")";
            return folder;
        }

        // A profile's folders under its name's: renamed when its name changed, or when numbered. Never the
        // active profile's while the game runs (its folder is the game's): Startup does those.
        static bool Reconcile(Profile &p)
        {
            if (!ValidId(p.id)) return false;   // (never a folder that isn't a profile's: Read leaves those out)
            if (IsFtls(p)) return false;        // (FTL's own profile keeps its id: its name is Rewind's)
            const std::string wanted = FolderName(p.name, p.id);
            if (wanted == p.id) return false;
            const std::string profiles = g_root + "profiles/", demos = g_root + "demos/";
            if (IsFolder(profiles + p.id) && !Files::Move(profiles + p.id, profiles + wanted))
            {
                Log("Profiles: \"%s\": its folder %s%s can't be renamed \"%s\" (%lu)", p.name.c_str(), profiles.c_str(), p.id.c_str(),
                    wanted.c_str(), Files::LastError());
                return false;
            }
            if (IsFolder(demos + p.id) && !Files::Move(demos + p.id, demos + wanted))
            {
                Log("Profiles: \"%s\": its demos' folder %s%s can't be renamed \"%s\" (%lu)", p.name.c_str(), demos.c_str(), p.id.c_str(),
                    wanted.c_str(), Files::LastError());
                Files::Move(profiles + wanted, profiles + p.id);   // (the two stay together)
                return false;
            }
            Log("Profiles: \"%s\": its folders are \"%s\" now (were \"%s\")", p.name.c_str(), wanted.c_str(), p.id.c_str());
            if (g_active == p.id) g_active = wanted;
            p.id = wanted;
            return true;
        }

        static void Stop(const std::string &why)
        {
            Log("Profiles: %s", why.c_str());
#ifdef _WIN32
            MessageBoxA(nullptr, ("FTL: Rewind can't start: " + why + "\n\nThe game's own folder is never used instead.").c_str(), "FTL: Rewind",
                        MB_OK | MB_ICONERROR);
            ExitProcess(1);
#else
            std::fprintf(stderr, "FTL: Rewind can't start: %s\nThe game's own folder is never used instead.\n", why.c_str());
            std::fflush(nullptr);
            std::_Exit(1);
#endif
        }

        // FTL's own folder, where vanilla FTL keeps its files (Windows: Documents\My Games\FasterThanLight\; Linux:
        // the XDG data folder's FasterThanLight/), with '/' at the end; rewind.cfg "ftl_folder" names another
        // (relative to the game folder). Empty where FTL's own profile isn't offered: "ftl_profile off"; the web
        // player; a game that verifies a demo (a Rewind folder of its own, for a moment); a test, unless its game's
        // rewind.cfg says "ftl_profile on" (its scenario is read only later). A development copy (rewind.cfg's
        // rewind_folder) without ftl_folder plays a stand-in, FasterThanLight\ in its own Rewind folder: never the
        // player's own. (g_root first.)
        static std::string FindFtlFolder()
        {
#ifdef REWIND_WEB
            return std::string();
#else
            const std::string offered = Config("ftl_profile");
            if (offered == "off" || !Verify::Folder().empty()) return std::string();
            std::string folder = Config("ftl_folder");
            if (!folder.empty())
            {
                if (!Files::IsAbsolute(folder)) folder = Files::CurrentFolder() + "/" + folder;
            }
            else if (!Config("rewind_folder").empty() || !Config("user_folder").empty()) folder = g_root + "FasterThanLight";
            else
            {
                const std::string games = Files::GamesFolder();
                if (games.empty()) return std::string();
                folder = games + "/FasterThanLight";
            }
            for (char &c : folder)
            {
                if (c == '\\') c = '/';
            }
            if (folder.back() != '/') folder += '/';
            return folder;
#endif
        }

        // FTL's own profile, as listed (its id a folder name of Rewind's: for its demos and Rewind's files of it).
        static Profile NewFtls()
        {
            return Profile{FolderName("FTL", std::string()), FTLS_NAME, {{FTLS, "on"}}};
        }

        // Before the game first plays FTL's own profile: every file in FTL's folder (its profile, its saved run, and
        // whatever else is there, Hyperspace's for one; not its subfolders) copied into backups\FTL <date>\ in
        // Rewind's folder, where `where` names it (relative to Rewind's folder). False if any can't be.
        static bool BackUpFtls(std::string &where)
        {
            char date[32];
            const std::time_t now = std::time(nullptr);
            std::strftime(date, sizeof(date), "%Y-%m-%d %H-%M-%S", std::localtime(&now));
            where = std::string("backups/FTL ") + date + "/";
            int files = 0, copied = 0;
            for (const Files::Entry &e : Files::List(g_ftlFolder)) files += e.folder ? 0 : 1;
            // (A new FTL's folder has no file yet: nothing to keep, and no empty folder for it.)
            if (files == 0)
            {
                Log("Profiles: FTL's own profile has no file yet (%s): nothing to back up before it is played", g_ftlFolder.c_str());
                return true;
            }
            if (!MakeFolder(g_root + where)) return false;
            files = 0;
            for (const Files::Entry &e : Files::List(g_ftlFolder))
            {
                if (e.folder) continue;
                ++files;
                if (Files::CopyNew(g_ftlFolder + e.name, g_root + where + e.name)) ++copied;
                else Log("Profiles: %s%s NOT backed up (%lu)", g_ftlFolder.c_str(), e.name.c_str(), Files::LastError());
            }
            Log("Profiles: FTL's own profile backed up before it is played: %d of %d files of %s in %s%s", copied, files,
                g_ftlFolder.c_str(), g_root.c_str(), where.c_str());
            return copied == files;
        }

        // A profile the game can play now: its folders there, or made (FTL's own profile: FTL's folder too).
        static bool Playable(const Profile &p)
        {
            if (IsFtls(p) && g_ftlFolder.empty()) return false;
            return MakeFolder(GameFolder(p.id)) && MakeFolder(Folder(p.id)) && MakeFolder(DemosFolderOf(p.id));
        }

        bool Startup()
        {
            if (!g_userFolder.empty()) return true;   // (Linux: already, from SIL's first question below)
            std::string folder = Verify::Folder();   // (a game that verifies a demo: a folder of its own, for a moment)
            if (folder.empty()) folder = Config("rewind_folder");
            if (folder.empty()) folder = Config("user_folder");   // (the same setting, by its other name)
            if (!folder.empty())
            {
                if (!Files::IsAbsolute(folder)) folder = Files::CurrentFolder() + "/" + folder;
            }
            else
            {
                // Windows: Documents\My Games\FTL-Rewind; Linux: ~/.local/share/FTL-Rewind (beside FTL's
                // FasterThanLight).
                std::string games = Files::GamesFolder();
                if (games.empty())
                {
#ifdef _WIN32
                    Stop("the Documents folder can't be found.");
#else
                    Stop("the data folder (XDG_DATA_HOME, or HOME's .local/share) can't be found.");
#endif
                    return false;
                }
                folder = games + "/FTL-Rewind";
            }
            for (char &c : folder)
            {
                if (c == '\\') c = '/';
            }
            if (folder.back() != '/') folder += '/';
            g_root = folder;
            if (!MakeFolder(g_root))
            {
                Stop("its folder " + g_root + " can't be made.");
                return false;
            }
            g_ftlFolder = FindFtlFolder();
            // (An entry left out: the file as it was stays beside the new one, once.)
            bool changed = Read();
            if (changed) Files::CopyNew(g_root + "profiles.ini", g_root + "profiles.ini.rejected");
            for (Profile &p : g_profiles) changed = Reconcile(p) || changed;   // (nothing is open yet)
            if (g_profiles.empty())
            {
                // (A new Rewind folder: FTL's own profile plays, where it is offered; else a new one of Rewind's.)
                g_profiles.push_back(!g_ftlFolder.empty() ? NewFtls() : Profile{FolderName("Profile 1", std::string()), "Profile 1", {}});
                changed = true;
                g_firstStart = true;
            }
            else if (!g_ftlFolder.empty() && !FindFtls())
            {
                g_profiles.push_back(NewFtls());   // (last: the order the player knows stays)
                changed = true;
                Log("Profiles: FTL's own profile (%s) is in the list now", g_ftlFolder.c_str());
            }
            if (!Find(g_active))
            {
                g_active = g_profiles.front().id;
                changed = true;
            }
            // The active profile's folders. Should they not be there and not be made (a name the system doesn't take
            // after all, a folder gone read-only; FTL's own profile not offered now), the first profile whose are
            // plays instead, rather than no game; or a new one of Rewind's.
            if (!Playable(*Find(g_active)))
            {
                const std::string wanted = g_active, wantedName = ActiveName();
                for (const Profile &p : g_profiles)
                {
                    if (p.id == wanted || !Playable(p)) continue;
                    g_active = p.id;
                    break;
                }
                if (g_active == wanted)
                {
                    Profile made{FolderName("Profile 1", std::string()), "Profile 1", {}};
                    if (!Playable(made))
                    {
                        Stop("the profile's folder " + GameFolder(wanted) + " can't be made.");
                        return false;
                    }
                    g_profiles.push_back(made);
                    g_active = made.id;
                }
                Log("Profiles: \"%s\" can't be played (its folder %s: %lu): \"%s\" plays instead", wantedName.c_str(), GameFolder(wanted).c_str(),
                    Files::LastError(), ActiveName().c_str());
                changed = true;
            }
            // FTL's own profile: its files backed up, before the game first plays them.
            Profile *active = Find(g_active);
            if (IsFtls(*active) && SettingOf(*active, "backup").empty())
            {
                std::string backup;
                if (!BackUpFtls(backup))
                {
                    Stop("FTL's own profile (" + g_ftlFolder + ") can't be backed up into " + g_root + backup + " before it is played.");
                    return false;
                }
                active->settings.emplace_back("backup", backup);
                changed = true;
            }
            std::string user = GameFolder(g_active);
            if (changed && !Write())
            {
                Stop("its list of profiles " + g_root + "profiles.ini can't be written.");
                return false;
            }
            if (!MakeFolder(ExternalFolder())) Log("Profiles: %s can't be made", ExternalFolder().c_str());
            g_userFolder = user;
            size_t index = 0;
            while (index < g_profiles.size() && g_profiles[index].id != g_active) ++index;
            Log("Profiles: \"%s\" (%u of %u), in %s", ActiveName().c_str(), (unsigned)index + 1, (unsigned)g_profiles.size(), user.c_str());
            return true;
        }
    }

    namespace Profiles
    {
        // ---- The actions

        struct Info
        {
            std::string id, name;
            bool active = false;
            std::string lastPlay;        // "YYYY-MM-DD HH:MM", or "never"
            int ships = -1;              // layouts unlocked (-1: not known, as for a profile never played)
            bool runSaved = false;       // a run waiting for Continue
            bool ftls = false;           // FTL's own profile
            bool playable = true;        // (FTL's own profile: offered now, FtlFolder)
            std::string gameFile;        // its own game file's name ("": the game's own ftl.dat)
        };

        static bool Exists(const std::string &path) { return Files::Exists(path); }

        // The game's files of FTL's own profile (FTL's folder holds others too: Hyperspace's, its settings on Linux).
        static const char *const FTLS_FILES[] = {"ae_prof.sav", "continue.sav"};

        // The newest write of the profile's files, the profile file present.
        static std::string LastPlay(const std::string &id)
        {
            const std::string folder = GameFolder(id);
            if (folder.empty() || !Exists(folder + "ae_prof.sav")) return "never";
            uint64_t newest = 0;
            const Profile *p = Find(id);
            if (p && IsFtls(*p))
            {
                for (const char *name : FTLS_FILES) newest = std::max(newest, Files::Written(folder + name));
                return Files::When(newest);
            }
            for (const Files::Entry &e : Files::List(folder))
            {
                if (!e.folder && e.written > newest) newest = e.written;
            }
            return Files::When(newest);
        }

        static int UnlockedNow()
        {
            int unlocked = 0;
            for (const auto &ship : G_->GetScoreKeeper()->unlocked)
            {
                for (bool layout : ship) unlocked += layout ? 1 : 0;
            }
            return unlocked;
        }

        static std::vector<Info> List()
        {
            std::vector<Info> list;
            // Another profile's unlocks: its file read into the game's memory (as a demo's profile is), then the active
            // one's put back from its own file (saved first, so nothing of it is lost).
            bool loaded = false;
            int active = UnlockedNow();
            for (const Profile &p : g_profiles)
            {
                Info info;
                info.id = p.id;
                info.name = p.name;
                info.active = p.id == g_active;
                info.ftls = IsFtls(p);
                info.playable = !info.ftls || !g_ftlFolder.empty();
                info.lastPlay = LastPlay(p.id);
                info.runSaved = info.playable && Exists(GameFolder(p.id) + "continue.sav");
                info.gameFile = Data::IsName(SettingOf(p, "gamefile")) ? SettingOf(p, "gamefile") : std::string();
                if (info.active) info.ships = active;
                else if (info.lastPlay != "never")
                {
                    if (!loaded) G_->GetScoreKeeper()->Save(false);
                    loaded = true;
                    if (Player::LoadProfile(GameFolder(p.id) + "ae_prof.sav")) info.ships = UnlockedNow();
                }
                list.push_back(info);   // (never played: no unlocks to tell yet)
            }
            if (loaded) Player::RestoreProfile();
            return list;
        }

        std::string Create(const std::string &name, const std::string &gameFile)
        {
            // (Empty: its folder can't be made, and there is no such profile.)
            // (Its own game file: the one given, its key ("*": the game's own ftl.dat), else the one in use.)
            const std::string file = !gameFile.empty() ? gameFile : Data::InUse().empty() ? std::string("*") : Data::InUse();
            Profile p{FolderName(name, std::string()), name, {{"gamefile", file}}};
            if (!MakeFolder(Folder(p.id)))
            {
                Log("Profiles: \"%s\" NOT made: its folder \"%s\" can't be made (%lu)", name.c_str(), p.id.c_str(), Files::LastError());
                return std::string();
            }
            g_profiles.push_back(p);
            Write();
            Log("Profiles: \"%s\" made, in \"%s\"", name.c_str(), p.id.c_str());
            return p.id;
        }

        // The active profile played: a run ended (games played, a score) or one saved for Continue. A new profile isn't:
        // it has nothing of any rules yet, so the game file it plays changes without a question.
        static bool ActivePlayed()
        {
            const ScoreKeeper *s = G_->GetScoreKeeper();
            return s->gamesPlayed > 0 || !s->topScores.empty() || Exists(GameFolder(g_active) + "continue.sav");
        }

        // The profile's id afterwards (its folder's name).
        static std::string Rename(const std::string &id, const std::string &name)
        {
            Profile *p = Find(id);
            if (!p || IsFtls(*p)) return id;   // (FTL's own profile: its name says what it is)
            Log("Profiles: \"%s\" renamed \"%s\"", p->name.c_str(), name.c_str());
            p->name = name;
            if (id != g_active) Reconcile(*p);
            else if (FolderName(name, id) != id) Log("Profiles: its folders take the name at the next start (the game has them open)");
            Write();
            return p->id;
        }

        // The profile's files (its progress, a run saved for Continue), not its demos.
        static std::string Duplicate(const std::string &id, const std::string &name)
        {
            Profile *from = Find(id);
            if (!from) return std::string();
            Profile copy = *from;
            const std::string fromName = from->name;   // (the list may move as it grows)
            const bool ftls = IsFtls(*from);
            const std::string source = GameFolder(id);
            if (ftls && source.empty()) return std::string();
            copy.id = FolderName(name, std::string());
            copy.name = name;
            // (A copy of FTL's own profile is one of Rewind's: not marked as FTL's, nor as backed up.)
            copy.settings.erase(std::remove_if(copy.settings.begin(), copy.settings.end(),
                                               [](const std::pair<std::string, std::string> &s) { return s.first == FTLS || s.first == "backup"; }),
                                copy.settings.end());
            if (!MakeFolder(Folder(copy.id)))
            {
                Log("Profiles: \"%s\" NOT duplicated: the folder \"%s\" can't be made (%lu)", fromName.c_str(), copy.id.c_str(), Files::LastError());
                return std::string();
            }
            g_profiles.push_back(copy);
            if (ftls)
            {
                for (const char *file : FTLS_FILES)
                {
                    if (Exists(source + file)) Files::CopyNew(source + file, Folder(copy.id) + file);
                }
            }
            else
            {
                for (const Files::Entry &e : Files::List(source))
                {
                    if (!e.folder) Files::CopyNew(source + e.name, Folder(copy.id) + e.name);
                }
            }
            Write();
            Log("Profiles: \"%s\" duplicated as \"%s\", in \"%s\"", fromName.c_str(), name.c_str(), copy.id.c_str());
            return copy.id;
        }

        // A folder (with '/') to the Recycle Bin (Linux: the Trash).
        static bool Remove(const std::string &folder, const std::string &id, const char *what)
        {
            if (!Exists(folder)) return true;
            (void)id;
            (void)what;
            return Files::Trash(folder);
        }

        static bool Delete(const std::string &id)
        {
            Profile *p = Find(id);
            if (!p || id == g_active || IsFtls(*p)) return false;   // (never FTL's own profile: vanilla FTL's too)
            std::string name = p->name;
            bool removed = Remove(Folder(id), id, "profile") && Remove(g_root + "demos/" + id + "/", id, "demos");
            if (removed)
            {
                g_profiles.erase(std::remove_if(g_profiles.begin(), g_profiles.end(), [&](const Profile &q) { return q.id == id; }), g_profiles.end());
                Write();
            }
            std::string where = std::string("deleted (to ") + RECYCLE_BIN + ")";
            Log("Profiles: \"%s\" %s", name.c_str(), removed ? where.c_str() : "NOT deleted");
            return removed;
        }

        static void OpenPath(std::string path)
        {
#ifdef _WIN32
            for (char &c : path)
            {
                if (c == '/') c = '\\';
            }
#endif
            Log("Profiles: the folder %s opened", path.c_str());
            Files::Explore(path);
        }

        static void OpenFolder(const std::string &id)
        {
            const std::string folder = GameFolder(id);
            if (!folder.empty()) OpenPath(folder);
        }

        // SHOW SAVE: the folder where the game keeps a profile's saved run, with continue.sav marked; false: none is there
        // now (the folder alone). A run tracker is pointed to that file (docs/trackers.md).
        static bool ShowSave(const std::string &id)
        {
            const std::string file = GameFolder(id) + "continue.sav";
            if (!Files::Exists(file))
            {
                OpenFolder(id);
                return false;
            }
            Log("Profiles: %s shown in its folder", file.c_str());
            Files::ShowFile(file);
            return true;
        }

        static bool g_restart = false;

        void Switch(const std::string &id)
        {
            Profile *p = Find(id);
            if (!p || id == g_active) return;
            // (Its folder must be there for the game that starts: one that can't be made isn't switched to.)
            if (!Playable(*p))
            {
                Log("Profiles: NOT switched to \"%s\": its folder can't be made (%lu)", p->name.c_str(), Files::LastError());
                Windows::ShowNotice("SWITCH PROFILE", "\"" + p->name + "\" can't be played: its folder can't be made.", {"OK"});
                return;
            }
            g_active = id;
            Write();
            Log("Profiles: switched to \"%s\": the game starts again", p->name.c_str());
            g_restart = true;
            G_->GetCApp()->Running = false;
        }

        void AfterExit()
        {
            if (!g_restart) return;
            if (!Files::StartGameAgain()) Log("Profiles: the game can't be started again (%lu)", Files::LastError());
        }

        void StartAgain(const std::string &why)
        {
            Log("Profiles: %s: the game starts again", why.c_str());
            g_restart = true;
            G_->GetCApp()->Running = false;
        }

        // ---- Export for vanilla FTL

        // The profile the game plays now, as vanilla FTL 1.6.9 writes its ae_prof.sav: the order of FTL's
        // ScoreKeeper::Save, AchievementTracker::SaveProfile and ScoreKeeper::SaveScores, read in its machine
        // code. Integers are 32-bit little-endian, a string its length and its bytes:
        //   9 (the format); the settings' openedList (Settings::settings + 0x90, which FTL writes there);
        //   the unlocked achievements: their count, then each one's id and difficulty, and for a ship's victory
        //     ("_VICTORY" in its id) the difficulties won at with layouts A, B and C;
        //   the 12 ships' layout A and layout C unlocked (layout B isn't saved: FTL unlocks it from achievements);
        //   the top scores: their count, then each one's name, ship, score, sector, victory, difficulty and AE;
        //   the ships' bests: their count over all 12 ships' 3 layouts, then the lists in that order, as above;
        //   the 4 statistics' most and total; games played; victories; the 5 crew records: value, name, species, male.
        // Into a new folder under Rewind's own (exports\<profile> <date>\), never FTL's: putting it over vanilla's own
        // progress is the player's step, which the notice explains. A run in progress isn't in it.
        static std::string ExportVanilla(const std::string &name, std::string &error)
        {
            ScoreKeeper *scores = G_->GetScoreKeeper();
            AchievementTracker *tracker = G_->GetAchievementTracker();
            if (!scores || !tracker || !Global_Settings_Settings)
            {
                error = "the game's profile isn't there";
                return std::string();
            }
            std::string out;
            auto i32 = [&out](int v) {
                for (int b = 0; b < 4; ++b) out += (char)((uint32_t)v >> (8 * b) & 0xff);
            };
            auto text = [&](const std::string &s) {
                i32((int)s.size());
                out += s;
            };
            auto topScores = [&](const std::vector<TopScore> &list) {
                for (const TopScore &t : list)
                {
                    text(t.name);
                    text(t.blueprint);
                    i32(t.score);
                    i32(t.sector);
                    i32(t.victory ? 1 : 0);
                    i32(t.difficulty);
                    i32(t.advancedContent ? 1 : 0);
                }
            };
            i32(9);
            i32(Global_Settings_Settings->openedList);
            int unlocked = 0;
            for (CAchievement *a : tracker->achievements) unlocked += a && a->unlocked ? 1 : 0;
            i32(unlocked);
            for (CAchievement *a : tracker->achievements)
            {
                if (!a || !a->unlocked) continue;
                text(a->name_id);
                i32(a->difficulty);
                if (a->name_id.find("_VICTORY") != std::string::npos)
                {
                    for (int layout = 0; layout < 3; ++layout) i32(a->shipDifficulties[layout]);
                }
            }
            const int SHIPS = 12;
            for (int ship = 0; ship < SHIPS; ++ship)
            {
                bool has = ship < (int)scores->unlocked.size();
                i32(has && scores->unlocked[ship].size() > 0 && scores->unlocked[ship][0] ? 1 : 0);
                i32(has && scores->unlocked[ship].size() > 2 && scores->unlocked[ship][2] ? 1 : 0);
            }
            i32((int)scores->topScores.size());
            topScores(scores->topScores);
            int bests = 0;
            for (int ship = 0; ship < SHIPS && ship < (int)scores->shipScores.size(); ++ship)
            {
                for (int layout = 0; layout < 3 && layout < (int)scores->shipScores[ship].size(); ++layout)
                    bests += (int)scores->shipScores[ship][layout].size();
            }
            i32(bests);
            for (int ship = 0; ship < SHIPS && ship < (int)scores->shipScores.size(); ++ship)
            {
                for (int layout = 0; layout < 3 && layout < (int)scores->shipScores[ship].size(); ++layout)
                    topScores(scores->shipScores[ship][layout]);
            }
            for (const StatTracker &stat : scores->stats)
            {
                i32(stat.max);
                i32(stat.total);
            }
            i32(scores->gamesPlayed);
            i32(scores->victories);
            for (const CrewStatTracker &crew : scores->crewStats)
            {
                i32(crew.max);
                text(crew.name);
                text(crew.species);
                i32(crew.male ? 1 : 0);
            }

            char date[32];
            std::time_t now = std::time(nullptr);
            std::strftime(date, sizeof(date), "%Y-%m-%d %H-%M-%S", std::localtime(&now));
            std::string folder = g_root + "exports/" + g_active + " " + date + "/";   // (the profile's folder name: Windows allows it)
            if (!MakeFolder(folder))
            {
                error = "its folder couldn't be made";
                return std::string();
            }
            std::ofstream file(folder + "ae_prof.sav", std::ios::binary);
            file.write(out.data(), (std::streamsize)out.size());
            file.close();
            if (!file)
            {
                error = "the file couldn't be written";
                return std::string();
            }
            Log("Profiles: \"%s\" exported for vanilla FTL to %sae_prof.sav (%u bytes: %d achievements, %d top scores, %d ship bests)",
                name.c_str(), folder.c_str(), (unsigned)out.size(), unlocked, (int)scores->topScores.size(), bests);
            return folder;
        }

        // ---- The window

        struct Manager : Windows::Window
        {
            std::vector<Info> profiles;
            Windows::List list;
            Windows::Button create, rename, duplicate, remove, folder, import, exporting, saveFolder, change;
            std::string message;
            // The GAME FILES tab: the packages the game can play (RewindData.cpp).
            // The MODS tab: the mods of the mods folder, and a game file made of them (RewindMods.cpp).
#ifdef REWIND_MODS
            enum { TAB_PROFILES, TAB_FILES, TAB_MODS, TABS };
            std::vector<Mods::Info> mods;
            Windows::List modList;
            Windows::Button modSwitch, modUp, modDown, build, modsFolder;
            int building = 0;            // frames until the game file is made (the note says so first)
            std::string setName;         // the game file of the mods that are on ("": none on, the game's own ftl.dat)
            std::string usedLine;        // what the game plays now, in a line
            std::string reading;         // the mods' files are still being read: how far ("": all are, the list is whole)
            std::string toPick;          // ... and the mod to pick then
#else
            enum { TAB_PROFILES, TAB_FILES, TABS };
#endif
            int tab = TAB_PROFILES;
            Style::Box tabs[TABS];
            std::vector<Data::FileInfo> files;
            Windows::List fileList;
            Windows::Button load, makeDefault, filesFolder;
            std::string madeOf, madeOfFile;   // the picked game file's mods, in a line (worked out when the pick changes)

            Manager()
            {
                list.name = "profile";
                list.rowHeight = 30.f;
                create.name = "new";
                create.label = "NEW";
                rename.name = "rename";
                rename.label = "RENAME";
                duplicate.name = "duplicate";
                duplicate.label = "DUPLICATE";
                remove.name = "delete";
                remove.label = "DELETE";
                folder.name = "folder";
                folder.label = "OPEN FOLDER";
                import.name = "import";
                import.label = "IMPORT";
                exporting.name = "export";
                exporting.label = "EXPORT";
                saveFolder.name = "savefolder";
                saveFolder.label = "SHOW SAVE";
                change.name = "switch";
                change.label = "SWITCH";
                fileList.name = "gamefile";
                fileList.rowHeight = 30.f;
                load.name = "load";
                load.label = "LOAD";
                makeDefault.name = "default";
                makeDefault.label = "SET DEFAULT";
                filesFolder.name = "gamefolder";
                filesFolder.label = "OPEN FOLDER";
#ifdef REWIND_MODS
                modList.name = "mod";
                modList.rowHeight = 30.f;
                modSwitch.name = "modswitch";
                modUp.name = "modup";
                modUp.label = "UP";
                modDown.name = "moddown";
                modDown.label = "DOWN";
                build.name = "build";
                build.label = "APPLY";
                modsFolder.name = "modsfolder";
                modsFolder.label = "OPEN FOLDER";
#endif
                Refresh(g_active);
            }

            Windows::List &ShownList()
            {
#ifdef REWIND_MODS
                if (tab == TAB_MODS) return modList;
#endif
                return tab == TAB_FILES ? fileList : list;
            }

            const Data::FileInfo *PickedFile() const { return fileList.picked >= 0 && fileList.picked < (int)files.size() ? &files[fileList.picked] : nullptr; }
            static std::string Shown(const Data::FileInfo &file) { return file.own ? "ftl.dat (the game's own)" : file.name; }
            static std::string Key(const Data::FileInfo &file) { return file.own ? "*" : file.name; }   // (a custom file may be named ftl.dat too)

            void RefreshFiles(const std::string &pick)
            {
                files = Data::List();
                fileList.count = (int)files.size();
                fileList.picked = -1;
                std::string all;
                for (size_t i = 0; i < files.size(); ++i)
                {
                    const Data::FileInfo &f = files[i];
                    if (Key(f) == pick) fileList.picked = (int)i;
                    all += std::string(all.empty() ? "" : "; ") + (f.own ? "the game's own ftl.dat" : f.name) + (f.inUse ? " in use" : "") + (f.isDefault ? " default" : "") + ", " + f.kind +
                           ", rules " + (f.fingerprint.empty() ? std::string("-") : f.fingerprint.substr(0, 8)) + ", " + std::to_string(f.files) + " files";
                }
                fileList.Show(fileList.picked);
                Log("GameFiles: %s", all.c_str());
            }

            // A file of other rules than the active profile's own game file has (one that isn't there: others).
            bool OtherRules(const Data::FileInfo &file) const
            {
                const std::string theirs = Data::Linked().empty() ? std::string("*") : Data::Linked();
                for (const Data::FileInfo &f : files)
                {
                    if (Key(f) == theirs) return f.fingerprint != file.fingerprint;
                }
                return true;
            }

            void OpenTab(int which)
            {
                if (which == tab) return;
                tab = which;
                message.clear();
                if (tab == TAB_FILES) RefreshFiles(Data::InUse().empty() ? "*" : Data::InUse());
#ifdef REWIND_MODS
                if (tab == TAB_MODS) RefreshMods(std::string());
                Log("Profiles: the %s tab", tab == TAB_MODS ? "MODS" : tab == TAB_FILES ? "GAME FILES" : "PROFILES");
#else
                Log("Profiles: the %s tab", tab == TAB_FILES ? "GAME FILES" : "PROFILES");
#endif
            }

#ifdef REWIND_MODS
            const Mods::Info *PickedMod() const { return modList.picked >= 0 && modList.picked < (int)mods.size() ? &mods[modList.picked] : nullptr; }

            // The list made anew, `pick` picked. Mods not read yet (new files; one switched on for the first time) are read
            // before that, for a few hundredths of a second a frame, and a line says how far it is: a mod may be
            // hundreds of megabytes.
            void RefreshMods(const std::string &pick)
            {
                toPick = pick;
                ReadMods();
            }

            void ReadMods()
            {
                const double began = RealMs();
                size_t of = 0;
                uint64_t size = 0;
                std::string next;
                for (size_t left; (left = Mods::Unread(of, next, size)) > 0; Mods::ReadNext())
                {
                    // (A big one only once its line has been drawn.)
                    const std::string line = "Reading mod " + std::to_string(of - left + 1) + " of " + std::to_string(of) + ": " + next + " ...";
                    if (RealMs() - began < 50.0 && (size < (16u << 20) || reading == line)) continue;
                    reading = line;
                    return;
                }
                reading.clear();
                ListMods(toPick);
            }

            void ListMods(const std::string &pick)
            {
                mods = Mods::List();
                modList.count = (int)mods.size();
                modList.picked = -1;
                std::string all;
                for (size_t i = 0; i < mods.size(); ++i)
                {
                    const Mods::Info &m = mods[i];
                    if (m.file == pick) modList.picked = (int)i;
                    all += std::string(all.empty() ? "" : "; ") + m.file + (m.on ? " on" : " off") + ", " + m.kind + ", " + std::to_string(m.files) + " files" +
                           (m.title.empty() ? "" : ", \"" + m.title + "\"") + (m.version.empty() ? "" : " " + m.version) + (m.author.empty() ? "" : " by " + m.author);
                }
                modList.Show(modList.picked);
                Log("Mods: %s", all.empty() ? "none in the folder" : all.c_str());
                // (The set that is on, by its game file's name, and what the game plays now.)
                setName = Mods::SetName(ModsSet());
                const std::string inUse = Data::InUse(), of = inUse.empty() ? std::string() : Mods::Of(inUse, Data::InUseChecksum());
                usedLine = inUse.empty() ? std::string("IN USE: the game's own ftl.dat, no mods.")
                                         : "IN USE: " + (of.empty() ? inUse + " (a game file not made of the mods here)" : of);
                Log("Mods: the set that is on: %s; %s", setName.empty() ? "none" : setName.c_str(), usedLine.c_str());
            }

            std::vector<Mods::Info> ModsSet() const
            {
                std::vector<Mods::Info> set;
                for (const Mods::Info &m : mods)
                {
                    if (m.on) set.push_back(m);
                }
                return set;
            }

            // (The mods that are on are what the game plays, and what every start plays.)
            bool SetInUse() const { return setName == Data::InUse() && Data::Default() == setName; }

            // The list as it stands written (mods.ini), the pick kept.
            void SaveMods(const std::string &pick)
            {
                if (!Mods::Save(mods)) message = "mods.ini couldn't be written (see the log).";
                const std::string said = message;
                RefreshMods(pick);
                message = said;
            }

            int ModsOn() const
            {
                int on = 0;
                for (const Mods::Info &m : mods) on += m.on ? 1 : 0;
                return on;
            }

            void RenderMods(float x, float y, float w, float h)
            {
                const float lx = x + 30.f, lw = w - 60.f, ly = y + 64.f;
                const GL_Color soft(0.7f, 0.73f, 0.77f, 1.f), white(1.f, 1.f, 1.f, 1.f), gold(1.f, 0.88f, 0.55f, 1.f), red(1.f, 0.55f, 0.47f, 1.f);
                const float cols[6] = {12.f, 58.f, 380.f, 470.f, 630.f, 806.f};
                const char *heads[6] = {"ON", "MOD", "VERSION", "AUTHOR", "KIND", "SIZE"};
                for (int c = 0; c < 6; ++c)
                {
                    CSurface::GL_SetColor(soft);
                    freetype::easy_print(10, lx + cols[c], ly - 20.f, heads[c]);
                }
                int place = 0;
                std::vector<int> places(mods.size(), 0);
                for (size_t i = 0; i < mods.size(); ++i) places[i] = mods[i].on ? ++place : 0;
                modList.Render(lx, ly, lw, 30.f * 9 + 8.f, [&](int index, float rx, float ry, float rw, float rh) {
                    const Mods::Info &m = mods[index];
                    // (Those that are on, numbered in the order they are applied.)
                    CSurface::GL_SetColor(m.on ? gold : soft);
                    freetype::easy_print(10, lx + cols[0], ry + 9.f, m.on ? std::to_string(places[index]) : std::string("-"));
                    CSurface::GL_SetColor(m.on ? gold : white);
                    Windows::PrintFit(12, lx + cols[1], ry + 8.f, m.title.empty() ? m.file : m.title, cols[2] - cols[1] - 10.f);
                    CSurface::GL_SetColor(white);
                    Windows::PrintFit(10, lx + cols[2], ry + 9.f, m.version, cols[3] - cols[2] - 10.f);
                    Windows::PrintFit(10, lx + cols[3], ry + 9.f, m.author, cols[4] - cols[3] - 10.f);
                    CSurface::GL_SetColor(m.unfit.empty() ? white : red);
                    Windows::PrintFit(10, lx + cols[4], ry + 9.f, m.kind, cols[5] - cols[4] - 10.f);
                    CSurface::GL_SetColor(white);
                    const unsigned long long kb = (unsigned long long)((m.size + 1023) >> 10);
                    freetype::easy_print(10, lx + cols[5], ry + 9.f, kb < 10240 ? std::to_string(kb) + " KB" : std::to_string((kb + 512) >> 10) + " MB");
                    (void)rx;
                    (void)rw;
                    (void)rh;
                });
                const Mods::Info *picked = PickedMod();
                const int on = ModsOn();
                float by = y + h - 112.f;
                const bool busy = building || !reading.empty();
                modSwitch.label = picked && picked->on ? "SWITCH OFF" : "SWITCH ON";
                modSwitch.enabled = picked && picked->unfit.empty() && !busy;
                modUp.enabled = picked && modList.picked > 0 && !busy;
                modDown.enabled = picked && modList.picked + 1 < (int)mods.size() && !busy;
                build.enabled = !busy && !SetInUse();
                CSurface::GL_SetColor(gold);
                Windows::PrintFit(10, lx, by - 48.f, usedLine, lw);
                // (Switched on here and played are two things until APPLY: said in red while they differ.)
                if (reading.empty() && setName != Data::InUse())
                {
                    CSurface::GL_SetColor(red);
                    freetype::easy_print(10, lx, by - 30.f, "NOT APPLIED YET: the game doesn't play the mods switched on here. APPLY plays them.");
                }
                modSwitch.Render(lx, by, 140.f, 34.f);
                modUp.Render(lx + 152.f, by, 70.f, 34.f);
                modDown.Render(lx + 234.f, by, 90.f, 34.f);
                build.Render(lx + 336.f, by, 120.f, 34.f);
                modsFolder.Render(lx + 468.f, by, 150.f, 34.f);
                std::string note = !reading.empty() ? reading
                                 : !message.empty() ? message
                                 : mods.empty() ? "Mods are .ftl or .zip files: put yours into the folder, and open this tab again."
                                 : !picked && SetInUse() ? (on ? "These mods are in use. A click on a mod picks it."
                                                               : "A click on a mod picks it. SWITCH ON those you want, then APPLY.")
                                 : !picked && !on ? "APPLY: the game starts again without mods."
                                 : !picked ? "APPLY: the game starts again with the " + std::to_string(on) + (on == 1 ? " mod that is on." : " mods that are on, applied in their order.")
                                 : !picked->unfit.empty() ? "It can't be applied: " + picked->unfit + "."
                                 : picked->on ? picked->file + ": on. Mods are applied from the top down: a later one goes over an earlier one."
                                              : picked->file + ": off. " + std::to_string(picked->files) + (picked->files == 1 ? " file" : " files") + " of the game's would be written or changed.";
                Note(lx, y + h - 60.f, lw, note);
                // (The note is drawn once before the work begins: it takes a second or two.)
                if (building && --building == 0) FinishApply();
                else if (!reading.empty()) ReadMods();
            }

            // APPLY: the game file of the mods that are on, found or made (none on: the game's own ftl.dat), is every
            // start's from now on, and the game starts again with it. Where its rules are others than the profile's
            // game file has, the profile is asked for first, as LOAD asks.
            void FinishApply()
            {
                const std::vector<Mods::Info> set = ModsSet();
                std::string name, error;
                std::vector<std::string> warnings;
                bool made = false;
                message.clear();
                if (!Mods::Apply(set, name, made, error, warnings))
                {
                    if (!error.empty()) error[0] = (char)std::toupper((unsigned char)error[0]);
                    Windows::ShowNotice("APPLY MODS", "The game file wasn't made, and nothing was changed.\n\n" + error + ".", {"OK"});
                    return;
                }
                RefreshFiles(name.empty() ? std::string("*") : name);
                const Data::FileInfo *file = fileList.picked >= 0 && fileList.picked < (int)files.size() ? &files[fileList.picked] : nullptr;
                if (!file || !file->unfit.empty())
                {
                    Windows::ShowNotice("APPLY MODS", "The game can't start with these mods' game file" + (file ? ": " + file->unfit : std::string()) +
                                                          ". Nothing was changed.", {"OK"});
                    return;
                }
                const std::string key = Key(*file);
                const std::string what = set.empty() ? std::string("no mods (the game's own ftl.dat)")
                                                     : std::to_string(set.size()) + (set.size() == 1 ? " mod (" : " mods (") + name + (made ? ", made now" : ", made before") +
                                                           (warnings.empty() ? "" : ", " + std::to_string(warnings.size()) + " warnings") + ")";
                auto go = [this, name, key, what](bool link) {
                    if (!Data::SetDefault(name))
                    {
                        message = "gamefiles.ini couldn't be written (see the log).";
                        return;
                    }
                    if (link)
                    {
                        SetSetting("gamefile", key);
                        Log("GameFiles: the profile plays %s from now on", name.empty() ? "the game's own ftl.dat" : name.c_str());
                    }
                    if (Data::InUse() == name)
                    {
                        RefreshMods(std::string());
                        message = "The game plays these already: every start does from now on.";
                        return;
                    }
                    StartAgain(what + " applied");
                    Close();
                };
                if (!OtherRules(*file)) return go(false);
                Profile *profile = Find(g_active);
                const std::string who = profile ? profile->name : std::string(), theirs = Data::Linked();
                if (!ActivePlayed())
                {
                    Log("GameFiles: \"%s\" wasn't played yet: no question", who.c_str());
                    return go(true);
                }
                const std::string mods = set.empty() ? std::string("without mods") : std::string("with these mods");
                Windows::ShowNotice("APPLY MODS",
                                    "\"" + who + "\" was played with " + (theirs.empty() ? std::string("ftl.dat (the game's own)") : theirs) +
                                        " so far: its unlocked ships, scores and saved run are of those rules, and " +
                                        (set.empty() ? "the game's own ftl.dat has" : "these mods give") + " others.\n\n" +
                                        "NEW PROFILE: a new profile plays " + mods + ", and \"" + who + "\" stays as it is.\n" +
                                        "THIS PROFILE: \"" + who + "\" plays " + mods + " from now on" +
                                        (profile && IsFtls(*profile) ? " (it is FTL's own profile: vanilla FTL plays it too)" : "") + ".\n" +
                                        "CANCEL: nothing changes.",
                                    {"CANCEL", "THIS PROFILE", "NEW PROFILE"}, [this, go, name, key, mods](int choice) {
                                        if (choice == 1) return go(true);
                                        if (choice == 2) return NewWith(name, key, mods);
                                        NothingApplied();
                                    });
            }

            // CANCEL: the list as the game plays now, so that it shows no mods that aren't played: those of the game
            // file in use on, in their order, the others off. (A game file not made here, or of mods gone: as it is.)
            void NothingApplied()
            {
                const std::string inUse = Data::InUse();
                std::vector<Mods::Info> set;
                if (inUse.empty() || Mods::Named(Mods::Of(inUse, Data::InUseChecksum(), true), set))
                {
                    // (Where the list has them in their order already, only switched; else they go to the top.)
                    size_t next = 0;
                    for (const Mods::Info &m : mods)
                    {
                        if (next < set.size() && m.file == set[next].file) ++next;
                    }
                    if (next == set.size())
                    {
                        for (Mods::Info &m : mods)
                        {
                            bool in = false;
                            for (const Mods::Info &s : set) in = in || s.file == m.file;
                            m.on = in;
                        }
                        set.clear();
                    }
                    std::vector<Mods::Info> back;
                    for (const Mods::Info &s : set)
                    {
                        for (const Mods::Info &m : mods)
                        {
                            if (m.file != s.file) continue;
                            back.push_back(m);
                            back.back().on = true;
                        }
                    }
                    for (const Mods::Info &m : mods)
                    {
                        bool in = false;
                        for (const Mods::Info &s : set) in = in || s.file == m.file;
                        if (in) continue;
                        back.push_back(m);
                        back.back().on = false;
                    }
                    if (!set.empty()) mods = back;
                    Log("Mods: nothing applied: the list back to the mods in use (%d on)", ModsOn());
                    SaveMods(std::string());
                }
                message = "Nothing was applied: the list shows the mods the game plays.";
            }

            // NEW PROFILE: a new profile of the mods' game file (the default too), and the game starts again with it.
            void NewWith(const std::string &name, const std::string &key, const std::string &mods)
            {
                Windows::ShowPrompt("NEW PROFILE", "Its name (it plays " + mods + "):", "Profile " + std::to_string(profiles.size() + 1), 32,
                                    [this, name, key](const std::string &value) {
                                        if (value.empty()) return NothingApplied();
                                        if (!Data::SetDefault(name))
                                        {
                                            message = "gamefiles.ini couldn't be written (see the log).";
                                            return;
                                        }
                                        const std::string made = Create(value, key);
                                        if (made.empty())
                                        {
                                            message = "The profile couldn't be made (see the log).";
                                            return;
                                        }
                                        Log("GameFiles: the new profile \"%s\" plays %s", value.c_str(), name.empty() ? "the game's own ftl.dat" : name.c_str());
                                        Refresh(made);
                                        Switch(made);
                                        Close();
                                    });
            }

            void ClickMods(int x, int y)
            {
                if (building || !reading.empty()) return;
                const float lx = (1280.f - 940.f) / 2.f + 30.f;
                const int row = modList.Click(x, y);
                const Mods::Info *picked = PickedMod();
                const std::string file = picked ? picked->file : std::string();
                // (A click on a row's number switches the mod, as the button does.)
                const bool toggled = row >= 0 && (float)x < lx + 58.f && picked && picked->unfit.empty();
                if (row >= 0 && !toggled) return;
                if (toggled || (picked && modSwitch.Hit(x, y)))
                {
                    mods[modList.picked].on = !mods[modList.picked].on;
                    SaveMods(file);
                }
                else if (picked && (modUp.Hit(x, y) || modDown.Hit(x, y)))
                {
                    const int other = modList.picked + (modUp.Hit(x, y) ? -1 : 1);
                    if (other < 0 || other >= (int)mods.size()) return;
                    std::swap(mods[modList.picked], mods[other]);
                    SaveMods(file);
                }
                else if (modsFolder.Hit(x, y))
                {
                    MakeFolder(Mods::Folder());
                    OpenPath(Mods::Folder());
                }
                else if (build.Hit(x, y))
                {
                    // (The work two frames on: the note says so first, it takes a second or two.)
                    const int on = ModsOn();
                    building = 2;
                    message = on ? "Making the game file of the " + std::to_string(on) + (on == 1 ? " mod that is on ..." : " mods that are on ...") : std::string("Without mods ...");
                }
            }
#endif

            // The game started again (as a profile switch starts it): with the game file gamefiles.ini says now.
            void StartAgain(const std::string &what)
            {
                Log("GameFiles: %s: the game starts again", what.c_str());
                g_restart = true;
                G_->GetCApp()->Running = false;
            }

            void RenderFiles(float x, float y, float w, float h)
            {
                const float lx = x + 30.f, lw = w - 60.f, ly = y + 64.f;
                const GL_Color soft(0.7f, 0.73f, 0.77f, 1.f), white(1.f, 1.f, 1.f, 1.f), gold(1.f, 0.88f, 0.55f, 1.f), red(1.f, 0.55f, 0.47f, 1.f);
                // (A checksum a frame: the list is there at once, its checksums come in.)
                for (Data::FileInfo &f : files)
                {
                    if (!f.checksum.empty() || !f.read) continue;
                    Data::Checksum(f);
                    break;
                }
                const float cols[7] = {12.f, 236.f, 340.f, 524.f, 598.f, 682.f, 744.f};
                const char *heads[7] = {"GAME FILE", "STATE", "KIND", "RULES", "CHECKSUM", "SIZE", "CHANGED"};
                for (int c = 0; c < 7; ++c)
                {
                    CSurface::GL_SetColor(soft);
                    freetype::easy_print(10, lx + cols[c], ly - 20.f, heads[c]);
                }
                fileList.Render(lx, ly, lw, 30.f * 9 + 8.f, [&](int index, float rx, float ry, float rw, float rh) {
                    const Data::FileInfo &f = files[index];
                    CSurface::GL_SetColor(f.inUse ? gold : white);
                    Windows::PrintFit(12, lx + cols[0], ry + 8.f, Shown(f), cols[1] - cols[0] - 6.f);
                    CSurface::GL_SetColor(white);
                    freetype::easy_print(10, lx + cols[1], ry + 9.f, f.inUse && f.isDefault ? "in use, default" : f.inUse ? "in use" : f.isDefault ? "default" : "");
                    CSurface::GL_SetColor(f.unfit.empty() ? white : red);
                    Windows::PrintFit(10, lx + cols[2], ry + 9.f, f.kind, cols[3] - cols[2] - 10.f);
                    CSurface::GL_SetColor(white);
                    freetype::easy_print(10, lx + cols[3], ry + 9.f, f.fingerprint.empty() ? std::string("-") : f.fingerprint.substr(0, 8));
                    freetype::easy_print(10, lx + cols[4], ry + 9.f, !f.read ? std::string("-") : f.checksum.empty() ? std::string("...") : f.checksum.substr(0, 8));
                    freetype::easy_print(10, lx + cols[5], ry + 9.f, std::to_string((unsigned long long)((f.size + (1u << 19)) >> 20)) + " MB");
                    freetype::easy_print(10, lx + cols[6], ry + 9.f, Files::When(f.written));
                    (void)rx;
                    (void)rw;
                    (void)rh;
                });
                const Data::FileInfo *picked = PickedFile();
                float by = y + h - 112.f;
#ifdef REWIND_MODS
                // A game file made in the MODS tab: its mods, in a line under the list.
                const std::string of = picked && !picked->own ? picked->name + " " + picked->checksum : std::string();
                if (of != madeOfFile)
                {
                    madeOfFile = of;
                    madeOf = picked && !picked->own ? Mods::Of(picked->name, picked->checksum) : std::string();
                }
                if (!madeOf.empty())
                {
                    CSurface::GL_SetColor(soft);
                    Windows::PrintFit(10, lx, ly + 30.f * 9 + 20.f, "Made here of the game's own ftl.dat and: " + madeOf, lw);
                }
#endif
                load.enabled = picked && picked->unfit.empty() && !picked->inUse;
                makeDefault.enabled = picked && picked->unfit.empty() && !picked->isDefault;
                load.Render(lx, by, 110.f, 34.f);
                makeDefault.Render(lx + 122.f, by, 150.f, 34.f);
                filesFolder.Render(lx + 284.f, by, 150.f, 34.f);
                std::string note = !message.empty() ? message
                                 : !picked ? "A game file is a complete ftl.dat, FTL's own or modded: put yours (<name>.dat) into the folder."
                                 : !picked->unfit.empty() ? "It can't be played: " + picked->unfit + "."
                                 : picked->inUse && picked->isDefault ? "The game plays this file now, and at every start."
                                 : picked->inUse && Key(*picked) == (Data::Linked().empty() ? std::string("*") : Data::Linked()) ? "The game plays this file now: it is this profile's game file."
                                 : picked->inUse ? "The game plays this file now. The next start plays the default again."
                                 : picked->isDefault ? "The default: every start plays it. LOAD starts the game again with it now."
                                                     : "LOAD starts the game again with it, for this once. SET DEFAULT: every start plays it.";
                Note(lx, y + h - 60.f, lw, note);
            }

            void ClickFiles(int x, int y)
            {
                if (fileList.Click(x, y) >= 0) return;
                const Data::FileInfo *picked = PickedFile();
                const std::string name = picked && !picked->own ? picked->name : std::string();   // ("": the game's own)
                const std::string shown = picked ? Shown(*picked) : std::string(), row = picked ? Key(*picked) : std::string();
                if (filesFolder.Hit(x, y))
                {
                    MakeFolder(Data::Folder());
                    OpenPath(Data::Folder());
                }
                else if (load.Hit(x, y) && OtherRules(*picked))
                {
                    Profile *profile = Find(g_active);
                    const std::string who = profile ? profile->name : std::string(), theirs = Data::Linked();
                    const std::string key = Key(*picked);
                    const std::string why = !ActivePlayed() ? "\"" + who + "\" wasn't played yet. "
                                            : "\"" + who + "\" was played with " + (theirs.empty() ? std::string("ftl.dat (the game's own)") : theirs) +
                                                  " so far, and " + shown + " has other rules: the profile's unlocked ships, scores and saved run "
                                                  "are of the first. " +
                                                  (profile && IsFtls(*profile) ? "It is FTL's own profile, vanilla FTL's files: a copy (PROFILES: DUPLICATE) keeps them apart. " : "");
                    Windows::ShowNotice("LOAD GAME FILE",
                                        why + "LINK: the profile plays " + shown + " from now on. ONCE: this start alone. The game starts again.",
                                        {"CANCEL", "ONCE", "LINK"}, [this, name, shown, key, who](int choice) {
                                            if (choice != 1 && choice != 2) return;
                                            if (!Data::StartOnceWith(name))
                                            {
                                                message = "gamefiles.ini couldn't be written (see the log).";
                                                return;
                                            }
                                            if (choice == 2)
                                            {
                                                SetSetting("gamefile", key);
                                                Log("GameFiles: \"%s\" plays %s from now on", who.c_str(), shown.c_str());
                                            }
                                            StartAgain(shown + (choice == 2 ? " loaded, the profile's game file now" : " loaded for one start, other rules than the profile's"));
                                            Close();
                                        });
                }
                else if (load.Hit(x, y))
                {
                    std::string standard = Data::Default();
                    Windows::ShowNotice("LOAD GAME FILE",
                                        "The game starts again with " + shown + ", for this once: the start after it plays the default again (" +
                                            (standard.empty() ? std::string("ftl.dat, the game's own") : standard) + ").",
                                        {"RESTART", "CANCEL"}, [this, name, shown](int choice) {
                                            if (choice != 0) return;
                                            if (!Data::StartOnceWith(name))
                                            {
                                                message = "gamefiles.ini couldn't be written (see the log).";
                                                return;
                                            }
                                            StartAgain(shown + " loaded for one start");
                                            Close();
                                        });
                }
                else if (makeDefault.Hit(x, y))
                {
                    if (!Data::SetDefault(name)) message = "gamefiles.ini couldn't be written (see the log).";
                    else if (OtherRules(*picked)) message = "The default from now on, but not for this profile: its own game file has other rules (LOAD links it).";
                    else message = "Every start plays " + shown + " from now on." + (picked->inUse ? "" : " LOAD starts the game again with it now.");
                    const std::string said = message;
                    RefreshFiles(row);
                    message = said;
                }
            }

            std::string Name() const override { return "profiles"; }

            // The line at the bottom: on two or three where it needs them, around the buttons' middle.
            static void Note(float x, float bottom, float width, const std::string &note)
            {
                CSurface::GL_SetColor(GL_Color(0.7f, 0.73f, 0.77f, 1.f));
                const size_t lines = std::max<size_t>(1, Style::Wrap(10, note, width, 3).size());
                Windows::PrintWrapped(10, x, bottom + 12.f - std::floor(Style::LinePitch(10) * (float)(lines - 1) / 2.f), note, width, 3);
                CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            }

            const Info *Picked() const { return list.picked >= 0 && list.picked < (int)profiles.size() ? &profiles[list.picked] : nullptr; }

            void Refresh(const std::string &pick)
            {
                profiles = List();
                list.count = (int)profiles.size();
                list.picked = -1;
                for (size_t i = 0; i < profiles.size(); ++i)
                {
                    if (profiles[i].id == pick) list.picked = (int)i;
                }
                list.Show(list.picked);
                std::string all;
                for (const Info &i : profiles)
                {
                    all += std::string(all.empty() ? "" : "; ") + "\"" + i.name + "\"" + (i.active ? " active" : "") + ", " + i.lastPlay + ", " +
                           std::to_string(i.ships) + " ships" + (i.runSaved ? ", a run saved" : "") + (i.gameFile.empty() ? "" : ", plays " + i.gameFile);
                }
                Log("Profiles: %s", all.c_str());
            }

            void Render() override
            {
                const float w = 940.f, h = 520.f, x = (1280.f - w) / 2.f, y = 110.f;
                const float lx = x + 30.f, lw = w - 60.f, ly = y + 64.f;
                Frame(x, y, w, h, "");
                // The tabs, the open one over the others (as the demo browser's).
#ifdef REWIND_MODS
                static const char *const TITLES[TABS] = {"PROFILES", "GAME FILES", "MODS"};
                static const char *const NAMES[TABS] = {"profiles", "gamefiles", "mods"};
#else
                static const char *const TITLES[TABS] = {"PROFILES", "GAME FILES"};
                static const char *const NAMES[TABS] = {"profiles", "gamefiles"};
#endif
                float tx = x;
                for (int t = 0; t < TABS; ++t)
                {
                    float next = tx;
                    tabs[t] = Style::Tab(tx, y, TITLES[t], t == 0, t == tab, t != tab && Windows::Hover(tabs[t]), next);
                    Windows::Place(std::string("tab:") + NAMES[t], tabs[t]);
                    tx = next;
                }
                if (tab != TABS - 1)
                {
                    float next = 0.f;
                    Style::Tab(tabs[tab].x + 7.f, y, TITLES[tab], tab == 0, true, false, next);
                }
                if (tab == TAB_FILES) return RenderFiles(x, y, w, h);
#ifdef REWIND_MODS
                if (tab == TAB_MODS) return RenderMods(x, y, w, h);
#endif
                const GL_Color soft(0.7f, 0.73f, 0.77f, 1.f), white(1.f, 1.f, 1.f, 1.f), gold(1.f, 0.88f, 0.55f, 1.f);
                const float cols[5] = {12.f, 310.f, 440.f, 566.f, 700.f};
                const char *heads[5] = {"PROFILE", "LAST PLAYED", "SHIPS UNLOCKED", "RUN IN PROGRESS", "GAME FILE"};
                for (int c = 0; c < 5; ++c)
                {
                    CSurface::GL_SetColor(soft);
                    freetype::easy_print(10, lx + cols[c], ly - 20.f, heads[c]);
                }
                list.Render(lx, ly, lw, 30.f * 9 + 8.f, [&](int index, float rx, float ry, float rw, float rh) {
                    const Info &i = profiles[index];
                    CSurface::GL_SetColor(i.active ? gold : white);
                    const std::string playing = i.active ? "   (playing now)" : "";
                    const float room = cols[1] - cols[0] - 14.f - (float)freetype::easy_measureWidth(12, playing);
                    Windows::PrintFit(12, lx + cols[0], ry + 8.f, i.name, room);
                    if (i.active) freetype::easy_print(12, lx + cols[0] + (float)freetype::easy_measureWidth(12, Style::Fit(12, i.name, room)), ry + 8.f, playing);
                    CSurface::GL_SetColor(white);
                    freetype::easy_print(10, lx + cols[1], ry + 9.f, i.lastPlay);
                    freetype::easy_print(10, lx + cols[2], ry + 9.f, i.ships < 0 ? std::string("-") : std::to_string(i.ships));
                    freetype::easy_print(10, lx + cols[3], ry + 9.f, i.runSaved ? "yes" : "");
                    Windows::PrintFit(10, lx + cols[4], ry + 9.f, i.gameFile.empty() ? std::string("ftl.dat (the game's own)") : i.gameFile, lw - cols[4] - 12.f);
                    (void)rx;
                    (void)rw;
                    (void)rh;
                });
                const Info *picked = Picked();
                float by = y + h - 112.f;
                create.Render(lx, by, 90.f, 34.f);
                duplicate.enabled = folder.enabled = saveFolder.enabled = picked && picked->playable;
                rename.enabled = picked && !picked->ftls;   // (FTL's own profile: neither renamed, nor deleted, nor exported:
                remove.enabled = picked && !picked->active && !picked->ftls;   // it is vanilla FTL's own)
                exporting.enabled = picked && picked->active && !picked->ftls;   // (the game holds only the active one's progress)
                rename.Render(lx + 102.f, by, 110.f, 34.f);
                duplicate.Render(lx + 224.f, by, 130.f, 34.f);
                remove.Render(lx + 366.f, by, 110.f, 34.f);
                folder.Render(lx + 488.f, by, 150.f, 34.f);
                import.Render(lx + 650.f, by, 110.f, 34.f);
                exporting.Render(lx + 772.f, by, 108.f, 34.f);
                float bottom = y + h - 60.f;
                std::string note = !message.empty() ? message
                                 : !picked ? "A click on a profile picks it."
                                 : picked->ftls && !picked->playable ? "FTL's own profile: vanilla FTL's files. Not offered in this game."
                                 : picked->ftls && picked->active ? "The game plays FTL's own profile now: vanilla FTL's files, in FTL's folder."
                                 : picked->ftls ? "FTL's own profile: vanilla FTL's files. SWITCH starts the game again with it."
                                 : picked->active ? "The game plays this profile now. EXPORT writes its progress for vanilla FTL. SHOW SAVE: where its saved run is (for a run tracker)."
                                                  : "SWITCH starts the game again with this profile. SHOW SAVE: where its saved run is (for a run tracker).";
                Note(lx, bottom, lw - 160.f - 12.f - 130.f - 16.f, note);
                saveFolder.Render(x + w - 30.f - 160.f - 12.f - 130.f, bottom, 130.f, 34.f);
                change.enabled = picked && !picked->active && picked->playable;
                change.Render(x + w - 30.f - 160.f, bottom, 160.f, 34.f);
                CSurface::GL_SetColor(white);
            }

            void Click(int x, int y) override
            {
                message.clear();
                for (int t = 0; t < TABS; ++t)
                {
                    if (tabs[t].Contains(x, y)) return OpenTab(t);
                }
                if (tab == TAB_FILES) return ClickFiles(x, y);
#ifdef REWIND_MODS
                if (tab == TAB_MODS) return ClickMods(x, y);
#endif
                if (list.Click(x, y) >= 0) return;
                const Info *picked = Picked();
                std::string id = picked ? picked->id : std::string(), name = picked ? picked->name : std::string();
                if (create.Hit(x, y))
                {
                    // (It plays the game file in use: one with other mods is made by the MODS tab's APPLY.)
                    const std::string plays = Data::InUse().empty() ? std::string("the game's own ftl.dat") : Data::InUse();
                    Windows::ShowPrompt("NEW PROFILE", "Its name (it plays " + plays + ", the game file in use):", "Profile " + std::to_string(profiles.size() + 1), 32,
                                        [this](const std::string &value) {
                                            if (value.empty()) return;
                                            const std::string made = Create(value);
                                            if (made.empty()) message = "It couldn't be made (see the log).";
                                            Refresh(made.empty() ? g_active : made);
                                        });
                }
                else if (rename.Hit(x, y))
                {
                    Windows::ShowPrompt("RENAME", "The profile's new name:", name, 32, [this, id](const std::string &value) {
                        Refresh(value.empty() ? id : Rename(id, value));
                    });
                }
                else if (duplicate.Hit(x, y))
                {
                    Windows::ShowPrompt("DUPLICATE", "The copy's name (it gets the progress and the saved run, not the demos):",
                                        name + " (copy)", 32, [this](const std::string &value) {
                                            if (value.empty()) return;
                                            const std::string made = Duplicate(Picked() ? Picked()->id : std::string(), value);
                                            if (made.empty()) message = "It couldn't be duplicated (see the log).";
                                            Refresh(made.empty() ? g_active : made);
                                        });
                }
                else if (remove.Hit(x, y))
                {
                    // (NO is Enter's: a profile goes only when DELETE is clicked.)
                    // (Both folders: the Recycle Bin must be there, on, and large enough for each.)
                    const std::string demos = DemosFolderOf(id);
                    const bool trash = Files::HasTrash(Folder(id)) && (!Exists(demos) || Files::HasTrash(demos));
                    Windows::ShowNotice("DELETE PROFILE",
                                        "Delete \"" + name + "\"? Its progress, its run saved for Continue, and its demos and fragments " +
                                            (trash ? std::string("go to ") + RECYCLE_BIN + "."
                                                   : std::string("are deleted for good: ") + RECYCLE_BIN +
                                                         " can't take them (there is none for its folder, it is switched off, or it is too small)."),
                                        {"NO", "DELETE"}, [this, id](int choice) {
                                            if (choice == 1 && !Delete(id)) message = "It couldn't be deleted (see the log).";
                                            Refresh(g_active);
                                        });
                }
                else if (folder.Hit(x, y)) OpenFolder(id);
                else if (saveFolder.Hit(x, y))
                {
                    if (!ShowSave(id)) message = "No run of \"" + name + "\" is saved now: continue.sav is in that folder while one is.";
                }
                else if (import.Hit(x, y)) Import::Open([this]() { Refresh(g_active); });
                else if (exporting.Hit(x, y))
                {
                    std::string error, folder = ExportVanilla(name, error);
                    if (folder.empty())
                    {
                        message = "It couldn't be exported: " + error + ".";
                        return;
                    }
                    std::string shown = folder;
#ifdef _WIN32
                    std::replace(shown.begin(), shown.end(), '/', '\\');
                    const std::string ftlFolder = "Documents\\My Games\\FasterThanLight";
#else
                    // (Where FTL keeps it: the XDG data folder, as SIL works it out.)
                    const std::string games = Files::GamesFolder();
                    const std::string ftlFolder = games.empty() ? "~/.local/share/FasterThanLight" : games + "/FasterThanLight";
#endif
                    Windows::ShowNotice("EXPORTED FOR VANILLA FTL",
                                        "The progress of \"" + name + "\" (unlocked ships, achievements, scores and statistics) is in " + shown +
                                            "ae_prof.sav, as vanilla FTL writes it. A run in progress isn't in it. To play it in vanilla FTL: close FTL; copy FTL's own ae_prof.sav aside first "
                                            "(" + ftlFolder + "); then copy the export over it. That replaces the progress "
                                            "there. The export changes nothing in FTL's folder.",
                                        {"OPEN FOLDER", "OK"}, [folder](int choice) {
                                            if (choice == 0) OpenPath(folder);
                                        });
                }
                else if (change.Hit(x, y))
                {
                    // The profile is played with a game file of its own (other rules: mods, another ftl.dat) that
                    // isn't in the game files' folder any more: said here, before the switch. SWITCH ANYWAY starts
                    // the game with the default game file for this start (the profile keeps its link: put the file
                    // back, and it plays again); CANCEL changes nothing. (Without this the game started again and
                    // only then said that the file wasn't loaded.)
                    const Profile *target = Find(id);
                    const std::string file = target && Data::IsName(SettingOf(*target, "gamefile")) ? SettingOf(*target, "gamefile") : std::string();
                    if (!file.empty() && !Files::Exists(Data::Folder() + file))
                    {
                        Log("Profiles: \"%s\" is played with %s, which isn't in %s: asked before the switch", name.c_str(), file.c_str(),
                            Data::Folder().c_str());
                        const std::string fallback = Data::Default().empty() ? std::string("the game's own ftl.dat") : "the default game file, " + Data::Default();
                        Windows::ShowNotice("GAME FILE NOT FOUND",
                                            "\"" + name + "\" is played with the game file " + file + " (mods, or another ftl.dat), and that file "
                                                "can't be found in the game files' folder. SWITCH ANYWAY: the game starts again with this profile and " +
                                                fallback + ". The profile's unlocked ships, scores and saved run may be of other rules. "
                                                "CANCEL: nothing changes.",
                                            {"SWITCH ANYWAY", "CANCEL"}, [this, id, file](int choice) {
                                                if (choice != 0)
                                                {
                                                    Log("Profiles: the switch is cancelled (%s not found)", file.c_str());
                                                    return;
                                                }
                                                Data::StartOnceWith(Data::Default());
                                                Switch(id);
                                                Close();
                                            });
                        return;
                    }
                    Windows::ShowNotice("SWITCH PROFILE", "The game starts again with \"" + name + "\".", {"RESTART", "CANCEL"},
                                        [this, id](int choice) {
                                            if (choice != 0) return;
                                            Switch(id);
                                            Close();
                                        });
                }
            }

            void Wheel(int steps) override { ShownList().Wheel(steps); }

            void Key(int key) override
            {
                if (key == 27) Close();
                else ShownList().Key(key);
            }
        };

        void OpenManager() { Windows::Open(new Manager()); }
    }

    std::string Setting(const std::string &key)
    {
        Profiles::Profile *p = Profiles::Find(Profiles::g_active);
        if (!p) return std::string();
        for (const auto &s : p->settings)
        {
            if (s.first == key) return s.second;
        }
        return std::string();
    }

    // (A new profile has none yet: the name the player entered in another profile then, the active one's first.)
    std::string PlayerName()
    {
        std::string name = Setting("player");
        for (const Profiles::Profile &p : Profiles::g_profiles)
        {
            for (const auto &s : p.settings)
            {
                if (name.empty() && s.first == "player") name = s.second;
            }
        }
        return name;
    }

    std::string AnySetting(const std::string &key)
    {
        std::string value = Setting(key);
        for (const Profiles::Profile &p : Profiles::g_profiles)
        {
            for (const auto &s : p.settings)
            {
                if (value.empty() && s.first == key) value = s.second;
            }
        }
        return value;
    }

    void SetSetting(const std::string &key, const std::string &value)
    {
        Profiles::Profile *p = Profiles::Find(Profiles::g_active);
        if (!p) return;
        std::string line = value;
        for (char &c : line)
        {
            if (c == '\n' || c == '\r') c = ' ';
        }
        bool set = false;
        for (auto &s : p->settings)
        {
            if (s.first == key)
            {
                s.second = line;
                set = true;
            }
        }
        if (!set) p->settings.emplace_back(key, line);
        ++Profiles::g_settingsChanges;
        if (!Profiles::Write()) Log("Profiles: can't write %sprofiles.ini", Profiles::g_root.c_str());
        Web::SettingChanged(key, line);   // (the web player's page keeps it for the next demo)
    }

    namespace Profiles
    {
        uint32_t SettingsChanges() { return g_settingsChanges; }

        void SettingsAfterRestore(uint32_t changesBefore)
        {
            if (changesBefore == g_settingsChanges) return;
            // (Changed after the keyframe: profiles.ini has them as SetSetting wrote them last. Profiles aren't made,
            // renamed or switched while a demo is watched, so the file's profiles are these.)
            const std::string active = g_active;
            Read();
            if (g_active.empty()) g_active = active;
            g_settingsChanges = changesBefore;
            Log("Profiles: the settings as profiles.ini has them, read again after a restore (changed after its keyframe)");
        }
    }
}

// The game's user folder (its settings, profile and run save): the active profile's (Profiles::Start), once there is
// one. From FTL: Hyperspace (overrides/FileHelper.cpp, commit 1b05a07a), GPL-3.0-or-later.
HOOK_STATIC(FileHelper, getUserFolder, () -> std::string)
{
    LOG_HOOK("HOOK_STATIC -> FileHelper::getUserFolder -> Begin (RewindProfiles.cpp)\n")
    if (!Rewind::Profiles::g_userFolder.empty()) return Rewind::Profiles::g_userFolder;
    return super();
}

#ifdef __linux__
// Linux: FTL's own files (ae_prof.sav, continue.sav, settings.ini, its logs) are its platform layer's (SIL's) "user
// data", in the folder SIL works out for each of them: $XDG_DATA_HOME/FasterThanLight/, else
// ~/.local/share/FasterThanLight/. It is the active profile's instead (settings.ini: Rewind's, below). SIL asks first in FTL's main, before the
// settings are read and before CApp::OnExecute (where Rewind starts on Windows): the profiles start here. (The string
// is SIL's, from its allocator: SIL frees it. Without a profile's folder, none: never FTL's own.)
HOOK_GLOBAL_PRIORITY(sys_userdata_get_data_path, -9000, (const char *program_name) -> char *)
{
    LOG_HOOK("HOOK_GLOBAL_PRIORITY -> sys_userdata_get_data_path -> Begin (RewindProfiles.cpp)\n")
    (void)program_name;
    Rewind::Profiles::Startup();
    const std::string &folder = Rewind::Profiles::g_userFolder;
    return folder.empty() ? nullptr : mem_strdup(folder.c_str(), 0);
}

// FTL's settings (settings.ini: the screen, the sound, the controls) are every profile's, as on Windows, where FTL
// keeps them in the game's folder: on Linux in Rewind's folder, not the profile's. SIL takes a path for its next
// operation (userdata_override_file_path, which FTL's Windows build calls for settings.ini itself); without it a new
// profile would start with FTL's first start (its language chooser) and its own settings. FTL's own profile plays with
// FTL's own settings.ini, in its folder: the player's controls as vanilla FTL has them.
static void SharedSettings(const char *path)
{
    const std::string root = Rewind::Profiles::Root();
    if (path && std::string(path) == "settings.ini" && !root.empty() && !Rewind::Profiles::PlaysFtls())
        userdata_override_file_path((root + "settings.ini").c_str());
}

HOOK_GLOBAL_PRIORITY(userdata_load_data, -9000, (const char *path, void **data_ret, unsigned int *size_ret) -> int)
{
    LOG_HOOK("HOOK_GLOBAL_PRIORITY -> userdata_load_data -> Begin (RewindProfiles.cpp)\n")
    SharedSettings(path);
    return super(path, data_ret, size_ret);
}

HOOK_GLOBAL_PRIORITY(userdata_save_data, -9000, (const char *path, const void *data, unsigned int size) -> int)
{
    LOG_HOOK("HOOK_GLOBAL_PRIORITY -> userdata_save_data -> Begin (RewindProfiles.cpp)\n")
    SharedSettings(path);
    return super(path, data, size);
}
#endif
