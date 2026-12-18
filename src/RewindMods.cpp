#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

// Mods: the .ftl and .zip files of <Rewind's folder>/mods (Slipstream's format, which ftlman reads too), listed in
// the PROFILES window's MODS tab. mods.ini beside profiles.ini keeps their order and which are on ("on <file>" and
// "off <file>" lines, first to last as they are applied).
//
// BUILD makes a custom game file of them: the game's own ftl.dat with the mods that are on applied in their order,
// by ModEngine.cpp, whose result is the file `ftlman patch` writes for the same mods, byte for byte. So it doesn't
// matter to a demo which of the two made the game file: the rules' fingerprint is the same. The game's own ftl.dat
// is never written, and the game file in use is never replaced. The made file is a custom game file like any other
// (RewindData.cpp): the GAME FILES tab loads it or makes it the default, and a profile can be linked to it.
//
// What a game file was made of is noted beside it, in <name>.dat.mods: the engine's number, the checksums of the
// made file and of the game's own ftl.dat, and each mod (its checksum and file name, its title and version). The
// note holds while the game file's checksum is the one it says. A demo recorded with such a file names the mods
// (META game_mods), for the record: what a demo needs of the data is HEAD's data, the rules.
namespace Rewind
{
    namespace Mods
    {
        namespace Engine = ::Rewind::ModEngine;

        std::string Folder() { return Profiles::Root() + "mods/"; }
        static std::string IniPath() { return Profiles::Root() + "mods.ini"; }

        static std::string ReadAll(const std::string &path, size_t most)
        {
            std::string all;
            FILE *f = std::fopen(path.c_str(), "rb");
            if (!f) return all;
            char buffer[4096];
            for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0 && all.size() < most;) all.append(buffer, n);
            std::fclose(f);
            return all;
        }

        static std::vector<std::string> Lines(const std::string &all)
        {
            std::vector<std::string> lines;
            for (size_t at = 0; at < all.size();)
            {
                size_t end = all.find('\n', at);
                if (end == std::string::npos) end = all.size();
                std::string line = all.substr(at, end - at);
                at = end + 1;
                while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
                if (!line.empty()) lines.push_back(line);
            }
            return lines;
        }

        // A mod's file name: a plain name ending in .ftl or .zip, nothing of a path.
        static bool IsName(const std::string &name)
        {
            if (name.size() < 5 || name.size() > 160 || name.find_first_of("/\\:*?\"<>|") != std::string::npos || name[0] == '.') return false;
            for (unsigned char c : name)
            {
                if (c < 0x20 || c == 0x7F) return false;
            }
            std::string end = name.substr(name.size() - 4);
            for (char &c : end) c = (char)std::tolower((unsigned char)c);
            return end == ".ftl" || end == ".zip";
        }

        static bool ValidUtf8(const std::string &s)
        {
            for (size_t i = 0; i < s.size();)
            {
                const unsigned char c = (unsigned char)s[i];
                const size_t more = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : 9;
                if (more == 9 || i + more >= s.size() + (more ? 0 : 1)) return false;
                for (size_t k = 1; k <= more; ++k)
                {
                    if (((unsigned char)s[i + k] & 0xC0) != 0x80) return false;
                }
                i += more + 1;
            }
            return true;
        }

        // A text in one line for a list's row, a note or a demo: no control characters, at most `most` bytes.
        static std::string OneLine(std::string value, size_t most)
        {
            if (!ValidUtf8(value))
            {
                for (char &c : value)
                {
                    if ((unsigned char)c >= 0x80) c = '?';
                }
            }
            std::string out;
            for (char ch : value)
            {
                unsigned char c = (unsigned char)ch;
                if (c < 0x20 || c == 0x7F) c = ' ';
                if (c == ' ' && (out.empty() || out.back() == ' ')) continue;
                out += (char)c;
            }
            while (!out.empty() && out.back() == ' ') out.pop_back();
            if (out.size() > most)
            {
                size_t cut = most;
                while (cut > 0 && ((unsigned char)out[cut] & 0xC0) == 0x80) --cut;
                out.resize(cut);
            }
            return out;
        }

        // A field of mod-appendix/metadata.xml (Slipstream's: <title>, <author>, <version>, mostly as CDATA).
        static std::string Field(const std::string &xml, const char *tag)
        {
            const std::string open = std::string("<") + tag + ">", close = std::string("</") + tag + ">";
            size_t from = xml.find(open);
            if (from == std::string::npos) return std::string();
            from += open.size();
            const size_t to = xml.find(close, from);
            if (to == std::string::npos) return std::string();
            std::string value = xml.substr(from, to - from);
            const size_t cdata = value.find("<![CDATA[");
            if (cdata != std::string::npos)
            {
                const size_t end = value.find("]]>", cdata + 9);
                value = value.substr(cdata + 9, end == std::string::npos ? std::string::npos : end - cdata - 9);
            }
            else
            {
                static const char *const NAMED[][2] = {{"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}, {"&apos;", "'"}, {"&amp;", "&"}};
                for (const auto &n : NAMED)
                {
                    for (size_t at = 0; (at = value.find(n[0], at)) != std::string::npos; ++at) value.replace(at, std::strlen(n[0]), n[1]);
                }
            }
            return OneLine(value, 60);
        }

        static std::string Sha(const std::string &path)
        {
            FILE *f = std::fopen(path.c_str(), "rb");
            if (!f) return std::string();
            Demo::Sha256 sha;
            static unsigned char buffer[1 << 16];
            for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0;) sha.Add(buffer, n);
            std::fclose(f);
            const std::string digest = sha.Digest();
            char hex[65] = "";
            for (size_t i = 0; i < 32; ++i) std::snprintf(hex + 2 * i, 3, "%02x", (unsigned char)digest[i]);
            return hex;
        }

        static void Describe(Info &mod)
        {
            Memory::OutsideArena outside;   // (the archive's directory read and dropped: none of it in the game's memory)
            Engine::Look look;
            std::string error;
            if (!Engine::Inspect(mod.path, look, error))
            {
                mod.kind = "not a mod";
                mod.unfit = "its archive can't be read (" + OneLine(error, 60) + ")";
                return;
            }
            mod.title = Field(look.metadata, "title");
            mod.author = Field(look.metadata, "author");
            mod.version = Field(look.metadata, "version");
            mod.files = (int)look.files.size();
            bool rules = false, hyperspace = false;
            for (const std::string &file : look.files)
            {
                if (file == "data/hyperspace.xml") hyperspace = true;
                if (Data::InRules(file)) rules = true;
            }
            if (hyperspace)
            {
                mod.kind = "needs FTL: Hyperspace";
                mod.unfit = "it is made for FTL: Hyperspace (it changes data/hyperspace.xml)";
            }
            else if (look.problem.find("Lua append script") != std::string::npos)
            {
                mod.kind = "needs ftlman (Lua)";
                mod.unfit = "it has a Lua script, which only ftlman runs";
            }
            else if (!look.problem.empty())
            {
                // (The engine's own refusals end in ": not supported".)
                std::string why = look.problem;
                if (why.size() > 15 && why.compare(why.size() - 15, 15, ": not supported") == 0) why.resize(why.size() - 15);
                mod.kind = "not supported";
                mod.unfit = "not supported: " + OneLine(why, 90);
            }
            else if (look.files.empty())
            {
                mod.kind = "nothing for FTL";
                mod.unfit = "none of its files is in a folder of FTL's (data, img, audio, fonts)";
            }
            else mod.kind = rules ? "changes rules" : "looks and sound";
        }

        // What was read of each mod's file, kept while its size and time are the same.
        struct Known
        {
            std::string path;
            uint64_t size, written;
            bool described, summed;
            Info mod;                    // (Describe's)
            std::string sha;
        };
        static std::vector<Known> g_known;

        static Known &KnownOf(const std::string &path, uint64_t size, uint64_t written)
        {
            size_t i = 0;
            while (i < g_known.size() && g_known[i].path != path) ++i;
            if (i == g_known.size()) g_known.push_back(Known());
            else if (g_known[i].size == size && g_known[i].written == written) return g_known[i];
            Known &known = g_known[i];
            known.path = path;
            known.size = size;
            known.written = written;
            known.described = known.summed = false;
            known.sha.clear();
            return known;
        }

        static const Info &Described(Known &known)
        {
            if (known.described) return known.mod;
            known.described = true;
            known.mod = Info();
            known.mod.path = known.path;
            Describe(known.mod);
            return known.mod;
        }

        static const std::string &Summed(Known &known)
        {
            if (known.summed) return known.sha;
            known.summed = true;
            known.sha = Sha(known.path);
            return known.sha;
        }

        static std::string ShaOf(const Info &mod) { return Summed(KnownOf(mod.path, mod.size, mod.written)); }

        // The mods folder's files, by name.
        static std::vector<Files::Entry> Found()
        {
            std::vector<Files::Entry> found;
            for (const Files::Entry &e : Files::List(Folder(), "*"))
            {
                if (!e.folder && IsName(e.name)) found.push_back(e);
            }
            std::sort(found.begin(), found.end(), [](const Files::Entry &a, const Files::Entry &b) { return a.name < b.name; });
            return found;
        }

        // The files not read yet: not known, or on in mods.ini without their checksum.
        static std::vector<Files::Entry> Unknown(const std::vector<Files::Entry> &found)
        {
            const std::vector<std::string> lines = Lines(ReadAll(IniPath(), 1u << 20));
            std::vector<Files::Entry> unknown;
            for (const Files::Entry &e : found)
            {
                const Known &known = KnownOf(Folder() + e.name, e.size, e.written);
                const bool on = std::find(lines.begin(), lines.end(), "on " + e.name) != lines.end();
                if (!known.described || (on && !known.summed && known.mod.unfit.empty())) unknown.push_back(e);
            }
            return unknown;
        }

        size_t Unread(size_t &of, std::string &next, uint64_t &size)
        {
            const std::vector<Files::Entry> found = Found(), unknown = Unknown(found);
            of = found.size();
            next = unknown.empty() ? std::string() : unknown[0].name;
            size = unknown.empty() ? 0 : unknown[0].size;
            return unknown.size();
        }

        void ReadNext()
        {
            const std::vector<Files::Entry> unknown = Unknown(Found());
            if (unknown.empty()) return;
            Known &known = KnownOf(Folder() + unknown[0].name, unknown[0].size, unknown[0].written);
            if (!known.described) Described(known);
            else Summed(known);
        }

        std::vector<Info> List()
        {
            std::vector<Info> mods;
            const std::vector<Files::Entry> found = Found();
            std::vector<bool> taken(found.size(), false);
            auto add = [&](size_t index, bool on) {
                taken[index] = true;
                const std::string path = Folder() + found[index].name;
                Info mod = Described(KnownOf(path, found[index].size, found[index].written));
                mod.file = found[index].name;
                mod.path = path;
                mod.on = on && mod.unfit.empty();
                mod.size = found[index].size;
                mod.written = found[index].written;
                mods.push_back(mod);
            };
            for (const std::string &line : Lines(ReadAll(IniPath(), 1u << 20)))
            {
                const bool on = line.compare(0, 3, "on ") == 0;
                if (!on && line.compare(0, 4, "off ") != 0) continue;
                const std::string name = line.substr(on ? 3 : 4);
                for (size_t i = 0; i < found.size(); ++i)
                {
                    if (!taken[i] && found[i].name == name) add(i, on);
                }
            }
            for (size_t i = 0; i < found.size(); ++i)
            {
                if (!taken[i]) add(i, false);
            }
            return mods;
        }

        bool Save(const std::vector<Info> &mods)
        {
            std::string text;
            for (const Info &mod : mods) text += std::string(mod.on ? "on " : "off ") + mod.file + "\n";
            return Files::Write(IniPath(), text);
        }

        static std::string NotePath(const std::string &name) { return Data::Folder() + name + ".mods"; }

        static bool Make(const std::string &name, const std::vector<Info> &on, std::string &error, std::vector<std::string> &warnings);
        static std::vector<Info> On()
        {
            std::vector<Info> on;
            for (const Info &mod : List())
            {
                if (mod.on) on.push_back(mod);
            }
            return on;
        }

        bool Build(const std::string &name, std::string &error, std::vector<std::string> &warnings)
        {
            const bool made = Make(name, On(), error, warnings);
            if (!made) Log("Mods: %s NOT made: %s", name.c_str(), error.c_str());
            return made;
        }

        // The game's own ftl.dat's checksum (kept, as every game file's is: worked out once).
        static std::string BaseSum()
        {
            for (Data::FileInfo &file : Data::List())
            {
                if (!file.own) continue;
                Data::Checksum(file);
                return file.checksum;
            }
            return std::string();
        }

        // What a set is made of, a line each: the engine, the game's own ftl.dat, each mod's checksum in order.
        static std::string SetLines(const std::vector<Info> &set)
        {
            std::string lines = "engine " + std::to_string(Engine::VERSION) + "\nbase " + BaseSum() + "\n";
            for (const Info &mod : set) lines += "mod " + ShaOf(mod) + "\n";
            return lines;
        }

        static std::string NameOf(const std::string &lines)
        {
            Demo::Sha256 sha;
            sha.Add((const unsigned char *)lines.data(), lines.size());
            const std::string digest = sha.Digest();
            char hex[9] = "";
            for (size_t i = 0; i < 4; ++i) std::snprintf(hex + 2 * i, 3, "%02x", (unsigned char)digest[i]);
            return std::string("mods-") + hex + ".dat";
        }

        std::string SetName(const std::vector<Info> &set) { return set.empty() ? std::string() : NameOf(SetLines(set)); }

        bool Apply(const std::vector<Info> &set, std::string &name, bool &made, std::string &error, std::vector<std::string> &warnings)
        {
            error.clear();
            warnings.clear();
            made = false;
            name.clear();
            if (set.empty()) return true;   // (the game's own ftl.dat)
            const std::string lines = SetLines(set);
            name = NameOf(lines);
            // Made here before? Its note says the same engine, ftl.dat and mods, and the file is the one it says.
            std::string noted, file;
            for (const std::string &line : Lines(ReadAll(NotePath(name), 1u << 16)))
            {
                if (line.compare(0, 7, "engine ") == 0 || line.compare(0, 5, "base ") == 0) noted += line + "\n";
                else if (line.compare(0, 4, "mod ") == 0 && line.size() >= 4 + 64) noted += line.substr(0, 4 + 64) + "\n";
                else if (line.compare(0, 5, "file ") == 0) file = line.substr(5);
            }
            if (noted == lines && !file.empty())
            {
                for (Data::FileInfo &f : Data::List())
                {
                    if (f.own || f.name != name) continue;
                    Data::Checksum(f);
                    if (f.checksum != file) break;
                    Log("Mods: %s is there for these %zu mods already (made here before): not made again", name.c_str(), set.size());
                    return true;
                }
            }
            made = Make(name, set, error, warnings);
            if (!made) Log("Mods: %s NOT made: %s", name.c_str(), error.c_str());
            return made;
        }

        bool Named(const std::string &gameMods, std::vector<Info> &set)
        {
            set.clear();
            // (A list cut short for its length ends "+<n> more", alone or after "; ": its mods aren't all named.)
            auto cutShort = [](const std::string &s) -> bool
            {
                if (s.size() < 7 || s.compare(s.size() - 5, 5, " more") != 0) return false;
                size_t p = s.size() - 5, digits = 0;
                for (; p > 0 && s[p - 1] >= '0' && s[p - 1] <= '9'; --p) ++digits;
                return digits > 0 && p > 0 && s[p - 1] == '+' && (p == 1 || (p >= 3 && s[p - 2] == ' ' && s[p - 3] == ';'));
            };
            if (gameMods.empty() || cutShort(gameMods)) return false;
            const std::vector<Info> here = List();
            for (size_t at = 0; at < gameMods.size();)
            {
                size_t end = gameMods.find("; ", at);
                if (end == std::string::npos) end = gameMods.size();
                const std::string one = gameMods.substr(at, end - at);
                at = end + 2;
                if (one.size() < 10 || one[one.size() - 9] != ' ') return false;
                const std::string file = one.substr(0, one.size() - 9), sum = one.substr(one.size() - 8);
                const Info *found = nullptr;
                for (const Info &mod : here)
                {
                    if (mod.file == file && mod.unfit.empty()) found = &mod;
                }
                if (!found || ShaOf(*found).compare(0, 8, sum) != 0) return false;
                set.push_back(*found);
            }
            return !set.empty();
        }

        static bool Make(const std::string &name, const std::vector<Info> &on, std::string &error, std::vector<std::string> &warnings)
        {
            error.clear();
            warnings.clear();
            if (!Data::IsName(name))
            {
                error = "\"" + name + "\" is no name for a game file";
                return false;
            }
            if (name == Data::InUse())
            {
                error = "the game plays " + name + " now: load another game file first, or give this one another name";
                return false;
            }
            if (on.empty())
            {
                error = "no mod is on";
                return false;
            }
            if (!Files::MakeFolder(Data::Folder()))
            {
                error = Data::Folder() + " can't be made";
                return false;
            }
            const std::string out = Data::Folder() + name, making = out + ".making";
            std::vector<std::string> paths;
            std::string all;
            for (const Info &mod : on)
            {
                paths.push_back(mod.path);
                all += std::string(all.empty() ? "" : ", ") + mod.file;
            }
            Log("Mods: %s made of the game's own ftl.dat and %s (mod engine %d)", name.c_str(), all.c_str(), Engine::VERSION);
            bool made = false;
            {
                Memory::OutsideArena outside;   // (megabytes read and dropped: none of it in the game's memory)
                made = Engine::Patch(Data::OwnFile(), paths, making, error, &warnings);
            }
            for (const std::string &w : warnings) Log("Mods: warning: %s", w.c_str());
            if (!made) return false;
            std::remove(NotePath(name).c_str());
            if (!Files::Replace(making, out))
            {
                Log("Mods: %s couldn't be put in place (error %lu)", out.c_str(), Files::LastError());
                std::remove(making.c_str());
                error = out + " can't be written";
                return false;
            }
            // The note of what it is made of: the made file's checksum (worked out now, and kept as every game
            // file's is), the game's own, the mods.
            std::string note = "engine " + std::to_string(Engine::VERSION) + "\n";
            for (Data::FileInfo &file : Data::List())
            {
                if (!file.own && file.name != name) continue;
                Data::Checksum(file);
                note += std::string(file.own ? "base " : "file ") + file.checksum + "\n";
            }
            for (const Info &mod : on)
            {
                note += "mod " + Sha(mod.path) + " " + mod.file + "\n";
                if (!mod.title.empty()) note += "title " + mod.title + "\n";
                if (!mod.version.empty()) note += "version " + mod.version + "\n";
            }
            if (!Files::Write(NotePath(name), note)) Log("Mods: %s couldn't be written (the game file is made)", NotePath(name).c_str());
            Log("Mods: %s made, %zu warnings", name.c_str(), warnings.size());
            return true;
        }

        std::string Of(const std::string &name, const std::string &checksum, bool brief)
        {
            if (name.empty() || checksum.empty()) return std::string();
            const std::vector<std::string> lines = Lines(ReadAll(NotePath(name), 1u << 16));
            bool same = false;
            std::vector<std::string> mods;
            for (const std::string &line : lines)
            {
                if (line.compare(0, 5, "file ") == 0) same = line.substr(5) == checksum;
                else if (line.compare(0, 4, "mod ") == 0 && line.size() > 4 + 65)
                {
                    const std::string file = OneLine(line.substr(4 + 65), 160);
                    mods.push_back(brief ? file + " " + line.substr(4, 8) : file);
                }
                else if (!brief && !mods.empty() && line.compare(0, 6, "title ") == 0) mods.back() += " (" + OneLine(line.substr(6), 60);
                else if (!brief && !mods.empty() && line.compare(0, 8, "version ") == 0)
                    mods.back() += std::string(mods.back().find(" (") == std::string::npos ? " (" : " ") + OneLine(line.substr(8), 60);
            }
            if (!same) return std::string();
            std::string all;
            for (size_t i = 0; i < mods.size(); ++i)
            {
                std::string one = mods[i];
                if (!brief && one.find(" (") != std::string::npos) one += ")";
                // (A demo's value: the site takes 200 characters.)
                const std::string rest = "; +" + std::to_string(mods.size() - i) + " more";
                if (brief && all.size() + one.size() + 2 + (i + 1 < mods.size() ? rest.size() : 0) > 200)
                {
                    all += all.empty() ? rest.substr(2) : rest;
                    break;
                }
                all += std::string(all.empty() ? "" : "; ") + one;
            }
            return all;
        }
    }
}
