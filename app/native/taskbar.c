// Takes the taskbar of Windows away while the bar runs, and brings it back. Its windows are only hidden, nothing in Explorer
// is changed. What it was like is written down first, in "taskbar.txt": whether it hid by itself, and which bar hid it. A
// second, small process waits for the bar, and brings the taskbar back when the bar ended without doing so.
#include <windows.h>
#include <shellapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool bar_folder(wchar_t *dir, bool make);

enum { LOOK = 2000 };
static const wchar_t kind[] = L"Shell_TrayWnd", kind_2[] = L"Shell_SecondaryTrayWnd";
static HANDLE thread, quit;
static volatile LONG lent; // somebody needs the taskbar for a moment
static HWINEVENTHOOK hook;
static DWORD hooked;

// Tests and "--try" have a folder of their own and leave the taskbar alone.
static bool mine(void) { return !GetEnvironmentVariableW(L"BLOODY_SMOOTH_HOME", NULL, 0) || _wgetenv(L"BLOODY_SMOOTH_TEST_TASKBAR"); }

static bool note(wchar_t *path) {
    wchar_t dir[MAX_PATH];
    return bar_folder(dir, true) && swprintf(path, MAX_PATH + 20, L"%ls\\taskbar.txt", dir) > 0;
}

// Who hid it, and whether it hid by itself before that.
static bool read_note(unsigned long *pid, int *alone) {
    wchar_t path[MAX_PATH + 20];
    char s[40] = "";
    DWORD n = 0;
    if (!note(path)) return false;
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return false;
    bool ok = ReadFile(f, s, sizeof s - 1, &n, NULL);
    CloseHandle(f);
    return ok && sscanf(s, "%lu %d", pid, alone) == 2;
}

static bool write_note(int alone) {
    wchar_t path[MAX_PATH + 20];
    char s[40];
    DWORD n = 0;
    if (!note(path)) return false;
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return false;
    int len = snprintf(s, sizeof s, "%lu %d\n", GetCurrentProcessId(), alone);
    bool ok = WriteFile(f, s, (DWORD)len, &n, NULL) && (int)n == len;
    CloseHandle(f);
    return ok;
}

// Shows (true) or hides all taskbars, one for each screen. Returns whether there was one.
static bool show_all(bool on) {
    bool any = false;
    for (int k = 0; k < 2; k++) for (HWND h = NULL; (h = FindWindowExW(NULL, h, k ? kind_2 : kind, NULL)); any = true)
        if ((IsWindowVisible(h) != 0) != on) ShowWindowAsync(h, on ? SW_SHOWNA : SW_HIDE);
    return any;
}

static int hides_alone(void) {
    APPBARDATA a = { .cbSize = sizeof a };
    return (SHAppBarMessage(ABM_GETSTATE, &a) & ABS_AUTOHIDE) != 0;
}

// A taskbar that does not hide by itself keeps its place on the screen, even when nobody sees it.
static void set_alone(int on) {
    APPBARDATA a = { .cbSize = sizeof a, .hWnd = FindWindowW(kind, NULL), .lParam = on ? ABS_AUTOHIDE : 0 };
    if (a.hWnd && hides_alone() != on) SHAppBarMessage(ABM_SETSTATE, &a);
}

// Puts everything back as the note says. With a number only when that bar wrote it.
static void bring_back(unsigned long only) {
    unsigned long pid;
    int alone;
    wchar_t path[MAX_PATH + 20];
    if (!read_note(&pid, &alone) || (only && pid != only)) return;
    for (int i = 0; i < 40 && !show_all(true); i++) Sleep(250); // Explorer may be starting
    set_alone(alone);
    if (note(path)) DeleteFileW(path);
}

static void CALLBACK shown(HWINEVENTHOOK h, DWORD e, HWND win, LONG what, LONG child, DWORD t, DWORD at) {
    (void)h; (void)e; (void)child; (void)t; (void)at;
    wchar_t c[40];
    if (what != OBJID_WINDOW || lent || !GetClassNameW(win, c, 40)) return;
    if (!wcscmp(c, kind) || !wcscmp(c, kind_2)) ShowWindowAsync(win, SW_HIDE);
}

// After Explorer has started again there is another taskbar, with another thread to listen to.
static void listen(void) {
    DWORD pid = 0;
    HWND h = FindWindowW(kind, NULL);
    DWORD tid = h ? GetWindowThreadProcessId(h, &pid) : 0;
    if (tid == hooked) return;
    if (hook) UnhookWinEvent(hook);
    hook = tid ? SetWinEventHook(EVENT_OBJECT_SHOW, EVENT_OBJECT_SHOW, NULL, shown, pid, tid, WINEVENT_OUTOFCONTEXT) : NULL;
    hooked = tid;
    if (tid) set_alone(1);
}

static DWORD WINAPI keep_away(void *unused) {
    (void)unused;
    MSG m;
    for (;;) {
        listen();
        if (!lent) show_all(false);
        DWORD w = MsgWaitForMultipleObjects(1, &quit, FALSE, LOOK, QS_ALLINPUT);
        if (w == WAIT_OBJECT_0) break;
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    }
    if (hook) UnhookWinEvent(hook);
    hook = NULL;
    hooked = 0;
    bring_back(GetCurrentProcessId());
    return 0;
}

static bool start_guard(const wchar_t *how, unsigned long pid) {
    wchar_t me[MAX_PATH], line[MAX_PATH + 60];
    STARTUPINFOW si = { .cb = sizeof si };
    PROCESS_INFORMATION pi;
    if (!GetModuleFileNameW(NULL, me, MAX_PATH)) return false;
    swprintf(line, MAX_PATH + 60, L"\"%ls\" %ls %lu", me, how, pid);
    if (!CreateProcessW(me, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return false;
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return true;
}

// Takes the taskbar of Windows away (1), or brings it back (0).
void sb_taskbar(uint32_t on) {
    if (on && !thread && mine()) {
        unsigned long pid;
        int alone;
        // A note that is there already comes from a bar that could not clean up. It knows best what it was like.
        if (!read_note(&pid, &alone)) alone = hides_alone();
        if (!write_note(alone)) return;
        // Without somebody to bring it back it stays.
        if (!start_guard(L"--guard", GetCurrentProcessId())) { bring_back(0); return; }
        quit = CreateEventW(NULL, TRUE, FALSE, NULL);
        thread = CreateThread(NULL, 0, keep_away, NULL, 0, NULL);
    } else if (!on && thread) {
        SetEvent(quit);
        WaitForSingleObject(thread, 4000);
        CloseHandle(thread); CloseHandle(quit);
        thread = quit = NULL;
    }
}

// The icons beside the clock can only be clicked where Windows shows them.
void taskbar_lend(bool on) {
    if (!thread) return;
    InterlockedExchange(&lent, on);
    show_all(on);
}

// "PID": the first copy starts a second one and ends, so that the one that waits is no child of the bar. Whoever ends the
// bar with all its children leaves it alone.
void sb_guard(const uint8_t *s, size_t n, uint32_t waits) {
    char t[20] = "";
    if (n >= sizeof t) return;
    memcpy(t, s, n);
    unsigned long pid = strtoul(t, NULL, 10);
    if (!pid) return;
    if (!waits) { start_guard(L"--guards", pid); return; }
    HANDLE bar = OpenProcess(SYNCHRONIZE, FALSE, pid);
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    if (bar) { WaitForSingleObject(bar, INFINITE); CloseHandle(bar); }
    bring_back(pid);
}

// For "--restore": whatever happened, the taskbar comes back.
void sb_restore(void) {
    unsigned long pid;
    int alone;
    if (read_note(&pid, &alone)) bring_back(0); else show_all(true);
}

typedef struct { HWND win; DWORD pid; HANDLE apart; } Other;

static BOOL CALLBACK other_bar(HWND h, LPARAM l) {
    Other *o = (Other *)l;
    wchar_t c[40], t[40];
    // Those of tests and of "--try" do not count, and a test of this counts only its own.
    if (!GetClassNameW(h, c, 40) || wcscmp(c, L"BloodySmooth") || !GetWindowTextW(h, t, 40) || wcscmp(t, L"Bloody Smooth bar") || GetPropW(h, L"BloodySmoothApart") != o->apart) return TRUE;
    GetWindowThreadProcessId(h, &o->pid);
    o->win = h;
    return FALSE;
}

// Two bars would lie on top of each other. The same program does not start twice (0). Another file, such as a version that
// was just downloaded, takes the place of the one that runs (1).
uint32_t sb_alone(void) {
    bool test = _wgetenv(L"BLOODY_SMOOTH_TEST_ALONE");
    if (!test && GetEnvironmentVariableW(L"BLOODY_SMOOTH_HOME", NULL, 0)) return 1;
    wchar_t me[MAX_PATH], path[MAX_PATH] = L"";
    DWORD n = MAX_PATH;
    Other o = { .apart = (HANDLE)(test ? 2ull : 0ull) };
    // Held until the program ends, so that of two that start at once the second one sees the first one's window.
    HANDLE one = CreateMutexW(NULL, FALSE, test ? L"Local\\Bloody Smooth starts (test)" : L"Local\\Bloody Smooth starts");
    if (one) WaitForSingleObject(one, 1000);
    EnumWindows(other_bar, (LPARAM)&o);
    if (!o.win) return 1;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, o.pid);
    if (!p) return 0;
    bool same = !QueryFullProcessImageNameW(p, 0, path, &n) || !GetModuleFileNameW(NULL, me, MAX_PATH) || !_wcsicmp(me, path);
    if (!same) PostMessageW(o.win, WM_CLOSE, 0, 0);
    bool gone = !same && WaitForSingleObject(p, 10000) == WAIT_OBJECT_0;
    CloseHandle(p);
    return gone;
}
