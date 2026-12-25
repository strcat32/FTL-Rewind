#include "Global.h"
#include "Rewind.h"

#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

// Files and folders, on Windows and on Linux: what FTL: Rewind does with its own folder (profiles, demos, the import
// from FTL's folder). Paths use '/', which Windows takes too. FTL's own files go through FTL (FileHelper), not here.
namespace Rewind
{
    namespace Files
    {
        std::vector<Entry> List(const std::string &folder, const std::string &pattern)
        {
            std::vector<Entry> entries;
#ifdef _WIN32
            WIN32_FIND_DATAA found;
            HANDLE search = FindFirstFileA((folder + pattern).c_str(), &found);
            if (search == INVALID_HANDLE_VALUE) return entries;
            do
            {
                Entry e;
                e.name = found.cFileName;
                if (e.name == "." || e.name == "..") continue;
                // (A junction or a link isn't listed: what it points at isn't this folder's.)
                if (found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
                e.folder = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                e.size = (uint64_t)found.nFileSizeHigh << 32 | found.nFileSizeLow;
                e.written = (uint64_t)found.ftLastWriteTime.dwHighDateTime << 32 | found.ftLastWriteTime.dwLowDateTime;
                entries.push_back(e);
            } while (FindNextFileA(search, &found));
            FindClose(search);
#else
            DIR *dir = opendir(folder.c_str());
            if (!dir) return entries;
            while (dirent *d = readdir(dir))
            {
                Entry e;
                e.name = d->d_name;
                if (e.name == "." || e.name == ".." || fnmatch(pattern.c_str(), d->d_name, 0) != 0) continue;
                // (The entry itself, not what a link points at: only files and folders that are this folder's own.
                // A link, a pipe or a device isn't listed: a pipe would block the read, a link leads elsewhere.)
                struct stat st;
                if (lstat((folder + e.name).c_str(), &st) != 0) continue;
                if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode)) continue;
                e.folder = S_ISDIR(st.st_mode);
                e.size = (uint64_t)st.st_size;
                e.written = (uint64_t)st.st_mtim.tv_sec * 1000000000ULL + (uint64_t)st.st_mtim.tv_nsec;
                entries.push_back(e);
            }
            closedir(dir);
#endif
            return entries;
        }

        bool Exists(const std::string &path)
        {
#ifdef _WIN32
            return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
#else
            struct stat st;
            return stat(path.c_str(), &st) == 0;
#endif
        }

        bool IsFolder(const std::string &path)
        {
#ifdef _WIN32
            DWORD attributes = GetFileAttributesA(path.c_str());
            return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
#else
            struct stat st;
            return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
#endif
        }

        uint64_t Written(const std::string &path)
        {
#ifdef _WIN32
            WIN32_FILE_ATTRIBUTE_DATA data;
            if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &data)) return 0;
            return ((uint64_t)data.ftLastWriteTime.dwHighDateTime << 32) | data.ftLastWriteTime.dwLowDateTime;
#else
            struct stat st;
            if (stat(path.c_str(), &st) != 0) return 0;
            return (uint64_t)st.st_mtim.tv_sec * 1000000000ULL + (uint64_t)st.st_mtim.tv_nsec;
#endif
        }

        std::string When(uint64_t written)
        {
            if (written == 0) return "?";
            char text[64];   // (room for any int the compilers can see, though a date needs 17)
#ifdef _WIN32
            FILETIME file = {(DWORD)written, (DWORD)(written >> 32)}, local;
            SYSTEMTIME t;
            if (!FileTimeToLocalFileTime(&file, &local) || !FileTimeToSystemTime(&local, &t)) return "?";
            std::snprintf(text, sizeof(text), "%04d-%02d-%02d %02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
#else
            std::time_t seconds = (std::time_t)(written / 1000000000ULL);
            struct tm t;
            if (!localtime_r(&seconds, &t)) return "?";
            std::snprintf(text, sizeof(text), "%04d-%02d-%02d %02d:%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min);
#endif
            return text;
        }

        bool MakeFolder(const std::string &path)
        {
#ifdef _WIN32
            // Each level in turn (CreateDirectoryA makes one).
            for (size_t at = path.find('/', 3); at != std::string::npos; at = path.find('/', at + 1))
            {
                CreateDirectoryA(path.substr(0, at).c_str(), nullptr);
            }
            CreateDirectoryA(path.c_str(), nullptr);
#else
            for (size_t at = path.find('/', 1); at != std::string::npos; at = path.find('/', at + 1))
            {
                mkdir(path.substr(0, at).c_str(), 0755);
            }
            mkdir(path.c_str(), 0755);
#endif
            return IsFolder(path);
        }

        bool Move(const std::string &from, const std::string &to)
        {
#ifdef _WIN32
            return MoveFileA(from.c_str(), to.c_str()) != 0;
#else
            // (rename would replace what is there: MoveFileA doesn't.)
            if (Exists(to))
            {
                errno = EEXIST;
                return false;
            }
            return std::rename(from.c_str(), to.c_str()) == 0;
#endif
        }

        // (Never a moment without the file: the old one goes as the new one takes its name, or nothing changes.)
        bool Replace(const std::string &from, const std::string &to)
        {
#ifdef _WIN32
            return MoveFileExA(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
            return std::rename(from.c_str(), to.c_str()) == 0;
#endif
        }

        bool CopyNew(const std::string &from, const std::string &to)
        {
#ifdef _WIN32
            return CopyFileA(from.c_str(), to.c_str(), TRUE) != 0;
#else
            // As CopyFileA: not over a file that is there, and the copy keeps the original's time.
            int in = open(from.c_str(), O_RDONLY);
            if (in < 0) return false;
            struct stat st;
            if (fstat(in, &st) != 0)
            {
                close(in);
                return false;
            }
            int out = open(to.c_str(), O_WRONLY | O_CREAT | O_EXCL, st.st_mode & 0777);
            if (out < 0)
            {
                close(in);
                return false;
            }
            char buffer[65536];
            bool ok = true;
            for (ssize_t n; ok && (n = read(in, buffer, sizeof(buffer))) != 0;)
            {
                if (n < 0)
                {
                    ok = errno == EINTR;
                    continue;
                }
                for (ssize_t done = 0; ok && done < n;)
                {
                    ssize_t w = write(out, buffer + done, (size_t)(n - done));
                    if (w < 0 && errno != EINTR) ok = false;
                    else if (w > 0) done += w;
                }
            }
            struct timespec times[2] = {st.st_atim, st.st_mtim};
            futimens(out, times);
            ok = close(out) == 0 && ok;
            close(in);
            if (!ok) std::remove(to.c_str());
            return ok;
#endif
        }

        // Through a new file beside it (<path>.tmp, made here and never one that is there: a link there is removed,
        // not followed), which then takes the name: a link at `path` is replaced, never written through.
        bool Write(const std::string &path, const std::string &bytes)
        {
            const std::string temporary = path + ".tmp";
#ifdef _WIN32
            DeleteFileA(temporary.c_str());
            HANDLE file = CreateFileA(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE) return false;
            bool ok = true;
            for (size_t done = 0; ok && done < bytes.size();)
            {
                DWORD wrote = 0;
                const size_t left = bytes.size() - done;
                ok = WriteFile(file, bytes.data() + done, (DWORD)(left < (1u << 20) ? left : (1u << 20)), &wrote, nullptr) && wrote > 0;
                done += wrote;
            }
            ok = CloseHandle(file) && ok;
            if (ok && MoveFileExA(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
            DeleteFileA(temporary.c_str());
            return false;
#else
            unlink(temporary.c_str());
            int out = open(temporary.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0644);
            if (out < 0) return false;
            bool ok = true;
            for (size_t done = 0; ok && done < bytes.size();)
            {
                ssize_t w = write(out, bytes.data() + done, bytes.size() - done);
                if (w < 0 && errno != EINTR) ok = false;
                else if (w > 0) done += (size_t)w;
            }
            ok = close(out) == 0 && ok;
            if (ok && std::rename(temporary.c_str(), path.c_str()) == 0) return true;
            unlink(temporary.c_str());
            return false;
#endif
        }

        // A folder (with '/') and all in it, for good. A link or a junction in it is removed itself: what it points at
        // is never entered.
        bool RemoveTree(const std::string &folder)
        {
            if (folder.empty()) return false;
#ifdef _WIN32
            WIN32_FIND_DATAA found;
            HANDLE search = FindFirstFileA((folder + "*").c_str(), &found);
            if (search != INVALID_HANDLE_VALUE)
            {
                do
                {
                    const std::string name = found.cFileName;
                    if (name == "." || name == "..") continue;
                    const bool isFolder = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                    const bool link = (found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
                    if (isFolder && !link) RemoveTree(folder + name + "/");
                    else if (isFolder) RemoveDirectoryA((folder + name).c_str());
                    else DeleteFileA((folder + name).c_str());
                } while (FindNextFileA(search, &found));
                FindClose(search);
            }
            return RemoveDirectoryA(folder.substr(0, folder.size() - 1).c_str()) != 0;
#else
            if (DIR *dir = opendir(folder.c_str()))
            {
                std::vector<std::string> names;
                while (dirent *d = readdir(dir)) names.push_back(d->d_name);
                closedir(dir);
                for (const std::string &name : names)
                {
                    if (name == "." || name == "..") continue;
                    struct stat st;
                    if (lstat((folder + name).c_str(), &st) != 0) continue;
                    if (S_ISDIR(st.st_mode)) RemoveTree(folder + name + "/");
                    else unlink((folder + name).c_str());
                }
            }
            return rmdir(folder.substr(0, folder.size() - 1).c_str()) == 0;
#endif
        }

        // A new folder for this game alone, "<name>-<something>", where temporary files go (Linux: the user's runtime
        // folder, else TMPDIR, else /tmp; only its owner gets in). Made here: never a folder that was there. With '/'
        // at the end; empty if it can't be made.
        std::string NewTempFolder(const std::string &name)
        {
#ifdef _WIN32
            char temp[MAX_PATH] = {};
            DWORD n = GetTempPathA(MAX_PATH, temp);
            if (!n || n >= MAX_PATH) return std::string();
            const std::string base = std::string(temp, n) + name + "-" + std::to_string((unsigned long)GetCurrentProcessId());
            for (int i = 1; i < 100; ++i)
            {
                std::string path = i == 1 ? base : base + "-" + std::to_string(i);
                if (CreateDirectoryA(path.c_str(), nullptr))
                {
                    for (char &c : path)
                    {
                        if (c == '\\') c = '/';
                    }
                    return path + "/";
                }
                if (GetLastError() != ERROR_ALREADY_EXISTS) break;
            }
            return std::string();
#else
            for (const char *variable : {"XDG_RUNTIME_DIR", "TMPDIR", ""})
            {
                const char *value = *variable ? std::getenv(variable) : "/tmp";
                if (!value || value[0] != '/') continue;
                std::string path = std::string(value) + "/" + name + "-XXXXXX";
                if (mkdtemp(&path[0])) return path + "/";   // (0700, and new: mkdtemp fails on a name that is there)
            }
            return std::string();
#endif
        }

        unsigned long LastError()
        {
#ifdef _WIN32
            return (unsigned long)GetLastError();
#else
            return (unsigned long)errno;
#endif
        }

        bool IsAbsolute(const std::string &path)
        {
#ifdef _WIN32
            return path.size() > 1 && path[1] == ':';
#else
            return !path.empty() && path[0] == '/';
#endif
        }

        std::string CurrentFolder()
        {
#ifdef _WIN32
            char cwd[MAX_PATH] = {};
            GetCurrentDirectoryA(MAX_PATH, cwd);
            return cwd;
#else
            char cwd[4096] = {};
            return getcwd(cwd, sizeof(cwd)) ? std::string(cwd) : std::string(".");
#endif
        }

        std::string GamesFolder()
        {
#ifdef _WIN32
            char documents[MAX_PATH] = {};
            if (SHGetFolderPathA(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, documents) != S_OK) return std::string();
            return std::string(documents) + "/My Games";
#else
            // (Where Linux's FTL keeps its own folder, FasterThanLight: the XDG data folder.)
            const char *data = std::getenv("XDG_DATA_HOME");
            if (data && data[0] == '/') return data;
            const char *home = std::getenv("HOME");
            if (!home || home[0] != '/') return std::string();
            return std::string(home) + "/.local/share";
#endif
        }

        std::string GameExecutable()
        {
#ifdef _WIN32
            char path[MAX_PATH] = "";
            GetModuleFileNameA(nullptr, path, MAX_PATH);
            return path;
#else
            char path[4096] = "";
            ssize_t n = readlink("/proc/self/exe", path, sizeof(path) - 1);
            return n > 0 ? std::string(path, (size_t)n) : std::string();
#endif
        }

#ifndef _WIN32
        // A program started beside the game, not waited for. (LD_PRELOAD is unset at the start: it doesn't load Rewind.)
        static bool Spawn(const std::vector<std::string> &args)
        {
            std::vector<char *> argv;
            for (const std::string &a : args) argv.push_back(const_cast<char *>(a.c_str()));
            argv.push_back(nullptr);
            pid_t pid;
            return posix_spawnp(&pid, argv[0], nullptr, nullptr, argv.data(), environ) == 0;
        }

        // The current date and time as the freedesktop trash writes it: 2026-11-05T01:02:03, local.
        static std::string TrashDate()
        {
            std::time_t now = std::time(nullptr);
            struct tm t;
            localtime_r(&now, &t);
            char text[32];
            std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%S", &t);
            return text;
        }
#endif

#ifdef _WIN32
        // What a folder (with '/') holds, or a file, in bytes; links and junctions aren't entered.
        static uint64_t TreeSize(const std::string &folder)
        {
            uint64_t bytes = 0;
            if (!folder.empty() && folder.back() != '/')
            {
                WIN32_FILE_ATTRIBUTE_DATA data;
                if (!GetFileAttributesExA(folder.c_str(), GetFileExInfoStandard, &data)) return 0;
                return (uint64_t)data.nFileSizeHigh << 32 | data.nFileSizeLow;
            }
            for (const Entry &e : List(folder)) bytes += e.folder ? TreeSize(folder + e.name + "/") : e.size;
            return bytes;
        }
#endif

#ifndef _WIN32
        // The freedesktop trash that takes a path (the file managers' "Trash"): the data folder's, or, for a path on another drive
        // than that, which a rename doesn't reach, its drive's own, .Trash-<the user's number> in the drive's top folder.
        struct TrashPlace
        {
            std::string folder;   // with '/'; empty: there is none
            std::string was;      // the path as its .trashinfo has it: whole, or in a drive's own from the drive's top folder on
        };
        static TrashPlace TrashOf(std::string path)
        {
            while (path.size() > 1 && path.back() == '/') path.pop_back();
            const size_t slash = path.rfind('/');
            char *real = realpath(slash == std::string::npos ? "." : path.substr(0, slash + 1).c_str(), nullptr);
            if (!real) return {};
            std::string at = real;
            std::free(real);
            const std::string whole = (at == "/" ? at : at + "/") + (slash == std::string::npos ? path : path.substr(slash + 1));
            struct stat here = {}, there = {};
            if (stat(at.c_str(), &here) != 0) return {};
            if (!GamesFolder().empty())
            {
                const std::string home = GamesFolder() + "/Trash/";
                if (MakeFolder(home + "files") && MakeFolder(home + "info") && stat(home.c_str(), &there) == 0 && there.st_dev == here.st_dev) return {home, whole};
            }
            while (at != "/")
            {
                const size_t last = at.rfind('/');
                const std::string up = last ? at.substr(0, last) : "/";
                if (stat(up.c_str(), &there) != 0 || there.st_dev != here.st_dev) break;
                at = up;
            }
            if (at != "/") at += "/";
            const std::string own = at + ".Trash-" + std::to_string((unsigned)getuid()) + "/";
            mkdir(own.c_str(), 0700);
            if (!MakeFolder(own + "files") || !MakeFolder(own + "info")) return {};
            return {own, whole.substr(at.size())};
        }
#endif

        bool HasTrash(const std::string &folder)
        {
#ifdef _WIN32
            std::string path = folder.substr(0, folder.rfind('/') + 1);   // (a file's: its folder)
            for (char &c : path)
            {
                if (c == '/') c = '\\';
            }
            SHQUERYRBINFO info = {};
            info.cbSize = sizeof(info);
            if (SHQueryRecycleBinA(path.c_str(), &info) != S_OK) return false;
            // The drive's Recycle Bin as its Properties set it: switched off ("Remove files immediately when
            // deleted"), or smaller than the folder, it takes nothing, and Windows deletes for good instead.
            // (Explorer keeps that per volume, by the volume's GUID. Never set: its defaults, a bin that keeps.)
            if (path.size() < 2 || path[1] != ':') return true;
            const char root[4] = {path[0], ':', '\\', '\0'};
            char volume[64] = {};
            if (!GetVolumeNameForVolumeMountPointA(root, volume, sizeof(volume))) return true;
            const char *first = std::strchr(volume, '{'), *last = std::strchr(volume, '}');
            if (!first || !last || last < first) return true;
            const std::string key = "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\BitBucket\\Volume\\" +
                                    std::string(first, (size_t)(last - first) + 1);
            DWORD nuke = 0, megabytes = 0, size = sizeof(DWORD);
            if (RegGetValueA(HKEY_CURRENT_USER, key.c_str(), "NukeOnDelete", RRF_RT_REG_DWORD, nullptr, &nuke, &size) == ERROR_SUCCESS && nuke)
                return false;
            size = sizeof(DWORD);
            if (RegGetValueA(HKEY_CURRENT_USER, key.c_str(), "MaxCapacity", RRF_RT_REG_DWORD, nullptr, &megabytes, &size) != ERROR_SUCCESS)
                return true;
            return TreeSize(folder) < (uint64_t)megabytes * 1024 * 1024;
#else
            return !TrashOf(folder).folder.empty();
#endif
        }

        bool Trash(const std::string &folder)
        {
            if (!Exists(folder)) return true;
            std::string path = folder;
            if (path.back() == '/') path.pop_back();
#ifdef _WIN32
            for (char &c : path)
            {
                if (c == '/') c = '\\';
            }
            // (The whole path: SHFileOperation deletes one that isn't for good, whatever FOF_ALLOWUNDO says.)
            char full[4 * MAX_PATH] = {};
            const DWORD length = GetFullPathNameA(path.c_str(), sizeof(full), full, nullptr);
            if (length == 0 || length >= sizeof(full)) return false;
            std::string from = std::string(full) + std::string(1, '\0');   // (SHFileOperation's list: double NUL at the end)
            SHFILEOPSTRUCTA op = {};
            op.wFunc = FO_DELETE;
            op.pFrom = from.c_str();
            // (FOF_WANTNUKEWARNING: should Windows still find no room in the Recycle Bin, it asks before it deletes
            // for good, whatever FOF_NOCONFIRMATION says. HasTrash is asked first, and the question says so.)
            op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | FOF_WANTNUKEWARNING;
            return SHFileOperationA(&op) == 0 && !op.fAnyOperationsAborted;
#else
            // It is moved into the trash's files/, and a .trashinfo beside it in its info/ saying where it was and when. A
            // name taken there gets a number.
            const TrashPlace place = TrashOf(path);
            const std::string &trash = place.folder;
            if (trash.empty())
            {
                // (None on its drive: for good, as Windows does it. HasTrash is asked first, and the question says so.)
                struct stat st = {};
                if (lstat(path.c_str(), &st) != 0) return false;
                return S_ISDIR(st.st_mode) ? RemoveTree(path + "/") : std::remove(path.c_str()) == 0;
            }
            std::string name = path.substr(path.rfind('/') + 1), unique = name;
            for (int n = 2; Exists(trash + "files/" + unique) || Exists(trash + "info/" + unique + ".trashinfo"); ++n)
            {
                unique = name + "." + std::to_string(n);
            }
            std::string info = trash + "info/" + unique + ".trashinfo";
            FILE *f = std::fopen(info.c_str(), "w");
            if (!f) return false;
            std::string encoded;
            for (unsigned char c : place.was)
            {
                char hex[4];
                if (std::isalnum(c) || std::strchr("/-_.~", c)) encoded += (char)c;
                else
                {
                    std::snprintf(hex, sizeof(hex), "%%%02X", c);
                    encoded += hex;
                }
            }
            std::fprintf(f, "[Trash Info]\nPath=%s\nDeletionDate=%s\n", encoded.c_str(), TrashDate().c_str());
            std::fclose(f);
            if (std::rename(path.c_str(), (trash + "files/" + unique).c_str()) == 0) return true;
            std::remove(info.c_str());
            return false;
#endif
        }

        void Explore(std::string path)
        {
#ifdef _WIN32
            for (char &c : path)
            {
                if (c == '/') c = '\\';
            }
            ShellExecuteA(nullptr, "explore", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
            Spawn({"xdg-open", path});
#endif
        }

        bool WebLink(const std::string &link)
        {
            const bool web = link.compare(0, 8, "https://") == 0 || link.compare(0, 7, "http://") == 0;
            if (!web || link.size() < 12 || link.size() > 400) return false;
            for (const char c : link)
            {
                if (c <= ' ' || c >= 0x7F || std::strchr("\"'<>^`{|}" "\\", c)) return false;
            }
            return true;
        }

        bool OpenLink(const std::string &link)
        {
            if (!WebLink(link)) return false;
#ifdef _WIN32
            return (INT_PTR)ShellExecuteA(nullptr, "open", link.c_str(), nullptr, nullptr, SW_SHOWNORMAL) > 32;
#else
            return Spawn({"xdg-open", link});
#endif
        }

        void ShowFile(const std::string &file)
        {
#ifdef _WIN32
            // (Explorer takes a whole path only, with '\\'.)
            char full[4 * MAX_PATH] = {};
            const DWORD n = GetFullPathNameA(file.c_str(), sizeof(full), full, nullptr);
            if (n == 0 || n >= sizeof(full)) return;
            ShellExecuteA(nullptr, "open", "explorer.exe", ("/select,\"" + std::string(full) + "\"").c_str(), nullptr, SW_SHOWNORMAL);
#else
            Explore(file.substr(0, file.rfind('/') + 1));   // (no one way to mark a file in every desktop's)
#endif
        }

        bool StartGameAgain()
        {
#ifdef _WIN32
            char exe[MAX_PATH] = {}, cwd[MAX_PATH] = {};
            GetModuleFileNameA(nullptr, exe, MAX_PATH);
            GetCurrentDirectoryA(MAX_PATH, cwd);
            std::string command = GetCommandLineA();
            STARTUPINFOA startup = {};
            startup.cb = sizeof(startup);
            PROCESS_INFORMATION process = {};
            if (!CreateProcessA(exe, &command[0], nullptr, nullptr, FALSE, 0, nullptr, cwd, &startup, &process)) return false;
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            return true;
#else
            // Through the launch script beside the game (FTLRewind), which preloads Rewind again, with the game's
            // own arguments.
            std::vector<std::string> args = {CurrentFolder() + "/FTLRewind"};
            FILE *f = std::fopen("/proc/self/cmdline", "rb");
            if (f)
            {
                std::string all;
                char buffer[4096];
                for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0;) all.append(buffer, n);
                std::fclose(f);
                size_t at = all.find('\0');   // (the first is the game's own path)
                while (at != std::string::npos && at + 1 < all.size())
                {
                    size_t end = all.find('\0', at + 1);
                    args.push_back(all.substr(at + 1, end == std::string::npos ? std::string::npos : end - at - 1));
                    at = end;
                }
            }
            return Spawn(args);
#endif
        }
    }
}
