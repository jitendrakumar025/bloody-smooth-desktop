// Files and folders for the Blood code: opening, reading, writing, and going through a folder, on any thread. What it is
// good for is decided in `disk.blood`, `zip.blood` and `find.blood`. Times are those of this computer, not UTC.
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

// Paths may be longer than old programs can take. The caller frees it.
static wchar_t *long_path(const uint8_t *s, size_t n, const wchar_t *end) {
    size_t room = n + wcslen(end) + 12, at = 0;
    wchar_t *u = malloc(room * sizeof *u), *o = malloc(room * sizeof *o);
    if (u && o && n < 32000) {
        int k = n ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, (int)n) : 0;
        const wchar_t *from = u;
        u[k] = 0;
        if (!wcsncmp(u, L"\\\\?\\", 4)) o[0] = 0;
        else if (!wcsncmp(u, L"\\\\", 2)) { wcscpy(o, L"\\\\?\\UNC\\"); from = u + 2; }
        else wcscpy(o, L"\\\\?\\");
        wcscat(o, from);
        at = wcslen(o);
        if (*end) { if (at && o[at - 1] == L'\\' && *end == L'\\') at--; wcscpy(o + at, end); }
        free(u);
        return o;
    }
    free(u); free(o);
    return NULL;
}
static uint64_t whole(FILETIME t) { return (uint64_t)t.dwHighDateTime << 32 | t.dwLowDateTime; }
static uint64_t here(FILETIME utc) { FILETIME l; return FileTimeToLocalFileTime(&utc, &l) ? whole(l) : 0; }

// ---- One file ----

enum { READ, READ_BUSY, MAKE };     // as in disk.blood

// To read a file that nobody writes to, to read one in any case, or to make a new one. Returns 0 when that is not possible.
uint64_t sb_disk_open(const uint8_t *path, size_t n, uint32_t how) {
    wchar_t *p = long_path(path, n, L"");
    HANDLE f = !p ? INVALID_HANDLE_VALUE
        : how == MAKE ? CreateFileW(p, GENERIC_WRITE | DELETE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL)
        : CreateFileW(p, GENERIC_READ, how == READ ? FILE_SHARE_READ : FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    free(p);
    return f == INVALID_HANDLE_VALUE ? 0 : (uint64_t)(uintptr_t)f;
}
static HANDLE file(uint64_t f) { return (HANDLE)(uintptr_t)f; }

uint64_t sb_disk_size(uint64_t f) { LARGE_INTEGER n; return GetFileSizeEx(file(f), &n) ? (uint64_t)n.QuadPart : 0; }

// Reads from a place in the file until there is no more room or no more file. Returns how much that was, or -1.
int64_t sb_disk_read(uint64_t f, uint64_t at, uint8_t *to, size_t n) {
    size_t all = 0;
    while (all < n) {
        OVERLAPPED o = { .Offset = (DWORD)(at + all), .OffsetHigh = (DWORD)((at + all) >> 32) };
        DWORD got = 0;
        if (!ReadFile(file(f), to + all, (DWORD)min(n - all, 1u << 20), &got, &o)) { if (GetLastError() == ERROR_HANDLE_EOF) break; return -1; }
        if (!got) break;
        all += got;
    }
    return (int64_t)all;
}
uint32_t sb_disk_write(uint64_t f, uint64_t at, const uint8_t *from, size_t n) {
    while (n) {
        OVERLAPPED o = { .Offset = (DWORD)at, .OffsetHigh = (DWORD)(at >> 32) };
        DWORD got = 0;
        if (!WriteFile(file(f), from, (DWORD)min(n, 1u << 20), &got, &o) || !got) return 0;
        from += got; at += got; n -= got;
    }
    return 1;
}
// Closes a file. A new one gets this time, unless it is 0, or goes again when it is not to be kept.
void sb_disk_close(uint64_t f, uint32_t keep, uint64_t time) {
    FILETIME local = { (DWORD)time, (DWORD)(time >> 32) }, utc;
    if (time && LocalFileTimeToFileTime(&local, &utc)) SetFileTime(file(f), NULL, NULL, &utc);
    if (!keep) { FILE_DISPOSITION_INFO gone = { TRUE }; SetFileInformationByHandle(file(f), FileDispositionInfo, &gone, sizeof gone); }
    CloseHandle(file(f));
}

// Its attributes, its size, when it was written, and the same in UTC. Returns 0 when there is no such thing.
uint32_t sb_disk_about(const uint8_t *path, size_t n, uint64_t *out, size_t cap) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    wchar_t *p = long_path(path, n, L"");
    bool ok = p && cap >= 4 && GetFileAttributesExW(p, GetFileExInfoStandard, &a);
    free(p);
    if (!ok) return 0;
    out[0] = a.dwFileAttributes; out[1] = (uint64_t)a.nFileSizeHigh << 32 | a.nFileSizeLow; out[2] = here(a.ftLastWriteTime); out[3] = whole(a.ftLastWriteTime);
    return 1;
}
// The whole path of a folder that somebody typed, such as "C:\\a\\..\\b".
uint64_t sb_disk_whole(const uint8_t *path, size_t n, uint8_t *out, size_t cap) {
    wchar_t *u = calloc(n + 2, sizeof *u), *o = malloc(32768 * sizeof *o);
    uint64_t k = 0;
    if (u && o && n) {
        int m = MultiByteToWideChar(CP_UTF8, 0, (const char *)path, (int)n, u, (int)n);
        // With this at its end, no name of a folder is taken for a device.
        if (m && u[m - 1] != L'\\') u[m] = L'\\';
        DWORD l = GetFullPathNameW(u, 32768, o, NULL);
        if (l && l < 32768) k = (uint64_t)WideCharToMultiByte(CP_UTF8, 0, o, (int)l, (char *)out, (int)cap, NULL, NULL);
    }
    free(u); free(o);
    return k;
}
uint32_t sb_disk_make(const uint8_t *path, size_t n) { wchar_t *p = long_path(path, n, L""); bool ok = p && CreateDirectoryW(p, NULL); free(p); return ok; }
// Deletes a file (0) or an empty folder (1).
uint32_t sb_disk_delete(const uint8_t *path, size_t n, uint32_t dir) { wchar_t *p = long_path(path, n, L""); bool ok = p && (dir ? RemoveDirectoryW(p) : DeleteFileW(p)); free(p); return ok; }

// The mark of a file from the internet, which is a small text beside it.
uint64_t sb_disk_mark(const uint8_t *path, size_t n, uint8_t *out, size_t cap) {
    wchar_t *p = long_path(path, n, L":Zone.Identifier");
    DWORD got = 0;
    HANDLE f = p ? CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL) : INVALID_HANDLE_VALUE;
    free(p);
    if (f == INVALID_HANDLE_VALUE) return 0;
    if (!ReadFile(f, out, (DWORD)cap, &got, NULL)) got = 0;
    CloseHandle(f);
    return got;
}
void sb_disk_set_mark(const uint8_t *path, size_t n, const uint8_t *s, size_t k) {
    wchar_t *p = long_path(path, n, L":Zone.Identifier");
    DWORD got;
    HANDLE f = p ? CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL) : INVALID_HANDLE_VALUE;
    free(p);
    if (f != INVALID_HANDLE_VALUE) { WriteFile(f, s, (DWORD)k, &got, NULL); CloseHandle(f); }
}

// ---- What is in a folder ----

// Whether files are listed that Windows hides (1), and also those that it protects (2).
static volatile LONG unhidden;
void sb_unhide(uint32_t which) { unhidden = (LONG)which; }
uint32_t sb_unhidden(void) { return (uint32_t)unhidden; }

// Why this thread could not go into a folder the last time.
static _Thread_local DWORD trouble;
DWORD disk_trouble(void) { return trouble; }

typedef struct { HANDLE h; bool more; WIN32_FIND_DATAW f; } Walk;
enum { HEAD = 28 };                 // what stands before each name, as `disk.blood` reads it

static void step(Walk *w) {
    do w->more = FindNextFileW(w->h, &w->f);
    while (w->more && w->f.cFileName[0] == L'.' && (!w->f.cFileName[1] || (w->f.cFileName[1] == L'.' && !w->f.cFileName[2])));
}
// Begins with a folder. Returns 0 when it cannot be read.
uint64_t sb_disk_enter(const uint8_t *path, size_t n) {
    wchar_t *p = long_path(path, n, L"\\*");
    Walk *w = p ? malloc(sizeof *w) : NULL;
    if (w && (w->h = FindFirstFileExW(p, FindExInfoBasic, &w->f, FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH)) == INVALID_HANDLE_VALUE) { trouble = GetLastError(); free(w); w = NULL; }
    free(p);
    if (!w) return 0;
    w->more = true;
    if (w->f.cFileName[0] == L'.' && (!w->f.cFileName[1] || (w->f.cFileName[1] == L'.' && !w->f.cFileName[2]))) step(w);
    return (uint64_t)(uintptr_t)w;
}
// Writes the next ones: attributes, kind of link, size, time, length of the name, and the name. Returns 0 after the last one.
uint64_t sb_disk_next(uint64_t walk, uint8_t *out, size_t cap) {
    Walk *w = (Walk *)(uintptr_t)walk;
    size_t at = 0;
    while (w->more && at + HEAD + MAX_PATH * 3 <= cap) {
        uint32_t a = w->f.dwFileAttributes, tag = a & FILE_ATTRIBUTE_REPARSE_POINT ? w->f.dwReserved0 : 0;
        uint64_t size = (uint64_t)w->f.nFileSizeHigh << 32 | w->f.nFileSizeLow, time = here(w->f.ftLastWriteTime);
        uint32_t k = (uint32_t)WideCharToMultiByte(CP_UTF8, 0, w->f.cFileName, (int)wcslen(w->f.cFileName), (char *)out + at + HEAD, MAX_PATH * 3, NULL, NULL);
        memcpy(out + at, &a, 4); memcpy(out + at + 4, &tag, 4); memcpy(out + at + 8, &size, 8); memcpy(out + at + 16, &time, 8); memcpy(out + at + 24, &k, 4);
        at += HEAD + k;
        step(w);
    }
    return at;
}
void sb_disk_leave(uint64_t walk) { Walk *w = (Walk *)(uintptr_t)walk; FindClose(w->h); free(w); }

// ---- Beside them ----

uint64_t sb_disk_now(void) { SYSTEMTIME s; FILETIME f; GetLocalTime(&s); return SystemTimeToFileTime(&s, &f) ? whole(f) : 0; }
uint64_t sb_disk_here(uint64_t utc) { return here((FILETIME){ (DWORD)utc, (DWORD)(utc >> 32) }); }
// Whether a drive is a folder on another computer.
uint32_t sb_disk_far(uint32_t letter) { return GetDriveTypeW((wchar_t[]){ (wchar_t)letter, L':', L'\\', 0 }) == DRIVE_REMOTE; }
// The folder for files that are only needed for a while, and a number that no other call and no other program gets now.
uint64_t sb_disk_temp(uint8_t *out, size_t cap) {
    wchar_t p[MAX_PATH + 2];
    DWORD k = GetTempPathW(MAX_PATH, p);
    return k && k <= MAX_PATH ? (uint64_t)WideCharToMultiByte(CP_UTF8, 0, p, (int)k, (char *)out, (int)cap, NULL, NULL) : 0;
}
uint64_t sb_disk_number(void) { static volatile LONG n; return (uint64_t)GetCurrentProcessId() << 32 | (uint32_t)InterlockedIncrement(&n); }
