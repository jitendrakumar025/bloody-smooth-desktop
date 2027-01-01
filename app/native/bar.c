// What the bar needs from Windows and is not in apps.blood or computer.blood: icons, live previews and the volume.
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
void sb_show(uint64_t win); // apps.blood

enum { ICON = 64, ICONS = 240, ICONS_KEPT = 40, PINS = 40 };

bool words_marked(const uint8_t *s, size_t n);
uint64_t sb_words(const uint8_t *s, size_t n, uint8_t *out, size_t cap);
static int widen(const uint8_t *s, size_t n, wchar_t *u, int cap) {
    int k = n ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, cap - 1) : 0;
    u[k] = 0;
    return k;
}

// ---- Icons ----

enum { WANTED, LOADING, READY };
static struct { wchar_t *app; uint32_t *px; uint32_t number; int state; } icons[ICONS];
static int icon_count;
static void forget_icons(int keep) { while (icon_count > keep) { icon_count--; free(icons[icon_count].app); free(icons[icon_count].px); } }

bool bar_picture(const wchar_t *path, int size, SIIGBF how, uint32_t *px) {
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
uint32_t *picture_cover(const wchar_t *path, uint32_t w, uint32_t h); // picture.blood

static uint32_t *load_icon(const wchar_t *app) {
    wchar_t path[1024];
    if (!wcscmp(app, L"explorer")) { GetWindowsDirectoryW(path, 900); wcscat(path, L"\\explorer.exe"); }
    else if (wcsncmp(app, L"steam:", 6) || !steam_icon(app, path)) wcscpy(path, app);
    else if (wcslen(path) > 4 && !_wcsicmp(path + wcslen(path) - 4, L".jpg")) {
        uint32_t *p = picture_cover(path, ICON, ICON), *own = p ? malloc(ICON * ICON * 4) : NULL;
        if (own) memcpy(own, p, ICON * ICON * 4);
        LocalFree(p);
        return own;
    }
    uint32_t *px = malloc(ICON * ICON * 4);
    if (px && !bar_picture(path, ICON, SIIGBF_ICONONLY, px)) { free(px); px = NULL; }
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
    if (words_marked(s, n)) { n = sb_words(s, n, (uint8_t *)open, sizeof open); s = (const uint8_t *)open; }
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
