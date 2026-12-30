// What the islands for screen time, GitHub and the wallpaper need: which program is in front, the public page with
// somebody's contributions, and pictures for the desktop, small enough to choose from.
#define COBJMACROS
#include <windows.h>
#include <winhttp.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

HWND layer_window(void);
bool bar_folder(wchar_t *dir, bool make);
bool window_program(HWND h, wchar_t *path);
void program_name(const wchar_t *path, wchar_t *out, int cap);
uint32_t *clip_read(const wchar_t *path, int w, int h);

enum { MSG_ICON = WM_APP + 5, MSG_FEED = WM_APP + 13, AWAY = 180000, LONGEST = 4000, NAMES = 32, PAGE = 4 << 20, DAYS = 400, SMALL = 64 };

const wchar_t *words_wide(const char *key);
static int widen(const uint8_t *s, size_t n, wchar_t *u, int cap) {
    int k = n ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, cap - 1) : 0;
    u[k] = 0;
    return k;
}

static uint64_t narrow(const wchar_t *u, int n, uint8_t *out, size_t cap) {
    int k = WideCharToMultiByte(CP_UTF8, 0, u, n, NULL, 0, NULL, NULL);
    return k > 0 && (size_t)k <= cap ? (uint64_t)WideCharToMultiByte(CP_UTF8, 0, u, n, (char *)out, k, NULL, NULL) : 0;
}

static void flat(wchar_t *s) { for (; *s; s++) if (*s == L'\t' || *s == L'\n' || *s == L'\r') *s = L' '; }

// ---- Screen time ----

static const wchar_t *name_of(const wchar_t *path) {
    static struct { wchar_t path[1024], name[128]; } known[NAMES];
    static int next;
    IShellItem *item;
    wchar_t *shown;
    for (int i = 0; i < NAMES; i++) if (!wcscmp(known[i].path, path)) return known[i].name;
    int i = next++ % NAMES;
    wcscpy(known[i].path, path);
    wcscpy(known[i].name, words_wide("App"));
    if (!wcscmp(path, L"explorer")) wcscpy(known[i].name, words_wide("File Explorer"));
    else if (wcsncmp(path, L"shell:", 6)) program_name(path, known[i].name, 128);
    else if (SUCCEEDED(SHCreateItemFromParsingName(path, NULL, &IID_IShellItem, (void **)&item))) {
        if (SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_NORMALDISPLAY, &shown))) { swprintf(known[i].name, 128, L"%.127ls", shown); CoTaskMemFree(shown); }
        IShellItem_Release(item);
    }
    known[i].name[127] = 0;
    flat(known[i].name);
    return known[i].name;
}

// Milliseconds since the last call, and the program and name of the window in front. Nothing when no program is, or when
// nobody touched the computer for a while and nothing `plays` either.
uint64_t sb_front(uint32_t plays, uint8_t *out, size_t cap) {
    static ULONGLONG last;
    static HWND known;
    static wchar_t path[1024];
    static bool counts;
    ULONGLONG now = GetTickCount64(), ms = last ? min(now - last, (ULONGLONG)LONGEST) : 0;
    LASTINPUTINFO in = { .cbSize = sizeof in };
    wchar_t line[1300], class[64];
    last = now;
    if (!ms || (!plays && GetLastInputInfo(&in) && (DWORD)now - in.dwTime > AWAY)) return 0;
    HWND h = GetForegroundWindow();
    h = h ? GetAncestor(h, GA_ROOTOWNER) : NULL;
    if (!h || h == layer_window()) return 0;
    if (h != known) {
        known = h;
        counts = window_program(h, path) && !StrStrIW(path, L"\\SystemApps\\") && !StrStrIW(path, L"\\LockApp");
        // Of Explorer only the folder windows count, not the desktop and the taskbar.
        if (counts && !wcscmp(path, L"explorer")) counts = GetClassNameW(h, class, 64) && (!wcscmp(class, L"CabinetWClass") || !wcscmp(class, L"BloodySmooth"));
    }
    if (!counts) return 0;
    int n = swprintf(line, 1300, L"%u\t%ls\t%ls", (unsigned)ms, path, name_of(path));
    return n > 0 ? narrow(line, n, out, cap) : 0;
}

// ---- GitHub ----

static SRWLOCK lock = SRWLOCK_INIT;
static char *news;
static size_t news_size;
static volatile LONG asking;

static void *from(const wchar_t *dll, const char *name) {
    HMODULE m = LoadLibraryExW(dll, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    return m ? (void *)GetProcAddress(m, name) : NULL;
}
#define HTTP(f) ((typeof(&f))from(L"winhttp.dll", #f))

// Reads the page into memory. Returns the answer of the server, 0 when there was none.
DWORD web_page(const wchar_t *host, const wchar_t *path, char *page, size_t cap, size_t *size) {
    DWORD code = 0, n = sizeof code, got;
    HINTERNET s = HTTP(WinHttpOpen)(L"Mozilla/5.0 (compatible; desktop bar)", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0), c = NULL, r = NULL;
    if (s) HTTP(WinHttpSetTimeouts)(s, 8000, 8000, 10000, 15000);
    if (s) c = HTTP(WinHttpConnect)(s, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (c) r = HTTP(WinHttpOpenRequest)(c, L"GET", path, NULL, NULL, NULL, WINHTTP_FLAG_SECURE);
    if (r && HTTP(WinHttpSendRequest)(r, NULL, 0, NULL, 0, 0, 0) && HTTP(WinHttpReceiveResponse)(r, NULL)
        && HTTP(WinHttpQueryHeaders)(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &code, &n, NULL))
        while (*size < cap - 1) {
            if (!HTTP(WinHttpReadData)(r, page + *size, (DWORD)(cap - 1 - *size), &got)) { code = 0; break; }
            if (!got) break;
            *size += got;
        }
    if (r) HTTP(WinHttpCloseHandle)(r);
    if (c) HTTP(WinHttpCloseHandle)(c);
    if (s) HTTP(WinHttpCloseHandle)(s);
    return code;
}

// The value of an attribute in the tag that ends at `end`.
static bool value(const char *tag, const char *end, const char *name, char *out, size_t cap) {
    const char *p = strstr(tag, name);
    size_t n = 0;
    if (!p || p >= end) return false;
    for (p += strlen(name); p < end && *p != '"' && n + 1 < cap; p++) out[n++] = *p;
    out[n] = 0;
    return true;
}

// Writes a line for each day: date, how many, and how strong the colour is, 0 to 4.
static size_t days_of(const char *page, char *out, size_t cap) {
    size_t n = 0;
    const char *tips = page;
    for (const char *p = page; (p = strstr(p, "data-date=\"")) != NULL; p++) {
        const char *tag = p, *end = strchr(p, '>'), *tip;
        char date[16], id[80], level[8], mark[100];
        while (tag > page && *tag != '<') tag--;
        if (!end || !value(tag, end, "data-date=\"", date, sizeof date) || !value(tag, end, "data-level=\"", level, sizeof level) || strlen(date) != 10) continue;
        long count = 0;
        if (value(tag, end, " id=\"", id, sizeof id)) {
            snprintf(mark, sizeof mark, "for=\"%s\"", id);
            // The hints are in the order of the days, so the search goes on where it was.
            tip = strstr(tips, mark);
            if (!tip) tip = strstr(page, mark);
            if (tip) { tips = tip; tip = strchr(tip, '>'); }
            if (tip) for (tip++; (*tip >= '0' && *tip <= '9') || *tip == ','; tip++) if (*tip != ',') count = count * 10 + (*tip - '0');
        }
        int k = snprintf(out + n, cap - n, "%s\t%ld\t%d\n", date, count, atoi(level));
        if (k < 0 || (size_t)k >= cap - n) break;
        n += (size_t)k;
    }
    return n;
}

static DWORD WINAPI ask(void *arg) {
    wchar_t *name = arg;
    const wchar_t *sample = _wgetenv(L"BLOODY_SMOOTH_TEST_HUB");
    char *page = malloc(PAGE), *text = malloc(DAYS * 40);
    size_t size = 0;
    DWORD code = 0;
    if (page && text) {
        // A test has a page of its own and leaves GitHub alone.
        if (sample) {
            HANDLE f = CreateFileW(sample, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
            DWORD got = 0;
            code = f == INVALID_HANDLE_VALUE ? 404 : 200;
            if (code == 200) { ReadFile(f, page, PAGE - 1, &got, NULL); CloseHandle(f); size = got; }
        } else {
            wchar_t path[120];
            swprintf(path, 120, L"/users/%ls/contributions", name);
            code = web_page(L"github.com", path, page, PAGE, &size);
        }
        page[size] = 0;
        int n = snprintf(text, DAYS * 40, "%lu\t%ls\n", (unsigned long)code, name);
        if (code == 200) n += (int)days_of(page, text + n, DAYS * 40 - (size_t)n);
        AcquireSRWLockExclusive(&lock);
        free(news);
        news = text; news_size = (size_t)n; text = NULL;
        ReleaseSRWLockExclusive(&lock);
    }
    free(page); free(text); free(name);
    InterlockedExchange(&asking, 0);
    PostMessageW(layer_window(), MSG_FEED, 0, 0);
    return 0;
}

// Reads the contributions of this user on a thread of its own. Returns 0 when that is not possible now.
uint32_t sb_hub_ask(const uint8_t *s, size_t n) {
    if (!n || n > 39) return 0;
    for (size_t i = 0; i < n; i++) if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= 'A' && s[i] <= 'Z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '-')) return 0;
    if (InterlockedExchange(&asking, 1)) return 0;
    wchar_t *name = calloc(40, sizeof *name);
    if (name) widen(s, n, name, 40);
    HANDLE h = name ? CreateThread(NULL, 0, ask, name, 0, NULL) : NULL;
    if (h) { CloseHandle(h); return 1; }
    free(name);
    InterlockedExchange(&asking, 0);
    return 0;
}

// The answer of the server and the user, then a line for each day.
uint64_t sb_hub_news(uint8_t *out, size_t cap) {
    AcquireSRWLockExclusive(&lock);
    size_t n = news_size <= cap ? news_size : 0;
    if (n) memcpy(out, news, n);
    free(news); news = NULL; news_size = 0;
    ReleaseSRWLockExclusive(&lock);
    return n;
}

// ---- Wallpaper ----

// In a test the wallpaper is only a line in a file.
static const wchar_t *pretend(void) { return _wgetenv(L"BLOODY_SMOOTH_TEST_WALL"); }

static void wallpaper(wchar_t *path) {
    path[0] = 0;
    if (!pretend()) { SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, path, 0); return; }
    uint8_t s[MAX_PATH];
    DWORD n = 0;
    HANDLE f = CreateFileW(pretend(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    if (ReadFile(f, s, MAX_PATH - 1, &n, NULL)) widen(s, n, path, MAX_PATH);
    CloseHandle(f);
}

// The picture on the desktop, and after a star when it was written, because Windows uses one name for many pictures.
uint64_t sb_wall_now(uint8_t *out, size_t cap) {
    wchar_t path[MAX_PATH], line[MAX_PATH + 20];
    WIN32_FILE_ATTRIBUTE_DATA a;
    wallpaper(path);
    if (!*path || !GetFileAttributesExW(path, GetFileExInfoStandard, &a)) return 0;
    int n = swprintf(line, MAX_PATH + 20, L"%ls*%08lx%08lx", path, a.ftLastWriteTime.dwHighDateTime, a.ftLastWriteTime.dwLowDateTime);
    return n > 0 ? narrow(line, n, out, cap) : 0;
}

static size_t pictures_in(const wchar_t *dir, bool deeper, uint8_t *out, size_t cap, int *left) {
    wchar_t find[MAX_PATH + 4], path[MAX_PATH * 2];
    WIN32_FIND_DATAW f;
    size_t at = 0;
    if (swprintf(find, MAX_PATH + 4, L"%ls\\*", dir) < 0) return 0;
    HANDLE h = FindFirstFileW(find, &f);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (f.cFileName[0] == L'.' || swprintf(path, MAX_PATH * 2, L"%ls\\%ls\n", dir, f.cFileName) < 0 || wcslen(path) >= MAX_PATH) continue;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            path[wcslen(path) - 1] = 0;
            if (deeper) at += pictures_in(path, false, out + at, cap - at, left);
            continue;
        }
        const wchar_t *e = wcsrchr(f.cFileName, L'.');
        if (!e || (_wcsicmp(e, L".jpg") && _wcsicmp(e, L".jpeg") && _wcsicmp(e, L".png") && _wcsicmp(e, L".bmp")) || *left <= 0) continue;
        --*left;
        at += narrow(path, (int)wcslen(path), out + at, cap - at);
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return at;
}

// The user's own pictures for the desktop, and those that come with Windows, a line for each.
uint64_t sb_walls(uint8_t *out, size_t cap) {
    wchar_t dir[MAX_PATH + 40];
    size_t at = 0;
    int left = 200;
    DWORD n = GetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_WALLS", dir, MAX_PATH);
    if (n && n < MAX_PATH) return pictures_in(dir, true, out, cap, &left);
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_MYPICTURES, NULL, 0, dir))) { wcscat(dir, L"\\Wallpapers"); at = pictures_in(dir, true, out, cap, &left); }
    GetWindowsDirectoryW(dir, MAX_PATH);
    wcscat(dir, L"\\Web\\Wallpaper");
    left = 100;
    return at + pictures_in(dir, true, out + at, cap - at, &left);
}

static DWORD WINAPI put_up(void *arg) {
    wchar_t *path = arg;
    if (pretend()) {
        uint8_t s[MAX_PATH * 3];
        DWORD k;
        HANDLE f = CreateFileW(pretend(), GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
        if (f != INVALID_HANDLE_VALUE) { WriteFile(f, s, (DWORD)narrow(path, (int)wcslen(path), s, sizeof s), &k, NULL); CloseHandle(f); }
    } else SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, path, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
    PostMessageW(layer_window(), WM_SETTINGCHANGE, SPI_SETDESKWALLPAPER, 0);
    free(path);
    return 0;
}

// Puts a picture on the desktop. Returns the one that was there, so that it can be chosen again. When Windows keeps that
// under a name which it uses for the next one too, it is a copy.
uint64_t sb_wall_set(const uint8_t *s, size_t n, uint8_t *out, size_t cap) {
    wchar_t was[MAX_PATH], copy[MAX_PATH + 40], *path = calloc(MAX_PATH, sizeof *path);
    uint64_t k = 0;
    if (!path || !n || n >= MAX_PATH || !widen(s, n, path, MAX_PATH)) { free(path); return 0; }
    wallpaper(was);
    if (*was && StrStrIW(was, L"\\Themes\\") && bar_folder(copy, true)) {
        wcscat(copy, L"\\wallpaper before.jpg");
        // Going back to the copy must not write over it.
        if (wcslen(copy) < MAX_PATH && _wcsicmp(copy, path) && CopyFileW(was, copy, FALSE)) wcscpy(was, copy);
    }
    if (*was) k = narrow(was, (int)wcslen(was), out, cap);
    HANDLE h = CreateThread(NULL, 0, put_up, path, 0, NULL);
    if (h) CloseHandle(h); else free(path);
    return k;
}

// Small pictures, loaded on a thread of their own. Only the window's thread adds and frees them.
enum { FREE, WANTED, LOADING, READY };
static struct { wchar_t *path; int w, h, state; uint32_t number, *px; ULONGLONG used; } small_ones[SMALL];
static SRWLOCK small_lock = SRWLOCK_INIT;
static bool small_thread;

static DWORD WINAPI load_small(void *unused) {
    (void)unused;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    for (;;) {
        wchar_t path[MAX_PATH + 20];
        uint32_t number = 0;
        int w = 0, h = 0;
        AcquireSRWLockExclusive(&small_lock);
        for (int i = 0; i < SMALL && !number; i++) if (small_ones[i].state == WANTED) {
            small_ones[i].state = LOADING;
            number = small_ones[i].number; w = small_ones[i].w; h = small_ones[i].h;
            wcscpy(path, small_ones[i].path);
        }
        if (!number) small_thread = false;
        ReleaseSRWLockExclusive(&small_lock);
        if (!number) break;
        wchar_t *star = wcschr(path, L'*');
        if (star) *star = 0;
        uint32_t *px = clip_read(path, w, h);
        AcquireSRWLockExclusive(&small_lock);
        for (int i = 0; i < SMALL; i++) if (small_ones[i].state == LOADING && small_ones[i].number == number) { small_ones[i].px = px; small_ones[i].state = READY; px = NULL; }
        ReleaseSRWLockExclusive(&small_lock);
        free(px);
        PostMessageW(layer_window(), MSG_ICON, 0, 0);
    }
    CoUninitialize();
    return 0;
}

static void drop_small(int i) { free(small_ones[i].path); free(small_ones[i].px); memset(&small_ones[i], 0, sizeof small_ones[i]); }

// The picture w x h pixels large, or NULL when it is not there yet.
const uint32_t *wall_picture(const uint8_t *s, size_t n, int w, int h) {
    static uint32_t numbers;
    wchar_t path[MAX_PATH + 20];
    const uint32_t *px = NULL;
    if (n >= MAX_PATH + 20 || !widen(s, n, path, MAX_PATH + 20)) return NULL;
    AcquireSRWLockExclusive(&small_lock);
    int i = 0, old = 0;
    while (i < SMALL && !(small_ones[i].state && small_ones[i].w == w && small_ones[i].h == h && !wcscmp(small_ones[i].path, path))) i++;
    if (i == SMALL) {
        for (i = 0; i < SMALL && small_ones[i].state; i++) if (small_ones[i].used < small_ones[old].used) old = i;
        if (i == SMALL) { i = old; drop_small(i); }
        small_ones[i].path = _wcsdup(path);
        small_ones[i].w = w; small_ones[i].h = h; small_ones[i].number = ++numbers;
        small_ones[i].state = small_ones[i].path ? WANTED : FREE;
        if (!small_thread) {
            HANDLE t = CreateThread(NULL, 0, load_small, NULL, 0, NULL);
            small_thread = t != NULL;
            if (t) CloseHandle(t);
        }
    }
    small_ones[i].used = GetTickCount64();
    px = small_ones[i].px;
    ReleaseSRWLockExclusive(&small_lock);
    return px;
}

// Frees all small pictures except the one of this path.
void sb_walls_forget(const uint8_t *s, size_t n) {
    wchar_t keep[MAX_PATH + 20] = { 0 };
    if (n < MAX_PATH + 20) widen(s, n, keep, MAX_PATH + 20);
    AcquireSRWLockExclusive(&small_lock);
    for (int i = 0; i < SMALL; i++) if (small_ones[i].state && wcscmp(small_ones[i].path, keep)) drop_small(i);
    ReleaseSRWLockExclusive(&small_lock);
}
