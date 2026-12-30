// The window switcher: the keys while Alt+Tab is under way, live pictures of the windows, and going to one of them.
#include <windows.h>
#include <dwmapi.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

HWND layer_window(void);
HWND layer_here(void);
bool layer_ours(HWND h);
int layer_down(int y);
int layer_px(int pt);
void layer_front(HWND h);
enum { MSG_HOT = WM_APP + 8, MSG_TURN = WM_APP + 10 };
enum { HOT_NEXT = 3, HOT_BACK, HOT_GO, HOT_SHOW, HOT_STAY, HOT_TASKS };

extern volatile LONG keys_taken; // 2 is Alt+Tab, 4 Ctrl+Shift+Escape
static volatile LONG turning; // 0 no, 1 until Alt is let go, 2 until something is chosen

static void nothing(void) {
    // A key that means nothing. Without a key in between, letting go of Alt would open the menu of the window in front.
    INPUT i[2] = { { .type = INPUT_KEYBOARD, .ki.wVk = 0xE8 }, { .type = INPUT_KEYBOARD, .ki = { .wVk = 0xE8, .dwFlags = KEYEVENTF_KEYUP } } };
    SendInput(2, i, sizeof *i);
}

static bool held(int key) { return GetAsyncKeyState(key) < 0; }

// Looks at one key for the hook in clip.c. Returns whether nobody else shall see it. Keys other than Alt+Tab and
// Ctrl+Shift+Escape are only taken while the switcher is on the screen, and nothing about them is stored.
bool turn_key(const KBDLLHOOKSTRUCT *k, bool down) {
    static bool tab, escape;
    DWORD c = k->vkCode;
    if (c == 0xE8) return false;
    if (c == VK_TAB) {
        if (!down) { bool was = tab; tab = false; return was; }
        if (!held(VK_MENU) || held(VK_LWIN) || held(VK_RWIN)) return turning != 0;
        if (!turning && !(keys_taken & 2)) return false;
        tab = true;
        if (!turning) { turning = held(VK_CONTROL) ? 2 : 1; nothing(); if (turning == 2) PostMessageW(layer_window(), MSG_HOT, HOT_STAY, 0); }
        PostMessageW(layer_window(), MSG_HOT, held(VK_SHIFT) ? HOT_BACK : HOT_NEXT, 0);
        return true;
    }
    if (c == VK_ESCAPE && !turning) {
        if (!down) { bool was = escape; escape = false; return was; }
        if (!held(VK_CONTROL) || !held(VK_SHIFT) || held(VK_MENU) || !(keys_taken & 4)) return false;
        if (!escape) PostMessageW(layer_window(), MSG_HOT, HOT_TASKS, 0);
        return escape = true;
    }
    if (!turning) return false;
    if (c == VK_MENU || c == VK_LMENU || c == VK_RMENU) {
        if (!down && turning == 1) { turning = 0; PostMessageW(layer_window(), MSG_HOT, HOT_GO, 0); }
        return false;
    }
    if (c == VK_SHIFT || c == VK_LSHIFT || c == VK_RSHIFT || c == VK_CONTROL || c == VK_LCONTROL || c == VK_RCONTROL || c == VK_LWIN || c == VK_RWIN) return false;
    // Should an end have been missed, the keys belong to the others again.
    if (turning == 1 ? !held(VK_MENU) : !layer_ours(GetForegroundWindow())) { turning = 0; return false; }
    if (down) PostMessageW(layer_window(), MSG_TURN, c, k->scanCode);
    return true;
}

void sb_turn_end(void) { turning = 0; }

// The letter that a key stands for, without the Alt that is held.
uint32_t turn_letter(WPARAM key, LPARAM scan) {
    BYTE state[256] = { 0 };
    wchar_t u[4];
    if (held(VK_SHIFT)) state[VK_SHIFT] = 0x80;
    if (GetKeyState(VK_CAPITAL) & 1) state[VK_CAPITAL] = 1;
    return ToUnicodeEx((UINT)key, (UINT)scan, state, u, 4, 4, GetKeyboardLayout(0)) == 1 && u[0] >= 32 && u[0] != 127 ? u[0] : 0;
}

// Brings a window to the front.
void sb_turn_to(uint64_t id) {
    HWND h = (HWND)(uintptr_t)id;
    if (!IsWindow(h)) return;
    if (IsIconic(h)) ShowWindowAsync(h, SW_RESTORE);
    layer_front(h);
}

// ---- Live pictures ----

enum { MOST = 40 };
static struct Live { HWND of; HTHUMBNAIL thumb; bool used; } live[MOST];
static int live_count;

// Shows these windows live: number, x, y, width and height of the box in each line. All others go.
void sb_turn_live(const uint8_t *s, size_t n) {
    char *text = malloc(n + 1), *p = text;
    if (!text) return;
    memcpy(text, s, n);
    text[n] = 0;
    for (int i = 0; i < live_count; i++) live[i].used = false;
    while (*p) {
        HWND of = (HWND)(uintptr_t)strtoull(p, &p, 10);
        long b[4];
        for (int i = 0; i < 4; i++) b[i] = strtol(p, &p, 10);
        while (*p && (*p < '0' || *p > '9')) p++;
        int i = 0;
        while (i < live_count && live[i].of != of) i++;
        if (i == live_count) {
            if (live_count == MOST) continue;
            live[i] = (struct Live){ .of = of };
            if (FAILED(DwmRegisterThumbnail(layer_here(), of, &live[i].thumb))) continue;
            live_count++;
        }
        live[i].used = true;
        SIZE z = { 0 };
        DwmQueryThumbnailSourceSize(live[i].thumb, &z);
        int w = layer_px(b[2]), h = layer_px(b[3]), tw = w, th = z.cx ? MulDiv(w, z.cy, z.cx) : h;
        if (th > h) { th = h; tw = z.cy ? MulDiv(h, z.cx, z.cy) : w; }
        // Small windows are not blown up.
        if (z.cx && tw > z.cx) { tw = z.cx; th = z.cy; }
        int x = layer_px(b[0]) + (w - tw) / 2, y = layer_down(b[1]) + (h - th) / 2;
        // A minimised window that Windows has no picture of is only a title bar, so its icon stays visible.
        DWM_THUMBNAIL_PROPERTIES how = { .dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE, .rcDestination = { x, y, x + tw, y + th }, .fVisible = z.cx > 0 && !(IsIconic(of) && z.cy < 60) };
        DwmUpdateThumbnailProperties(live[i].thumb, &how);
    }
    for (int i = 0; i < live_count;) { if (live[i].used) i++; else { DwmUnregisterThumbnail(live[i].thumb); live[i] = live[--live_count]; } }
    free(text);
}
