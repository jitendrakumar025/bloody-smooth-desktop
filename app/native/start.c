// What Start needs from Windows: installed apps, files opened lately, and the names of the user's own files.
// Everything here that can take long runs on a thread of its own, which ends by itself.
#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

HWND layer_window(void);
enum { MSG_GATHERED = WM_APP + 4 };

static SRWLOCK lock = SRWLOCK_INIT;
static char *news;               // lines of kind, key and name, until Blood fetches them
static size_t news_size;
static LONG busy, want_files;

// ---- The user's files ----

enum { FILES_MAX = 40000, DEEP = 8 };
static wchar_t *names;           // full paths, one after the other, each with a zero at its end
static uint32_t *starts, names_used, names_room, file_count;

static void add_file(const wchar_t *path) {
    uint32_t n = (uint32_t)wcslen(path) + 1;
    AcquireSRWLockExclusive(&lock);
    if (want_files && file_count < FILES_MAX) {
        if (names_used + n > names_room) {
            uint32_t room = names_room ? names_room * 2 : 65536;
            wchar_t *made = realloc(names, room * sizeof *names);
            if (made) { names = made; names_room = room; }
        }
        if (!starts) starts = malloc(FILES_MAX * sizeof *starts);
        if (starts && names_used + n <= names_room) { memcpy(names + names_used, path, n * sizeof *path); starts[file_count++] = names_used; names_used += n; }
    }
    ReleaseSRWLockExclusive(&lock);
}

static void walk(wchar_t *path, size_t n, int deep) {
    WIN32_FIND_DATAW f;
    if (n > 900 || !want_files || file_count >= FILES_MAX) return;
    wcscpy(path + n, L"\\*");
    HANDLE h = FindFirstFileExW(path, FindExInfoBasic, &f, FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (f.cFileName[0] == L'.' || f.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        path[n] = L'\\';
        wcscpy(path + n + 1, f.cFileName);
        add_file(path);
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && deep && _wcsicmp(f.cFileName, L"node_modules")) walk(path, n + 1 + wcslen(f.cFileName), deep - 1);
    } while (want_files && FindNextFileW(h, &f));
    FindClose(h);
}

static void drop_files(void) {
    AcquireSRWLockExclusive(&lock);
    want_files = 0;
    free(names); free(starts);
    names = NULL; starts = NULL; names_used = names_room = file_count = 0;
    ReleaseSRWLockExclusive(&lock);
}

// How well a name fits the words: 0 not at all, otherwise more is better.
static int fits(const wchar_t *name, wchar_t words[8][64], int count) {
    int score = 1000 - min(400, (int)wcslen(name));
    for (int i = 0; i < count; i++) {
        const wchar_t *at = StrStrIW(name, words[i]);
        if (!at) return 0;
        if (at == name) score += 1000; else if (!iswalnum(at[-1])) score += 500;
    }
    return score;
}

// The files whose names hold all the words, the best first: path and name in each line.
uint64_t sb_find_files(const uint8_t *s, size_t n, uint8_t *out, size_t cap) {
    enum { BEST = 6 };
    wchar_t u[256], words[8][64];
    int count = 0, score[BEST] = { 0 }, at[BEST] = { 0 };
    size_t size = 0;
    if (!n || n > 250) return 0;
    u[MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, 255)] = 0;
    wchar_t *next, *w = wcstok(u, L" ", &next);
    for (; w && count < 8; w = wcstok(NULL, L" ", &next)) { wcsncpy(words[count], w, 63); words[count++][63] = 0; }
    if (!count) return 0;
    AcquireSRWLockShared(&lock);
    for (uint32_t i = 0; i < file_count; i++) {
        const wchar_t *path = names + starts[i], *name = wcsrchr(path, L'\\') + 1;
        int k = BEST, f = fits(name, words, count);
        while (k && f > score[k - 1]) k--;
        if (!f || k == BEST) continue;
        for (int j = BEST - 1; j > k; j--) { score[j] = score[j - 1]; at[j] = at[j - 1]; }
        score[k] = f; at[k] = (int)i;
    }
    for (int k = 0; k < BEST && score[k]; k++) {
        const wchar_t *path = names + starts[at[k]];
        wchar_t line[2200];
        int m = swprintf(line, 2200, L"%ls\t%ls\n", path, wcsrchr(path, L'\\') + 1);
        if (m > 0 && size + (size_t)m * 3 < cap) size += (size_t)WideCharToMultiByte(CP_UTF8, 0, line, m, (char *)out + size, (int)(cap - size), NULL, NULL);
    }
    ReleaseSRWLockShared(&lock);
    return size;
}

// ---- Apps and recent files ----

typedef struct { wchar_t *key, *name; } App;
static int by_name(const void *a, const void *b) { return StrCmpLogicalW(((const App *)a)->name, ((const App *)b)->name); }

typedef struct { char *s; size_t n, room; } Text;
static void put_line(Text *t, char kind, const wchar_t *key, const wchar_t *name) {
    wchar_t u[2400];
    int n = swprintf(u, 2400, L"%c\t%ls\t%ls\n", kind, key, name);
    if (n < 0) return;
    if (t->n + (size_t)n * 3 > t->room) { size_t room = t->room * 2 + (size_t)n * 3; char *s = realloc(t->s, room); if (!s) return; t->s = s; t->room = room; }
    t->n += (size_t)WideCharToMultiByte(CP_UTF8, 0, u, n, t->s + t->n, (int)(t->room - t->n), NULL, NULL);
}

// ---- Steam ----

// Where Steam is. A test has a folder of its own.
static bool steam_folder(wchar_t *dir) {
    const wchar_t *test = _wgetenv(L"BLOODY_SMOOTH_TEST_STEAM");
    DWORD n = MAX_PATH * sizeof *dir;
    if (test) { wcsncpy(dir, test, MAX_PATH - 1); dir[MAX_PATH - 1] = 0; return true; }
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, NULL, dir, &n)) return false;
    for (wchar_t *c = dir; *c; c++) if (*c == L'/') *c = L'\\';
    return *dir != 0;
}

static char *read_small(const wchar_t *path) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD n = f != INVALID_HANDLE_VALUE ? GetFileSize(f, NULL) : 0, got = 0;
    char *s = n && n < 1 << 20 ? malloc(n + 1) : NULL;
    if (s) { if (!ReadFile(f, s, n, &got, NULL)) got = 0; s[got] = 0; }
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    return s;
}

// The next value of a name in Steam's files, where each line is "name" "value". Returns where to go on, or NULL.
static const char *steam_value(const char *s, const char *name, wchar_t *out, int cap) {
    char mark[40], u[1200];
    size_t n = 0;
    snprintf(mark, sizeof mark, "\"%s\"", name);
    if (!s || !(s = strstr(s, mark)) || !(s = strchr(s + strlen(mark), '"'))) return NULL;
    for (s++; *s && *s != '"' && n + 1 < sizeof u; s++) { if (*s == '\\' && s[1]) s++; u[n++] = *s; }
    int k = MultiByteToWideChar(CP_UTF8, 0, u, (int)n, out, cap - 1);
    out[max(k, 0)] = 0;
    return k > 0 ? s : NULL;
}

// The games that are installed in one of Steam's folders. Those that Windows lists too are left out.
static int steam_games(const wchar_t *library, App *apps, int n, int most) {
    wchar_t path[MAX_PATH * 2], id[32], name[256], state[32];
    WIN32_FIND_DATAW f;
    int known = n;
    swprintf(path, MAX_PATH * 2, L"%.259ls\\steamapps\\appmanifest_*.acf", library);
    HANDLE h = FindFirstFileW(path, &f);
    if (h == INVALID_HANDLE_VALUE) return n;
    do {
        swprintf(path, MAX_PATH * 2, L"%.259ls\\steamapps\\%.200ls", library, f.cFileName);
        char *s = read_small(path);
        bool ok = steam_value(s, "appid", id, 32) && steam_value(s, "name", name, 256) && steam_value(s, "StateFlags", state, 32) && _wtoi(state) & 4 && wcsspn(id, L"0123456789") == wcslen(id);
        free(s);
        // Parts that games share are no games.
        ok = ok && wcscmp(id, L"228980") && wcsncmp(name, L"Proton ", 7) && wcsncmp(name, L"Steam Linux Runtime", 19);
        for (int i = 0; ok && i < known; i++) ok = _wcsicmp(apps[i].name, name) != 0;
        if (!ok || n == most) continue;
        for (wchar_t *c = name; *c; c++) if (*c < 32) *c = L' ';
        apps[n].key = malloc(64 * sizeof(wchar_t));
        apps[n].name = _wcsdup(name);
        swprintf(apps[n++].key, 64, L"steam://rungameid/%ls", id);
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return n;
}

static int gather_steam(App *apps, int n, int most) {
    wchar_t dir[MAX_PATH], path[MAX_PATH + 60], library[MAX_PATH];
    if (!steam_folder(dir)) return n;
    swprintf(path, MAX_PATH + 60, L"%ls\\steamapps\\libraryfolders.vdf", dir);
    char *s = read_small(path);
    bool own = false;
    for (const char *p = s; (p = steam_value(p, "path", library, MAX_PATH)) != NULL;) { own |= !_wcsicmp(library, dir); n = steam_games(library, apps, n, most); }
    free(s);
    return own ? n : steam_games(dir, apps, n, most);
}

// The file with the icon of a game: the one Windows has for uninstalling it, or the small picture that Steam keeps.
bool steam_icon(const wchar_t *app, wchar_t *path) {
    const wchar_t *id = wcsrchr(app, L'/');
    wchar_t key[160], dir[MAX_PATH], find[MAX_PATH + 100];
    DWORD n = MAX_PATH * sizeof *path;
    WIN32_FIND_DATAW f;
    if (!id || wcslen(id) > 20) return false;
    swprintf(key, 160, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Steam App %ls", id + 1);
    if (!RegGetValueW(HKEY_LOCAL_MACHINE, key, L"DisplayIcon", RRF_RT_REG_SZ, NULL, path, &n)) {
        wchar_t *cut = wcsrchr(path, L',');
        if (cut) *cut = 0;
        PathUnquoteSpacesW(path);
        if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) return true;
    }
    if (!steam_folder(dir)) return false;
    swprintf(path, 1024, L"%ls\\appcache\\librarycache\\%ls_icon.jpg", dir, id + 1);
    if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) return true;
    // Newer ones have a folder for each game, where the icon is the picture whose name is a sum of 40 letters.
    swprintf(find, MAX_PATH + 100, L"%ls\\appcache\\librarycache\\%ls\\*.jpg", dir, id + 1);
    HANDLE h = FindFirstFileW(find, &f);
    bool found = false;
    if (h != INVALID_HANDLE_VALUE) {
        do if (wcslen(f.cFileName) == 44) { swprintf(path, 1024, L"%ls\\appcache\\librarycache\\%ls\\%ls", dir, id + 1, f.cFileName); found = true; } while (!found && FindNextFileW(h, &f));
        FindClose(h);
    }
    if (!found) swprintf(path, 1024, L"%ls\\steam.exe", dir);
    return true;
}

static void gather_apps(Text *t) {
    IShellItem *folder, *item;
    IEnumShellItems *all;
    static App apps[1000];
    int n = 0;
    if (FAILED(SHGetKnownFolderItem(&FOLDERID_AppsFolder, KF_FLAG_DEFAULT, NULL, &IID_IShellItem, (void **)&folder))) return;
    if (SUCCEEDED(IShellItem_BindToHandler(folder, NULL, &BHID_EnumItems, &IID_IEnumShellItems, (void **)&all))) {
        while (n < 1000 && IEnumShellItems_Next(all, 1, &item, NULL) == S_OK) {
            wchar_t *name = NULL, *id = NULL;
            if (SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_NORMALDISPLAY, &name)) && SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_PARENTRELATIVEPARSING, &id)) && wcslen(id) < 1000) {
                size_t len = wcslen(id) + 24;
                apps[n].key = malloc(len * sizeof(wchar_t));
                apps[n].name = _wcsdup(name);
                if (!wcscmp(id, L"Microsoft.Windows.Explorer")) wcscpy(apps[n].key, L"explorer"); else swprintf(apps[n].key, len, L"shell:AppsFolder\\%ls", id);
                n++;
            }
            CoTaskMemFree(name); CoTaskMemFree(id);
            IShellItem_Release(item);
        }
        IEnumShellItems_Release(all);
    }
    IShellItem_Release(folder);
    n = gather_steam(apps, n, 1000);
    qsort(apps, (size_t)n, sizeof *apps, by_name);
    for (int i = 0; i < n; i++) { put_line(t, 'a', apps[i].key, apps[i].name); free(apps[i].key); free(apps[i].name); }
}

static void gather_recent(Text *t) {
    enum { LAST = 40 };
    static WIN32_FIND_DATAW last[LAST];
    wchar_t dir[MAX_PATH], path[MAX_PATH * 2], to[MAX_PATH];
    WIN32_FIND_DATAW f;
    int n = 0, shown = 0;
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_RECENT, NULL, 0, dir))) return;
    swprintf(path, MAX_PATH * 2, L"%ls\\*.lnk", dir);
    HANDLE h = FindFirstFileW(path, &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        int k = n;
        while (k && CompareFileTime(&f.ftLastWriteTime, &last[k - 1].ftLastWriteTime) > 0) k--;
        if (k == LAST) continue;
        if (n < LAST) n++;
        memmove(last + k + 1, last + k, (size_t)(n - 1 - k) * sizeof *last);
        last[k] = f;
    } while (FindNextFileW(h, &f));
    FindClose(h);
    IShellLinkW *link;
    IPersistFile *file;
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&link))) return;
    if (SUCCEEDED(IShellLinkW_QueryInterface(link, &IID_IPersistFile, (void **)&file))) {
        for (int i = 0; i < n && shown < 6; i++) {
            swprintf(path, MAX_PATH * 2, L"%ls\\%ls", dir, last[i].cFileName);
            to[0] = 0;
            if (FAILED(IPersistFile_Load(file, path, STGM_READ)) || IShellLinkW_GetPath(link, to, MAX_PATH, NULL, 0) != S_OK || to[1] != L':') continue;
            DWORD a = GetFileAttributesW(to);
            if (a == INVALID_FILE_ATTRIBUTES || a & FILE_ATTRIBUTE_DIRECTORY || !wcsrchr(to, L'\\')) continue;
            put_line(t, 'r', to, wcsrchr(to, L'\\') + 1);
            shown++;
        }
        IPersistFile_Release(file);
    }
    IShellLinkW_Release(link);
}

static DWORD WINAPI gather(void *unused) {
    (void)unused;
    Text t = { 0 };
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    gather_recent(&t);
    gather_apps(&t);
    AcquireSRWLockExclusive(&lock);
    free(news); news = t.s; news_size = t.n;
    ReleaseSRWLockExclusive(&lock);
    PostMessageW(layer_window(), MSG_GATHERED, 0, 0);
    if (want_files && !file_count) {
        const KNOWNFOLDERID *own[] = { &FOLDERID_Desktop, &FOLDERID_Documents, &FOLDERID_Downloads, &FOLDERID_Pictures, &FOLDERID_Music, &FOLDERID_Videos };
        for (int i = 0; i < 6; i++) {
            wchar_t *p = NULL, path[1400];
            if (SUCCEEDED(SHGetKnownFolderPath(own[i], 0, NULL, &p)) && wcslen(p) < 300) { wcscpy(path, p); walk(path, wcslen(path), DEEP); }
            CoTaskMemFree(p);
        }
    }
    CoUninitialize();
    InterlockedExchange(&busy, 0);
    return 0;
}

// Looks for apps and recent files, and with `files` for the user's own files too. News comes as an event.
void sb_gather(uint32_t files) {
    if (files) want_files = 1; else drop_files();
    if (InterlockedExchange(&busy, 1)) return;
    HANDLE h = CreateThread(NULL, 0, gather, NULL, 0, NULL);
    if (h) CloseHandle(h); else busy = 0;
}
void sb_files_forget(void) { drop_files(); }

uint64_t sb_gathered(uint8_t *out, size_t cap) {
    AcquireSRWLockExclusive(&lock);
    size_t n = news_size <= cap ? news_size : 0;
    if (n) memcpy(out, news, n);
    free(news); news = NULL; news_size = 0;
    ReleaseSRWLockExclusive(&lock);
    return n;
}

// 1 locks, 2 sleeps, 3 restarts, 4 shuts down.
void sb_power(uint32_t what) {
    if (what == 1) LockWorkStation();
    else if (what == 2) {
        HMODULE m = LoadLibraryExW(L"powrprof.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        BOOLEAN(WINAPI *sleep)(BOOLEAN, BOOLEAN, BOOLEAN) = (BOOLEAN(WINAPI *)(BOOLEAN, BOOLEAN, BOOLEAN))(void *)GetProcAddress(m, "SetSuspendState");
        if (sleep) sleep(FALSE, FALSE, FALSE);
    } else {
        wchar_t exe[MAX_PATH + 20];
        UINT k = GetSystemDirectoryW(exe, MAX_PATH);
        wcscpy(exe + k, L"\\shutdown.exe");
        ShellExecuteW(NULL, NULL, exe, what == 3 ? L"/r /t 0" : L"/s /hybrid /t 0", NULL, SW_HIDE);
    }
}

uint64_t sb_clip_text(uint8_t *out, size_t cap) {
    uint64_t n = 0;
    if (!OpenClipboard(layer_window())) return 0;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    const wchar_t *u = h ? GlobalLock(h) : NULL;
    if (u) { n = (uint64_t)WideCharToMultiByte(CP_UTF8, 0, u, (int)min(wcslen(u), cap / 3), (char *)out, (int)cap, NULL, NULL); GlobalUnlock(h); }
    CloseClipboard();
    return n;
}
