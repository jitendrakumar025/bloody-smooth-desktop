// A one-pass folder listing, load figures, the clock, and starting programs.
#include <windows.h>
#include <shellapi.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

const wchar_t *words_wide(const char *key), *words_locale(void);
static int widen(const uint8_t *s, size_t n, wchar_t *out, int cap) {
    int k = n ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, out, cap - 1) : 0;
    out[k] = 0;
    return k;
}

static uint64_t ft(FILETIME f) { return ((uint64_t)f.dwHighDateTime << 32) | f.dwLowDateTime; }

// Processor load since the last call and memory in use, both in percent: cpu | mem << 8.
uint32_t sb_load(void) {
    static uint64_t idle0, all0;
    FILETIME i, k, u;
    GetSystemTimes(&i, &k, &u);
    uint64_t idle = ft(i), all = ft(k) + ft(u), di = idle - idle0, da = all - all0;
    uint32_t cpu = all0 && da ? (uint32_t)((da - di) * 100 / da) : 0;
    idle0 = idle; all0 = all;
    MEMORYSTATUSEX m = { .dwLength = sizeof m };
    GlobalMemoryStatusEx(&m);
    return cpu | m.dwMemoryLoad << 8;
}

// "14:05" and the date as Windows writes it, separated by a newline. how: 0 as set in Windows, 1 with 24 hours, 2 with 12.
uint64_t sb_clock(uint32_t how, uint8_t *out, size_t cap) {
    wchar_t t[32], d[64], b[100];
    if (!GetTimeFormatEx(how == 2 ? L"en-US" : NULL, how ? 0 : TIME_NOSECONDS, NULL, how == 1 ? L"HH:mm" : how ? L"h:mm tt" : NULL, t, 32)) return 0;
    if (!GetDateFormatEx(words_locale(), 0, NULL, words_wide("ddd d@clock"), d, 64, NULL)) return 0;
    int n = swprintf(b, 100, L"%ls\n%ls", t, d);
    return (uint64_t)WideCharToMultiByte(CP_UTF8, 0, b, n, (char *)out, (int)cap, NULL, NULL);
}

// Writes one line for a list of files at `at`: D or F, size in bytes, a number that orders by date, the date to show, and
// the name, split by tabs. Returns where the next line goes. When that is more than cap, nothing was written.
size_t list_line(uint8_t *out, size_t at, size_t cap, bool dir, uint64_t size, FILETIME local, const wchar_t *name) {
    static const char *months[] = { /* word */ "Jan@short", /* word */ "Feb@short", /* word */ "Mar@short", /* word */ "Apr@short", /* word */ "May@short", /* word */ "Jun@short", /* word */ "Jul@short", /* word */ "Aug@short", /* word */ "Sep@short", /* word */ "Oct@short", /* word */ "Nov@short", /* word */ "Dec@short" };
    size_t n = wcslen(name);
    if (at + n * 3 + 150 > cap) return at + n * 3 + 150;
    SYSTEMTIME now, s;
    FILETIME fnow;
    GetLocalTime(&now);
    SystemTimeToFileTime(&now, &fnow);
    if (!FileTimeToSystemTime(&local, &s)) FileTimeToSystemTime(&(FILETIME){ 0 }, &s);
    uint64_t today = ft(fnow) / 864000000000ull, d = ft(local) / 864000000000ull;
    char date[90];
    if (d == today || d + 1 == today) snprintf(date, sizeof date, "\016%s\017, %02d:%02d", d == today ? "Today" : "Yesterday", s.wHour, s.wMinute);
    else snprintf(date, sizeof date, "\016{0} {1} {2}\020%d\020\016%s\017\020%d\017, %02d:%02d", s.wDay, months[(s.wMonth + 11) % 12], s.wYear, s.wHour, s.wMinute);
    at += (size_t)snprintf((char *)out + at, cap - at, "%c\t%llu\t%llu\t%s\t", dir ? 'D' : 'F', (unsigned long long)size, (unsigned long long)ft(local), date);
    if (n) at += (size_t)WideCharToMultiByte(CP_UTF8, 0, name, (int)n, (char *)out + at, (int)(cap - at), NULL, NULL);
    out[at++] = '\n';
    return at;
}

uint64_t zip_list(const wchar_t *path, uint8_t *out, size_t cap);

// Whether files are listed that Windows hides (1), and also those that it protects (2).
static uint32_t unhidden;
void sb_unhide(uint32_t which) { unhidden = which; }
bool list_shows(DWORD attributes) {
    return !(attributes & FILE_ATTRIBUTE_HIDDEN) || ((unhidden & 1) && (!(attributes & FILE_ATTRIBUTE_SYSTEM) || (unhidden & 2)));
}

// The day it is, counted from 1601, the first of this month, the first of the last month, and the first of this year.
void sb_days(int32_t *out, size_t n) {
    SYSTEMTIME s;
    GetLocalTime(&s);
    for (size_t i = 0; i < n && i < 4; i++) {
        SYSTEMTIME d = { .wYear = s.wYear, .wMonth = s.wMonth, .wDay = i ? 1 : s.wDay };
        FILETIME f;
        if (i == 2) { if (d.wMonth == 1) { d.wMonth = 12; d.wYear--; } else d.wMonth--; }
        if (i == 3) d.wMonth = 1;
        out[i] = SystemTimeToFileTime(&d, &f) ? (int32_t)(ft(f) / 864000000000ull) : 0;
    }
}

// Lists a folder in one pass. Returns the bytes the whole list needs, or 0 if the folder cannot be read. If that is more than cap, the list is
// not complete and the caller asks again with more room.
uint64_t list_folder(const wchar_t *dir, uint8_t *out, size_t cap) {
    wchar_t p[1032];
    size_t k = wcslen(dir);
    if (k > 1024) return 0;
    wcscpy(p, dir);
    wcscpy(p + k, k && p[k - 1] == L'\\' ? L"*" : L"\\*");
    WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileExW(p, FindExInfoBasic, &f, FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return 0;
    size_t at = 0;
    out[at++] = '\n'; // so that an empty folder differs from one that cannot be read
    do {
        if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..") || !list_shows(f.dwFileAttributes)) continue;
        FILETIME l;
        size_t line = at;
        FileTimeToLocalFileTime(&f.ftLastWriteTime, &l);
        at = list_line(out, at, cap, f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY, ((uint64_t)f.nFileSizeHigh << 32) | f.nFileSizeLow, l, f.cFileName);
        // A small letter for what is hidden.
        if ((f.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) && at <= cap) out[line] |= 32;
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return at;
}
// The same for a path as text, which can also lead into a ZIP archive.
uint64_t sb_list(const uint8_t *path, size_t n, uint8_t *out, size_t cap) {
    wchar_t p[1024];
    if (n > 1000) return 0;
    widen(path, n, p, 1000);
    uint64_t all = list_folder(p, out, cap);
    return all ? all : zip_list(p, out, cap);
}

// Opens a file with the program Windows has for it.
void sb_open(const uint8_t *path, size_t n) {
    wchar_t p[1024];
    if (n > 1000) return;
    widen(path, n, p, 1024);
    // A test only wants to know what would be opened.
    wchar_t test[MAX_PATH];
    if (GetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_OPEN", test, MAX_PATH)) {
        FILE *f = _wfopen(test, L"ab");
        if (f) { fwrite(path, 1, n, f); fwrite("\r\n", 1, 2, f); fclose(f); }
        return;
    }
    ShellExecuteW(NULL, L"open", p, NULL, NULL, SW_SHOWNORMAL);
}

// Starts this program again as a folder window.
static void window_on(const wchar_t *dir) {
    wchar_t me[MAX_PATH], cmd[MAX_PATH + 1100];
    size_t k = wcslen(dir);
    GetModuleFileNameW(NULL, me, MAX_PATH);
    // A backslash at the end would take the quote behind it away.
    swprintf(cmd, MAX_PATH + 1100, L"\"%ls\" --files \"%ls%ls\"", me, dir, k && dir[k - 1] == L'\\' ? L"\\" : L"");
    STARTUPINFOW si = { .cb = sizeof si };
    PROCESS_INFORMATION pi;
    if (CreateProcessW(me, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}
void sb_files_in(const uint8_t *path, size_t n) {
    wchar_t p[1024];
    if (n > 1000) return;
    widen(path, n, p, 1024);
    window_on(p);
}
// On This PC (1) or on the user's home folder (0).
void sb_files(uint32_t pc) {
    wchar_t home[MAX_PATH];
    if (!GetEnvironmentVariableW(L"USERPROFILE", home, MAX_PATH)) wcscpy(home, L"C:\\");
    window_on(pc ? L"" : home);
}
