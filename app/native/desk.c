// The menu of the desktop. A right click there is taken before Explorer sees it; together with Shift, or on an icon that is
// no file on the desktop, it goes on to Explorer as ever. deskview.blood finds out what is there.
#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <stdint.h>
#include <string.h>

HWND layer_window(void);
extern const ULONG_PTR keys_mark; // on clicks that this program makes, see keys.c
enum { MSG_HOT = WM_APP + 8, HOT_DESK = 130, MSG_LOOK = WM_APP + 1 };

static volatile LONG wanted;
int desk_find(void);
static volatile LONG deciding;
static DWORD thread;
static POINT at;
static HWND under;

static void right_click(void) {
    INPUT i[2] = { { .type = INPUT_MOUSE, .mi = { .dwFlags = MOUSEEVENTF_RIGHTDOWN, .dwExtraInfo = keys_mark } }, { .type = INPUT_MOUSE, .mi = { .dwFlags = MOUSEEVENTF_RIGHTUP, .dwExtraInfo = keys_mark } } };
    SendInput(2, i, sizeof *i);
}

static bool is(HWND h, const wchar_t *name) { wchar_t c[64]; return h && GetClassNameW(h, c, 64) && !wcscmp(c, name); }

static bool on_desktop(POINT p) {
    static const wchar_t *test;
    static bool asked;
    if (!asked) { asked = true; test = _wgetenv(L"BLOODY_SMOOTH_TEST_DESK"); }
    HWND h = WindowFromPoint(p), top = h ? GetAncestor(h, GA_ROOT) : NULL;
    // A test has a window of its own for the desktop.
    if (test) { wchar_t t[200]; return top && GetWindowTextW(top, t, 200) && !wcscmp(t, test); }
    return (is(top, L"Progman") || is(top, L"WorkerW")) && (h == top || is(h, L"SHELLDLL_DefView") || (is(h, L"SysListView32") && is(GetParent(h), L"SHELLDLL_DefView")));
}

// Asks what is at the place, which can take a moment, so the mouse must not wait for it.
static DWORD WINAPI decide(void *unused) {
    (void)unused;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    int what = desk_find();
    CoUninitialize();
    InterlockedExchange(&deciding, 0);
    if (what == 2 || !PostMessageW(layer_window(), MSG_HOT, HOT_DESK, 0)) right_click();
    return 0;
}

static LRESULT CALLBACK mouse(int code, WPARAM w, LPARAM l) {
    static bool taken;
    const MSLLHOOKSTRUCT *m = (const MSLLHOOKSTRUCT *)l;
    if (code != HC_ACTION || (w != WM_RBUTTONDOWN && w != WM_RBUTTONUP) || m->dwExtraInfo == keys_mark) return CallNextHookEx(NULL, code, w, l);
    if (w == WM_RBUTTONDOWN) {
        taken = GetAsyncKeyState(VK_SHIFT) >= 0 && on_desktop(m->pt) && !IsHungAppWindow(layer_window()) && !IsHungAppWindow(GetAncestor(WindowFromPoint(m->pt), GA_ROOT));
        if (taken) return 1;
    } else if (taken) {
        taken = false;
        if (InterlockedExchange(&deciding, 1)) return 1;
        at = m->pt;
        under = GetAncestor(WindowFromPoint(at), GA_ROOT);
        HANDLE t = CreateThread(NULL, 0, decide, NULL, 0, NULL);
        if (t) CloseHandle(t); else InterlockedExchange(&deciding, 0);
        return 1;
    }
    return CallNextHookEx(NULL, code, w, l);
}

// While one window fills the only screen, nobody can click on the desktop, and the mouse is not listened to at all.
static bool reachable(void) {
    RECT r, both;
    HWND h = GetForegroundWindow();
    if (GetSystemMetrics(SM_CMONITORS) > 1 || !h || is(h, L"Progman") || is(h, L"WorkerW") || !GetWindowRect(h, &r)) return true;
    MONITORINFO i = { .cbSize = sizeof i };
    if (IsZoomed(h) || !GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTOPRIMARY), &i)) return !IsZoomed(h);
    return !(IntersectRect(&both, &r, &i.rcMonitor) && EqualRect(&both, &i.rcMonitor));
}

static DWORD WINAPI listen(void *unused) {
    (void)unused;
    MSG m;
    HHOOK hook = NULL;
    PeekMessageW(&m, NULL, 0, 0, PM_NOREMOVE);
    do {
        bool on = wanted && reachable();
        if (on && !hook) hook = SetWindowsHookExW(WH_MOUSE_LL, mouse, GetModuleHandleW(NULL), 0);
        if (!on && hook) { UnhookWindowsHookEx(hook); hook = NULL; }
        while (GetMessageW(&m, NULL, 0, 0) > 0 && m.message != MSG_LOOK) DispatchMessageW(&m);
    } while (m.message != WM_QUIT);
    return 0;
}

// For bar.c: another window came to the front.
void desk_look(void) { if (thread) PostThreadMessageW(thread, MSG_LOOK, 0, 0); }

void sb_desk(uint32_t on) {
    wanted = on != 0;
    if (on && !thread) {
        HANDLE t = CreateThread(NULL, 0, listen, NULL, 0, &thread);
        if (t) { SetThreadPriority(t, THREAD_PRIORITY_TIME_CRITICAL); CloseHandle(t); } else thread = 0;
    }
    desk_look();
}

POINT desk_at(void) { return at; }
HWND desk_under(void) { return under; }

// For keys.c: whether Ctrl+V means the desktop now, and there are files to paste. Anything else is left to Explorer, and so
// is a name that is being typed.
bool desk_takes_paste(void) {
    HWND h = GetForegroundWindow();
    const wchar_t *test = _wgetenv(L"BLOODY_SMOOTH_TEST_DESK");
    wchar_t t[200], c[64] = L"";
    GUITHREADINFO i = { .cbSize = sizeof i };
    if (!h || !IsClipboardFormatAvailable(CF_HDROP)) return false;
    if (test ? !GetWindowTextW(h, t, 200) || wcscmp(t, test) : !is(h, L"Progman") && !is(h, L"WorkerW")) return false;
    if (!GetGUIThreadInfo(GetWindowThreadProcessId(h, NULL), &i) || !i.hwndFocus) return false;
    GetClassNameW(i.hwndFocus, c, 64);
    return test ? !wcsstr(c, L"Edit") && !wcsstr(c, L"EDIT") : !wcscmp(c, L"SysListView32") || !wcscmp(c, L"SHELLDLL_DefView") || i.hwndFocus == h;
}

// The menu of Windows, at the place of the click.
void sb_desk_windows(void) { SetCursorPos(at.x, at.y); right_click(); }

uint64_t sb_desk_folder(uint8_t *out, size_t cap) {
    wchar_t *p = NULL;
    const wchar_t *test = _wgetenv(L"BLOODY_SMOOTH_TEST_DESK_DIR");
    if (!test && FAILED(SHGetKnownFolderPath(&FOLDERID_Desktop, 0, NULL, &p))) return 0;
    int n = WideCharToMultiByte(CP_UTF8, 0, test ? test : p, -1, (char *)out, (int)cap, NULL, NULL);
    CoTaskMemFree(p);
    return n > 0 ? (uint64_t)n - 1 : 0;
}
