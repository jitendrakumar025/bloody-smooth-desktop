// What takes a folder window longer than a moment to know: how large folders are, and what is below one with a part in
// its name. Each has one thread at a time, which stops when something else is asked for.
#include <windows.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

HWND layer_window(void);
size_t list_line(uint8_t *out, size_t at, size_t cap, bool dir, uint64_t size, FILETIME local, const wchar_t *name);
void zip_each(const wchar_t *path, bool (*each)(void *on, const wchar_t *name, bool dir, uint64_t size, FILETIME local), void *on);

enum { SIZES, FOUND };
enum { MSG_FEED = WM_APP + 13, LONGEST = 32000, DEEPEST = 200, MOST = 5000 };

typedef struct { int what; LONG turn; wchar_t *dir, *text; size_t dir_n; wchar_t path[LONGEST + 300]; UINT found; } Ask;
static volatile LONG turns[2];
static volatile LONG walkers;       // threads that may have a folder open
static SRWLOCK lock = SRWLOCK_INIT;
static struct { uint8_t *text; size_t n, room; bool busy, news; ULONGLONG told; } got[2];

static wchar_t *widen(const uint8_t *s, size_t n) {
    wchar_t *u = calloc(n + 2, sizeof *u);
    if (u && n) MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, (int)n);
    return u;
}
bool list_shows(DWORD attributes);
static bool over(const Ask *a) { return turns[a->what] != a->turn; }

// Adds a line to what was found out, and tells the window now and then.
static void tell(const Ask *a, bool dir, uint64_t size, FILETIME local, const wchar_t *name) {
    bool now = false;
    AcquireSRWLockExclusive(&lock);
    if (!over(a)) {
        size_t need = wcslen(name) * 3 + 120;
        if (got[a->what].n + need > got[a->what].room) {
            uint8_t *more = realloc(got[a->what].text, (got[a->what].room + need) * 2);
            if (more) { got[a->what].text = more; got[a->what].room = (got[a->what].room + need) * 2; }
        }
        if (got[a->what].n + need <= got[a->what].room) got[a->what].n = list_line(got[a->what].text, got[a->what].n, got[a->what].room, dir, size, local, name);
        now = GetTickCount64() - got[a->what].told > 150;
        if (now) got[a->what].told = GetTickCount64();
        got[a->what].news = true;
    }
    ReleaseSRWLockExclusive(&lock);
    if (now) PostMessageW(layer_window(), MSG_FEED, 0, 0);
}

static wchar_t up(wchar_t c) { return c < 128 ? (c >= L'a' && c <= L'z' ? (wchar_t)(c - 32) : c) : (wchar_t)(uintptr_t)CharUpperW((LPWSTR)(uintptr_t)c); }
// Whether `part`, which is in capitals already, is in the last part of a name.
static bool has(const wchar_t *name, const wchar_t *part) {
    const wchar_t *slash = wcsrchr(name, L'\\');
    for (const wchar_t *p = slash ? slash + 1 : name; *p; p++) {
        size_t i = 0;
        while (part[i] && p[i] && up(p[i]) == part[i]) i++;
        if (!part[i]) return true;
    }
    return false;
}

static HANDLE first(Ask *a, size_t n, WIN32_FIND_DATAW *f) {
    wcscpy(a->path + n, n && a->path[n - 1] == L'\\' ? L"*" : L"\\*");
    return FindFirstFileExW(a->path, FindExInfoBasic, f, FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH);
}
static bool inside(const WIN32_FIND_DATAW *f) {
    // Links to other places are not followed: they could lead round in a circle, and what they hold is not in here.
    // Folders that OneDrive keeps have the same mark but are no links.
    // What is only online is left alone, because looking into it would fetch it.
    if (f->dwFileAttributes & FILE_ATTRIBUTE_RECALL_ON_OPEN) return false;
    return (f->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !((f->dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(f->dwReserved0));
}
static bool dots(const wchar_t *s) { return s[0] == L'.' && (!s[1] || (s[1] == L'.' && !s[2])); }
static size_t append(Ask *a, size_t n, const wchar_t *name) {
    size_t k = wcslen(name);
    if (n + k + 4 > LONGEST) return 0;
    if (n && a->path[n - 1] != L'\\') a->path[n++] = L'\\';
    wmemcpy(a->path + n, name, k + 1);
    return n + k;
}

// The folders in one folder. It is read to its end and closed before any of them is gone into, because Windows does not
// move or delete a folder while something further down in it is open.
typedef struct { wchar_t *names; size_t n, room; } Deeper;
static void later(Deeper *d, const wchar_t *name) {
    size_t k = wcslen(name) + 1;
    if (d->n + k + 1 > d->room) {
        wchar_t *more = realloc(d->names, (d->room * 2 + k + 512) * sizeof *more);
        if (!more) return;
        d->names = more; d->room = d->room * 2 + k + 512;
    }
    wmemcpy(d->names + d->n, name, k);
    d->n += k;
}

static uint64_t weigh(Ask *a, size_t n, int deep) {
    WIN32_FIND_DATAW f;
    Deeper in = { 0 };
    uint64_t all = 0;
    HANDLE h = deep < DEEPEST ? first(a, n, &f) : INVALID_HANDLE_VALUE;
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (dots(f.cFileName)) continue;
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) all += (uint64_t)f.nFileSizeHigh << 32 | f.nFileSizeLow;
        else if (inside(&f)) later(&in, f.cFileName);
    } while (!over(a) && FindNextFileW(h, &f));
    FindClose(h);
    for (size_t i = 0; i < in.n && !over(a); i += wcslen(in.names + i) + 1) { size_t k = append(a, n, in.names + i); if (k) all += weigh(a, k, deep + 1); }
    free(in.names);
    return all;
}

static void seek(Ask *a, size_t n, int deep) {
    WIN32_FIND_DATAW f;
    Deeper in = { 0 };
    HANDLE h = deep < DEEPEST ? first(a, n, &f) : INVALID_HANDLE_VALUE;
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        // What is hidden is only found when it is in the list too.
        if (dots(f.cFileName) || !list_shows(f.dwFileAttributes)) continue;
        bool dir = f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY;
        // The window knows by itself what is right in its folder.
        if (deep && has(f.cFileName, a->text)) {
            FILETIME local;
            if (!append(a, n, f.cFileName)) continue;
            FileTimeToLocalFileTime(&f.ftLastWriteTime, &local);
            tell(a, dir, dir ? 0 : (uint64_t)f.nFileSizeHigh << 32 | f.nFileSizeLow, local, a->path + a->dir_n);
            if (++a->found >= MOST) break;
        }
        if (inside(&f)) later(&in, f.cFileName);
    } while (!over(a) && FindNextFileW(h, &f));
    FindClose(h);
    for (size_t i = 0; i < in.n && !over(a) && a->found < MOST; i += wcslen(in.names + i) + 1) { size_t k = append(a, n, in.names + i); if (k) seek(a, k, deep + 1); }
    free(in.names);
}
static bool each(void *on, const wchar_t *name, bool dir, uint64_t size, FILETIME local) {
    Ask *a = on;
    if (wcschr(name, L'\\') && has(name, a->text)) { tell(a, dir, dir ? 0 : size, local, name); a->found++; }
    return !over(a) && a->found < MOST;
}

static DWORD WINAPI work(void *arg) {
    Ask *a = arg;
    size_t n = wcslen(a->dir);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    // With this in front, paths can be longer than 260 letters.
    if (n < LONGEST - 10) {
        wcscpy(a->path, a->dir[0] == L'\\' ? L"\\\\?\\UNC" : L"\\\\?\\");
        wcscat(a->path, a->dir + (a->dir[0] == L'\\'));
        n = wcslen(a->path);
        a->dir_n = n + (a->path[n - 1] != L'\\');
        if (a->what == FOUND) { seek(a, n, 0); if (!a->found && !over(a)) zip_each(a->dir, each, a); }
        // On a network this would take too long and keep the other computer busy.
        else for (wchar_t root[4] = { a->dir[0], L':', L'\\' }, *p = GetDriveTypeW(root) == DRIVE_REMOTE ? root + 3 : a->text; *p && !over(a);) {
            wchar_t *e = wcschr(p, L'\n');
            if (e) *e = 0;
            size_t k = append(a, n, p);
            uint64_t all = k ? weigh(a, k, 1) : 0;
            if (!over(a)) tell(a, true, all, (FILETIME){ 0 }, p);
            if (!e) break;
            p = e + 1;
        }
    }
    AcquireSRWLockExclusive(&lock);
    bool mine = !over(a);
    if (mine) { got[a->what].busy = false; got[a->what].news = true; }
    ReleaseSRWLockExclusive(&lock);
    if (mine) PostMessageW(layer_window(), MSG_FEED, 0, 0);
    free(a->dir); free(a->text); free(a);
    InterlockedDecrement(&walkers);
    return 0;
}

// Asks for the sizes of folders in `dir`, a line with the name of each (0), or for what is below it with `text` in its name (1).
// Without a text it only stops what is under way.
void sb_find(uint32_t what, const uint8_t *dir, size_t n, const uint8_t *text, size_t m) {
    if (what > 1) return;
    AcquireSRWLockExclusive(&lock);
    LONG turn = InterlockedIncrement(&turns[what]);
    got[what].n = 0; got[what].news = got[what].busy = false; got[what].told = GetTickCount64() - 100;
    ReleaseSRWLockExclusive(&lock);
    if (!m) return;
    Ask *a = calloc(1, sizeof *a);
    if (!a) return;
    a->what = (int)what; a->turn = turn; a->dir = widen(dir, n); a->text = widen(text, m);
    if (what == FOUND && a->text) for (wchar_t *p = a->text; *p; p++) *p = up(*p);
    got[what].busy = true;
    InterlockedIncrement(&walkers);
    HANDLE t = a->dir && a->text ? CreateThread(NULL, 0, work, a, 0, NULL) : NULL;
    if (!t) { InterlockedDecrement(&walkers); got[what].busy = false; free(a->dir); free(a->text); free(a); return; }
    CloseHandle(t);
}

// For files.c, before something is done with files: ends both, and waits until no folder is open any more.
void find_stop(void) {
    sb_find(SIZES, NULL, 0, NULL, 0);
    sb_find(FOUND, NULL, 0, NULL, 0);
    for (int i = 0; walkers && i < 100; i++) Sleep(2);
}

// The lines that are known by now, as sb_list writes them. Returns the bytes they need; with too little room nothing is written.
uint64_t sb_find_news(uint32_t what, uint8_t *out, size_t cap) {
    if (what > 1) return 0;
    AcquireSRWLockExclusive(&lock);
    size_t n = got[what].n;
    if (n && n <= cap) { memcpy(out, got[what].text, n); got[what].news = false; }
    ReleaseSRWLockExclusive(&lock);
    return n;
}
// Seconds of a clock that only runs forward.
uint64_t sb_seconds(void) { return GetTickCount64() / 1000; }
// Whether it is still under way (1), and whether there is something that was not fetched yet (2).
uint32_t sb_find_state(uint32_t what) {
    if (what > 1) return 0;
    AcquireSRWLockExclusive(&lock);
    uint32_t s = got[what].busy | (uint32_t)got[what].news << 1;
    got[what].news = false;
    ReleaseSRWLockExclusive(&lock);
    return s;
}
