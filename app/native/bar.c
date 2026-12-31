// What the bar needs from Windows: open windows and pinned apps, their icons, live previews, and the state of the
// disk, memory, network, sound and battery.
#define COBJMACROS
#include <winsock2.h>
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <shellapi.h>
#include <propsys.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <winioctl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

HWND layer_window(void);
void layer_front(HWND h);
extern const ULONG_PTR keys_mark; // on keys that this program presses, see keys.c
int layer_px(int pt);
RECT layer_home(void);
HWND layer_here(void);
bool layer_ours(HWND h);
int layer_side(HWND h);
void layer_windows_changed(void);

enum { ICON = 64, ICONS = 240, ICONS_KEPT = 40, PINS = 40 };

bool words_marked(const uint8_t *s, size_t n);
size_t words_open(const uint8_t *s, size_t n, char *out, size_t cap);
const wchar_t *words_wide(const char *key);
static int widen(const uint8_t *s, size_t n, wchar_t *u, int cap) {
    int k = n ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, cap - 1) : 0;
    u[k] = 0;
    return k;
}

// ---- Windows and apps ----

typedef struct { uint8_t *out; size_t cap, at; HWND front; } List;

static void line(List *l, const wchar_t *a, const wchar_t *b, const wchar_t *c, const wchar_t *d) {
    wchar_t u[2600];
    int n = swprintf(u, 2600, L"%ls\t%ls\t%ls\t%ls\n", a, b, c, d);
    if (n > 0 && l->at + (size_t)n * 3 < l->cap) l->at += (size_t)WideCharToMultiByte(CP_UTF8, 0, u, n, (char *)l->out + l->at, (int)(l->cap - l->at), NULL, NULL);
}

static void flat(wchar_t *s) { for (; *s; s++) if (*s == L'\t' || *s == L'\n' || *s == L'\r') *s = L' '; }

static bool app_id(HWND h, wchar_t *out, int cap) {
    static const PROPERTYKEY key = { { 0x9f4c2855, 0x9f79, 0x4b39, { 0xa8, 0xd0, 0xe1, 0xd4, 0x2d, 0xe1, 0xd5, 0xf3 } }, 5 }; // PKEY_AppUserModel_ID
    IPropertyStore *p;
    PROPVARIANT v = { 0 };
    bool ok = false;
    if (FAILED(SHGetPropertyStoreForWindow(h, &IID_IPropertyStore, (void **)&p))) return false;
    if (SUCCEEDED(IPropertyStore_GetValue(p, &key, &v)) && v.vt == VT_LPWSTR) { swprintf(out, (size_t)cap, L"shell:AppsFolder\\%ls", v.pwszVal); ok = true; }
    PropVariantClear(&v);
    IPropertyStore_Release(p);
    return ok;
}

// The taskbar of Windows keeps windows of one program together and shows the icon of its file. So ours have names of
// their own there, with the icon, the name and the command for a pinned one.
void taskbar_as(HWND h, bool tasks) {
    static const GUID set = { 0x9f4c2855, 0x9f79, 0x4b39, { 0xa8, 0xd0, 0xe1, 0xd4, 0x2d, 0xe1, 0xd5, 0xf3 } };
    wchar_t me[MAX_PATH], v[4][MAX_PATH + 40];
    static const DWORD ids[] = { 2, 4, 3, 5 }; // RelaunchCommand, RelaunchDisplayNameResource, RelaunchIconResource, ID
    IPropertyStore *s;
    GetModuleFileNameW(NULL, me, MAX_PATH);
    swprintf(v[0], MAX_PATH + 40, L"\"%ls\" %ls", me, tasks ? L"--tasks" : L"--files \"\"");
    wcscpy(v[1], words_wide(tasks ? "Task Manager" : "File Explorer"));
    wcscpy(v[2], tasks ? L"%SystemRoot%\\System32\\Taskmgr.exe,0" : L"%SystemRoot%\\explorer.exe,0");
    wcscpy(v[3], tasks ? L"BloodySmooth.Tasks" : L"BloodySmooth.Folders");
    if (FAILED(SHGetPropertyStoreForWindow(h, &IID_IPropertyStore, (void **)&s))) return;
    for (int i = 0; i < 4; i++) {
        PROPERTYKEY key = { set, ids[i] };
        PROPVARIANT p = { .vt = VT_LPWSTR, .pwszVal = v[i] };
        IPropertyStore_SetValue(s, &key, &p);
    }
    IPropertyStore_Commit(s);
    IPropertyStore_Release(s);
}

// Whether a window is one that a taskbar shows.
static bool is_app(HWND h) {
    LONG ex = GetWindowLongW(h, GWL_EXSTYLE);
    int cloaked = 0;
    if (!IsWindowVisible(h) || layer_ours(h)) return false;
    // For pictures: only the windows of one program are there.
    static int only = -1;
    DWORD pid;
    if (only < 0) { const wchar_t *s = _wgetenv(L"BLOODY_SMOOTH_TEST_APPS"); only = s ? _wtoi(s) : 0; }
    if (only && (!GetWindowThreadProcessId(h, &pid) || (int)pid != only)) return false;
    if (!(ex & WS_EX_APPWINDOW) && (GetWindow(h, GW_OWNER) || (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)))) return false;
    DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked);
    return !cloaked && GetWindowTextLengthW(h);
}

// The program of a window, by its file. Apps from the Store that share one are told apart by their own name.
bool window_program(HWND h, wchar_t *path) {
    DWORD pid = 0, n = 1024;
    GetWindowThreadProcessId(h, &pid);
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    bool ok = proc && QueryFullProcessImageNameW(proc, 0, path, &n);
    if (proc) CloseHandle(proc);
    if (!ok) return false;
    const wchar_t *file = wcsrchr(path, L'\\');
    wchar_t kind[40] = L"";
    GetClassNameW(h, kind, 40);
    // Our own windows count as those of Windows whose place they take: the task manager and Explorer. They are known
    // by their kind, so that one of another version, under another file name, does not show up with our icon.
    if (GetPropW(h, L"BloodySmoothTasks")) { path[GetSystemDirectoryW(path, 900)] = 0; wcscat(path, L"\\Taskmgr.exe"); }
    else if (!wcscmp(kind, L"BloodySmooth") || (file && !_wcsicmp(file, L"\\explorer.exe"))) wcscpy(path, L"explorer");
    else if (file && !_wcsicmp(file, L"\\ApplicationFrameHost.exe") && !app_id(h, path, 1024)) return false;
    return true;
}

static BOOL CALLBACK each_window(HWND h, LPARAM p) {
    List *l = (List *)p;
    wchar_t title[300], path[1024], num[24];
    if (!is_app(h) || !GetWindowTextW(h, title, 290)) return TRUE;
    if (!window_program(h, path)) return TRUE;
    flat(title);
    swprintf(num, 24, L"%llu", (unsigned long long)(uintptr_t)h);
    size_t k = wcslen(title);
    swprintf(title + k, 300 - k, L"\t%d", layer_side(h));
    line(l, num, path, h == l->front ? L"1" : L"0", title);
    return TRUE;
}

void desk_look(void);

// The windows a taskbar shows, the front one first: number, app, whether it has the focus, title, screen.
uint64_t sb_windows(uint8_t *out, size_t cap) {
    List l = { out, cap, 0, GetForegroundWindow() };
    EnumWindows(each_window, (LPARAM)&l);
    desk_look();
    return l.at;
}

static BOOL CALLBACK in_way(HWND h, LPARAM p) {
    RECT *bar = (RECT *)p, r, both;
    if (IsIconic(h) || !is_app(h)) return TRUE;
    // A test has windows of its own to go by, whatever else is open.
    static int only = -1;
    DWORD pid;
    if (only < 0) { const wchar_t *s = _wgetenv(L"BLOODY_SMOOTH_TEST_PID"); only = s ? _wtoi(s) : 0; }
    if (only && (!GetWindowThreadProcessId(h, &pid) || (int)pid != only)) return TRUE;
    // The frame as it is seen, without the invisible border that windows are resized with.
    if (FAILED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r)) || !IntersectRect(&both, &r, bar)) return TRUE;
    SetRectEmpty(bar);
    return FALSE;
}

// Whether a window of an app reaches into the place of the bar.
uint32_t sb_in_way(void) {
    RECT bar = layer_home();
    EnumWindows(in_way, (LPARAM)&bar);
    return IsRectEmpty(&bar) != 0;
}

static void CALLBACK moved(HWINEVENTHOOK k, DWORD what, HWND h, LONG object, LONG child, DWORD thread, DWORD ms) {
    (void)k; (void)what; (void)h; (void)object; (void)child; (void)thread; (void)ms;
    layer_windows_changed();
}

// Tells when a window was moved, too, for as long as the bar goes out of the way of windows.
void sb_dodge(uint32_t on) {
    static HWINEVENTHOOK hook;
    if (on && !hook) hook = SetWinEventHook(EVENT_SYSTEM_MOVESIZEEND, EVENT_SYSTEM_MOVESIZEEND, NULL, moved, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    if (!on && hook) { UnhookWinEvent(hook); hook = NULL; }
}

// Where a pinned shortcut stands in the order of the taskbar, which Windows keeps as a list of file names among other data.
static int pin_place(const wchar_t *name) {
    static uint8_t data[65536];
    static DWORD n;
    size_t len = wcslen(name) * 2;
    if (!n) { n = sizeof data; if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Taskband", L"Favorites", RRF_RT_REG_BINARY, NULL, data, &n)) n = 1; }
    for (size_t i = 0; i + len <= n; i++) if (!memcmp(data + i, name, len)) return (int)i;
    return 65536;
}

// The apps pinned to the taskbar of Windows: shortcut, app, name.
uint64_t sb_pins(uint8_t *out, size_t cap) {
    List l = { out, cap, 0, NULL };
    wchar_t dir[MAX_PATH], find[MAX_PATH + 80];
    WIN32_FIND_DATAW f, all[PINS];
    int count = 0;
    IShellLinkW *link;
    IPersistFile *file;
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, dir))) return 0;
    wcscat(dir, L"\\Microsoft\\Internet Explorer\\Quick Launch\\User Pinned\\TaskBar");
    swprintf(find, MAX_PATH + 80, L"%ls\\*.lnk", dir);
    line(&l, L"explorer", L"explorer", words_wide("File Explorer"), L"");
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&link))) return l.at;
    HANDLE h = FindFirstFileW(find, &f);
    if (h != INVALID_HANDLE_VALUE) { do all[count++] = f; while (count < PINS && FindNextFileW(h, &f)); FindClose(h); }
    for (int i = 1; i < count; i++) for (int k = i; k && pin_place(all[k].cFileName) < pin_place(all[k - 1].cFileName); k--) { f = all[k]; all[k] = all[k - 1]; all[k - 1] = f; }
    if (SUCCEEDED(IShellLinkW_QueryInterface(link, &IID_IPersistFile, (void **)&file))) {
        for (int i = 0; i < count; i++) {
            wchar_t lnk[MAX_PATH * 2], to[MAX_PATH] = { 0 }, *name = all[i].cFileName;
            swprintf(lnk, MAX_PATH * 2, L"%ls\\%ls", dir, name);
            if (FAILED(IPersistFile_Load(file, lnk, STGM_READ)) || IShellLinkW_GetPath(link, to, MAX_PATH, NULL, 0) != S_OK || !*to) continue;
            const wchar_t *base = wcsrchr(to, L'\\');
            if (base && !_wcsicmp(base, L"\\explorer.exe")) continue;
            name[wcslen(name) - 4] = 0;
            line(&l, lnk, to, name, L"");
        }
        IPersistFile_Release(file);
    }
    IShellLinkW_Release(link);
    return l.at;
}

void sb_show(uint64_t id) {
    HWND h = (HWND)(uintptr_t)id;
    if (IsIconic(h)) ShowWindowAsync(h, SW_RESTORE);
    layer_front(h);
}
void sb_minimize(uint64_t id) { ShowWindowAsync((HWND)(uintptr_t)id, SW_MINIMIZE); }
void sb_end(uint64_t id) { PostMessageW((HWND)(uintptr_t)id, WM_CLOSE, 0, 0); }

void sb_launch(const uint8_t *s, size_t n) {
    wchar_t u[1024];
    // A test only wants to know which settings would be opened.
    const wchar_t *test = _wgetenv(L"BLOODY_SMOOTH_TEST_LAUNCH");
    FILE *f = test && n >= 12 && !memcmp(s, "ms-settings:", 12) ? _wfopen(test, L"ab") : NULL;
    if (f) { fwrite(s, 1, n, f); fputc('\n', f); fclose(f); return; }
    if (n < 1000 && widen(s, n, u, 1024)) ShellExecuteW(NULL, NULL, u, NULL, NULL, SW_SHOWNORMAL);
}

// Presses the Windows key, together with a letter if there is one.
void sb_win_key(uint32_t letter) {
    INPUT i[4] = { 0 };
    int n = 0;
    for (int k = 0; k < 4; k++) { i[k].type = INPUT_KEYBOARD; i[k].ki.dwExtraInfo = keys_mark; }
    i[n++].ki.wVk = VK_LWIN;
    if (letter) { i[n++].ki.wVk = (WORD)letter; i[n].ki.wVk = (WORD)letter; i[n++].ki.dwFlags = KEYEVENTF_KEYUP; }
    i[n].ki.wVk = VK_LWIN; i[n++].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput((UINT)n, i, sizeof *i);
}

// ---- Icons ----

enum { WANTED, LOADING, READY };
static struct { wchar_t *app; uint32_t *px; uint32_t number; int state; } icons[ICONS];
static int icon_count;
static void forget_icons(int keep) { while (icon_count > keep) { icon_count--; free(icons[icon_count].app); free(icons[icon_count].px); } }

static bool picture(const wchar_t *path, int size, SIIGBF how, uint32_t *px) {
    IShellItemImageFactory *f;
    HBITMAP b = NULL;
    BITMAP info;
    if (FAILED(SHCreateItemFromParsingName(path, NULL, &IID_IShellItemImageFactory, (void **)&f))) return false;
    SIZE want = { size, size };
    HRESULT hr = IShellItemImageFactory_GetImage(f, want, how, &b);
    // Right after the start Windows may still be getting its icons ready, and then the first one has to be asked for again.
    for (int i = 0; i < 40 && hr == E_PENDING; i++) { Sleep(25); hr = IShellItemImageFactory_GetImage(f, want, how, &b); }
    IShellItemImageFactory_Release(f);
    if (FAILED(hr)) return false;
    memset(px, 0, (size_t)size * size * 4);
    GetObjectW(b, sizeof info, &info);
    int w = info.bmWidth, h = abs(info.bmHeight);
    uint32_t *all = w <= size && h <= size ? malloc((size_t)w * h * 4) : NULL;
    if (all) {
        BITMAPINFO bi = { .bmiHeader = { .biSize = sizeof(BITMAPINFOHEADER), .biWidth = w, .biHeight = -h, .biPlanes = 1, .biBitCount = 32 } };
        HDC dc = GetDC(NULL);
        GetDIBits(dc, b, 0, (UINT)h, all, &bi, DIB_RGB_COLORS);
        ReleaseDC(NULL, dc);
        for (int y = 0; y < h; y++) memcpy(px + (size_t)(y + (size - h) / 2) * size + (size - w) / 2, all + (size_t)y * w, (size_t)w * 4);
        free(all);
    }
    DeleteObject(b);
    return all != NULL;
}

bool steam_icon(const wchar_t *app, wchar_t *path);
uint32_t *clip_read(const wchar_t *path, int w, int h);

static uint32_t *load_icon(const wchar_t *app) {
    wchar_t path[1024];
    if (!wcscmp(app, L"explorer")) { GetWindowsDirectoryW(path, 900); wcscat(path, L"\\explorer.exe"); }
    else if (wcsncmp(app, L"steam:", 6) || !steam_icon(app, path)) wcscpy(path, app);
    else if (wcslen(path) > 4 && !_wcsicmp(path + wcslen(path) - 4, L".jpg")) return clip_read(path, ICON, ICON);
    uint32_t *px = malloc(ICON * ICON * 4);
    if (px && !picture(path, ICON, SIIGBF_ICONONLY, px)) { free(px); px = NULL; }
    return px;
}

const uint32_t *home_art(void);
const uint32_t *tray_art(const wchar_t *name);
void sb_sky_paint(int32_t kind, uint32_t *out, size_t n);

// The weather for a name like "sky:3". `sky_read.blood` paints each kind once, and it stays.
static const uint32_t *sky_art(const wchar_t *name) {
    enum { SIDE = 64, KINDS = 9 };
    static uint32_t *made[KINDS];
    int kind = _wtoi(name + 4);
    if (kind < 0 || kind >= KINDS) return NULL;
    if (!made[kind] && (made[kind] = malloc(SIDE * SIDE * sizeof(uint32_t)))) sb_sky_paint(kind, made[kind], SIDE * SIDE);
    return made[kind];
}

static SRWLOCK icon_lock = SRWLOCK_INIT;
static bool icon_thread;

// Loads the icons that were asked for without waiting, and ends when there are no more.
static DWORD WINAPI load_icons(void *unused) {
    (void)unused;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    for (;;) {
        wchar_t path[1024] = { 0 };
        uint32_t number = 0;
        AcquireSRWLockExclusive(&icon_lock);
        for (int i = 0; i < icon_count && !number; i++) if (icons[i].state == WANTED) { icons[i].state = LOADING; number = icons[i].number; wcscpy(path, icons[i].app); }
        if (!number) icon_thread = false;
        ReleaseSRWLockExclusive(&icon_lock);
        if (!number) break;
        uint32_t *px = load_icon(path);
        AcquireSRWLockExclusive(&icon_lock);
        for (int i = 0; i < icon_count; i++) if (icons[i].number == number) { icons[i].px = px; icons[i].state = READY; px = NULL; break; }
        ReleaseSRWLockExclusive(&icon_lock);
        free(px);
        PostMessageW(layer_window(), WM_APP + 5, 0, 0);
    }
    CoUninitialize();
    return 0;
}

// The icon of an app or file, ICON pixels wide, with colours multiplied by alpha. NULL when there is none, or none yet.
// Pictures are only ever freed on the window's own thread, so the caller can use one until it asks for the next.
const uint32_t *bar_icon(const uint8_t *app, size_t n, bool wait) {
    static uint32_t numbers;
    wchar_t u[1024];
    const uint32_t *found = NULL;
    if (n > 1000) return NULL;
    widen(app, n, u, 1024);
    if (!wcscmp(u, L"cover")) return home_art();
    if (!wcsncmp(u, L"tray:", 5)) return tray_art(u);
    if (!wcsncmp(u, L"sky:", 4)) return sky_art(u);
    AcquireSRWLockExclusive(&icon_lock);
    int i = 0;
    while (i < icon_count && wcscmp(icons[i].app, u)) i++;
    if (i < icon_count) found = icons[i].px;
    else {
        if (icon_count == ICONS) forget_icons(ICONS_KEPT);
        i = icon_count++;
        icons[i].app = _wcsdup(u);
        icons[i].number = ++numbers;
        icons[i].px = NULL;
        icons[i].state = wait ? READY : WANTED;
        if (wait) found = icons[i].px = load_icon(u);
        else if (!icon_thread) {
            HANDLE h = CreateThread(NULL, 0, load_icons, NULL, 0, NULL);
            icon_thread = h != NULL;
            if (h) CloseHandle(h);
        }
    }
    ReleaseSRWLockExclusive(&icon_lock);
    return found;
}

// Loads an icon ahead of its use.
void sb_icon_ahead(const uint8_t *app, size_t n) { bar_icon(app, n, false); }

// Frees the icons that only Start shows further down.
void sb_icons_forget(void) {
    AcquireSRWLockExclusive(&icon_lock);
    forget_icons(ICONS_KEPT);
    ReleaseSRWLockExclusive(&icon_lock);
}

// A lively colour that goes with a picture, ICON by ICON pixels as covers are, too, or 0 when there is hardly any colour in it.
static uint32_t lively(const uint32_t *px) {
    double best = 0, sum[24] = { 0 };
    int at = -1;
    for (int i = 0; i < ICON * ICON; i++) {
        int r = px[i] >> 16 & 255, g = px[i] >> 8 & 255, b = px[i] & 255, hi = max(r, max(g, b)), lo = min(r, min(g, b)), d = hi - lo;
        if (d < 24) continue;
        double h = hi == r ? (double)(g - b) / d : hi == g ? 2 + (double)(b - r) / d : 4 + (double)(r - g) / d;
        if (h < 0) h += 6;
        sum[(int)(h * 4) % 24] += (double)d * d / hi;
    }
    for (int i = 0; i < 24; i++) { double s = sum[i] + (sum[(i + 1) % 24] + sum[(i + 23) % 24]) / 2; if (s > best) { best = s; at = i; } }
    if (at < 0 || best < 2000) return 0;
    double h = (at + 0.5) / 4, x = h - 2 * (int)(h / 2) - 1, c = 0.66 * 0.96, m = 0.96 - c;
    x = c * (1 - (x < 0 ? -x : x));
    double rgb[6][3] = { { c, x, 0 }, { x, c, 0 }, { 0, c, x }, { 0, x, c }, { x, 0, c }, { c, 0, x } }, *k = rgb[(int)h % 6];
    return 0xFF000000 | (uint32_t)((k[0] + m) * 255) << 16 | (uint32_t)((k[1] + m) * 255) << 8 | (uint32_t)((k[2] + m) * 255);
}

// The colour that goes with the wallpaper (0), or the accent colour of Windows (1), also when the wallpaper is grey.
// 2 is the colour of the cover of what plays, or 0 when it has none.
uint32_t sb_accent(uint32_t of) {
    static uint32_t px[ICON * ICON];
    wchar_t path[MAX_PATH] = { 0 };
    if (of == 2) { const uint32_t *cover = home_art(); return cover ? lively(cover) : 0; }
    SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, path, 0);
    uint32_t found = !of && *path && picture(path, ICON, SIIGBF_THUMBNAILONLY, px) ? lively(px) : 0;
    if (found) return found;
    DWORD c = 0xFFD77800, n = sizeof c;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", L"AccentColor", RRF_RT_REG_DWORD, NULL, &c, &n);
    return 0xFF000000 | (c & 255) << 16 | (c & 0xFF00) | (c >> 16 & 255);
}

// ---- Live previews ----

enum { TILES = 6, TILE_W = 208, TILE_H = 126, TILE_HEAD = 30, GAP = 8 };
enum { TIMER_SHOW = 1, TIMER_HIDE, TIMER_ESCAPE };
static HWND peek;
bool layer_lit(void);
const wchar_t *layer_face(void);
static struct { HWND win; HTHUMBNAIL thumb; } tiles[TILES], next[TILES];
static HWND over_bar; // the bar that a preview or a name belongs to
static int tile_count, next_count, peek_x, hot_tile = -1;
static bool hot_close;

static void drop_tiles(void) { for (int i = 0; i < tile_count; i++) if (tiles[i].thumb) DwmUnregisterThumbnail(tiles[i].thumb); tile_count = 0; }
// The window that is dragged by its preview, where it was before, and where on it the pointer is.
static HWND carried;
static WINDOWPLACEMENT was;
static HMONITOR was_on;
static POINT press, grip;
static int press_tile = -1;
extern volatile LONG preview_drag;

static void hide_peek(void) { if (carried) return; press_tile = -1; KillTimer(peek, TIMER_SHOW); KillTimer(peek, TIMER_HIDE); drop_tiles(); ShowWindow(peek, SW_HIDE); }

static RECT tile(int i) { int x = layer_px(GAP + i * (TILE_W + GAP)); return (RECT){ x, layer_px(GAP), x + layer_px(TILE_W), layer_px(GAP + TILE_HEAD + TILE_H) }; }

static void show_peek(void) {
    RECT bar;
    if (carried) return;
    drop_tiles();
    GetWindowRect(over_bar, &bar);
    int w = layer_px(GAP + next_count * (TILE_W + GAP)), h = layer_px(GAP * 2 + TILE_HEAD + TILE_H), x = bar.left + peek_x - w / 2;
    MONITORINFO mi = { sizeof mi };
    GetMonitorInfoW(MonitorFromWindow(over_bar, MONITOR_DEFAULTTONEAREST), &mi);
    x = max(mi.rcWork.left + 8, min(x, mi.rcWork.right - w - 8));
    tile_count = next_count;
    hot_tile = -1;
    for (int i = 0; i < tile_count; i++) {
        tiles[i] = next[i];
        RECT r = tile(i);
        SIZE s = { 1, 1 };
        if (FAILED(DwmRegisterThumbnail(peek, tiles[i].win, &tiles[i].thumb))) { tiles[i].thumb = NULL; continue; }
        DwmQueryThumbnailSourceSize(tiles[i].thumb, &s);
        r.top += layer_px(TILE_HEAD); r.left += layer_px(4); r.right -= layer_px(4); r.bottom -= layer_px(4);
        int rw = r.right - r.left, rh = r.bottom - r.top, tw = rw, th = s.cx ? MulDiv(rw, s.cy, s.cx) : rh;
        if (th > rh) { th = rh; tw = s.cy ? MulDiv(rh, s.cx, s.cy) : rw; }
        r.left += (rw - tw) / 2; r.top += (rh - th) / 2; r.right = r.left + tw; r.bottom = r.top + th;
        DWM_THUMBNAIL_PROPERTIES p = { .dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_SOURCECLIENTAREAONLY, .rcDestination = r, .fVisible = TRUE };
        DwmUpdateThumbnailProperties(tiles[i].thumb, &p);
    }
    // Above the bar, or below it when that is at the top.
    int y = bar.top + bar.bottom < mi.rcWork.top + mi.rcWork.bottom ? bar.bottom + layer_px(8) : bar.top - h - layer_px(8);
    SetWindowPos(peek, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(peek, NULL, TRUE);
}

static void carry_to(POINT p) { SetWindowPos(carried, NULL, p.x - grip.x, p.y - grip.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS); }

// The window itself takes the place of its preview and follows the pointer.
static void carry_off(int i, POINT p) {
    HWND h = tiles[i].win;
    was = (WINDOWPLACEMENT){ .length = sizeof was };
    if (!GetWindowPlacement(h, &was)) return;
    was_on = MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST);
    int w = was.rcNormalPosition.right - was.rcNormalPosition.left;
    grip = (POINT){ w / 2, layer_px(16) };
    if (was.showCmd != SW_SHOWNORMAL) {
        WINDOWPLACEMENT now = was;
        now.showCmd = SW_SHOWNOACTIVATE;
        now.flags = WPF_ASYNCWINDOWPLACEMENT;
        SetWindowPlacement(h, &now);
    }
    // The previews only go out of sight, because a window that is hidden loses the mouse.
    drop_tiles();
    SetWindowPos(peek, NULL, -32000, -32000, 1, 1, SWP_NOZORDER | SWP_NOACTIVATE);
    carried = h;
    preview_drag = 1;
    SetTimer(peek, TIMER_ESCAPE, 30, NULL);
    layer_front(h);
    carry_to(p);
}

// Lets go of it. At the top edge it fills the screen, as it also does on another screen when it did so before.
static void put_down(bool stays) {
    HWND h = carried;
    POINT p;
    if (!h) return;
    carried = NULL;
    preview_drag = 0;
    KillTimer(peek, TIMER_ESCAPE);
    if (GetCapture() == peek) ReleaseCapture();
    hide_peek();
    if (!stays) { was.flags |= WPF_ASYNCWINDOWPLACEMENT; SetWindowPlacement(h, &was); return; }
    GetCursorPos(&p);
    MONITORINFO mi = { .cbSize = sizeof mi };
    HMONITOR on = MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST);
    bool filled = was.showCmd == SW_SHOWMAXIMIZED || (was.showCmd == SW_SHOWMINIMIZED && was.flags & WPF_RESTORETOMAXIMIZED);
    if (GetWindowLongW(h, GWL_STYLE) & WS_MAXIMIZEBOX && GetMonitorInfoW(on, &mi) && (p.y <= mi.rcMonitor.top + 2 || (filled && on != was_on))) ShowWindowAsync(h, SW_MAXIMIZE);
}

static LRESULT CALLBACK peek_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_TIMER: {
        POINT p;
        RECT r;
        if (w == TIMER_ESCAPE) { if (preview_drag == 2 || GetAsyncKeyState(VK_ESCAPE) < 0) put_down(false); return 0; }
        KillTimer(h, w);
        if (w == TIMER_SHOW) { show_peek(); return 0; }
        GetCursorPos(&p); GetWindowRect(h, &r);
        if (!PtInRect(&r, p)) hide_peek();
        return 0;
    }
    case WM_MOUSEMOVE: {
        POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        int hot = -1;
        if (carried) { GetCursorPos(&p); carry_to(p); return 0; }
        if (press_tile >= 0 && w & MK_LBUTTON) {
            if (abs(p.x - press.x) > 6 || abs(p.y - press.y) > 6) { int i = press_tile; press_tile = -1; ClientToScreen(h, &p); carry_off(i, p); }
            return 0;
        }
        for (int i = 0; i < tile_count; i++) { RECT r = tile(i); if (PtInRect(&r, p)) hot = i; }
        RECT r = tile(hot < 0 ? 0 : hot);
        bool close = hot >= 0 && p.x > r.right - layer_px(28) && p.y < r.top + layer_px(TILE_HEAD);
        KillTimer(h, TIMER_HIDE);
        TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 };
        TrackMouseEvent(&t);
        if (hot != hot_tile || close != hot_close) { hot_tile = hot; hot_close = close; InvalidateRect(h, NULL, TRUE); }
        return 0;
    }
    case WM_MOUSELEAVE: if (carried || press_tile >= 0) return 0; SetTimer(h, TIMER_HIDE, 250, NULL); return 0;
    case WM_LBUTTONDOWN:
        if (hot_tile < 0 || hot_tile >= tile_count || hot_close) return 0;
        press_tile = hot_tile;
        press = (POINT){ GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        SetCapture(h);
        return 0;
    case WM_CAPTURECHANGED: if (carried) put_down(true); press_tile = -1; return 0;
    case WM_LBUTTONUP: case WM_MBUTTONUP:
        if (carried) { put_down(true); return 0; }
        if (GetCapture() == h) ReleaseCapture();
        if (hot_tile < 0 || hot_tile >= tile_count) return 0;
        if (hot_close || m == WM_MBUTTONUP) { PostMessageW(tiles[hot_tile].win, WM_CLOSE, 0, 0); hide_peek(); }
        else { HWND to = tiles[hot_tile].win; hide_peek(); sb_show((uint64_t)(uintptr_t)to); }
        return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: {
        RECT r;
        GetClientRect(h, &r);
        HBRUSH b = CreateSolidBrush(layer_lit() ? 0xF3F0F1 : 0x241E20);
        FillRect((HDC)w, &r, b);
        DeleteObject(b);
        return 1;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        LOGFONTW lf = { .lfHeight = -layer_px(12), .lfWeight = 400, .lfQuality = CLEARTYPE_QUALITY, };
        wcscpy(lf.lfFaceName, layer_face());
        HFONT text = CreateFontIndirectW(&lf);
        lf.lfHeight = -layer_px(9);
        wcscpy(lf.lfFaceName, L"Segoe Fluent Icons");
        HFONT sign = CreateFontIndirectW(&lf);
        HGDIOBJ old = SelectObject(dc, text);
        SetBkMode(dc, TRANSPARENT);
        for (int i = 0; i < tile_count; i++) {
            RECT r = tile(i);
            wchar_t t[200];
            if (i == hot_tile) { HBRUSH b = CreateSolidBrush(layer_lit() ? 0xE2DEE0 : 0x3A3336); FillRect(dc, &r, b); DeleteObject(b); }
            r.bottom = r.top + layer_px(TILE_HEAD); r.left += layer_px(8); r.right -= layer_px(30);
            SelectObject(dc, text);
            SetTextColor(dc, layer_lit() ? 0x1C1A1A : 0xF2F2F2);
            DrawTextW(dc, t, GetWindowTextW(tiles[i].win, t, 200), &r, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
            r.left = r.right; r.right += layer_px(28);
            SelectObject(dc, sign);
            SetTextColor(dc, i == hot_tile && hot_close ? 0x7070FF : layer_lit() ? 0x66605E : 0xA6A0A0);
            DrawTextW(dc, L"\xE711", 1, &r, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        }
        SelectObject(dc, old);
        DeleteObject(text); DeleteObject(sign);
        EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}

// ---- The name of what the pointer is on ----

static HWND label;
static wchar_t label_text[200];
static int label_x, label_y; // the second is below 0 for a name above the whole bar

static HFONT label_font(void) {
    LOGFONTW lf = { .lfHeight = -layer_px(12), .lfWeight = 400, .lfQuality = CLEARTYPE_QUALITY };
    wcscpy(lf.lfFaceName, layer_face());
    return CreateFontIndirectW(&lf);
}

static void hide_label(void) { if (label) { KillTimer(label, TIMER_SHOW); ShowWindow(label, SW_HIDE); } }

static void show_label(void) {
    RECT bar;
    SIZE s = { 0 };
    HDC dc = GetDC(label);
    HFONT font = label_font();
    HGDIOBJ old = SelectObject(dc, font);
    GetTextExtentPoint32W(dc, label_text, (int)wcslen(label_text), &s);
    SelectObject(dc, old); DeleteObject(font); ReleaseDC(label, dc);
    GetWindowRect(over_bar, &bar);
    MONITORINFO mi = { sizeof mi };
    GetMonitorInfoW(MonitorFromWindow(over_bar, MONITOR_DEFAULTTONEAREST), &mi);
    int w = min(s.cx + layer_px(22), layer_px(360)), h = layer_px(30), x = bar.left + label_x - w / 2;
    x = max(mi.rcWork.left + 8, min(x, mi.rcWork.right - w - 8));
    int y = bar.top + bar.bottom < mi.rcWork.top + mi.rcWork.bottom ? bar.bottom + layer_px(8) : bar.top - h - layer_px(8);
    if (label_y >= 0) y = bar.top + label_y - h - layer_px(6);
    SetWindowPos(label, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(label, NULL, TRUE);
    UpdateWindow(label);
}

static LRESULT CALLBACK label_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TIMER) { KillTimer(h, w); show_label(); return 0; }
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) {
        PAINTSTRUCT ps;
        RECT r;
        HDC dc = BeginPaint(h, &ps);
        GetClientRect(h, &r);
        HBRUSH b = CreateSolidBrush(layer_lit() ? 0xF3F0F1 : 0x241E20);
        FillRect(dc, &r, b);
        DeleteObject(b);
        HFONT font = label_font();
        HGDIOBJ old = SelectObject(dc, font);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, layer_lit() ? 0x1C1A1A : 0xF2F2F2);
        InflateRect(&r, -layer_px(8), 0);
        DrawTextW(dc, label_text, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(dc, old); DeleteObject(font);
        EndPaint(h, &ps);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// Shows a name above x after a moment, or at once when another name is there. Inside a panel y tells where, else it is -1.
void sb_name(const uint8_t *s, size_t n, int32_t x, int32_t y) {
    char open[1200];
    if (words_marked(s, n)) { n = words_open(s, n, open, sizeof open); s = (const uint8_t *)open; }
    if (n > 590) n = 590;
    while (n == 590 && (s[n - 1] & 0xC0) == 0x80) n--;
    if (!widen(s, n, label_text, 200)) label_text[0] = 0;
    if (!label) {
        WNDCLASSW c = { .lpfnWndProc = label_proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"BloodySmoothName" };
        RegisterClassW(&c);
        label = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, c.lpszClassName, L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, c.hInstance, NULL);
        int round = 3;
        DwmSetWindowAttribute(label, 33, &round, sizeof round); // DWMWA_WINDOW_CORNER_PREFERENCE
    }
    over_bar = layer_here();
    label_x = layer_px(x);
    label_y = y < 0 ? -1 : layer_px(y);
    SetTimer(label, TIMER_SHOW, IsWindowVisible(label) ? 30 : 380, NULL);
}

// Shows these windows above x after a moment, or at once when other previews are on the screen.
void sb_peek(const uint8_t *list, size_t n, int32_t x) {
    char s[256];
    if (n > 250) n = 250;
    hide_label();
    memcpy(s, list, n);
    s[n] = 0;
    if (!peek) {
        WNDCLASSW c = { .lpfnWndProc = peek_proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"BloodySmoothPeek", .hCursor = LoadCursorW(NULL, IDC_ARROW) };
        RegisterClassW(&c);
        peek = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, c.lpszClassName, L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, c.hInstance, NULL);
        int round = 2;
        DwmSetWindowAttribute(peek, 33, &round, sizeof round); // DWMWA_WINDOW_CORNER_PREFERENCE
    }
    over_bar = layer_here();
    next_count = 0;
    for (char *p = s; *p && next_count < TILES;) {
        next[next_count].win = (HWND)(uintptr_t)strtoull(p, &p, 10);
        next[next_count++].thumb = NULL;
        while (*p && (*p < '0' || *p > '9')) p++;
    }
    peek_x = layer_px(x);
    KillTimer(peek, TIMER_HIDE);
    SetTimer(peek, TIMER_SHOW, IsWindowVisible(peek) ? 40 : 380, NULL);
}

void sb_peek_hide(uint32_t now) {
    hide_label();
    if (!peek) return;
    KillTimer(peek, TIMER_SHOW);
    if (now) hide_peek(); else SetTimer(peek, TIMER_HIDE, 250, NULL);
}

// ---- The state of the computer ----

// Bytes: disk with Windows free, all of it, memory in use, all of it.
void sb_space(uint64_t *out, size_t n) {
    ULARGE_INTEGER left = { 0 }, all = { 0 };
    MEMORYSTATUSEX m = { .dwLength = sizeof m };
    wchar_t win[MAX_PATH];
    if (n < 4) return;
    GetWindowsDirectoryW(win, MAX_PATH);
    win[3] = 0;
    GetDiskFreeSpaceExW(win, &left, &all, NULL);
    GlobalMemoryStatusEx(&m);
    out[0] = left.QuadPart; out[1] = all.QuadPart; out[2] = m.ullTotalPhys - m.ullAvailPhys; out[3] = m.ullTotalPhys;
}

// How busy the disk with Windows was since the last time, in percent. Asking for the counters needs no rights.
uint32_t sb_disk_busy(void) {
    static HANDLE disk = INVALID_HANDLE_VALUE;
    static LONGLONG idle, when;
    DISK_PERFORMANCE d;
    DWORD got;
    if (disk == INVALID_HANDLE_VALUE) {
        wchar_t win[MAX_PATH], name[8] = L"\\\\.\\C:";
        if (GetWindowsDirectoryW(win, MAX_PATH)) name[4] = win[0];
        disk = CreateFileW(name, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        when = 0;
    }
    if (disk == INVALID_HANDLE_VALUE || !DeviceIoControl(disk, IOCTL_DISK_PERFORMANCE, NULL, 0, &d, sizeof d, &got, NULL)) return 0;
    LONGLONG rest = d.IdleTime.QuadPart - idle, all = d.QueryTime.QuadPart - when;
    bool first = !when;
    idle = d.IdleTime.QuadPart; when = d.QueryTime.QuadPart;
    if (first || all <= 0 || rest < 0 || rest >= all) return 0;
    return (uint32_t)((all - rest) * 100 / all);
}

// Percent, and 256 while charging. 512 means there is no battery.
uint32_t sb_battery(void) {
    SYSTEM_POWER_STATUS s;
    if (!GetSystemPowerStatus(&s) || s.BatteryFlag & 128 || s.BatteryLifePercent > 100) return 512;
    return s.BatteryLifePercent | (s.ACLineStatus == 1 ? 256u : 0);
}

// 0 without a network, 1 over Wi-Fi, 2 over a cable. It only looks at the routes; nothing is sent.
uint32_t sb_net(void) {
    DWORD i;
    MIB_IFROW r = { 0 };
    if (GetBestInterface(0x08080808, &i) != NO_ERROR) return 0;
    r.dwIndex = i;
    return GetIfEntry(&r) == NO_ERROR && r.dwType == IF_TYPE_IEEE80211 ? 1 : 2;
}

// Bytes a second that came and went since the last time.
void sb_net_rate(uint64_t *out, size_t n) {
    static uint64_t in, sent;
    static ULONGLONG then;
    static DWORD last;
    DWORD i;
    MIB_IF_ROW2 r = { 0 };
    if (n < 2) return;
    out[0] = out[1] = 0;
    if (GetBestInterface(0x08080808, &i) != NO_ERROR) { last = 0; return; }
    r.InterfaceIndex = i;
    if (GetIfEntry2(&r) != NO_ERROR) { last = 0; return; }
    ULONGLONG now = GetTickCount64();
    if (last == i && now > then && r.InOctets >= in && r.OutOctets >= sent) {
        out[0] = (r.InOctets - in) * 1000 / (now - then);
        out[1] = (r.OutOctets - sent) * 1000 / (now - then);
    }
    in = r.InOctets; sent = r.OutOctets; then = now; last = i;
}

static const GUID id_enumerator = { 0xA95664D2, 0x9614, 0x4F35, { 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6 } };
static const GUID cls_enumerator = { 0xBCDE0395, 0xE52F, 0x467C, { 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E } };
static const GUID id_volume = { 0x5CDF2C82, 0x841E, 0x4546, { 0x97, 0x22, 0x0C, 0xF7, 0x40, 0x78, 0x22, 0x9A } };
static const GUID id_meter = { 0xC02216F6, 0x8C67, 0x4B5B, { 0x9D, 0x00, 0xD0, 0x08, 0xE7, 0x3E, 0x00, 0x64 } };
static IAudioEndpointVolume *volume;
static IAudioMeterInformation *meter;

static HRESULT STDMETHODCALLTYPE told_ask(IAudioEndpointVolumeCallback *me, const IID *id, void **out) { (void)id; *out = me; return S_OK; }
static ULONG STDMETHODCALLTYPE told_count(IAudioEndpointVolumeCallback *me) { (void)me; return 1; }
static HRESULT STDMETHODCALLTYPE told(IAudioEndpointVolumeCallback *me, AUDIO_VOLUME_NOTIFICATION_DATA *d) { (void)me; (void)d; PostMessageW(layer_window(), WM_APP + 3, 0, 0); return S_OK; }
static IAudioEndpointVolumeCallbackVtbl told_table = { told_ask, told_count, told_count, told };
static IAudioEndpointVolumeCallback told_object = { &told_table };

// Finds the sound output again, which can be another one than before.
void sb_sound_find(void) {
    IMMDeviceEnumerator *e;
    IMMDevice *d;
    if (volume) { IAudioEndpointVolume_UnregisterControlChangeNotify(volume, &told_object); IAudioEndpointVolume_Release(volume); volume = NULL; }
    if (meter) { IAudioMeterInformation_Release(meter); meter = NULL; }
    if (FAILED(CoCreateInstance(&cls_enumerator, NULL, CLSCTX_ALL, &id_enumerator, (void **)&e))) return;
    if (SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(e, eRender, eMultimedia, &d))) {
        if (SUCCEEDED(IMMDevice_Activate(d, &id_volume, CLSCTX_ALL, NULL, (void **)&volume))) IAudioEndpointVolume_RegisterControlChangeNotify(volume, &told_object);
        IMMDevice_Activate(d, &id_meter, CLSCTX_ALL, NULL, (void **)&meter);
        IMMDevice_Release(d);
    }
    IMMDeviceEnumerator_Release(e);
}

// How loud the sound output is at this moment, in thousandths. Nothing is recorded.
uint32_t bar_peak(void) {
    float v = 0;
    if (meter) IAudioMeterInformation_GetPeakValue(meter, &v);
    return (uint32_t)(v * 1000);
}

// Percent, and 256 while muted. 512 means there is no sound output.
uint32_t sb_volume(void) {
    float v;
    BOOL mute = FALSE;
    if (!volume || FAILED(IAudioEndpointVolume_GetMasterVolumeLevelScalar(volume, &v))) return 512;
    IAudioEndpointVolume_GetMute(volume, &mute);
    return (uint32_t)(v * 100 + 0.5f) | (mute ? 256u : 0);
}

void sb_volume_set(int32_t percent) { if (volume) IAudioEndpointVolume_SetMasterVolumeLevelScalar(volume, (float)max(0, min(100, percent)) / 100, NULL); }
void sb_volume_mute(void) { BOOL m; if (volume && SUCCEEDED(IAudioEndpointVolume_GetMute(volume, &m))) IAudioEndpointVolume_SetMute(volume, !m, NULL); }
// Some outputs end the silence by themselves when they get louder, so turning it around could bring it back.
void sb_volume_unmute(void) { if (volume) IAudioEndpointVolume_SetMute(volume, FALSE, NULL); }

bool bar_has_volume(void) { return volume != NULL; }

uint64_t sb_user(uint8_t *out, size_t cap) {
    wchar_t u[256];
    DWORD n = 256;
    return GetUserNameW(u, &n) && n > 1 ? (uint64_t)WideCharToMultiByte(CP_UTF8, 0, u, (int)n - 1, (char *)out, (int)cap, NULL, NULL) : 0;
}

// ---- What the bar remembers ----

uint32_t sb_autostart(uint32_t set);

// Until 0.12 the program was called Smooth Blood. What was kept under that name moves over, and so does its start with
// Windows, which then begins this program.
static void old_name(const wchar_t *dir) {
    static const wchar_t run[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", was[] = L"Smooth Blood";
    static bool done;
    wchar_t old[MAX_PATH + 20];
    if (done) return;
    done = true;
    swprintf(old, MAX_PATH + 20, L"%.*ls%ls", (int)(wcsrchr(dir, L'\\') + 1 - dir), dir, was);
    if (GetFileAttributesW(dir) == INVALID_FILE_ATTRIBUTES && GetFileAttributesW(old) != INVALID_FILE_ATTRIBUTES) MoveFileW(old, dir);
    if (RegGetValueW(HKEY_CURRENT_USER, run, was, RRF_RT_REG_SZ, NULL, NULL, NULL) == ERROR_SUCCESS) {
        sb_autostart(1);
        RegDeleteKeyValueW(HKEY_CURRENT_USER, run, was);
    }
}

// The folder where the bar keeps its things.
bool bar_folder(wchar_t *dir, bool make) {
    DWORD n = GetEnvironmentVariableW(L"BLOODY_SMOOTH_HOME", dir, MAX_PATH);
    if (!n || n >= MAX_PATH) {
        if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, dir))) return false;
        wcscat(dir, L"\\Bloody Smooth");
        old_name(dir);
    }
    if (make) CreateDirectoryW(dir, NULL);
    return true;
}

static bool memory_file(wchar_t *path, uint32_t which, bool make) {
    wchar_t dir[MAX_PATH + 20];
    return bar_folder(dir, make) && swprintf(path, MAX_PATH + 20, L"%ls\\%ls", dir, which == 9 ? L"pins.txt" : which == 8 ? L"window.txt" : which == 7 ? L"history.txt" : which == 6 ? L"rules.txt" : which == 5 ? L"folders.txt" : which == 4 ? L"screen.txt" : which == 3 ? L"settings.txt" : which == 2 ? L"clips.txt" : which ? L"home.txt" : L"apps.txt") > 0;
}

// 0 is the list of apps, 1 what the home panel keeps, 2 the kept clips, 3 the settings, 4 the screen time, 5 how folders are shown,
// 6 the rules for programs, 7 what they used, 8 how large the folder window was, 9 what is pinned to Quick access.
uint64_t sb_recall(uint32_t which, uint8_t *out, size_t cap) {
    wchar_t path[MAX_PATH + 20];
    DWORD n = 0;
    if (!memory_file(path, which, false)) return 0;
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    if (!ReadFile(f, out, (DWORD)cap, &n, NULL)) n = 0;
    CloseHandle(f);
    return n;
}

void sb_remember(uint32_t which, const uint8_t *s, size_t n) {
    wchar_t path[MAX_PATH + 20], fresh[MAX_PATH + 30];
    DWORD k = 0;
    if (!memory_file(path, which, true)) return;
    // The new file takes the place of the old one only when it is whole.
    swprintf(fresh, MAX_PATH + 30, L"%ls.new", path);
    HANDLE f = CreateFileW(fresh, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    bool ok = WriteFile(f, s, (DWORD)n, &k, NULL) && k == n;
    CloseHandle(f);
    for (int i = 0; ok && i < 5 && !MoveFileExW(fresh, path, MOVEFILE_REPLACE_EXISTING); i++) Sleep(10);
    DeleteFileW(fresh);
}

// Whether this program starts when the user signs in: 1 yes, 0 no. With 1 or 0 for `set` it is changed first.
uint32_t sb_autostart(uint32_t set) {
    static const wchar_t run[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", name[] = L"Bloody Smooth";
    wchar_t me[MAX_PATH], line[MAX_PATH + 3];
    GetModuleFileNameW(NULL, me, MAX_PATH);
    int n = swprintf(line, MAX_PATH + 3, L"\"%ls\"", me);
    if (set == 1) RegSetKeyValueW(HKEY_CURRENT_USER, run, name, REG_SZ, line, (DWORD)(n + 1) * 2);
    if (set == 0) RegDeleteKeyValueW(HKEY_CURRENT_USER, run, name);
    return RegGetValueW(HKEY_CURRENT_USER, run, name, RRF_RT_REG_SZ, NULL, NULL, NULL) == ERROR_SUCCESS;
}

// Shows the folder with what the bar remembers.
void sb_data_open(void) {
    wchar_t dir[MAX_PATH + 20], me[MAX_PATH], line[MAX_PATH * 2 + 40];
    if (!bar_folder(dir, true)) return;
    GetModuleFileNameW(NULL, me, MAX_PATH);
    swprintf(line, MAX_PATH * 2 + 40, L"\"%ls\" --files \"%ls\"", me, dir);
    STARTUPINFOW si = { .cb = sizeof si };
    PROCESS_INFORMATION pi;
    if (CreateProcessW(me, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}
