// What a folder window asks of Windows that can take long: computers in the network and what they share, folders on
// them, starting something as administrator, and the details of one file. Each of these waits on a thread of its own,
// so a computer that does not answer, or a question that is open, never holds up the window.
#define COBJMACROS
#include <windows.h>
#include <winnetwk.h>
#include <lm.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <propsys.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

HWND layer_window(void);
HANDLE layer_watching(const wchar_t *dir);
void layer_watch(HANDLE w);
uint64_t sb_disk_list(const uint8_t *dir, size_t n, uint8_t *out, size_t cap);
DWORD disk_trouble(void);
enum { MSG_FEED = WM_APP + 13 };
enum { FINE, SILENT, DENIED, GIVEN_UP };

static wchar_t *widen(const uint8_t *s, size_t n) {
    wchar_t *u = calloc(n + 2, sizeof *u);
    if (u && n) MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, (int)n);
    return u;
}
static void run(LPTHREAD_START_ROUTINE what, void *with) {
    HANDLE t = CreateThread(NULL, 0, what, with, 0, NULL);
    if (t) CloseHandle(t);
}

// ---- The network ----

typedef struct { LONG turn; bool sign; wchar_t path[1024]; } Visit;
static SRWLOCK lock = SRWLOCK_INIT;
static volatile LONG turns;
static struct { uint8_t *text; size_t n; bool busy, news; int said; } got;
static HANDLE watched = INVALID_HANDLE_VALUE;   // tells of changes in the folder that was opened last

static void unwatch(HANDLE w) { if (w != INVALID_HANDLE_VALUE) FindCloseChangeNotification(w); }

// Whether a path leads to another computer.
uint32_t sb_far(const uint8_t *path, size_t n) {
    if (n > 2 && path[0] == '\\' && path[1] == '\\') return path[2] != '?' && path[2] != '.';
    if (n < 2 || path[1] != ':') return 0;
    return GetDriveTypeW((wchar_t[]){ path[0], L':', L'\\', 0 }) == DRIVE_REMOTE;
}

// Gives the window what is known so far. `text` belongs to this from now on.
static bool tell(const Visit *v, uint8_t *text, size_t n, int said, bool end) {
    if (!text) n = 0;
    AcquireSRWLockExclusive(&lock);
    bool mine = v->turn == turns;
    if (mine) { free(got.text); got.text = text; got.n = n; got.said = said; got.busy = !end; got.news = true; }
    ReleaseSRWLockExclusive(&lock);
    if (mine) PostMessageW(layer_window(), MSG_FEED, 0, 0); else free(text);
    return mine;
}

typedef struct { uint8_t *text; size_t n, room; } Lines;
static bool line(Lines *l, const wchar_t *name) {
    char u[MAX_PATH * 3], all[MAX_PATH * 3 + 16];
    if (!WideCharToMultiByte(CP_UTF8, 0, name, -1, u, sizeof u, NULL, NULL)) return false;
    int k = snprintf(all, sizeof all, "D\t0\t0\t\t%s\n", u);
    // The same computer can be known to Windows in more than one way.
    for (size_t i = 0; i + (size_t)k <= l->n; i++) if ((!i || l->text[i - 1] == '\n') && !_strnicmp((char *)l->text + i, all, (size_t)k)) return false;
    if (l->n + (size_t)k + 1 > l->room) {
        uint8_t *more = realloc(l->text, l->room * 2 + (size_t)k + 1024);
        if (!more) return false;
        l->text = more; l->room = l->room * 2 + (size_t)k + 1024;
    }
    memcpy(l->text + l->n, all, (size_t)k);
    l->n += (size_t)k;
    return true;
}
static uint8_t *copy(const Lines *l) { uint8_t *c = malloc(l->n + 1); if (c) memcpy(c, l->text, l->n); return c; }

// A made-up network for tests, a line for each thing in it: NAME is a computer, NAME! one that wants a name and a
// password, NAME? one that does not answer, and NAME\share=C:\folder what a computer shares.
static bool pretend(const wchar_t *path, Lines *l, wchar_t *real, int *said) {
    wchar_t file[MAX_PATH], row[1200];
    if (!GetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_NET", file, MAX_PATH)) return false;
    FILE *f = _wfopen(file, L"rt, ccs=UTF-8");
    *said = SILENT;
    while (f && fgetws(row, 1200, f)) {
        row[wcscspn(row, L"\r\n")] = 0;
        wchar_t *to = wcschr(row, L'='), *in = wcschr(row, L'\\');
        size_t k = wcslen(row), m = in ? (size_t)(in - row) : k;
        wchar_t kind = !in && k ? row[k - 1] : 0;
        if (kind == L'!' || kind == L'?') row[--k] = 0, m = k; else kind = 0;
        if (!*path) { if (!in) { line(l, row); *said = FINE; } continue; }
        if (_wcsnicmp(path + 2, row, m) || (path[2 + m] && path[2 + m] != L'\\')) continue;
        if (kind) { if (kind == L'?') Sleep(3000); *said = kind == L'?' ? SILENT : DENIED; break; }
        if (!path[2 + m]) { *said = FINE; if (in && to) { *to = 0; line(l, in + 1); } continue; }
        if (!in || !to) continue;
        *to = 0;
        size_t s = wcslen(row);
        if (!_wcsnicmp(path + 2, row, s) && (!path[2 + s] || path[2 + s] == L'\\')) { swprintf(real, 1024, L"%ls%ls", to + 1, path + 2 + s); *said = FINE; break; }
    }
    if (f) fclose(f);
    return true;
}

static int computers(const Visit *v, Lines *l) {
    IShellItem *place;
    IEnumShellItems *all;
    if (FAILED(SHGetKnownFolderItem(&FOLDERID_NetworkFolder, KF_FLAG_DEFAULT, NULL, &IID_IShellItem, (void **)&place))) return SILENT;
    HRESULT hr = IShellItem_BindToHandler(place, NULL, &BHID_EnumItems, &IID_IEnumShellItems, (void **)&all);
    IShellItem_Release(place);
    if (FAILED(hr)) return SILENT;
    // Finding them takes a while, so each one is shown as soon as it is there.
    for (IShellItem *it; v->turn == turns && IEnumShellItems_Next(all, 1, &it, NULL) == S_OK; IShellItem_Release(it)) {
        wchar_t *name = NULL;
        if (FAILED(IShellItem_GetDisplayName(it, SIGDN_DESKTOPABSOLUTEPARSING, &name))) continue;
        if (name[0] == L'\\' && name[1] == L'\\' && name[2] && !wcschr(name + 2, L'\\') && line(l, name + 2)) tell(v, copy(l), l->n, FINE, false);
        CoTaskMemFree(name);
    }
    IEnumShellItems_Release(all);
    return FINE;
}

static int meaning(DWORD e) {
    switch (e) {
    case ERROR_ACCESS_DENIED: case ERROR_LOGON_FAILURE: case ERROR_INVALID_PASSWORD: case ERROR_BAD_USERNAME: case ERROR_ACCOUNT_RESTRICTION:
    case ERROR_NO_SUCH_LOGON_SESSION: case ERROR_LOGON_TYPE_NOT_GRANTED: case ERROR_NOT_AUTHENTICATED: case ERROR_NETWORK_ACCESS_DENIED:
        return DENIED;
    case ERROR_CANCELLED: return GIVEN_UP;
    default: return SILENT;
    }
}

// Windows asks for the name and the password in its own window and keeps them to itself.
static int sign_in(const wchar_t *path) {
    wchar_t to[1024];
    size_t k = 2 + wcscspn(path + 2, L"\\");
    if (path[k]) { k++; k += wcscspn(path + k, L"\\"); swprintf(to, 1024, L"%.*ls", (int)k, path); }
    else swprintf(to, 1024, L"%ls\\IPC$", path);
    NETRESOURCEW r = { .dwType = RESOURCETYPE_ANY, .lpRemoteName = to };
    DWORD e = WNetAddConnection3W(layer_window(), &r, NULL, NULL, CONNECT_INTERACTIVE | CONNECT_TEMPORARY);
    return e ? meaning(e) : FINE;
}

static int shares(const wchar_t *path, Lines *l) {
    SHARE_INFO_1 *all = NULL;
    DWORD n = 0, of = 0, on = 0;
    NET_API_STATUS e;
    do {
        e = NetShareEnum((wchar_t *)path, 1, (LPBYTE *)&all, MAX_PREFERRED_LENGTH, &n, &of, &on);
        if (e && e != ERROR_MORE_DATA) return meaning(e);
        for (DWORD i = 0; i < n; i++) {
            size_t k = wcslen(all[i].shi1_netname);
            // Printers and what computers share only for themselves are no folders to open.
            if (all[i].shi1_type == STYPE_DISKTREE && k && all[i].shi1_netname[k - 1] != L'$') line(l, all[i].shi1_netname);
        }
        NetApiBufferFree(all);
        all = NULL;
    } while (e == ERROR_MORE_DATA);
    return FINE;
}

static int folder(const wchar_t *path, Lines *l) {
    uint8_t dir[4000];
    int k = WideCharToMultiByte(CP_UTF8, 0, path, (int)wcslen(path), (char *)dir, sizeof dir, NULL, NULL);
    for (size_t cap = 65536;;) {
        uint8_t *more = realloc(l->text, cap);
        if (!more) return SILENT;
        l->text = more;
        uint64_t n = sb_disk_list(dir, (size_t)k, l->text, cap);
        if (!n) return meaning(disk_trouble());
        if (n <= cap) { l->n = n; return FINE; }
        cap = n + 65536;
    }
}

static DWORD WINAPI visit(void *arg) {
    Visit *v = arg;
    Lines l = { 0 };
    wchar_t real[1024] = { 0 };
    int said = FINE;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    // Like the lists of folders, these start with an empty line, so that nothing in them differs from no answer.
    bool all = !v->path[0], one = !all && v->path[0] == L'\\' && !wcschr(v->path + 2, L'\\');
    if (all || one) { l.text = malloc(l.room = 4096); if (l.text) l.text[l.n++] = '\n'; else l.room = 0; }
    if (pretend(v->path, &l, real, &said)) { if (*real) said = folder(real, &l); }
    else for (int i = 0; i < 2; i++) {
        said = all ? computers(v, &l) : one ? shares(v->path, &l) : folder(v->path, &l);
        if (said != DENIED || !v->sign || i || v->path[0] != L'\\' || v->turn != turns) break;
        said = sign_in(v->path);
        if (said != FINE) break;
    }
    if (said != FINE) { free(l.text); l.text = NULL; l.n = 0; }
    // Beginning to watch can take long too. A folder that is only read again is watched already.
    if (said == FINE && v->sign && !all && !one) {
        HANDLE w = layer_watching(*real ? real : v->path);
        AcquireSRWLockExclusive(&lock);
        if (v->turn == turns) { HANDLE old = watched; watched = w; w = old; }
        ReleaseSRWLockExclusive(&lock);
        unwatch(w);
    }
    tell(v, l.text, l.n, said, true);
    CoUninitialize();
    free(v);
    return 0;
}

// Asks for what is at a path: all computers for an empty one, what a computer shares, or a folder there. With `sign`,
// Windows may ask for a name and a password. What was asked for before is forgotten.
void sb_far_ask(const uint8_t *path, size_t n, uint32_t sign) {
    AcquireSRWLockExclusive(&lock);
    LONG turn = InterlockedIncrement(&turns);
    free(got.text);
    got.text = NULL; got.n = 0; got.news = false; got.busy = sign < 2; got.said = FINE;
    ReleaseSRWLockExclusive(&lock);
    Visit *v = sign < 2 ? calloc(1, sizeof *v) : NULL;
    if (!v) return;
    v->turn = turn; v->sign = sign;
    if (n && n < 3000) MultiByteToWideChar(CP_UTF8, 0, (const char *)path, (int)n, v->path, 1023);
    run(visit, v);
}
// From now on the window is told when something in that folder is different.
void sb_far_watch(void) {
    AcquireSRWLockExclusive(&lock);
    HANDLE w = watched;
    watched = INVALID_HANDLE_VALUE;
    ReleaseSRWLockExclusive(&lock);
    layer_watch(w);
}
// Whether it is still under way (1), whether there is something new (2), and how it went, from bit 4 on.
uint32_t sb_far_state(void) {
    AcquireSRWLockExclusive(&lock);
    uint32_t s = got.busy | (uint32_t)got.news << 1 | (uint32_t)got.said << 4;
    ReleaseSRWLockExclusive(&lock);
    return s;
}
uint64_t sb_far_news(uint8_t *out, size_t cap) {
    AcquireSRWLockExclusive(&lock);
    size_t n = got.n;
    if (n <= cap) { if (n) memcpy(out, got.text, n); got.news = false; }
    ReleaseSRWLockExclusive(&lock);
    return n;
}

// ---- Drives that are folders of other computers ----

static struct { uint64_t left, size, at; bool busy; } far_room[26];
static volatile LONG drives_news;

static DWORD WINAPI measure(void *arg) {
    int i = (int)(intptr_t)arg;
    ULARGE_INTEGER left = { 0 }, size = { 0 };
    DWORD mode;
    SetThreadErrorMode(SEM_FAILCRITICALERRORS, &mode);
    if (!GetDiskFreeSpaceExW((wchar_t[]){ (wchar_t)(L'A' + i), L':', L'\\', 0 }, &left, &size, NULL)) size.QuadPart = 0;
    AcquireSRWLockExclusive(&lock);
    bool differs = far_room[i].left != left.QuadPart || far_room[i].size != size.QuadPart;
    far_room[i].left = left.QuadPart; far_room[i].size = size.QuadPart; far_room[i].busy = false; far_room[i].at = GetTickCount64();
    ReleaseSRWLockExclusive(&lock);
    if (differs) { drives_news = 1; PostMessageW(layer_window(), MSG_FEED, 0, 0); }
    return 0;
}

// The name of such a drive, and its room as far as it is known. The other computer is asked for it meanwhile.
void far_drive(wchar_t letter, wchar_t *name, size_t cap, uint64_t *left, uint64_t *size) {
    wchar_t to[1024] = { 0 };
    DWORD k = 1024;
    int i = (letter | 32) - L'a';
    wcscpy_s(name, cap, L"\016Network drive\017");
    if (i < 0 || i > 25) return;
    if (WNetGetConnectionW((wchar_t[]){ letter, L':', 0 }, to, &k) == NO_ERROR) {
        wchar_t *cut = wcsrchr(to, L'\\');
        if (cut && cut > to + 2 && wcslen(cut) + (size_t)(cut - to) + 5 < cap) swprintf(name, cap, L"%ls (%.*ls)", cut + 1, (int)(cut - to), to);
    }
    AcquireSRWLockExclusive(&lock);
    *left = far_room[i].left; *size = far_room[i].size;
    bool ask = !far_room[i].busy && (!far_room[i].at || GetTickCount64() - far_room[i].at > 10000);
    if (ask) far_room[i].busy = true;
    ReleaseSRWLockExclusive(&lock);
    if (ask) run(measure, (void *)(intptr_t)i);
}

static DWORD WINAPI connect_drive(void *arg) {
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (WNetConnectionDialog(layer_window(), RESOURCETYPE_DISK) == NO_ERROR) { drives_news = 1; PostMessageW(layer_window(), MSG_FEED, 0, 0); }
    CoUninitialize();
    InterlockedExchange((volatile LONG *)arg, 0);
    return 0;
}
// Opens Windows' own window that gives a folder of another computer a letter.
void sb_far_map(void) {
    static volatile LONG open;
    if (!InterlockedExchange(&open, 1)) run(connect_drive, (void *)&open);
}
// Whether the drives should be read again.
uint32_t sb_far_drives(void) { return (uint32_t)InterlockedExchange(&drives_news, 0); }

// ---- Starting something as administrator ----

typedef struct { wchar_t *file, *how, *dir; } Start;

static DWORD WINAPI start(void *arg) {
    Start *s = arg;
    wchar_t test[MAX_PATH];
    // Tests only look at what would be started.
    if (GetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_ADMIN", test, MAX_PATH)) {
        FILE *f = _wfopen(test, L"at, ccs=UTF-8");
        if (f) { fwprintf(f, L"runas\t%ls\t%ls\t%ls\n", s->file, s->how ? s->how : L"", s->dir ? s->dir : L""); fclose(f); }
    } else {
        CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        // With this verb Windows always asks the person first. When they say no, nothing is started.
        SHELLEXECUTEINFOW e = { .cbSize = sizeof e, .fMask = SEE_MASK_NOASYNC, .hwnd = layer_window(), .lpVerb = L"runas", .lpFile = s->file, .lpParameters = s->how, .lpDirectory = s->dir, .nShow = SW_SHOWNORMAL };
        ShellExecuteExW(&e);
        CoUninitialize();
    }
    free(s->file); free(s->how); free(s->dir); free(s);
    return 0;
}

void admin_start(const wchar_t *file, const wchar_t *how, const wchar_t *dir) {
    Start *s = calloc(1, sizeof *s);
    if (!s) return;
    s->file = _wcsdup(file); s->how = how && *how ? _wcsdup(how) : NULL; s->dir = dir && *dir ? _wcsdup(dir) : NULL;
    if (s->file) run(start, s); else free(s);
}

// What PowerShell gets to start in a folder. In its quotes only quotes mean something, and it knows five kinds of them.
bool admin_place(const wchar_t *dir, wchar_t *out, size_t cap) {
    static const wchar_t before[] = L"-NoExit -Command \"Set-Location -LiteralPath '";
    size_t k = wcslen(before);
    if (cap < k + 8) return false;
    wcscpy(out, before);
    for (; *dir; dir++) {
        if (k + 5 > cap || *dir == L'"' || *dir < 32) return false;
        out[k++] = *dir;
        if (*dir == L'\'' || (*dir >= 0x2018 && *dir <= 0x201B)) out[k++] = *dir;
    }
    wcscpy(out + k, L"'\"");
    return true;
}

// Starts a program or a file (0), or PowerShell in a folder (1), as administrator.
void sb_admin(uint32_t what, const uint8_t *path, size_t n) {
    wchar_t *p = widen(path, n);
    if (!p || !*p) { free(p); return; }
    if (!what) {
        wchar_t *cut = p[1] == L':' || p[0] == L'\\' ? wcsrchr(p, L'\\') : NULL, dir[1024] = { 0 };
        if (cut && cut - p < 1000) swprintf(dir, 1024, L"%.*ls", (int)(cut - p + 1), p);
        admin_start(p, NULL, dir);
    } else {
        wchar_t to[1024], how[2400], tool[MAX_PATH + 60];
        DWORD k = 1024;
        // An administrator does not have the drives that somebody connected, but can go to the folder itself.
        if (p[1] == L':' && GetDriveTypeW((wchar_t[]){ p[0], L':', L'\\', 0 }) == DRIVE_REMOTE && WNetGetConnectionW((wchar_t[]){ p[0], L':', 0 }, to, &k) == NO_ERROR && wcslen(to) + wcslen(p) < 1000) {
            wcscat(to, p + 2);
            free(p);
            p = _wcsdup(to);
        }
        UINT m = GetSystemDirectoryW(tool, MAX_PATH);
        if (p && m && admin_place(p, how, 2400)) { wcscpy(tool + m, L"\\WindowsPowerShell\\v1.0\\powershell.exe"); admin_start(tool, how, NULL); }
    }
    free(p);
}

// ---- The details of one file ----

static wchar_t *detail_want;
static bool detail_busy;
static struct { uint64_t when, size; uint32_t w, h; bool dir, news; } detail;

static uint32_t number(IPropertyStore *p, REFPROPERTYKEY key) {
    PROPVARIANT v = { 0 };
    uint32_t n = FAILED(IPropertyStore_GetValue(p, key, &v)) ? 0 : v.vt == VT_UI4 ? v.ulVal : v.vt == VT_UI2 ? v.uiVal : 0;
    PropVariantClear(&v);
    return n;
}

static DWORD WINAPI look_up(void *unused) {
    static const PROPERTYKEY keys[] = {
        { { 0x6444048F, 0x4C8B, 0x11D1, { 0x8B, 0x70, 0x08, 0x00, 0x36, 0xB1, 0x1A, 0x03 } }, 3 }, { { 0x6444048F, 0x4C8B, 0x11D1, { 0x8B, 0x70, 0x08, 0x00, 0x36, 0xB1, 0x1A, 0x03 } }, 4 },
        { { 0x64440491, 0x4C8B, 0x11D1, { 0x8B, 0x70, 0x08, 0x00, 0x36, 0xB1, 0x1A, 0x03 } }, 3 }, { { 0x64440491, 0x4C8B, 0x11D1, { 0x8B, 0x70, 0x08, 0x00, 0x36, 0xB1, 0x1A, 0x03 } }, 4 },
        // How the camera was held, for pictures and for films
        { { 0x14B81DA1, 0x0135, 0x4D31, { 0x96, 0xD9, 0x6C, 0xBF, 0xC9, 0x67, 0x1A, 0x99 } }, 274 }, { { 0x64440491, 0x4C8B, 0x11D1, { 0x8B, 0x70, 0x08, 0x00, 0x36, 0xB1, 0x1A, 0x03 } }, 42 } };
    (void)unused;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    AcquireSRWLockExclusive(&lock);
    for (wchar_t *p; (p = detail_want);) {
        detail_want = NULL;
        ReleaseSRWLockExclusive(&lock);
        WIN32_FILE_ATTRIBUTE_DATA a = { 0 };
        FILETIME local = { 0 };
        IPropertyStore *store;
        uint32_t w = 0, h = 0;
        GetFileAttributesExW(p, GetFileExInfoStandard, &a);
        FileTimeToLocalFileTime(&a.ftLastWriteTime, &local);
        bool dir = a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY;
        // Reading a file that is only online would fetch it.
        if (!dir && !(a.dwFileAttributes & (FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS | FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_OFFLINE)) && SUCCEEDED(SHGetPropertyStoreFromParsingName(p, NULL, GPS_DEFAULT, &IID_IPropertyStore, (void **)&store))) {
            for (int i = 0; i < 4 && !(w && h); i += 2) { w = number(store, &keys[i]); h = number(store, &keys[i + 1]); }
            uint32_t held = number(store, &keys[4]), turned = number(store, &keys[5]);
            if ((held >= 5 && held <= 8) || turned == 90 || turned == 270) { uint32_t k = w; w = h; h = k; }
            IPropertyStore_Release(store);
        }
        free(p);
        AcquireSRWLockExclusive(&lock);
        if (detail_want) continue;
        detail.when = (uint64_t)local.dwHighDateTime << 32 | local.dwLowDateTime;
        detail.size = (uint64_t)a.nFileSizeHigh << 32 | a.nFileSizeLow;
        detail.w = w; detail.h = h; detail.dir = dir; detail.news = true;
        PostMessageW(layer_window(), MSG_FEED, 0, 0);
    }
    detail_busy = false;
    ReleaseSRWLockExclusive(&lock);
    CoUninitialize();
    return 0;
}

// Asks for the details of a file or folder. Only the last one that was asked for is answered.
void sb_detail(const uint8_t *path, size_t n) {
    wchar_t *p = n ? widen(path, n) : NULL;
    AcquireSRWLockExclusive(&lock);
    free(detail_want);
    detail_want = p;
    detail.news = false;
    bool begin = p && !detail_busy;
    if (begin) detail_busy = true;
    ReleaseSRWLockExclusive(&lock);
    if (begin) run(look_up, NULL);
}
// The date it was changed, its size, and the width and the height of a picture or a film. Returns whether there is something new.
uint32_t sb_detail_news(uint64_t *out, size_t n) {
    AcquireSRWLockExclusive(&lock);
    bool news = detail.news && n >= 4;
    if (news) { out[0] = detail.when; out[1] = detail.size; out[2] = detail.w; out[3] = detail.h; detail.news = false; }
    ReleaseSRWLockExclusive(&lock);
    return news;
}
