// What Start needs from Windows: installed apps, files opened lately, and the names of the user's own files. What of that is
// taken and how it is searched decides `gather.blood`, on a thread that is made here and ends by itself.
#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

HWND layer_window(void);
void sb_gather_work(void);
uint64_t sb_files_seek(const uint8_t *names, size_t n, const uint8_t *words, size_t m, uint8_t *out, size_t cap);
uint64_t sb_steam_icon(const uint8_t *app, size_t n, uint8_t *out, size_t cap);
enum { MSG_GATHERED = WM_APP + 4 };

static SRWLOCK lock = SRWLOCK_INIT;
static uint8_t *news;            // lines of kind, key and name, until Blood fetches them
static size_t news_size;
static uint8_t *names;           // the user's own files, as gather.blood writes them
static size_t names_used, names_room;
static LONG busy, want_files;

static size_t narrow(const wchar_t *u, uint8_t *out, size_t cap) { int k = cap ? WideCharToMultiByte(CP_UTF8, 0, u, (int)wcslen(u), (char *)out, (int)cap, NULL, NULL) : 0; return (size_t)max(k, 0); }
static bool widen(const uint8_t *s, size_t n, wchar_t *u, int cap) { int k = n ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, cap - 1) : 0; u[max(k, 0)] = 0; return k > 0; }

// ---- The user's files ----

uint32_t sb_gather_wanted(void) { return want_files && !names_used; }

uint32_t sb_gather_keep(const uint8_t *s, size_t n) {
    AcquireSRWLockExclusive(&lock);
    bool ok = want_files != 0;
    if (ok && names_used + n > names_room) {
        size_t room = max(names_room * 2, names_used + n + 65536);
        uint8_t *made = realloc(names, room);
        if (made) { names = made; names_room = room; } else ok = false;
    }
    if (ok) { memcpy(names + names_used, s, n); names_used += n; }
    ReleaseSRWLockExclusive(&lock);
    return ok;
}

void sb_files_forget(void) {
    AcquireSRWLockExclusive(&lock);
    want_files = 0;
    free(names);
    names = NULL; names_used = names_room = 0;
    ReleaseSRWLockExclusive(&lock);
}

uint64_t sb_find_files(const uint8_t *s, size_t n, uint8_t *out, size_t cap) {
    AcquireSRWLockShared(&lock);
    uint64_t k = names_used ? sb_files_seek(names, names_used, s, n, out, cap) : 0;
    ReleaseSRWLockShared(&lock);
    return k;
}

// The folder with links to the files opened lately, and those with the user's own files, a line for each.
uint64_t sb_gather_folders(uint8_t *out, size_t cap) {
    const KNOWNFOLDERID *all[] = { &FOLDERID_Recent, &FOLDERID_Desktop, &FOLDERID_Documents, &FOLDERID_Downloads, &FOLDERID_Pictures, &FOLDERID_Music, &FOLDERID_Videos };
    size_t at = 0;
    for (int i = 0; i < 7; i++) {
        wchar_t *p = NULL;
        if (SUCCEEDED(SHGetKnownFolderPath(all[i], 0, NULL, &p)) && wcslen(p) < 300) at += narrow(p, out + at, cap - at - 1);
        out[at++] = '\n';
        CoTaskMemFree(p);
    }
    return at;
}

// ---- Apps and recent files ----

// The file that a link leads to.
uint64_t sb_gather_target(const uint8_t *s, size_t n, uint8_t *out, size_t cap) {
    wchar_t path[1200], to[MAX_PATH] = { 0 };
    IShellLinkW *link;
    IPersistFile *file;
    uint64_t k = 0;
    if (!widen(s, n, path, 1200) || FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&link))) return 0;
    if (SUCCEEDED(IShellLinkW_QueryInterface(link, &IID_IPersistFile, (void **)&file))) {
        if (SUCCEEDED(IPersistFile_Load(file, path, STGM_READ)) && IShellLinkW_GetPath(link, to, MAX_PATH, NULL, 0) == S_OK) k = narrow(to, out, cap);
        IPersistFile_Release(file);
    }
    IShellLinkW_Release(link);
    return k;
}

// All apps that Windows lists, a line for each with what it calls them and their name.
uint64_t sb_gather_apps(uint8_t *out, size_t cap) {
    IShellItem *folder, *item;
    IEnumShellItems *all;
    size_t at = 0;
    if (FAILED(SHGetKnownFolderItem(&FOLDERID_AppsFolder, KF_FLAG_DEFAULT, NULL, &IID_IShellItem, (void **)&folder))) return 0;
    if (SUCCEEDED(IShellItem_BindToHandler(folder, NULL, &BHID_EnumItems, &IID_IEnumShellItems, (void **)&all))) {
        while (IEnumShellItems_Next(all, 1, &item, NULL) == S_OK) {
            wchar_t *name = NULL, *id = NULL;
            if (SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_NORMALDISPLAY, &name)) && SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_PARENTRELATIVEPARSING, &id)) && at + (wcslen(id) + wcslen(name)) * 3 + 2 <= cap) {
                at += narrow(id, out + at, cap - at);
                out[at++] = '\t';
                at += narrow(name, out + at, cap - at);
                out[at++] = '\n';
            }
            CoTaskMemFree(name); CoTaskMemFree(id);
            IShellItem_Release(item);
        }
        IEnumShellItems_Release(all);
    }
    IShellItem_Release(folder);
    return at;
}

// Bytes that order names as Windows orders files, so that 2 comes before 10.
uint64_t sb_gather_order(const uint8_t *s, size_t n, uint8_t *out, size_t cap) {
    wchar_t name[300];
    int k = widen(s, n, name, 300) ? LCMapStringEx(LOCALE_NAME_USER_DEFAULT, LCMAP_SORTKEY | SORT_DIGITSASNUMBERS | LINGUISTIC_IGNORECASE, name, -1, (LPWSTR)out, (int)cap, NULL, NULL, 0) : 0;
    return (uint64_t)max(k, 0);
}

// The file with the icon of a game.
bool steam_icon(const wchar_t *app, wchar_t *path) {
    uint8_t s[200], file[3000];
    uint64_t n = sb_steam_icon(s, narrow(app, s, sizeof s), file, sizeof file);
    return n && n <= sizeof file && widen(file, n, path, 1024);
}

void sb_gather_tell(const uint8_t *s, size_t n) {
    uint8_t *made = malloc(n + 1);
    if (made) memcpy(made, s, n);
    AcquireSRWLockExclusive(&lock);
    free(news); news = made; news_size = made ? n : 0;
    ReleaseSRWLockExclusive(&lock);
    PostMessageW(layer_window(), MSG_GATHERED, 0, 0);
}

static DWORD WINAPI gather(void *unused) {
    (void)unused;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    sb_gather_work();
    CoUninitialize();
    InterlockedExchange(&busy, 0);
    return 0;
}

// Looks for apps and recent files, and with `files` for the user's own files too. News comes as an event.
void sb_gather(uint32_t files) {
    if (files) want_files = 1; else sb_files_forget();
    if (InterlockedExchange(&busy, 1)) return;
    HANDLE h = CreateThread(NULL, 0, gather, NULL, 0, NULL);
    if (h) CloseHandle(h); else busy = 0;
}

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
