/*
 * bps-patch.exe: applies a BPS patch to a file, in place. FTL: Rewind's installer (install.cmd) downgrades its copy of
 * FTLGame.exe with it, using the patches of the Hyperspace team's FTL-Version-Rollback.
 *
 *   bps-patch <file> <patch.bps>
 *
 * The file is replaced only when the patch fits: the file must be the patch's source (its size and CRC-32), the result
 * its target, and the patch itself whole (its own CRC-32). Otherwise the file stays as it was, and the exit code is 1.
 *
 * BPS (by byuu, public domain): "BPS1", the source's, the target's and the metadata's sizes, the metadata, then
 * actions until 12 bytes before the end, then the CRC-32s of the source, the target and the patch (all but its last 4
 * bytes). An action is a number: its lowest 2 bits the kind, the rest the length less one.
 *   0 SourceRead: the source's bytes at the target's position.
 *   1 TargetRead: the patch's next bytes.
 *   2 SourceCopy: bytes from a position in the source, moved by a signed number first.
 *   3 TargetCopy: bytes from a position in the target written so far (overlapping: byte by byte), moved likewise.
 * Numbers are variable-length: 7 bits a byte, the top bit set on the last byte, and each further byte adds one more
 * of its place (so that every number has one spelling).
 *
 * Built by tools/build.sh with the build container's MinGW compiler; kernel32 and shell32 only, no C runtime.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <windows.h>
#include <shellapi.h>

#define LIMIT (1024u * 1024u * 1024u) /* (any file larger is no FTLGame.exe) */

static HANDLE g_err;

static void Say(const char *text)
{
    DWORD length = 0, written = 0;
    while (text[length]) ++length;
    WriteFile(g_err, text, length, &written, NULL);
}

static void SayNumber(unsigned long long n)
{
    char digits[24];
    int i = (int)sizeof(digits) - 1;
    digits[i] = 0;
    do
    {
        digits[--i] = (char)('0' + n % 10);
        n /= 10;
    } while (n && i > 0);
    Say(digits + i);
}

static unsigned int g_crcTable[256];

static void CrcInit(void)
{
    for (unsigned int i = 0; i < 256; ++i)
    {
        unsigned int c = i;
        for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        g_crcTable[i] = c;
    }
}

static unsigned int Crc(const unsigned char *data, unsigned int size)
{
    unsigned int c = 0xFFFFFFFFu;
    for (unsigned int i = 0; i < size; ++i) c = g_crcTable[(c ^ data[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

static unsigned char *ReadAll(const wchar_t *path, unsigned int *size)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER length;
    unsigned char *data = NULL;
    if (GetFileSizeEx(file, &length) && length.QuadPart < LIMIT)
    {
        *size = (unsigned int)length.QuadPart;
        data = (unsigned char *)HeapAlloc(GetProcessHeap(), 0, *size ? *size : 1);
        unsigned int done = 0;
        while (data && done < *size)
        {
            DWORD got = 0;
            if (!ReadFile(file, data + done, *size - done, &got, NULL) || got == 0)
            {
                HeapFree(GetProcessHeap(), 0, data);
                data = NULL;
                break;
            }
            done += got;
        }
    }
    CloseHandle(file);
    return data;
}

static int WriteAll(const wchar_t *path, const unsigned char *data, unsigned int size)
{
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return 0;
    unsigned int done = 0;
    while (done < size)
    {
        DWORD wrote = 0;
        if (!WriteFile(file, data + done, size - done, &wrote, NULL) || wrote == 0) break;
        done += wrote;
    }
    int ok = done == size;
    if (!CloseHandle(file)) ok = 0;
    return ok;
}

/* The patch's reading position; every read checks it against the actions' end. */
static const unsigned char *g_patch;
static unsigned int g_at, g_end;
static int g_bad;

static unsigned long long Number(void)
{
    unsigned long long n = 0, place = 1;
    for (;;)
    {
        if (g_at >= g_end || place > (1ull << 56))
        {
            g_bad = 1;
            return 0;
        }
        unsigned char x = g_patch[g_at++];
        n += (unsigned long long)(x & 0x7F) * place;
        if (x & 0x80) return n;
        place <<= 7;
        n += place;
    }
}

static unsigned int Le32(const unsigned char *p)
{
    return (unsigned int)p[0] | (unsigned int)p[1] << 8 | (unsigned int)p[2] << 16 | (unsigned int)p[3] << 24;
}

/* Moves a copy's position by the signed number that comes next; 0 when it would leave [0, limit]. */
static int Move(unsigned long long *position, unsigned long long limit)
{
    unsigned long long data = Number();
    unsigned long long by = data >> 1;
    if (g_bad) return 0;
    if (data & 1)
    {
        if (by > *position) return 0;
        *position -= by;
    }
    else
    {
        if (by > limit - *position) return 0;
        *position += by;
    }
    return 1;
}

static int Patch(const wchar_t *path, const wchar_t *patchPath)
{
    unsigned int sourceSize = 0, patchSize = 0;
    unsigned char *source = ReadAll(path, &sourceSize);
    if (!source)
    {
        Say("bps-patch: the file can't be read\r\n");
        return 1;
    }
    unsigned char *patch = ReadAll(patchPath, &patchSize);
    if (!patch)
    {
        Say("bps-patch: the patch can't be read\r\n");
        return 1;
    }
    if (patchSize < 4 + 3 + 12 || patch[0] != 'B' || patch[1] != 'P' || patch[2] != 'S' || patch[3] != '1')
    {
        Say("bps-patch: the patch is not a BPS patch\r\n");
        return 1;
    }
    if (Crc(patch, patchSize - 4) != Le32(patch + patchSize - 4))
    {
        Say("bps-patch: the patch is damaged (its checksum is wrong)\r\n");
        return 1;
    }
    if (Crc(source, sourceSize) != Le32(patch + patchSize - 12))
    {
        Say("bps-patch: the file is not the one this patch is for\r\n");
        return 1;
    }
    g_patch = patch;
    g_at = 4;
    g_end = patchSize - 12;
    unsigned long long wantSource = Number(), wantTarget = Number(), metadata = Number();
    if (g_bad || wantSource != sourceSize || wantTarget >= LIMIT || metadata > g_end - g_at)
    {
        Say("bps-patch: the file is not the one this patch is for\r\n");
        return 1;
    }
    g_at += (unsigned int)metadata;
    unsigned int targetSize = (unsigned int)wantTarget;
    unsigned char *target = (unsigned char *)HeapAlloc(GetProcessHeap(), 0, targetSize ? targetSize : 1);
    if (!target)
    {
        Say("bps-patch: not enough memory\r\n");
        return 1;
    }
    unsigned long long out = 0, sourceAt = 0, targetAt = 0;
    while (g_at < g_end && !g_bad)
    {
        unsigned long long action = Number();
        if (g_bad) break;
        unsigned long long length = (action >> 2) + 1;
        if (length > targetSize - out)
        {
            g_bad = 1;
            break;
        }
        switch ((int)(action & 3))
        {
        case 0: /* SourceRead */
            if (out + length > sourceSize)
            {
                g_bad = 1;
                break;
            }
            for (unsigned long long i = 0; i < length; ++i) target[out + i] = source[out + i];
            break;
        case 1: /* TargetRead */
            if (length > g_end - g_at)
            {
                g_bad = 1;
                break;
            }
            for (unsigned long long i = 0; i < length; ++i) target[out + i] = patch[g_at++];
            break;
        case 2: /* SourceCopy */
            if (!Move(&sourceAt, sourceSize) || length > sourceSize - sourceAt)
            {
                g_bad = 1;
                break;
            }
            for (unsigned long long i = 0; i < length; ++i) target[out + i] = source[sourceAt++];
            break;
        default: /* TargetCopy */
            if (!Move(&targetAt, out) || targetAt >= out)
            {
                g_bad = 1;
                break;
            }
            for (unsigned long long i = 0; i < length; ++i) target[out + i] = target[targetAt++];
            break;
        }
        out += length;
    }
    if (g_bad || out != targetSize)
    {
        Say("bps-patch: the patch is damaged (its actions don't fit)\r\n");
        return 1;
    }
    if (Crc(target, targetSize) != Le32(patch + patchSize - 8))
    {
        Say("bps-patch: the result is not the patch's target (its checksum is wrong)\r\n");
        return 1;
    }

    /* The result beside the file first, then in its place. */
    wchar_t staged[MAX_PATH + 16];
    unsigned int n = 0;
    while (path[n] && n < MAX_PATH) staged[n] = path[n], ++n;
    if (path[n])
    {
        Say("bps-patch: the file's path is too long\r\n");
        return 1;
    }
    const wchar_t *suffix = L".bps-new";
    for (unsigned int i = 0; suffix[i]; ++i) staged[n++] = suffix[i];
    staged[n] = 0;
    if (!WriteAll(staged, target, targetSize))
    {
        DeleteFileW(staged);
        Say("bps-patch: the result can't be written\r\n");
        return 1;
    }
    if (!MoveFileExW(staged, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        DeleteFileW(staged);
        Say("bps-patch: the file can't be replaced (is the game running?)\r\n");
        return 1;
    }
    Say("bps-patch: patched, ");
    SayNumber(sourceSize);
    Say(" bytes to ");
    SayNumber(targetSize);
    Say("\r\n");
    return 0;
}

void __stdcall Start(void)
{
    g_err = GetStdHandle(STD_ERROR_HANDLE);
    CrcInit();
    int count = 0;
    wchar_t **args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!args || count != 3)
    {
        Say("usage: bps-patch <file> <patch.bps>\r\n");
        ExitProcess(2);
    }
    ExitProcess((UINT)Patch(args[1], args[2]));
}
