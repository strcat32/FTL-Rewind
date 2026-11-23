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
                struct stat st;
                if (stat((folder + e.name).c_str(), &st) != 0) continue;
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

        bool HasTrash(const std::string &folder)
        {
#ifdef _WIN32
            std::string path = folder;
            for (char &c : path)
            {
                if (c == '/') c = '\\';
            }
            SHQUERYRBINFO info = {};
            info.cbSize = sizeof(info);
            return SHQueryRecycleBinA(path.c_str(), &info) == S_OK;
#else
            return !GamesFolder().empty();
#endif
        }

        bool Trash(const std::string &folder)
        {
            if (!Exists(folder)) return true;
            std::string path = folder.substr(0, folder.size() - 1);
#ifdef _WIN32
            for (char &c : path)
            {
                if (c == '/') c = '\\';
            }
            std::string from = path + std::string(1, '\0');   // (SHFileOperation's list: double NUL at the end)
            SHFILEOPSTRUCTA op = {};
            op.wFunc = FO_DELETE;
            op.pFrom = from.c_str();
            op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
            return SHFileOperationA(&op) == 0 && !op.fAnyOperationsAborted;
#else
            // The freedesktop trash in the data folder (the file managers' "Trash"): the folder moved into
            // Trash/files/, and a .trashinfo beside it in Trash/info/ saying where it was and when. A name taken there
            // gets a number.
            std::string trash = GamesFolder() + "/Trash/";
            if (GamesFolder().empty() || !MakeFolder(trash + "files") || !MakeFolder(trash + "info")) return false;
            std::string name = path.substr(path.rfind('/') + 1), unique = name;
            for (int n = 2; Exists(trash + "files/" + unique) || Exists(trash + "info/" + unique + ".trashinfo"); ++n)
            {
                unique = name + "." + std::to_string(n);
            }
            std::string info = trash + "info/" + unique + ".trashinfo";
            FILE *f = std::fopen(info.c_str(), "w");
            if (!f) return false;
            std::string encoded;
            for (unsigned char c : path)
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
