// A small drawing layer: one window per process, painted in software and shown by Windows' own compositor.
//
// The window is painted in strips of at most STRIP rows, so there is never a picture of the whole window in this
// process. All sizes that cross to Blood are in points; one point is one pixel at 100% scale.
//
// Windows runs loops of its own while a window is moved or resized, and calls the window procedure from there.
// The message loop therefore lives on a fiber: the procedure can hand an event to Blood from anywhere, and
// goes on where it was when Blood asks for the next one.
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <objbase.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

enum { STRIP = 96, FONTS = 32, ICONS = 96, FINE = 4 };
enum { MSG_EDIT = WM_APP + 1, MSG_JOB, MSG_VOLUME, MSG_GATHERED, MSG_ICON, MSG_NEWS, MSG_QUICK, MSG_HOT, MSG_CLIP, MSG_TURN, MSG_TRAY, MSG_PICKED, MSG_FEED, MSG_PRESS, MSG_GLIDE };
static UINT told; // what another window of ours sends when settings changed
enum { TIMER_TICK = 1, TIMER_CHANGED, TIMER_FRAME, TIMER_SHELL, TIMER_ICONS, TIMER_WAVE, TIMER_DRAG, TIMER_TURN, TIMER_LOOK, TIMER_REST, TIMER_TRAY, TIMER_PICKED, TIMER_FEED, TIMER_ROLL, TIMER_READ, TIMER_GLIDE, TIMER_COPIED };
enum { NEEDED = 560 }; // the height in points that the panels need at least
enum { BAR = 46, EDGE = 8 }; // the height of the bar without a panel, and how far it is from the edge, in points
static int late[3], late_side; // the end of a drag that came while Blood was busy, and the bar it was on
enum { EV_QUIT, EV_PAINT, EV_CLICK, EV_MOVE, EV_LEAVE, EV_WHEEL, EV_KEY, EV_TICK, EV_SIZE, EV_UP, EV_EDIT, EV_CHANGED, EV_FRAME, EV_SHELL, EV_VOLUME, EV_GATHERED, EV_AWAY, EV_CHAR, EV_COPIED, EV_NEWS, EV_WAVE, EV_DRAG, EV_QUICK, EV_HOT, EV_CLIP, EV_LOOK, EV_EDGE, EV_TRAY, EV_PICKED, EV_FEED, EV_ROLL, EV_READ, EV_SEE };
enum { HOLD_CTRL = 1, HOLD_SHIFT = 2, HOLD_ALT = 4, BY_DOUBLE = 8, BY_RIGHT = 16, BY_DRAG = 32, BY_MIDDLE = 64 };

#include "glide.h"

uint32_t sb_folders(uint32_t on);
void taskbar_as(HWND h, bool tasks);
void sb_taskbar(uint32_t on);
LRESULT reader_root(HWND h, WPARAM w, LPARAM l);
void reader_after(bool counts);
void reader_tell(HWND h);
void reader_press(HWND h, WPARAM w, LPARAM l);
void reader_gone(HWND h);
void reader_field(HWND h);
void sb_watch_end(void);
bool glass_open(HWND above);
void glass_use(int side);
void glass_close(void);
void glass_cut(HRGN all);
void glass_place(int x, int y, int w, int h);
void glass_hide(void);
void glass_shapes(const RECT *r, const int *round, const int *strong, int n);
uint32_t bar_peak(void);
uint32_t turn_letter(WPARAM key, LPARAM scan);
void drop_open(HWND h);
void drop_close(HWND h);
void drop_run(void);
extern bool drop_due;
const uint32_t *bar_icon(const uint8_t *app, size_t n, bool wait);
const uint32_t *wall_picture(const uint8_t *s, size_t n, int w, int h);
const uint32_t *clip_picture(const uint8_t *s, size_t n, int w, int h, bool fill, int *pw, int *ph);

static HWND win;                     // the window that all below is about: of the bars, the one on the screen at hand
static HWND first;                   // the one that stays and gets the news: the bar of the main screen, or the only window
static void *app_fiber, *loop_fiber;
static struct { uint32_t kind; int32_t a, b, c; } event;
static int dpi = 96, over;           // the scale of the screen with the size of the settings, as if it were the scale alone
static int size_now = 100;           // the size from the settings, in percent
static bool glass, missed, closing;
static int jobs;                     // file operations still running on threads of their own
static HWND edit;                    // the one text field, while something is typed
static WNDPROC edit_proc;
static bool edit_tabs;               // there are more text fields, and Tab goes to the next
static HFONT edit_font;
static HBRUSH edit_brush;
static bool at_top;                  // the bar is at the top of the screen, and panels open below it
static int origin;                   // how far down in the window 0 is, in pixels: a panel in the middle starts there, the bar above it
static int slid;                     // how far the bar has gone over the edge, in pixels
static bool away;                    // it is gone, and only the edge waits for the pointer
static int put_w, put_h;             // the size of the bar with its panel, in pixels
static HWND before;                  // the window that had the keyboard before this one took it
static bool solid;                   // there is no glass, so the painting has to be opaque
static bool no_glass;                // nor can there be any
static bool lit;                     // the light theme
static wchar_t face[LF_FACESIZE] = L"Segoe UI";
static UINT shell_message;           // what Windows calls the news about windows of all programs
static HANDLE watch = INVALID_HANDLE_VALUE;

// The bars, one on each screen, the main screen first. What is said above of the window is kept here for the others while
// `side` is at hand. `room` is where windows can be on that screen, and `all` is the whole screen.
enum { SIDES = 6 };
static struct Side { HWND win, edge; RECT room, all; int dpi, over, origin, slid, put_w, put_h; bool away, cut; } sides[SIDES];
static int side, side_count;
static struct { RECT room, all; } screens[SIDES]; // what Windows said last
static int screen_count;
static bool pretended;               // the screens are those of a test
static void add_spaces(void);
static bool space_wanted, space_due; // whether space is kept for the bars, and whether something changed about it
static HWND edge;                    // a line at the edge that nobody sees; the pointer resting on it brings the bar back
static bool cut;                     // only a part of the window is there

static HDC strip_dc, ink_dc;         // the strip being painted, and white-on-black text to take coverage from
static HBITMAP strip_bmp, ink_bmp;
static uint32_t *strip_px, *ink_px;
static int strip_w, ink_w, ink_h, strip_y, strip_h, paint_end;
static struct { uint32_t *px; int y, h; } whole; // the strip as it is, while sb_view shows only a part of it
static RECT dirty;
static HDC paint_dc;

static struct { int size, weight, dpi; HFONT font; int height; } fonts[FONTS];
static int font_count;
static struct { wchar_t ext[16]; int size; HICON icon; } icons[ICONS];
static int icon_count;

// All of Blood paints for the dark theme. For the light one, greys and veils of white are turned around here, and
// colours stay. The dark ink on top of the accent colour becomes white, because the accent is a deep one then.
static uint32_t tone(uint32_t c) {
    if (!lit) return c;
    uint32_t a = c >> 24, r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, hi = max(r, max(g, b)), lo = min(r, min(g, b)), l = (r + g + b) / 3;
    // The paper of the folder window is white, as in Windows.
    if ((c & 0xFFFFFF) == 0x201020 || (c & 0xFFFFFF) == 0x191919) return a << 24 | 0xFFFFFF;
    if (hi - lo > 14 || !l) return c;
    if (l == 255 && a < 255) return a * 5 / 8 << 24;
    l = l < 64 ? 255 - l * 13 / 20 : 22 + (255 - l) * 228 / 255;
    return a << 24 | l << 16 | l << 8 | l;
}
// The paper of the text field, which is the RAISED of the folder window.
static COLORREF edit_paper(void) { uint32_t c = tone(0xFF2B2B2B); return RGB(c >> 16 & 255, c >> 8 & 255, c & 255); }
bool layer_lit(void) { return lit; }
const wchar_t *layer_face(void) { return face; }

static int px(int pt) { return MulDiv(pt, dpi, 96); }
// The scale of a screen with the size from the settings. A size above the normal one leaves the panels the height they need.
static int sized(int real, int room_h) {
    int most = MulDiv(room_h, 96, NEEDED);
    return min(MulDiv(real, size_now, 100), max(real, most));
}
static int sized_for(HWND h) {
    MONITORINFO i = { sizeof i };
    GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTOPRIMARY), &i);
    return sized((int)GetDpiForWindow(h), i.rcMonitor.bottom - i.rcMonitor.top - MulDiv(48, (int)GetDpiForWindow(h), 96));
}
static int pt(int p) { return MulDiv(p, 96, dpi); }
static int down(LPARAM l) { return pt(GET_Y_LPARAM(l) - origin); }
int layer_down(int y) { return px(y) + origin; }

static uint32_t *bitmap(HDC dc, HBITMAP *bmp, int w, int h) {
    BITMAPINFO bi = { .bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB } };
    void *bits = NULL;
    HBITMAP made = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!made) return NULL;
    SelectObject(dc, made);
    if (*bmp) DeleteObject(*bmp);
    *bmp = made;
    return bits;
}

// Some calls that Blood makes, such as starting a program, let Windows call the window procedure on Blood's own
// fiber. There is nobody to hand an event to then, so it is dropped, and a missed painting is made up for later.
static bool waiting(void) { return GetCurrentFiber() == loop_fiber; }

static void emit3(uint32_t kind, int32_t a, int32_t b, int32_t c) {
    if (!waiting()) return;
    event.kind = kind; event.a = a; event.b = b; event.c = c;
    SwitchToFiber(app_fiber);
    // What only moves or is painted is no news for a screen reader.
    if (kind != EV_PAINT && kind != EV_READ) reader_after(kind != EV_MOVE && kind != EV_LEAVE && kind != EV_WAVE && kind != EV_FRAME && kind != EV_ROLL);
}

static void emit(uint32_t kind, int32_t a, int32_t b) { emit3(kind, a, b, 0); }

static int mods(void) {
    return (GetKeyState(VK_CONTROL) < 0 ? HOLD_CTRL : 0) | (GetKeyState(VK_SHIFT) < 0 ? HOLD_SHIFT : 0) | (GetKeyState(VK_MENU) < 0 ? HOLD_ALT : 0);
}

// Enter and Escape end the typing, and so does the focus going elsewhere. The news is posted, because Blood
// destroys the field when it hears it, and a window must not go away in the middle of its own message.
static LRESULT CALLBACK edit_keys(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_GETOBJECT) reader_field(h);
    if (m == WM_KEYDOWN && (w == VK_RETURN || w == VK_ESCAPE)) { PostMessageW(win, MSG_EDIT, w == VK_RETURN, (LPARAM)h); return 0; }
    if (m == WM_KEYDOWN && w == VK_TAB && edit_tabs) { PostMessageW(win, MSG_EDIT, GetKeyState(VK_SHIFT) < 0 ? 5 : 4, (LPARAM)h); return 0; }
    if (m == WM_CHAR && (w == '\r' || w == 27 || w == '\t')) return 0;
    if (m == WM_KILLFOCUS) PostMessageW(win, MSG_EDIT, 3, (LPARAM)h);
    return CallWindowProcW(edit_proc, h, m, w, l);
}

static void forget_fonts(void) {
    for (int i = 0; i < font_count; i++) DeleteObject(fonts[i].font);
    font_count = 0;
    for (int i = 0; i < icon_count; i++) if (icons[i].icon) DestroyIcon(icons[i].icon);
    icon_count = 0;
}

static int side_of(HWND h) { for (int i = 0; i < side_count; i++) if (sides[i].win == h) return i; return -1; }
bool layer_ours(HWND h) { return h && (h == win || side_of(h) >= 0); }

// Takes the bar of another screen at hand.
static void use(int i) {
    if (i < 0 || i >= side_count || i == side) return;
    struct Side *s = &sides[side];
    s->dpi = dpi; s->over = over; s->origin = origin; s->slid = slid; s->put_w = put_w; s->put_h = put_h; s->away = away; s->edge = edge; s->cut = cut;
    s = &sides[side = i];
    dpi = s->dpi; over = s->over; origin = s->origin; slid = s->slid; put_w = s->put_w; put_h = s->put_h; away = s->away; edge = s->edge; cut = s->cut; win = s->win;
    glass_use(i);
    glide_use(i);
}
// The size of what is painted. A bar may be on its way to that.
static RECT inside(void) {
    RECT c = { 0, 0, put_w, put_h };
    if (!glass) GetClientRect(win, &c);
    return c;
}
// Has a part of the window at hand painted again, or all of it.
static void soil(const RECT *r) {
    if (glass) glide_soil(r);
    InvalidateRect(win, glass ? NULL : r, FALSE);
}
static void invalidate_all(void) {
    int was = side;
    soil(NULL);
    for (int i = 0; i < side_count; i++) if (i != was) { use(i); soil(NULL); }
    use(was);
}
// Shows the next step of a bar on its way. What the user does comes first.
static void glide_on(HWND h) {
    int i = side_of(h);
    if (i < 0) return;
    glass_use(i); glide_use(i);
    if (glide_step()) { if (HIWORD(GetQueueStatus(QS_INPUT))) SetTimer(h, TIMER_GLIDE, USER_TIMER_MINIMUM, NULL); else PostMessageW(h, MSG_GLIDE, 0, 0); }
    glass_use(side); glide_use(side);
}

// For reader.c: has Blood list what is in a window, taps something in it, scrolls to it, and types.
bool layer_read(HWND h) {
    if (!waiting()) return false;
    int was = side, i = side_of(h);
    if (i >= 0) use(i);
    emit(EV_READ, 0, 0);
    use(was);
    return true;
}
void layer_read_soon(void) { SetTimer(first, TIMER_READ, 80, NULL); }
void layer_tap(HWND h, int x, int y, bool twice) {
    int i = side_of(h);
    if (i >= 0) use(i);
    if (!glass) SetFocus(h);
    emit(EV_MOVE, x, y);
    for (int k = 0; k <= twice; k++) { emit3(EV_CLICK, x, y, k ? BY_DOUBLE : 0); emit(EV_UP, x, y); }
    emit(EV_LEAVE, 0, 0);
}
void layer_see(HWND h, int id) { (void)h; emit(EV_SEE, id, 0); }
void layer_type(HWND h, int erase, const wchar_t *s) {
    (void)h;
    while (erase-- > 0) emit(EV_KEY, VK_BACK, 0);
    for (; *s; s++) {
        bool two = IS_HIGH_SURROGATE(s[0]) && IS_LOW_SURROGATE(s[1]);
        if (*s >= 32) emit(EV_CHAR, two ? 0x10000 + ((s[0] & 0x3FF) << 10) + (s[1] & 0x3FF) : s[0], 0);
        s += two;
    }
}
bool layer_typing(void) { return edit && GetFocus() == edit; }
bool layer_bar(void) { return glass; }
int layer_across(int x) { return px(x); }

// ---- A window whose tabs are in its title bar ----

uint64_t sb_recall(uint32_t which, uint8_t *out, size_t cap);
void sb_remember(uint32_t which, const uint8_t *s, size_t n);

enum { HEAD = 40, HEAD_BUTTON = 46 };
static bool headed, head_over;
static int head_end = 12;
static WPARAM head_press;

// How far the tabs reach; the window can be moved by what is right of them. Tells whether it fills the screen.
uint32_t sb_head(int32_t end) { head_end = end; return IsZoomed(win) != 0; }

// What is at a point of the upper rim, which Windows would take for a part of the inside.
static LRESULT head_part(HWND h, LPARAM l) {
    POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
    RECT r;
    ScreenToClient(h, &p);
    GetClientRect(h, &r);
    int b = (r.right - p.x - 1) / px(HEAD_BUTTON);
    if (!IsZoomed(h) && p.y < px(4)) return p.x < px(8) ? HTTOPLEFT : p.x >= r.right - px(8) ? HTTOPRIGHT : HTTOP;
    if (p.y >= px(HEAD)) return HTCLIENT;
    // Windows 11 shows its layouts when the pointer rests on the middle one.
    if (b < 3) return b == 0 ? HTCLOSE : b == 1 ? HTMAXBUTTON : HTMINBUTTON;
    return p.x >= px(head_end) ? HTCAPTION : HTCLIENT;
}

static bool head_button(WPARAM w) { return w == HTCLOSE || w == HTMAXBUTTON || w == HTMINBUTTON; }

// The messages of the title bar. False leaves them to Windows.
static bool head_does(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *out) {
    *out = 0;
    switch (m) {
    case WM_NCCALCSIZE: {
        // The frame stays at the other sides, with its shadow. A window that fills the screen reaches beyond it by the frame.
        RECT *r = (RECT *)l;
        LONG top = r->top;
        UINT real = GetDpiForWindow(h);
        *out = DefWindowProcW(h, m, w, l);
        r->top = top + (IsZoomed(h) ? GetSystemMetricsForDpi(SM_CYSIZEFRAME, real) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, real) : 0);
        return true;
    }
    case WM_NCHITTEST:
        *out = DefWindowProcW(h, m, w, l);
        if (*out == HTCLIENT) *out = head_part(h, l);
        return true;
    case WM_NCMOUSEMOVE: {
        POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        ScreenToClient(h, &p);
        if (!head_over) { TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE | TME_NONCLIENT, h, 0 }; TrackMouseEvent(&t); head_over = true; }
        emit3(EV_MOVE, pt(p.x), pt(p.y), 0);
        return head_button(w);
    }
    case WM_NCMOUSELEAVE: head_over = false; head_press = 0; if (!over) emit(EV_LEAVE, 0, 0); return false;
    case WM_NCLBUTTONDOWN: case WM_NCLBUTTONDBLCLK:
        head_press = head_button(w) ? w : 0;
        return head_press != 0;
    case WM_NCLBUTTONUP:
        if (head_press && head_press == w) PostMessageW(h, WM_SYSCOMMAND, w == HTCLOSE ? SC_CLOSE : w == HTMINBUTTON ? SC_MINIMIZE : IsZoomed(h) ? SC_RESTORE : SC_MAXIMIZE, 0);
        head_press = 0;
        return head_button(w);
    }
    return false;
}

// The size of the window in points and whether it filled the screen, for the next one.
static void head_keep(HWND h) {
    WINDOWPLACEMENT p = { .length = sizeof p };
    char s[60];
    if (!GetWindowPlacement(h, &p)) return;
    const RECT *r = &p.rcNormalPosition;
    bool full = p.showCmd == SW_SHOWMAXIMIZED || (p.showCmd == SW_SHOWMINIMIZED && (p.flags & WPF_RESTORETOMAXIMIZED));
    int n = snprintf(s, sizeof s, "%ld %ld %d", (r->right - r->left) * 96 / dpi, (r->bottom - r->top) * 96 / dpi, full);
    sb_remember(8, (const uint8_t *)s, (size_t)n);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    LRESULT part;
    if (headed && head_does(h, m, w, l, &part)) return part;
    if (m == WM_GETOBJECT && (long)l == -25 && (h == first || side_of(h) >= 0)) return reader_root(h, w, l); // UiaRootObjectId
    if (m == MSG_PRESS) { if (waiting()) reader_press(h, w, l); return 0; }
    if (m == MSG_GLIDE || (m == WM_TIMER && w == TIMER_GLIDE)) { if (m == WM_TIMER) KillTimer(h, TIMER_GLIDE); glide_on(h); return 0; }
    if (m == WM_DESTROY) reader_gone(h);
    // What happens on the bar of a screen is told with that one at hand. While Blood is at work the choice is its own.
    if (h != win && waiting() && (m == WM_PAINT || m == WM_SIZE || (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || m == WM_MOUSELEAVE || (m == WM_TIMER && (w == TIMER_FRAME || w == TIMER_REST)))) use(side_of(h));
    // On the way to another size the window begins elsewhere than it will.
    if (glass && h == win && (m == WM_MOUSEMOVE || (m >= WM_LBUTTONDOWN && m <= WM_MBUTTONDBLCLK))) { POINT d = glide_drift(); l = MAKELPARAM(GET_X_LPARAM(l) - d.x, GET_Y_LPARAM(l) - d.y); }
    if (glass && h != first) switch (m) {
    // News for all windows come to the first one, too.
    case WM_DISPLAYCHANGE: case WM_SETTINGCHANGE: return DefWindowProcW(h, m, w, l);
    case WM_CLOSE: PostMessageW(first, m, w, l); return 0;
    case WM_DESTROY: drop_close(h); return 0;
    }
    switch (m) {
    case WM_PAINT: {
        if (!waiting()) { missed = true; ValidateRect(h, NULL); return 0; }
        if (glass) {
            // The bar is painted as a picture first, and shown when all of it is right.
            ValidateRect(h, NULL);
            dirty = glide_take();
            paint_dc = glide_dc();
            strip_h = 0;
            strip_y = dirty.top - origin;
            paint_end = dirty.bottom - origin;
            if (paint_dc && !IsRectEmpty(&dirty)) {
                RECT part = dirty;
                emit(EV_PAINT, 0, 0);
                // Blood may have another bar at hand by now.
                glass_use(side_of(h)); glide_use(side_of(h));
                if (glide_painted(&part)) PostMessageW(h, MSG_GLIDE, 0, 0);
                glass_use(side); glide_use(side);
            }
            paint_dc = NULL;
            return 0;
        }
        PAINTSTRUCT ps;
        paint_dc = BeginPaint(h, &ps);
        dirty = ps.rcPaint;
        strip_h = 0;
        strip_y = dirty.top - origin;
        paint_end = dirty.bottom - origin;
        if (dirty.right > dirty.left && dirty.bottom > dirty.top) emit(EV_PAINT, 0, 0);
        paint_dc = NULL;
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_SIZE:
        if (glass) return 0;
        if (w != SIZE_MINIMIZED) { InvalidateRect(h, NULL, FALSE); emit(EV_SIZE, 0, 0); }
        return 0;
    case WM_DPICHANGED: {
        const RECT *r = (const RECT *)l;
        int i = side_of(h);
        if (i >= 0 && i != side) sides[i].dpi = sized_for(h); else dpi = sized_for(h);
        forget_fonts();
        space_due = true;
        if (glass) SetTimer(first, TIMER_SHELL, 40, NULL);
        if (!glass) SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (!over) { TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); over = 1; }
        emit3(EV_MOVE, pt(GET_X_LPARAM(l)), down(l), GetCapture() == h ? BY_DRAG : 0);
        return 0;
    case WM_MOUSELEAVE: over = 0; emit(EV_LEAVE, 0, 0); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
        if (!glass) SetFocus(h);
        SetCapture(h);
        emit3(EV_CLICK, pt(GET_X_LPARAM(l)), down(l), mods() | (m == WM_LBUTTONDBLCLK ? BY_DOUBLE : 0));
        return 0;
    case WM_LBUTTONUP: if (GetCapture() == h) ReleaseCapture(); emit(EV_UP, pt(GET_X_LPARAM(l)), down(l)); return 0;
    case WM_MBUTTONUP: emit3(EV_CLICK, pt(GET_X_LPARAM(l)), down(l), mods() | BY_MIDDLE); return 0;
    // The buttons at the side of the mouse lead back and forward, as the keys for that do.
    case WM_XBUTTONUP: case WM_NCXBUTTONUP: if (glass) break; emit(EV_KEY, GET_XBUTTON_WPARAM(w) == XBUTTON1 ? VK_BROWSER_BACK : VK_BROWSER_FORWARD, 0); return TRUE;
    case WM_APPCOMMAND:
        if (glass || (GET_APPCOMMAND_LPARAM(l) != APPCOMMAND_BROWSER_BACKWARD && GET_APPCOMMAND_LPARAM(l) != APPCOMMAND_BROWSER_FORWARD)) break;
        emit(EV_KEY, GET_APPCOMMAND_LPARAM(l) == APPCOMMAND_BROWSER_BACKWARD ? VK_BROWSER_BACK : VK_BROWSER_FORWARD, 0);
        return TRUE;
    case WM_RBUTTONUP:
        if (!glass) SetFocus(h);
        emit3(EV_CLICK, pt(GET_X_LPARAM(l)), down(l), mods() | BY_RIGHT);
        return 0;
    case WM_MOUSEWHEEL: {
        POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        ScreenToClient(h, &p);
        if (glass) p.x -= glide_drift().x;
        emit(EV_WHEEL, GET_WHEEL_DELTA_WPARAM(w), pt(p.x));
        return 0;
    }
    case WM_KEYDOWN: emit(EV_KEY, (int32_t)w, mods()); return 0;
    // Alt alone would open the menu of the window, which the bar does not have.
    case WM_SYSKEYUP: if (glass && w == VK_MENU) return 0; break;
    case WM_SYSKEYDOWN:
        if (glass && w == VK_MENU) return 0;
        if (w == VK_LEFT || w == VK_RIGHT || w == VK_UP || w == 'D' || w == VK_RETURN) { emit(EV_KEY, (int32_t)w, mods()); return 0; }
        break;
    case WM_SYSCHAR: if (w == 'd' || w == 'D' || w == '\r') return 0; break;
    case WM_TIMER:
        if (w == TIMER_TICK) { emit(EV_TICK, 0, 0); return 0; }
        if (w == TIMER_FRAME) { emit(EV_FRAME, 0, 0); return 0; }
        if (w == TIMER_TURN) { if (waiting()) { KillTimer(h, TIMER_TURN); emit(EV_HOT, 6, 0); } return 0; }
        if (w == TIMER_REST) { if (waiting()) { KillTimer(h, TIMER_REST); emit(EV_EDGE, 0, 0); } return 0; }
        if (w == TIMER_TRAY) { if (waiting()) { KillTimer(h, TIMER_TRAY); emit(EV_TRAY, 0, 0); } return 0; }
        if (w == TIMER_PICKED) { if (waiting()) { KillTimer(h, TIMER_PICKED); emit(EV_PICKED, 0, 0); } return 0; }
        if (w == TIMER_FEED) { if (waiting()) { KillTimer(h, TIMER_FEED); emit(EV_FEED, 0, 0); } return 0; }
        if (w == TIMER_LOOK) { if (waiting()) { KillTimer(h, TIMER_LOOK); emit(EV_LOOK, 0, 0); } return 0; }
        if (w == TIMER_DRAG) { if (waiting()) { KillTimer(h, TIMER_DRAG); use(late_side); emit3(EV_DRAG, late[0], late[1], late[2]); } return 0; }
        if (w == TIMER_ROLL) { emit(EV_ROLL, 0, 0); return 0; }
        if (w == TIMER_WAVE) { emit(EV_WAVE, (int32_t)bar_peak(), 0); return 0; }
        if (w == TIMER_READ) { if (waiting()) { KillTimer(h, TIMER_READ); reader_tell(win); } return 0; }
        if (w == TIMER_COPIED) { if (waiting() && !GetOpenClipboardWindow()) { KillTimer(h, TIMER_COPIED); emit(EV_COPIED, 0, 0); } return 0; }
        if (w == TIMER_ICONS) { KillTimer(h, TIMER_ICONS); invalidate_all(); return 0; }
        if (w == TIMER_SHELL) { if (waiting()) { KillTimer(h, TIMER_SHELL); emit(EV_SHELL, 0, 0); } return 0; }
        // While Blood is busy, in a menu for example, the timer goes on and the news waits.
        if (waiting()) { KillTimer(h, TIMER_CHANGED); emit(EV_CHANGED, 0, 0); }
        return 0;
    case MSG_EDIT: if (edit && (HWND)l == edit) emit(EV_EDIT, (int32_t)w, 0); return 0;
    case MSG_JOB:
        jobs--;
        if (closing && !jobs) { DestroyWindow(h); return 0; }
        SetTimer(h, TIMER_CHANGED, 30, NULL);
        return 0;
    case MSG_GATHERED: emit(EV_GATHERED, 0, 0); return 0;
    case MSG_ICON: SetTimer(h, TIMER_ICONS, 25, NULL); return 0;
    case WM_ACTIVATE: if (glass && h == win && LOWORD(w) == WA_INACTIVE) emit(EV_AWAY, 0, 0); break;
    case WM_CHAR: {
        static wchar_t high;
        if (w < 32 || w == 127) return 0;
        if (IS_HIGH_SURROGATE(w)) { high = (wchar_t)w; return 0; }
        emit(EV_CHAR, IS_LOW_SURROGATE(w) ? 0x10000 + ((high & 0x3FF) << 10) + (int32_t)(w & 0x3FF) : (int32_t)w, 0);
        return 0;
    }
    case MSG_HOT: case WM_HOTKEY: emit(EV_HOT, (int32_t)w, 0); return 0;
    case MSG_TURN: {
        uint32_t c = turn_letter(w, l);
        emit(EV_KEY, (int32_t)w, mods() & ~HOLD_ALT);
        if (c) emit(EV_CHAR, (int32_t)c, 0);
        return 0;
    }
    case MSG_TRAY: SetTimer(h, TIMER_TRAY, 60, NULL); return 0;
    case MSG_PICKED: SetTimer(h, TIMER_PICKED, 30, NULL); return 0;
    case MSG_FEED: SetTimer(h, TIMER_FEED, 10, NULL); return 0;
    case MSG_CLIP: emit(EV_CLIP, 0, 0); return 0;
    case MSG_QUICK: emit(EV_QUICK, 0, 0); return 0;
    case MSG_NEWS: emit(EV_NEWS, 0, 0); return 0;
    case MSG_VOLUME: emit(EV_VOLUME, 0, 0); return 0;
    case WM_DISPLAYCHANGE: case WM_SETTINGCHANGE: if (m == WM_SETTINGCHANGE) SetTimer(h, TIMER_LOOK, 150, NULL); if (glass) SetTimer(h, TIMER_SHELL, 200, NULL); break;
    case WM_CLIPBOARDUPDATE:
        // The program that copied often still needs the clipboard. Who opens it at once makes the copy of that program fail.
        if (glass) { SetTimer(h, TIMER_COPIED, 150, NULL); return 0; }
        InvalidateRect(h, NULL, FALSE); return 0;
    case WM_COMMAND: if (HIWORD(w) == EN_CHANGE && edit && (HWND)l == edit) emit(EV_EDIT, 2, 0); return 0;
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)w, lit ? 0x1C1A1A : 0xF2F2F2);
        SetBkColor((HDC)w, edit_paper());
        return (LRESULT)edit_brush;
    case WM_GETMINMAXINFO:
        if (!glass) { ((MINMAXINFO *)l)->ptMinTrackSize = headed ? (POINT){ px(400), px(320) } : (POINT){ px(660), px(420) }; return 0; }
        break;
    case WM_CLOSE:
        // A copy that is still running finishes first; the program only leaves the screen.
        if (jobs) { closing = true; ShowWindow(h, SW_HIDE); return 0; }
        break;
    case WM_MOUSEACTIVATE: if (glass) return MA_NOACTIVATE; break;
    // The end of the session ends this program without a further word, so folders go back to Explorer here.
    case WM_ENDSESSION: if (w && glass) { sb_folders(0); sb_watch_end(); sb_taskbar(0); } return 0;
    case WM_DESTROY: if (headed) head_keep(h); drop_close(h); PostQuitMessage(0); return 0;
    }
    if (told && m == told) { if (h == first) SetTimer(h, TIMER_LOOK, 10, NULL); return 0; }
    if (shell_message && m == shell_message) {
        // Windows come and go in bursts, and one that went to another screen is 16. So the bar looks at them a moment later, once. A call for attention names its window.
        if (w == HSHELL_FLASH) emit(EV_SHELL, (int32_t)l, 0);
        else if (w == HSHELL_WINDOWCREATED || w == HSHELL_WINDOWDESTROYED || w == HSHELL_WINDOWACTIVATED || w == HSHELL_RUDEAPPACTIVATED || w == HSHELL_GETMINRECT || w == 16) SetTimer(h, TIMER_SHELL, 40, NULL);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static bool open_full;
static void CALLBACK loop(void *unused) {
    (void)unused;
    MSG m = { 0 };
    ShowWindow(win, glass ? SW_SHOWNOACTIVATE : open_full ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL);
    while (m.message != WM_QUIT) {
        HANDLE w = watch;
        DWORD n = w != INVALID_HANDLE_VALUE;
        if (MsgWaitForMultipleObjectsEx(n, &w, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE) == WAIT_OBJECT_0 && n) {
            static ULONGLONG last;
            // Many changes in a row, as in a download, are told of a few times a second.
            if (GetTickCount64() - last > 250) { last = GetTickCount64(); SetTimer(first, TIMER_CHANGED, 250, NULL); }
            if (!FindNextChangeNotification(w)) { FindCloseChangeNotification(w); watch = INVALID_HANDLE_VALUE; }
        }
        while (m.message != WM_QUIT && PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) if (m.message != WM_QUIT) { TranslateMessage(&m); DispatchMessageW(&m); if (drop_due) drop_run(); }
    }
    for (;;) emit(EV_QUIT, 0, 0);
}

static bool test_screens(void) {
    // A test can pretend that there are others: a file with left, top, right and bottom of one in each line.
    const wchar_t *path = _wgetenv(L"BLOODY_SMOOTH_TEST_SCREENS");
    FILE *f = path ? _wfopen(path, L"r") : NULL;
    if (!f) return false;
    long v[4];
    while (screen_count < SIDES && fscanf(f, "%ld %ld %ld %ld", v, v + 1, v + 2, v + 3) == 4) {
        screens[screen_count].room = screens[screen_count].all = (RECT){ v[0], v[1], v[2], v[3] };
        screen_count++;
    }
    fclose(f);
    return pretended = screen_count > 0;
}

static BOOL CALLBACK each_screen(HMONITOR m, HDC dc, RECT *r, LPARAM p) {
    (void)dc; (void)r; (void)p;
    MONITORINFO i = { sizeof i };
    if (!GetMonitorInfoW(m, &i) || screen_count == SIDES) return TRUE;
    int to = screen_count++;
    // The main screen is the first one, the others follow from left to right.
    while (to && (i.dwFlags & MONITORINFOF_PRIMARY || (to > 1 && screens[to - 1].all.left > i.rcMonitor.left))) { screens[to] = screens[to - 1]; to--; }
    screens[to].room = i.rcWork; screens[to].all = i.rcMonitor;
    return TRUE;
}

// Looks which screens there are: all, or only the main one. Returns how many get a bar with the next sb_sides.
uint32_t sb_screens(uint32_t all) {
    screen_count = 0;
    if (!test_screens()) EnumDisplayMonitors(NULL, NULL, each_screen, 0);
    add_spaces();
    if (!screen_count) return (uint32_t)side_count; // for a moment there can be none, as when they are switched
    if (!all) screen_count = 1;
    return (uint32_t)screen_count;
}

static HWND open_bar(const wchar_t *title, int x, int y, int w, int h) {
    HWND b = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED, L"BloodySmooth", title, WS_POPUP, x, y, w, h, NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (!b) return NULL;
    int round = 1; // DWMWCP_DONOTROUND
    DwmSetWindowAttribute(b, 33, &round, sizeof round); // DWMWA_WINDOW_CORNER_PREFERENCE
    drop_open(b);
    return b;
}

// ---- Keeping space for the bar ----

// Windows keeps space at an edge for a window that asks, as for its own taskbar. A window that nobody sees asks for each
// bar, so that nothing depends on whether the bar itself is there or has a panel open.
static struct { HWND win; RECT at; bool top; } spaces[SIDES];
static UINT taskbar_made;
enum { MSG_SPACE = WM_APP + 60, SPACE = EDGE + BAR + 4 };

static LRESULT CALLBACK space_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == MSG_SPACE) { if (w == ABN_POSCHANGED) { space_due = true; SetTimer(first, TIMER_SHELL, 40, NULL); } return 0; }
    // A new taskbar knows nothing of the space.
    if (taskbar_made && m == taskbar_made) {
        for (int i = 0; i < SIDES; i++) if (spaces[i].win == h) { APPBARDATA a = { sizeof a, h, MSG_SPACE }; SHAppBarMessage(ABM_NEW, &a); SetRectEmpty(&spaces[i].at); }
        space_due = true;
        SetTimer(first, TIMER_SHELL, 500, NULL);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void keep_spaces(void) {
    if (!space_due) return;
    space_due = false;
    for (int i = 0; i < SIDES; i++) {
        APPBARDATA a = { sizeof a, spaces[i].win, MSG_SPACE };
        if (!space_wanted || pretended || i >= side_count) {
            if (a.hWnd) { SHAppBarMessage(ABM_REMOVE, &a); DestroyWindow(a.hWnd); spaces[i].win = NULL; SetRectEmpty(&spaces[i].at); }
            continue;
        }
        if (!a.hWnd) {
            WNDCLASSW c = { .lpfnWndProc = space_proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"BloodySmoothSpace" };
            RegisterClassW(&c);
            if (!taskbar_made) taskbar_made = RegisterWindowMessageW(L"TaskbarCreated");
            a.hWnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, c.lpszClassName, L"", WS_POPUP, sides[i].all.left, sides[i].all.top, 1, 1, NULL, NULL, c.hInstance, NULL);
            if (!a.hWnd) continue;
            if (!SHAppBarMessage(ABM_NEW, &a)) { DestroyWindow(a.hWnd); continue; }
            spaces[i].win = a.hWnd;
        }
        // A test takes less, so that the icons on the desktop stay where they are.
        const wchar_t *less = _wgetenv(L"BLOODY_SMOOTH_TEST_SPACE");
        int thick = MulDiv(less ? _wtoi(less) : SPACE, i == side ? dpi : sides[i].dpi, 96);
        a.uEdge = at_top ? ABE_TOP : ABE_BOTTOM;
        a.rc = sides[i].all;
        // Windows moves the place away from its taskbar.
        SHAppBarMessage(ABM_QUERYPOS, &a);
        if (at_top) a.rc.bottom = a.rc.top + thick; else a.rc.top = a.rc.bottom - thick;
        if (EqualRect(&a.rc, &spaces[i].at) && spaces[i].top == at_top) continue;
        SHAppBarMessage(ABM_SETPOS, &a);
        spaces[i].at = a.rc;
        spaces[i].top = at_top;
    }
}

// What Windows says of the room on a screen lacks the space for the bar, which is just where the bar has to be.
static void add_spaces(void) {
    for (int i = 0; i < screen_count; i++) for (int k = 0; k < SIDES; k++) {
        RECT both, *at = &spaces[k].at, *room = &screens[i].room;
        if (!spaces[k].win || !IntersectRect(&both, at, &screens[i].all)) continue;
        if (spaces[k].top) room->top = min(room->top, at->top); else room->bottom = max(room->bottom, at->bottom);
    }
}

// Keeps space for the bars, so that maximised windows end before them (1), or gives it back (0).
void sb_keep_space(uint32_t on) {
    // A test must not move the windows of the user.
    if (_wgetenv(L"BLOODY_SMOOTH_HOME") && !_wgetenv(L"BLOODY_SMOOTH_TEST_SPACE")) on = 0;
    if (space_wanted != (on != 0)) { space_wanted = on != 0; space_due = true; }
    if (screen_count) keep_spaces();
}

// The size of everything, in percent of what is usual on the screen.
void sb_size(uint32_t percent) {
    if ((int)percent == size_now) return;
    size_now = (int)percent;
    if (!win) return;
    for (int i = 0; i < side_count; i++) if (i != side) sides[i].dpi = sized_for(sides[i].win);
    dpi = sized_for(win);
    forget_fonts();
    space_due = true;
    if (glass) { if (screen_count) keep_spaces(); } else PostMessageW(win, WM_SIZE, SIZE_RESTORED, 0);
    invalidate_all();
}

// Opens a bar for each screen that sb_screens found and has none, and closes those of screens that are gone.
void sb_sides(void) {
    if (!screen_count) return;
    int was = side;
    while (side_count > screen_count) {
        int i = side_count - 1;
        space_due = true;
        use(i);
        if (edge) DestroyWindow(edge);
        HWND gone = win;
        glass_close();
        glide_close();
        if (IsWindow(gone)) DestroyWindow(gone);
        edge = NULL;
        use(0);
        sides[i] = (struct Side){ 0 };
        side_count--;
    }
    for (int i = 0; i < screen_count; i++) {
        if (!EqualRect(&sides[i].all, &screens[i].all)) space_due = true;
        sides[i].room = screens[i].room; sides[i].all = screens[i].all;
        if (i < side_count) continue;
        wchar_t title[40];
        swprintf(title, 40, L"Bloody Smooth bar %d", i + 1);
        HWND b = open_bar(title, sides[i].room.left, sides[i].room.top, 1, 1);
        if (!b) break;
        BOOL dark = !lit;
        DwmSetWindowAttribute(b, 20, &dark, sizeof dark); // DWMWA_USE_IMMERSIVE_DARK_MODE
        sides[i].win = b;
        sides[i].dpi = sized_for(b);
        side_count++;
        use(i);
        glide_open(b);
        if (!no_glass && !glass_open(b)) no_glass = solid = true;
    }
    use(was < side_count ? was : 0);
    keep_spaces();
}

// Takes the bar of this screen at hand, tells which one is, and which one the pointer is on.
void sb_side(uint32_t i) { use((int)i); }
uint32_t sb_side_now(void) { return (uint32_t)side; }
static int side_at(POINT p) { for (int i = 0; i < side_count; i++) if (PtInRect(&sides[i].all, p)) return i; return -1; }
uint32_t sb_side_pointer(void) {
    POINT p;
    GetCursorPos(&p);
    int i = side_at(p);
    return (uint32_t)(i < 0 ? side : i);
}

// The screen that the middle of a window is on, or would be if it were not minimised.
int layer_side(HWND h) {
    WINDOWPLACEMENT p = { .length = sizeof p };
    RECT r;
    if (side_count < 2) return 0;
    if (IsIconic(h) && GetWindowPlacement(h, &p)) r = p.rcNormalPosition; else if (!GetWindowRect(h, &r)) return 0;
    return max(side_at((POINT){ (r.left + r.right) / 2, (r.top + r.bottom) / 2 }), 0);
}

// The icon of this program. It is in the program in these sizes, and any other size would be blurred.
static int logo_size(int most) {
    static const int all[] = { 256, 128, 64, 48, 40, 32, 24, 20, 16 };
    for (int i = 0; i < 9; i++) if (all[i] <= most) return all[i];
    return 16;
}
// The icon that Windows has for its own window of this kind, whose place ours takes.
static HICON theirs(bool tasks, int size) {
    wchar_t p[MAX_PATH + 20];
    HICON i = NULL;
    UINT id;
    if (tasks) { p[GetSystemDirectoryW(p, MAX_PATH)] = 0; wcscat(p, L"\\Taskmgr.exe"); }
    else { p[GetWindowsDirectoryW(p, MAX_PATH)] = 0; wcscat(p, L"\\explorer.exe"); }
    PrivateExtractIconsW(p, 0, size, size, &i, &id, 1, 0);
    return i;
}

static HICON logo(int size) { return LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(1), IMAGE_ICON, size, size, LR_DEFAULTCOLOR); }

// Opens the window: a bar on glass at the bottom of the work area, or an ordinary dark window.
uint32_t sb_window(const uint8_t *title, size_t n, int32_t w, int32_t h, uint32_t bar) {
    wchar_t t[1024];
    if (n > 1000) return 0;
    t[MultiByteToWideChar(CP_UTF8, 0, (const char *)title, (int)n, t, 1023)] = 0;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    dpi = (int)GetDpiForSystem();
    glass = bar != 0;
    int real = dpi;
    // An ordinary window opens on the screen that the pointer is on.
    MONITORINFO on = { sizeof on };
    POINT pointer;
    if (!bar && GetCursorPos(&pointer)) {
        HMONITOR m = MonitorFromPoint(pointer, MONITOR_DEFAULTTOPRIMARY);
        HMODULE core = LoadLibraryExW(L"Shcore.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        HRESULT(WINAPI *ask)(HMONITOR, int, UINT *, UINT *) = core ? (HRESULT(WINAPI *)(HMONITOR, int, UINT *, UINT *))(void *)GetProcAddress(core, "GetDpiForMonitor") : NULL;
        UINT dx, dy;
        if (GetMonitorInfoW(m, &on) && ask && SUCCEEDED(ask(m, 0, &dx, &dy))) real = (int)dx; else on.dwFlags = MONITORINFOF_PRIMARY;
    } else on.dwFlags = MONITORINFOF_PRIMARY;
    WNDCLASSW c = { .style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS, .lpfnWndProc = proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"BloodySmooth", .hCursor = LoadCursorW(NULL, IDC_ARROW) };
    if (!RegisterClassW(&c)) return 0;
    app_fiber = ConvertThreadToFiber(NULL);
    loop_fiber = CreateFiber(256 * 1024, loop, NULL);
    if (!app_fiber || !loop_fiber) return 0;
    strip_dc = CreateCompatibleDC(NULL);
    ink_dc = CreateCompatibleDC(NULL);

    RECT wa;
    if (on.dwFlags & MONITORINFOF_PRIMARY) SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0); else wa = on.rcWork;
    if (on.dwFlags & MONITORINFOF_PRIMARY) GetMonitorInfoW(MonitorFromPoint((POINT){ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &on);
    dpi = sized(real, on.rcMonitor.bottom - on.rcMonitor.top - MulDiv(48, real, 96));
    // Our own bar covers the bottom of the screen without Windows knowing of it, unless its space is kept.
    HWND own = bar ? NULL : FindWindowW(c.lpszClassName, L"Bloody Smooth bar");
    if (own) {
        RECT at, both;
        GetWindowRect(own, &at);
        if (!IntersectRect(&both, &at, &wa)) {}
        else if (at.top + at.bottom < wa.top + wa.bottom) wa.top += px(56); else wa.bottom -= px(72);
    }
    DWORD style = bar ? WS_POPUP : WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, ex = bar ? WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE : 0;
    RECT r = { 0, 0, px(w), px(h) };
    headed = !bar && !wcscmp(t, L"Files");
    if (!headed) AdjustWindowRectExForDpi(&r, style, FALSE, ex, (UINT)real);
    else {
        // As large as the last one, and the first one fills the screen.
        char was[60] = { 0 };
        int kw, kh, full = 1;
        if (sb_recall(8, (uint8_t *)was, sizeof was - 1) && sscanf(was, "%d %d %d", &kw, &kh, &full) == 3 && kw >= 400 && kh >= 320 && kw < 10000 && kh < 10000) r = (RECT){ 0, 0, min(px(kw), wa.right - wa.left), px(kh) };
        else full = 1;
        open_full = full != 0;
    }
    int ww = r.right - r.left, hh = min(r.bottom - r.top, wa.bottom - wa.top - (bar ? 0 : px(16)));
    int x = wa.left + (wa.right - wa.left - ww) / 2, y = bar ? wa.bottom - hh - px(8) : wa.top + (wa.bottom - wa.top - hh) / 2;
    if (bar) OleInitialize(NULL);
    first = win = bar ? open_bar(t, x, max(y, wa.top), ww, hh) : CreateWindowExW(ex, c.lpszClassName, t, style, x, max(y, wa.top), ww, hh, NULL, NULL, c.hInstance, NULL);
    if (!win) return 0;
    told = RegisterWindowMessageW(L"BloodySmoothSettings");
    if (bar && GetEnvironmentVariableW(L"BLOODY_SMOOTH_HOME", NULL, 0)) SetPropW(win, L"BloodySmoothApart", (HANDLE)(_wgetenv(L"BLOODY_SMOOTH_TEST_ALONE") ? 2ull : 1ull));
    if (!bar) {
        int round = 2; // DWMWCP_ROUND
        DwmSetWindowAttribute(win, 33, &round, sizeof round); // DWMWA_WINDOW_CORNER_PREFERENCE
        SendMessageW(win, WM_SETICON, ICON_SMALL, (LPARAM)theirs(!headed, GetSystemMetricsForDpi(SM_CXSMICON, (UINT)real)));
        SendMessageW(win, WM_SETICON, ICON_BIG, (LPARAM)theirs(!headed, GetSystemMetricsForDpi(SM_CXICON, (UINT)real)));
        AddClipboardFormatListener(win);
        OleInitialize(NULL);
        taskbar_as(win, !headed);
        if (wcscmp(t, L"Task Manager")) drop_open(win); else SetPropW(win, L"BloodySmoothTasks", (HANDLE)1);
    }
    if (bar) {
        sides[0] = (struct Side){ .win = win, .room = wa, .all = wa };
        side_count = 1;
        glide_open(win);
        no_glass = solid = !glass_open(win);
        shell_message = RegisterWindowMessageW(L"SHELLHOOK");
        RegisterShellHookWindow(win);
        AddClipboardFormatListener(win);
    }
    return 1;
}

// Waits for the next event and writes its three numbers. The first call shows the window.
uint32_t sb_next(int32_t *out, size_t n) {
    if (missed) { missed = false; invalidate_all(); }
    SwitchToFiber(loop_fiber);
    if (n >= 3) { out[0] = event.a; out[1] = event.b; out[2] = event.c; }
    return event.kind;
}

static void show_strip(void) {
    if (strip_h) BitBlt(paint_dc, dirty.left, strip_y + origin, dirty.right - dirty.left, strip_h, strip_dc, dirty.left, 0, SRCCOPY);
}

// During EV_PAINT: moves on to the next strip and fills it with `argb`. Returns 0 when the window is painted.
uint32_t sb_strip(uint32_t argb) {
    if (!paint_dc) return 0;
    if (whole.px) { strip_px = whole.px; strip_y = whole.y; strip_h = whole.h; whole.px = NULL; }
    show_strip();
    strip_y += strip_h;
    strip_h = paint_end - strip_y < STRIP ? paint_end - strip_y : STRIP;
    if (strip_h <= 0) { strip_h = 0; return 0; }
    RECT c = inside();
    if (c.right > strip_w) {
        uint32_t *made = bitmap(strip_dc, &strip_bmp, c.right, STRIP);
        if (!made) { strip_h = 0; return 0; }
        strip_px = made; strip_w = c.right;
    }
    GdiFlush();
    argb = tone(argb);
    uint32_t a = argb >> 24, v = a << 24 | (argb >> 16 & 255) * a / 255 << 16 | (argb >> 8 & 255) * a / 255 << 8 | (argb & 255) * a / 255;
    // Only what must be painted is touched, here and in all that draws below. That keeps small changes cheap.
    // Between the islands of a bar there is a trace that nobody sees, because the pointer goes through what is empty.
    int row = strip_y + origin, from = !glass ? 0 : at_top ? 0 : put_h - px(BAR), to = !glass ? 0 : from + px(BAR);
    for (int j = 0; j < strip_h; j++) for (int i = dirty.left; i < dirty.right; i++) strip_px[j * strip_w + i] = !v && row + j >= from && row + j < to ? 0x01000000 : v;
    return 1;
}

// During EV_PAINT, until the next strip: what is drawn at 0 appears y points further down, and only between `top` and
// `top + h` of the window. Without a height nothing is cut off.
void sb_view(int32_t y, int32_t top, int32_t h) {
    if (whole.px) { strip_px = whole.px; strip_y = whole.y; strip_h = whole.h; }
    whole.px = strip_px; whole.y = strip_y; whole.h = strip_h;
    if (h) {
        int a = max(strip_y, px(top)), b = min(strip_y + strip_h, px(top + h));
        if (b < a) b = a;
        strip_px += (ptrdiff_t)(a - strip_y) * strip_w;
        strip_y = a; strip_h = b - a;
    }
    strip_y -= px(y);
}

// Lays colour over a pixel; both are kept premultiplied, as the compositor wants them.
static inline void blend(uint32_t *p, uint32_t argb, uint32_t coverage) {
    uint32_t a = (argb >> 24) * coverage / 255, k = 255 - a, d = *p;
    if (!a) return;
    uint32_t r = (argb >> 16 & 255) * a / 255 + (d >> 16 & 255) * k / 255, g = (argb >> 8 & 255) * a / 255 + (d >> 8 & 255) * k / 255;
    uint32_t b = (argb & 255) * a / 255 + (d & 255) * k / 255, o = a + (d >> 24) * k / 255;
    *p = o << 24 | r << 16 | g << 8 | b;
}

// How much of a pixel a rounded corner covers, from 16 samples.
static uint32_t corner(int dx, int dy, int r) {
    int in = 0;
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
        int x = 8 * (r - dx) - 2 * i - 1, y = 8 * (r - dy) - 2 * j - 1;
        in += x * x + y * y <= 64 * r * r;
    }
    return (uint32_t)in * 255 / 16;
}

void sb_fill(int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius, uint32_t argb) {
    int l = px(x), t = px(y), r = px(x + w), b = px(y + h), q = px(radius);
    argb = tone(argb);
    int y0 = t > strip_y ? t : strip_y, y1 = b < strip_y + strip_h ? b : strip_y + strip_h, x0 = max(l, dirty.left), x1 = min(r, dirty.right);
    if (y0 >= y1 || x0 >= x1) return;
    GdiFlush();
    for (int j = y0; j < y1; j++) {
        uint32_t *row = strip_px + (size_t)(j - strip_y) * strip_w;
        int dy = j - t < b - 1 - j ? j - t : b - 1 - j;
        for (int i = x0; i < x1; i++) {
            int dx = i - l < r - 1 - i ? i - l : r - 1 - i;
            blend(row + i, argb, dx < q && dy < q ? corner(dx, dy, q) : 255);
        }
    }
}

// Fonts are made FINE times as large as they are shown. Text is then scaled down to the strip, which gives the even
// spacing and smooth edges that Windows' small sizes lack. Weight 1 asks for the icon font of Windows 11.
static int font(int size, int weight) {
    for (int i = 0; i < font_count; i++) if (fonts[i].size == size && fonts[i].weight == weight && fonts[i].dpi == dpi) return i;
    if (font_count == FONTS) { for (int i = 0; i < font_count; i++) DeleteObject(fonts[i].font); font_count = 0; }
    HFONT f = CreateFontW(-MulDiv(size * FINE, dpi, 96), 0, 0, 0, weight == 1 ? 400 : weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, weight == 1 ? L"Segoe Fluent Icons" : face);
    TEXTMETRICW m;
    SelectObject(ink_dc, f);
    GetTextMetricsW(ink_dc, &m);
    fonts[font_count].size = size; fonts[font_count].weight = weight; fonts[font_count].dpi = dpi; fonts[font_count].font = f; fonts[font_count].height = m.tmHeight;
    return font_count++;
}

// Texts are English and marked: `tongue.blood` has them in the language of the user.
bool words_marked(const uint8_t *s, size_t n);
size_t words_open(const uint8_t *s, size_t n, char *out, size_t cap);
const wchar_t *words_face(void);

static int wide(const uint8_t *s, size_t n, wchar_t *u, int cap) {
    char open[6000];
    if (words_marked(s, n)) { n = words_open(s, n, open, sizeof open); s = (const uint8_t *)open; }
    int k = n ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)(n < 1700 ? n : 1700), u, cap) : 0;
    return k || !n ? k : MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)(n < (size_t)cap ? n : (size_t)cap), u, cap);
}

// For tests: writes each marked text that would not fit in one of the languages to the file BLOODY_SMOOTH_TEST_CUT, with
// the width there is, the width of the text now, and the languages with what they need.
int words_try(int to);
static void note_cut(const uint8_t *s, size_t n, int w, int f) {
    static int on = -1;
    static wchar_t file[MAX_PATH];
    static uint32_t seen[4096];
    if (on < 0) on = GetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_CUT", file, MAX_PATH) > 0;
    if (!on || !words_marked(s, n)) return;
    uint32_t hash = 2166136261u ^ (uint32_t)w;
    for (size_t i = 0; i < n; i++) if (s[i] < '0' || s[i] > '9') hash = (hash ^ s[i]) * 16777619u;
    hash |= 1;
    for (uint32_t i = hash % 4096, k = 0; k < 64; i = (i + 1) % 4096, k++) { if (seen[i] == hash) return; if (!seen[i]) { seen[i] = hash; break; } }
    char out[4000];
    int at = 0, was = words_try(-1);
    for (int to = -1; to < 16; to++) {
        wchar_t u[600];
        SIZE e;
        words_try(to < 0 ? was : to);
        int k = wide(s, n, u, 600);
        SelectObject(ink_dc, fonts[f].font);
        GetTextExtentPoint32W(ink_dc, u, k, &e);
        int need = e.cx / FINE + 1;
        if (to < 0) {
            at += snprintf(out, 700, "%d\t%d\t%d\t", pt(w), pt(need), fonts[f].size);
            at += WideCharToMultiByte(CP_UTF8, 0, u, k, out + at, 1200, NULL, NULL);
        } else if (need > w && at < 3600) at += snprintf(out + at, 40, "\t%d:%d", to, pt(need));
    }
    words_try(was);
    out[at++] = '\n';
    HANDLE h = CreateFileW(file, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL);
    DWORD got;
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, out, (DWORD)at, &got, NULL); CloseHandle(h); }
}

// The width of a line of text, in points, rounded up.
uint32_t sb_measure(const uint8_t *s, size_t n, int32_t size, int32_t weight) {
    wchar_t u[600];
    SIZE e = { 0 };
    int k = wide(s, n, u, 600);
    SelectObject(ink_dc, fonts[font(size, weight)].font);
    GetTextExtentPoint32W(ink_dc, u, k, &e);
    return (uint32_t)(MulDiv(e.cx, 96, dpi * FINE) + 1);
}

// One line of text in the box at x, y, as wide as w: at its left, at its right (1) or in its middle (2). Text that does
// not fit ends in an ellipsis.
void sb_text(int32_t x, int32_t y, int32_t w, const uint8_t *s, size_t n, int32_t size, int32_t weight, uint32_t right, uint32_t argb) {
    int f = font(size, weight), h = fonts[f].height / FINE + 1, t = px(y), l = px(x), bw = px(w);
    if (!n || bw <= 0 || t >= strip_y + strip_h || t + h <= strip_y || l >= dirty.right || l + bw <= dirty.left) return;
    note_cut(s, n, bw, f);
    wchar_t u[600];
    int k = wide(s, n, u, 600);
    SIZE e;
    SelectObject(ink_dc, fonts[f].font);
    GetTextExtentPoint32W(ink_dc, u, k, &e);
    int need = e.cx / FINE + 2;
    if (need < bw) { if (right) l += right == 2 ? (bw - need) / 2 : bw - need; bw = need; }
    int fw = bw * FINE, fh = h * FINE;
    if (fw > ink_w || fh > ink_h) {
        int nw = fw > ink_w ? fw : ink_w, nh = fh > ink_h ? fh : ink_h;
        uint32_t *made = bitmap(ink_dc, &ink_bmp, nw, nh);
        if (!made) return;
        ink_px = made; ink_w = nw; ink_h = nh;
    }
    argb = tone(argb);
    SetTextColor(ink_dc, 0xFFFFFF);
    SetBkMode(ink_dc, TRANSPARENT);
    GdiFlush();
    for (int j = 0; j < fh; j++) memset(ink_px + (size_t)j * ink_w, 0, (size_t)fw * 4);
    RECT box = { 0, 0, fw, fh };
    DrawTextW(ink_dc, u, k, &box, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS | DT_LEFT);
    GdiFlush();
    for (int j = 0; j < h; j++) {
        int at = t + j - strip_y;
        if (at < 0 || at >= strip_h) continue;
        uint32_t *row = strip_px + (size_t)at * strip_w;
        for (int i = max(0, dirty.left - l); i < bw && l + i < dirty.right; i++) {
            uint32_t sum = 0;
            for (int v = 0; v < FINE; v++) {
                const uint32_t *ink = ink_px + (size_t)(j * FINE + v) * ink_w + i * FINE;
                for (int q = 0; q < FINE; q++) sum += ink[q] & 255;
            }
            if (!sum) continue;
            // Light text on dark looks too thin when it is only averaged, so the middle tones are lifted a little.
            uint32_t ink = sum / (FINE * FINE);
            blend(row + l + i, argb, ink + ink * (255 - ink) / 850);
        }
    }
}

// ---- A long title that moves ----

// The whole line as it covers the pixels, made once, so that each step only has to lay it over the bar again.
static struct { uint8_t *ink; int w, h, size, weight, dpi; char text[600]; size_t n; } line;
enum { LINE_MOST = 6000 };

// Another language: what was measured and drawn so far is of no use.
void layer_words_changed(void) { free(line.ink); line.ink = NULL; if (win) invalidate_all(); }

static int roll_step(void) { return max(1, (dpi + 48) / 96); }

static bool make_line(const uint8_t *s, size_t n, int size, int weight) {
    if (line.ink && line.n == n && line.size == size && line.weight == weight && line.dpi == dpi && !memcmp(line.text, s, n)) return true;
    int f = font(size, weight), h = fonts[f].height / FINE + 1, part = 256;
    wchar_t u[600];
    int k = wide(s, n, u, 600);
    SIZE e;
    SelectObject(ink_dc, fonts[f].font);
    GetTextExtentPoint32W(ink_dc, u, k, &e);
    int w = min(e.cx / FINE + 2, LINE_MOST);
    if (part * FINE > ink_w || h * FINE > ink_h) {
        int nw = max(part * FINE, ink_w), nh = max(h * FINE, ink_h);
        uint32_t *made = bitmap(ink_dc, &ink_bmp, nw, nh);
        if (!made) return false;
        ink_px = made; ink_w = nw; ink_h = nh;
    }
    free(line.ink);
    line.ink = calloc((size_t)w * h, 1);
    if (!line.ink) return false;
    SetTextColor(ink_dc, 0xFFFFFF);
    SetBkMode(ink_dc, TRANSPARENT);
    for (int x = 0; x < w; x += part) {
        RECT box = { 0, 0, part * FINE, h * FINE };
        GdiFlush();
        for (int j = 0; j < h * FINE; j++) memset(ink_px + (size_t)j * ink_w, 0, (size_t)part * FINE * 4);
        ExtTextOutW(ink_dc, -x * FINE, 0, ETO_CLIPPED, &box, u, (UINT)k, NULL);
        GdiFlush();
        for (int j = 0; j < h; j++) for (int i = 0; i < part && x + i < w; i++) {
            uint32_t sum = 0;
            for (int v = 0; v < FINE; v++) for (int q = 0; q < FINE; q++) sum += ink_px[(size_t)(j * FINE + v) * ink_w + i * FINE + q] & 255;
            sum /= FINE * FINE;
            line.ink[(size_t)j * w + x + i] = (uint8_t)min(255u, sum + sum * (255 - sum) / 850);
        }
    }
    line.w = w; line.h = h; line.size = size; line.weight = weight; line.dpi = dpi; line.n = n;
    memcpy(line.text, s, n);
    return true;
}

// A text that is too long for its box, after so many steps to the left. It follows itself after the gap, and fades at
// both ends of the box, at the left only once it has left its place.
void sb_text_roll(int32_t x, int32_t y, int32_t w, const uint8_t *s, size_t n, int32_t size, int32_t weight, int32_t gone, int32_t gap, uint32_t argb) {
    int t = px(y), l = px(x), bw = px(w), soft = px(8);
    if (n > sizeof line.text || !make_line(s, n, size, weight) || line.w < bw) { sb_text(x, y, w, s, n, size, weight, 0, argb); return; }
    if (t >= strip_y + strip_h || t + line.h <= strip_y || l >= dirty.right || l + bw <= dirty.left) return;
    int round = line.w + px(gap), from = gone * roll_step() % round;
    argb = tone(argb);
    GdiFlush();
    for (int j = max(0, strip_y - t); j < line.h && t + j < strip_y + strip_h; j++) {
        uint32_t *row = strip_px + (size_t)(t + j - strip_y) * strip_w;
        for (int i = max(0, dirty.left - l); i < bw && l + i < dirty.right; i++) {
            int at = from + i;
            if (at >= round) at -= round;
            uint32_t ink = at < line.w ? line.ink[(size_t)j * line.w + at] : 0;
            if (!ink) continue;
            if (i >= bw - soft) ink = ink * (uint32_t)(bw - i) / (uint32_t)(soft + 1);
            if (gone && i < soft) ink = ink * (uint32_t)(i + 1) / (uint32_t)(soft + 1);
            blend(row + l + i, argb, ink);
        }
    }
}

// Whether the text is back at its place after so many steps.
uint32_t sb_rolled(int32_t gone, int32_t gap) { return !line.ink || gone * roll_step() >= line.w + px(gap); }

// The icon Windows has for a kind of file, found by the ending of its name. kind: 0 file, 1 folder, 2 drive, 3 Windows'
// drive, up to 7 for the network, 8 for this program itself, and from 9 on the places that Windows has an icon for.
void sb_icon(int32_t x, int32_t y, int32_t size, const uint8_t *name, size_t n, uint32_t kind) {
    int t = px(y), s = px(size);
    // Our own icon only comes in its own sizes, in the middle of the place for it.
    int aside = kind == 8 ? (s - logo_size(s)) / 2 : 0;
    if (kind == 8) s = logo_size(s);
    if (kind > 17 || t >= strip_y + strip_h || t + s <= strip_y || px(x) >= dirty.right || px(x) + s <= dirty.left) return;
    wchar_t ext[16] = { 0 };
    if (kind) { ext[0] = L'/'; ext[1] = (wchar_t)(L'0' + kind); }
    else {
        size_t dot = n;
        while (dot && name[dot - 1] != '.') dot--;
        if (dot > 1 && n - dot < 14) { ext[0] = L'.'; MultiByteToWideChar(CP_UTF8, 0, (const char *)name + dot, (int)(n - dot), ext + 1, 14); CharLowerW(ext); }
    }
    int i = 0;
    while (i < icon_count && (icons[i].size != s || wcscmp(icons[i].ext, ext))) i++;
    if (i == icon_count) {
        if (icon_count == ICONS) { for (int k = 0; k < ICONS; k++) if (icons[k].icon) DestroyIcon(icons[k].icon); i = icon_count = 0; }
        wcscpy(icons[i].ext, ext);
        icons[i].size = s; icons[i].icon = NULL;
        icon_count++;
        SHFILEINFOW f = { 0 };
        if (!kind && ext[0] && s <= GetSystemMetricsForDpi(SM_CXSMICON, (UINT)dpi) &&
            SHGetFileInfoW(ext, FILE_ATTRIBUTE_NORMAL, &f, sizeof f, SHGFI_ICON | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES)) icons[i].icon = f.hIcon;
        if (kind == 8) icons[i].icon = logo(s);
        else if (!icons[i].icon) {
            static const int ids[] = { -2, -3, -32, -36, -109, -143, -33, -120, 0, -183, -184, -113, -112, -108, -189, -1043, -55, -51380 }; // file, folder, drive, the one of Windows, computer, shared folder, network drive, network, -, desktop, downloads, pictures, documents, music, videos, OneDrive, bin, home
            wchar_t p[MAX_PATH + 20];
            UINT id, k = GetSystemDirectoryW(p, MAX_PATH);
            wcscpy(p + k, kind == 17 ? L"\\shell32.dll" : L"\\imageres.dll");
            PrivateExtractIconsW(p, ids[kind], s, s, &icons[i].icon, &id, 1, 0);
        }
    }
    if (icons[i].icon) DrawIconEx(strip_dc, px(x) + aside, t + aside - strip_y, icons[i].icon, s, s, 0, NULL, DI_NORMAL);
}

// The line around a shape with round corners, one pixel wide.
void sb_edge_round(int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius, uint32_t argb) {
    int l = px(x), t = px(y), r = px(x + w), b = px(y + h), q = min(px(radius), (b - t) / 2);
    argb = tone(argb);
    int y0 = t > strip_y ? t : strip_y, y1 = b < strip_y + strip_h ? b : strip_y + strip_h, x0 = max(l, dirty.left), x1 = min(r, dirty.right);
    GdiFlush();
    for (int j = y0; j < y1; j++) {
        uint32_t *row = strip_px + (size_t)(j - strip_y) * strip_w;
        int dy = j - t < b - 1 - j ? j - t : b - 1 - j;
        for (int i = x0; i < x1; i++) {
            int dx = i - l < r - 1 - i ? i - l : r - 1 - i;
            uint32_t out = dx < q && dy < q ? corner(dx, dy, q) : 255, in = dx < 1 || dy < 1 ? 0 : dx < q && dy < q ? corner(dx - 1, dy - 1, q - 1) : 255;
            if (out > in) blend(row + i, argb, out - in);
        }
    }
}

void sb_edge(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t argb) { sb_edge_round(x, y, w, h, h, argb); }

static float fpt(int32_t sixteenths) { return (float)sixteenths * (float)dpi / (96 * 16); }
static uint32_t near_edge(float d) { return d <= -0.5f ? 255 : d >= 0.5f ? 0 : (uint32_t)((0.5f - d) * 255); }

// A line through points, given as x and y in sixteenths of a point, as thick as `thick` sixteenths, with round ends.
void sb_path(const int32_t *p, size_t n, int32_t thick, uint32_t argb) {
    float half = fpt(thick) / 2, lo_x = 1e9f, hi_x = 0, lo_y = 1e9f, hi_y = 0;
    if (n < 4 || n > 512) return;
    argb = tone(argb);
    static float q[512];
    for (size_t i = 0; i + 1 < n; i += 2) {
        q[i] = fpt(p[i]); q[i + 1] = fpt(p[i + 1]) - (float)strip_y;
        lo_x = min(lo_x, q[i]); hi_x = max(hi_x, q[i]); lo_y = min(lo_y, q[i + 1]); hi_y = max(hi_y, q[i + 1]);
    }
    GdiFlush();
    for (int j = max(0, (int)(lo_y - half - 1)); j < min(strip_h, (int)(hi_y + half + 2)); j++) for (int i = max(dirty.left, (int)(lo_x - half - 1)); i < min(dirty.right, (int)(hi_x + half + 2)); i++) {
        float x = (float)i + 0.5f, y = (float)j + 0.5f, best = 1e9f;
        for (size_t k = 0; k + 3 < n; k += 2) {
            float ax = q[k], ay = q[k + 1], bx = q[k + 2] - ax, by = q[k + 3] - ay, len = bx * bx + by * by;
            if (x < min(ax, q[k + 2]) - half - 1 || x > max(ax, q[k + 2]) + half + 1) continue;
            float s = len > 0 ? ((x - ax) * bx + (y - ay) * by) / len : 0;
            s = s < 0 ? 0 : s > 1 ? 1 : s;
            float dx = x - ax - s * bx, dy = y - ay - s * by, d = dx * dx + dy * dy;
            if (d < best) best = d;
        }
        if (best < (half + 1) * (half + 1)) blend(strip_px + (size_t)j * strip_w + i, argb, near_edge(sqrtf(best) - half));
    }
}

// Fills what is between a line and `bottom`, all in sixteenths of a point. The points go from left to right.
void sb_area(const int32_t *p, size_t n, int32_t bottom, uint32_t argb) {
    if (n < 4) return;
    float end = fpt(bottom) - (float)strip_y;
    size_t k = 0;
    argb = tone(argb);
    GdiFlush();
    for (int i = max(dirty.left, (int)fpt(p[0])); i < min(dirty.right, (int)fpt(p[n - 2 + (n & 1)])); i++) {
        float x = (float)i + 0.5f;
        while (k + 5 < n && fpt(p[k + 2]) < x) k += 2;
        float ax = fpt(p[k]), ay = fpt(p[k + 1]), bx = fpt(p[k + 2]), by = fpt(p[k + 3]), y = (bx > ax ? ay + (by - ay) * max(0.0f, min(1.0f, (x - ax) / (bx - ax))) : by) - (float)strip_y;
        for (int j = max(0, (int)y); j < min(strip_h, (int)end); j++) blend(strip_px + (size_t)j * strip_w + i, argb, near_edge(y - (float)j - 0.5f));
    }
}

// The part of a ring that `thousandths` say, clockwise from the top. x, y and the outer radius are in points, `thick` in sixteenths.
void sb_ring(int32_t x, int32_t y, int32_t radius, int32_t thick, uint32_t thousandths, uint32_t argb) {
    float cx = fpt(x * 16), cy = fpt(y * 16) - (float)strip_y, half = fpt(thick) / 2, r = fpt(radius * 16) - half, end = (float)min(thousandths, 1000u) * 6.2831853f / 1000;
    float ex = cx + r * sinf(end), ey = cy - r * cosf(end);
    int reach = (int)(r + half + 2);
    argb = tone(argb);
    GdiFlush();
    for (int j = max(0, (int)cy - reach); j < min(strip_h, (int)cy + reach); j++) for (int i = max(dirty.left, (int)cx - reach); i < min(dirty.right, (int)cx + reach); i++) {
        float dx = (float)i + 0.5f - cx, dy = (float)j + 0.5f - cy, d = fabsf(sqrtf(dx * dx + dy * dy) - r);
        if (d > half + 1) continue;
        float at = atan2f(dx, -dy);
        if (at < 0) at += 6.2831853f;
        if (at > end) {
            float a = hypotf(dx, dy + r), b = hypotf(cx + dx - ex, cy + dy - ey);
            d = min(a, b);
        }
        blend(strip_px + (size_t)j * strip_w + i, argb, near_edge(d - half));
    }
}

// The icon of an app with its middle at x, y, all in sixteenths of a point, so that it can grow smoothly.
// Without `wait`, an icon that is not there yet is left out and comes with a later painting.
void sb_app(int32_t x, int32_t y, int32_t size, const uint8_t *app, size_t n, uint32_t wait) {
    if (strip_h <= 0) return;
    const uint32_t *src = bar_icon(app, n, wait != 0);
    float s = fpt(size), l = fpt(x) - s / 2, t = fpt(y) - s / 2 - (float)strip_y, step = 64 / s;
    if (!src) { sb_fill((x - size / 2) / 16, (y - size / 2) / 16, size / 16, size / 16, 6, 0x18FFFFFF); return; }
    GdiFlush();
    for (int j = max(0, (int)t); j < min(strip_h, (int)(t + s) + 1); j++) for (int i = max(dirty.left, (int)l); i < min(dirty.right, (int)(l + s) + 1); i++) {
        uint32_t sum[4] = { 0 };
        for (int k = 0; k < 4; k++) {
            // Four samples in each pixel, each between four pixels of the picture.
            float u = ((float)i + 0.25f + 0.5f * (float)(k & 1) - l) * step - 0.5f, v = ((float)j + 0.25f + 0.5f * (float)(k >> 1) - t) * step - 0.5f;
            int iu = (int)floorf(u), iv = (int)floorf(v), fu = (int)((u - (float)iu) * 256), fv = (int)((v - (float)iv) * 256);
            for (int c = 0; c < 4; c++) {
                int a = iu + (c & 1), b = iv + (c >> 1);
                if (a < 0 || b < 0 || a > 63 || b > 63) continue;
                uint32_t p = src[b * 64 + a], w = (uint32_t)((c & 1 ? fu : 256 - fu) * (c >> 1 ? fv : 256 - fv));
                for (int e = 0; e < 4; e++) sum[e] += (p >> (8 * e) & 255) * w >> 8;
            }
        }
        uint32_t *d = strip_px + (size_t)j * strip_w + i, out = 0, keep = 255 - min(255u, sum[3] >> 10);
        for (int e = 0; e < 4; e++) out |= min(255u, (sum[e] >> 10) + (*d >> (8 * e) & 255) * keep / 255) << (8 * e);
        *d = out;
    }
}

uint32_t sb_width(void) { RECT c = inside(); return (uint32_t)pt(c.right); }
uint32_t sb_height(void) { RECT c = inside(); return (uint32_t)pt(c.bottom); }
void sb_repaint(int32_t y, int32_t h) {
    RECT c = inside();
    c.top = px(y) + origin; c.bottom = px(y + h) + origin + 1;
    soil(&c);
}
void sb_every(uint32_t ms) { if (ms) SetTimer(first, TIMER_TICK, ms, NULL); else KillTimer(first, TIMER_TICK); }
void sb_close(void) { PostMessageW(first, WM_CLOSE, 0, 0); }

void sb_title(const uint8_t *s, size_t n) {
    wchar_t u[1024];
    u[wide(s, n, u, 1023)] = 0;
    SetWindowTextW(win, u);
}

// Tells of changes in one folder from now on, or of none when there is no path.
bool bin_named(const wchar_t *path);
bool bin_watched(wchar_t *out, size_t room);
HANDLE layer_watching(const wchar_t *dir) { return FindFirstChangeNotificationW(dir, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE); }
void layer_watch(HANDLE w) {
    if (watch != INVALID_HANDLE_VALUE) FindCloseChangeNotification(watch);
    watch = w;
}
void sb_watch(const uint8_t *path, size_t n) {
    wchar_t u[1024];
    u[wide(path, n, u, 1023)] = 0;
    if (bin_named(u) && !bin_watched(u, 1024)) n = 0;
    layer_watch(n ? layer_watching(u) : INVALID_HANDLE_VALUE);
}

void sb_edit_end(void) {
    HWND e = edit;
    edit = NULL;
    if (!e) return;
    DestroyWindow(e);
    SetFocus(win);
}

// Opens the text field. With `stem` 1, a name is selected up to its ending. With 2 there are more fields, and Tab is told as 4 or 5.
void sb_edit(int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t *s, size_t n, uint32_t stem) {
    wchar_t u[1024];
    int k = wide(s, n, u, 1023), end = k;
    u[k] = 0;
    sb_edit_end();
    edit_tabs = stem == 2;
    if (stem == 1) { while (end && u[end - 1] != L'.') end--; end = end > 1 ? end - 1 : k; }
    if (edit_font) DeleteObject(edit_font);
    edit_font = CreateFontW(-px(13), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
    if (!edit_brush) edit_brush = CreateSolidBrush(edit_paper());
    HWND e = CreateWindowExW(0, L"EDIT", u, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, px(x), px(y), px(w), px(h), win, NULL, NULL, NULL);
    if (!e) return;
    SendMessageW(e, WM_SETFONT, (WPARAM)edit_font, FALSE);
    SendMessageW(e, EM_SETSEL, 0, end);
    edit_proc = (WNDPROC)SetWindowLongPtrW(e, GWLP_WNDPROC, (LONG_PTR)edit_keys);
    edit = e;
    SetFocus(e);
}

uint64_t sb_edit_text(uint8_t *out, size_t cap) {
    wchar_t u[1024];
    int k = edit ? GetWindowTextW(edit, u, 1024) : 0;
    return k ? (uint64_t)WideCharToMultiByte(CP_UTF8, 0, u, k, (char *)out, (int)cap, NULL, NULL) : 0;
}

// Shows a menu and waits for the choice: the number of the line from 1, or 0. A line "-" separates, and "!" before a
// line greys it out. A line that begins with 3 opens a menu of its own with the lines up to one that is only a 4. With AT_POINTER for x it opens where the desktop was clicked.
enum { AT_POINTER = -32768 };
POINT desk_at(void);
HWND desk_under(void);
void layer_front(HWND h);
uint32_t sb_menu(const uint8_t *s, size_t n, int32_t x, int32_t y) {
    static int shown = -1;
    if (shown != lit) {
        // Dark menus have no documented call; these two are what Windows' own programs use, by number.
        HMODULE ux = LoadLibraryExW(L"uxtheme.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        int(WINAPI *mode)(int) = (int(WINAPI *)(int))(void *)GetProcAddress(ux, MAKEINTRESOURCEA(135));
        void(WINAPI *flush)(void) = (void(WINAPI *)(void))(void *)GetProcAddress(ux, MAKEINTRESOURCEA(136));
        if (mode && flush) { mode(lit ? 3 : 2); flush(); }
        shown = lit;
    }
    wchar_t u[2048];
    int k = wide(s, n, u, 2047);
    u[k] = 0;
    HMENU m = CreatePopupMenu(), whole = m;
    UINT id = 1;
    for (wchar_t *p = u; *p; id++) {
        wchar_t *e = wcschr(p, L'\n');
        if (e) *e = 0;
        if (*p == 3) { HMENU in = CreatePopupMenu(); AppendMenuW(whole, MF_POPUP, (UINT_PTR)in, p + 1); m = in; }
        else if (*p == 4) m = whole;
        else if (!wcscmp(p, L"-")) AppendMenuW(m, MF_SEPARATOR, 0, NULL);
        // A sign in front says that a line cannot be chosen, or that it is on.
        else AppendMenuW(m, *p == L'!' ? MF_GRAYED : *p == 2 ? MF_CHECKED : MF_STRING, id, *p == L'!' || *p == 2 ? p + 1 : p);
        if (!e) break;
        p = e + 1;
    }
    m = whole;
    bool below = glass && at_top && y < 0;
    POINT at = { px(x), below ? px(BAR - y) : px(y) + origin };
    if (glass) { POINT d = glide_drift(); at.x += d.x; at.y += d.y; }
    ClientToScreen(win, &at);
    if (x == AT_POINTER) at = desk_at();
    // A menu only goes away by a click elsewhere when its window is in front, which the bar never is by itself.
    HWND front = GetForegroundWindow();
    if (glass) { if (front && !layer_ours(front)) before = front; layer_front(win); }
    UINT got = (UINT)TrackPopupMenuEx(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | (!glass || x == AT_POINTER ? 0 : below ? TPM_CENTERALIGN : TPM_BOTTOMALIGN | TPM_CENTERALIGN), at.x, at.y, win, NULL);
    // After a click on the desktop the keyboard belongs to the desktop, as it does with the menu of Windows.
    if (x == AT_POINTER && IsWindow(desk_under())) front = desk_under();
    if (glass && front) SetForegroundWindow(front);
    DestroyMenu(m);
    return got;
}

// For files.c: the window that a file operation belongs to, and the count of operations under way.
HWND layer_job(void) { jobs++; return first; }
void layer_job_done(HWND h) { PostMessageW(h, MSG_JOB, 0, 0); }
// The window that news are sent to, and the bar that is at hand.
HWND layer_window(void) { return first; }
HWND layer_here(void) { return win; }
bool layer_glass(void) { return glass; }
void layer_windows_changed(void) { SetTimer(first, TIMER_SHELL, 40, NULL); }
int layer_px(int p) { return px(p); }

// The place of the bar on the screen when all of it is there.
static RECT home_place(void) {
    RECT wa = sides[side].room;
    int x = wa.left + (wa.right - wa.left - put_w) / 2, y = at_top ? wa.top + px(EDGE) : wa.bottom - put_h - px(EDGE);
    return (RECT){ x, y, x + put_w, y + put_h };
}
RECT layer_home(void) { return home_place(); }

static LRESULT CALLBACK edge_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_MOUSEMOVE) { SetTimer(h, 1, 90, NULL); return 0; }
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (m == WM_TIMER) {
        RECT r;
        POINT p;
        KillTimer(h, 1);
        GetWindowRect(h, &r);
        GetCursorPos(&p);
        InflateRect(&r, 0, px(4));
        for (int i = 0; waiting() && i < side_count; i++) if (i != side && sides[i].edge == h) { use(i); break; }
        // Someone who only passes on the way to the taskbar, or moves a window, does not mean the bar.
        if (h == edge && away && PtInRect(&r, p) && GetAsyncKeyState(VK_LBUTTON) >= 0) emit(EV_EDGE, 1, 0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void show_edge(void) {
    if (!edge) {
        WNDCLASSW c = { .lpfnWndProc = edge_proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"BloodySmoothEdge", .hCursor = LoadCursorW(NULL, IDC_ARROW) };
        RegisterClassW(&c);
        edge = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED, c.lpszClassName, L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, c.hInstance, NULL);
        SetLayeredWindowAttributes(edge, 0, 1, LWA_ALPHA);
    }
    RECT r = home_place();
    int thick = px(2);
    SetWindowPos(edge, HWND_TOPMOST, r.left, at_top ? r.top - px(EDGE) : r.bottom + px(EDGE) - thick, put_w, thick, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

// Shows the windows. The one with the glass is as large as the screen has room, except for a rim at the far side, and only
// its shapes move: moving both would be two steps that can be seen.
static void put(void) {
    RECT pane = sides[side].room;
    if (at_top) pane.bottom -= px(EDGE); else pane.top += px(EDGE);
    if (!solid) glass_place(pane.left, pane.top, pane.right - pane.left, pane.bottom - pane.top);
    glide_glass(!solid, pane);
    if (!IsWindowVisible(win)) SetWindowPos(win, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
}

// Only what has not gone over the edge may be seen, because the taskbar of Windows can be there.
static void cut_slid(void) {
    int gone = max(0, slid - px(EDGE));
    if (gone) SetWindowRgn(win, at_top ? CreateRectRgn(0, gone, put_w, put_h) : CreateRectRgn(0, 0, put_w, put_h - gone), FALSE);
    else if (cut) SetWindowRgn(win, NULL, FALSE);
    cut = gone > 0;
}

// Puts the bar, w by h points, at the middle of its edge of the screen, and glass behind the shapes: number, x, y, width,
// height and radius of each, see glide.h for the numbers. `above` is how much of it lies above 0. It goes there in `ms`,
// as soon as it is painted. Returns whether there is glass.
uint32_t sb_place(int32_t w, int32_t h, int32_t above, uint32_t ms, const int32_t *shapes, size_t n) {
    static RECT rooms[SIDES];
    Shape all[GLIDE_MOST];
    int k = 0;
    put_w = px(w); put_h = px(h); origin = px(above);
    if (away) { show_edge(); return !solid; }
    put();
    for (size_t i = 0; i + 5 < n && k < GLIDE_MOST; i += 6, k++) {
        const int32_t *s = shapes + i;
        all[k] = (Shape){ { px(s[1]), px(s[2]) + origin, px(s[1] + s[3]), px(s[2] + s[4]) + origin }, px(s[5]), s[0], 1000 };
    }
    RECT r = home_place();
    // On another screen, or one of another size, there is no way from the old place to the new one.
    if (slid || !EqualRect(&rooms[side], &sides[side].room)) ms = 0;
    rooms[side] = sides[side].room;
    glide_place((POINT){ r.left, r.top }, put_w, put_h, all, k, (int)ms, at_top);
    glide_slide(at_top ? -slid : slid);
    cut_slid();
    glide_glass_again();
    InvalidateRect(win, NULL, FALSE);
    return !solid;
}

// Puts the bar at the top of the screen (1) or at the bottom (0) from the next sb_place on.
void sb_at_top(uint32_t top) { if (at_top != (top != 0)) space_due = true; at_top = top != 0; }

// Moves the bar over the edge: 0 is all there, 1000 gone. After it was gone, sb_place shows it again.
void sb_slide(int32_t thousandths) {
    bool was = away;
    slid = MulDiv(px(BAR + EDGE), thousandths, 1000);
    away = thousandths >= 1000;
    if (away && !was) { ShowWindow(win, SW_HIDE); glass_hide(); show_edge(); }
    if (was && !away) ShowWindow(edge, SW_HIDE);
    if (was || away || put_h > px(BAR)) return;
    put();
    glide_slide(at_top ? -slid : slid);
    cut_slid();
}

// Tells in a while (EV_EDGE, 0) that it is time to see whether the bar can go.
void sb_rest(uint32_t ms) { if (ms) SetTimer(win, TIMER_REST, ms, NULL); else KillTimer(win, TIMER_REST); }

// Whether the pointer is on the bar, or between it and the edge.
uint32_t sb_near(void) {
    RECT r = home_place();
    POINT p;
    GetCursorPos(&p);
    if (at_top) r.top -= px(EDGE); else r.bottom += px(EDGE);
    return PtInRect(&r, p) != 0;
}

// Asks for frames about sixty times a second, as long as something moves.
void sb_turn_soon(uint32_t ms) { if (ms) SetTimer(first, TIMER_TURN, ms, NULL); else KillTimer(first, TIMER_TURN); }
void sb_frames(uint32_t on) { if (on) SetTimer(win, TIMER_FRAME, 15, NULL); else KillTimer(win, TIMER_FRAME); }

// Listens to the sound that plays, fifteen times a second, unless Windows is told to show no movement.
void sb_wave(uint32_t on) {
    BOOL moves = TRUE;
    if (on) SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0);
    if (on && moves) SetTimer(first, TIMER_WAVE, 66, NULL); else KillTimer(first, TIMER_WAVE);
}

// The next step of a long title, again and again after so many milliseconds. 0 ends that.
void sb_roll(uint32_t ms) { if (ms) SetTimer(first, TIMER_ROLL, ms, NULL); else KillTimer(first, TIMER_ROLL); }

// For drop.c: files are over the bar (1), were dropped (2) or left again (0).
bool layer_drag(int screen_x, int screen_y, int how) {
    static int over_side;
    POINT p = { screen_x, screen_y };
    RECT r;
    if (!glass) {
        if (!waiting()) return false;
        ScreenToClient(win, &p);
        emit3(EV_DRAG, pt(p.x), pt(p.y), how);
        return true;
    }
    // Files that leave are not over any bar, so they were over the one from before.
    for (int i = 0; how && i < side_count; i++) if (GetWindowRect(sides[i].win, &r) && PtInRect(&r, p)) over_side = i;
    if (over_side >= side_count) over_side = 0;
    if (waiting()) use(over_side);
    ScreenToClient(sides[over_side].win, &p);
    p.y -= over_side == side ? origin : sides[over_side].origin;
    if (!waiting()) {
        // Without the end the panel would stay open.
        if (how != 1) { late[0] = pt(p.x); late[1] = pt(p.y); late[2] = how; late_side = over_side; SetTimer(first, TIMER_DRAG, 20, NULL); }
        return false;
    }
    emit3(EV_DRAG, pt(p.x), pt(p.y), how);
    return true;
}

void sb_repaint_box(int32_t x, int32_t y, int32_t w, int32_t h) {
    RECT c = { px(x), px(y) + origin, px(x + w) + 1, px(y + h) + origin + 1 };
    soil(&c);
}

void sb_repaint_at(int32_t x, int32_t w) {
    RECT c = inside();
    c.left = px(x); c.right = px(x + w) + 1;
    soil(&c);
}

// The room there is on the screen, in points.
void sb_screen(int32_t *out, size_t n) {
    RECT wa = sides[side].room;
    if (n >= 2) { out[0] = pt(wa.right - wa.left); out[1] = pt(wa.bottom - wa.top); }
}

// Brings a window to the front. Windows allows that to the program in front and to the one that sent the last key. So a key
// that means nothing is sent first. A real key may come in between, such as Ctrl that is let go after Ctrl+Alt+Tab, and
// then the other program has the last one again. Therefore each try sends its own.
void layer_front(HWND h) {
    INPUT i[2] = { { .type = INPUT_KEYBOARD, .ki.wVk = 0xE8 }, { .type = INPUT_KEYBOARD, .ki = { .wVk = 0xE8, .dwFlags = KEYEVENTF_KEYUP } } };
    SetForegroundWindow(h);
    for (int k = 0; k < 20 && GetForegroundWindow() != h; k++) {
        SendInput(2, i, sizeof *i);
        // The first try is at once, the later ones give the key a moment to arrive.
        if (k) Sleep(5);
        SetForegroundWindow(h);
    }
}

// Takes the keyboard (1), gives it back to the window that had it (0).
void sb_focus(uint32_t on) {
    if (!on) { if (GetForegroundWindow() == win && before) SetForegroundWindow(before); return; }
    HWND front = GetForegroundWindow();
    if (front && !layer_ours(front)) before = front;
    // A window that is not there cannot have the keyboard.
    if (away || slid) { sb_slide(0); put(); glide_slide(0); cut_slid(); }
    layer_front(win);
    SetFocus(win);
}
HWND layer_before(void) { return before; }

// How many bytes of a text fit into one line w points wide, up to the end of a word where there is one.
uint64_t sb_fit(const uint8_t *s, size_t n, int32_t w, int32_t size) {
    wchar_t u[600];
    size_t part = n < 590 ? n : 590;
    while (part && part < n && (s[part] & 0xC0) == 0x80) part--;
    int k = part ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)part, u, 600) : 0, fits = 0;
    SIZE e;
    SelectObject(ink_dc, fonts[font(size, 400)].font);
    if (!k || !GetTextExtentExPointW(ink_dc, u, k, px(w) * FINE, &fits, NULL, &e)) return n;
    if (fits >= k) return part;
    int end = fits;
    while (end && u[end - 1] != L' ') end--;
    if (!end) end = fits ? fits : 1;
    if (end > 1 && IS_HIGH_SURROGATE(u[end - 1])) end--;
    return (uint64_t)WideCharToMultiByte(CP_UTF8, 0, u, end, NULL, 0, NULL, NULL);
}

// Lays a picture over the middle of a box, made smaller if it does not fit. Its colours are multiplied by alpha. Without a
// picture it only tells whether any of the box is being painted.
bool layer_paint(int x, int y, int w, int h, const uint32_t *from, int pw, int ph, int radius) {
    int l = px(x), t = px(y), bw = px(w), bh = px(h);
    if (t >= strip_y + strip_h || t + bh <= strip_y || l >= dirty.right || l + bw <= dirty.left) return false;
    if (!from || pw <= 0 || ph <= 0) return true;
    int ow = pw, oh = ph;
    if (ow > bw) { oh = max(1, MulDiv(oh, bw, ow)); ow = bw; }
    if (oh > bh) { ow = max(1, MulDiv(ow, bh, oh)); oh = bh; }
    l += (bw - ow) / 2; t += (bh - oh) / 2;
    GdiFlush();
    for (int j = max(t, strip_y); j < min(t + oh, strip_y + strip_h); j++) {
        uint32_t *row = strip_px + (ptrdiff_t)(j - strip_y) * strip_w;
        const uint32_t *src = from + (size_t)((j - t) * (int64_t)ph / oh) * pw;
        int dy = min(j - t, t + oh - 1 - j);
        for (int i = max(l, dirty.left); i < min(l + ow, dirty.right); i++) {
            int dx = min(i - l, l + ow - 1 - i);
            uint32_t c = src[ow == pw ? i - l : (i - l) * (int64_t)pw / ow], part = dx < radius && dy < radius ? corner(dx, dy, radius) : 255, keep = 255 - (c >> 24) * part / 255, d = row[i], out = 0;
            for (int e = 0; e < 32; e += 8) out |= min(255u, (c >> e & 255) * part / 255 + (d >> e & 255) * keep / 255) << e;
            row[i] = out;
        }
    }
    return true;
}

// A picture from a file in a box, with round corners: covering all of it, or whole and in the middle.
void sb_picture(int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius, const uint8_t *s, size_t n, uint32_t fill) {
    int l = px(x), t = px(y), bw = px(w), bh = px(h), q = px(radius), pw = 0, ph = 0;
    if (t >= strip_y + strip_h || t + bh <= strip_y || l >= dirty.right || l + bw <= dirty.left) return;
    // Those for the desktop are large, so they are loaded aside and painted when they are there.
    bool wall = n > 5 && !memcmp(s, "wall:", 5);
    const uint32_t *p = wall ? wall_picture(s + 5, n - 5, bw, bh) : clip_picture(s, n, bw, bh, fill != 0, &pw, &ph);
    if (wall) { pw = bw; ph = bh; }
    if (!p) { if (fill) sb_fill(x, y, w, h, radius, 0x18FFFFFF); return; }
    l += (bw - pw) / 2; t += (bh - ph) / 2;
    GdiFlush();
    for (int j = max(t, strip_y); j < min(t + ph, strip_y + strip_h); j++) {
        uint32_t *row = strip_px + (size_t)(j - strip_y) * strip_w;
        int dy = min(j - t, t + ph - 1 - j);
        for (int i = max(l, dirty.left); i < min(l + pw, dirty.right); i++) {
            int dx = min(i - l, l + pw - 1 - i);
            uint32_t c = p[(size_t)(j - t) * pw + (i - l)], part = dx < q && dy < q ? corner(dx, dy, q) : 255, keep = 255 - (c >> 24) * part / 255, d = row[i], out = 0;
            for (int e = 0; e < 32; e += 8) out |= min(255u, (c >> e & 255) * part / 255 + (d >> e & 255) * keep / 255) << e;
            row[i] = out;
        }
    }
}

// Takes the light or the dark theme for everything in this window.
void sb_look(uint32_t light) {
    BOOL dark = !light;
    COLORREF caption = light ? 0xF1F1F1 : 0x181616;
    lit = light != 0;
    DwmSetWindowAttribute(win, 20, &dark, sizeof dark); // DWMWA_USE_IMMERSIVE_DARK_MODE
    for (int i = 0; i < side_count; i++) DwmSetWindowAttribute(sides[i].win, 20, &dark, sizeof dark);
    if (!glass) DwmSetWindowAttribute(win, 35, &caption, sizeof caption); // DWMWA_CAPTION_COLOR
    if (edit_brush) { DeleteObject(edit_brush); edit_brush = NULL; }
    if (edit) { edit_brush = CreateSolidBrush(edit_paper()); InvalidateRect(edit, NULL, TRUE); }
    invalidate_all();
}

static int CALLBACK is_there(const LOGFONTW *f, const TEXTMETRICW *m, DWORD kind, LPARAM found) {
    (void)m; (void)kind;
    wcscpy((wchar_t *)found, f->lfFaceName);
    return 0;
}

// Writes with this typeface from now on, or with the usual one when there is none of that name. Returns whether there is.
uint32_t sb_face(const uint8_t *s, size_t n) {
    LOGFONTW f = { .lfCharSet = DEFAULT_CHARSET };
    wchar_t found[LF_FACESIZE] = { 0 }, u[1024];
    int k = wide(s, n, u, 1023);
    u[k] = 0;
    if (k && k < LF_FACESIZE) { wcscpy(f.lfFaceName, u); EnumFontFamiliesExW(ink_dc, &f, is_there, (LPARAM)found, 0); }
    const wchar_t *to = *found ? u : words_face();
    if (wcscmp(face, to)) { wcscpy(face, to); forget_fonts(); invalidate_all(); }
    return *found != 0;
}

// What is behind the bar: 0 what is there, blurred, 1 the wallpaper, blurred, 2 nothing.
bool glass_kind(int kind);
void sb_behind(uint32_t kind) { solid = no_glass || kind == 2 || !glass_kind((int)kind); 
    int was = side;
    if (solid && !no_glass) for (int i = 0; i < side_count; i++) { use(i); glass_shapes(NULL, NULL, NULL, 0); }
    use(was);
}

// Whether things may move, which Windows can be told not to do.
uint32_t sb_moves(void) { BOOL on = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0); return on != 0; }

static BOOL CALLBACK tell_one(HWND h, LPARAM unused) {
    (void)unused;
    wchar_t c[20];
    if (!layer_ours(h) && GetClassNameW(h, c, 20) && !wcscmp(c, L"BloodySmooth")) PostMessageW(h, told, 0, 0);
    return TRUE;
}
// Lets the other windows of ours know that settings are different.
void sb_tell(void) { EnumWindows(tell_one, 0); }
