// The icons that programs put beside the clock. Windows keeps a list of all that it has ever shown, with program, number
// and picture, and tells for each whether it is there now. Both are only read here. For a click, Windows' own list of
// hidden icons is opened and the click goes to the icon in it, so the program notices no difference.
//
// Until 0.12 a hidden window stood in for the taskbar and listened to what programs say. Explorer crashed once inside
// TranslucentTB when that window went away, so nothing here pretends to be the taskbar or tells programs of a new one.
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <tlhelp32.h>
#include <wincodec.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

HWND layer_window(void);
extern const ULONG_PTR keys_mark; // on keys that this program presses, see keys.c
void program_name(const wchar_t *path, wchar_t *out, int cap);
void taskbar_lend(bool on);

enum { MOST = 64, ENTRIES = 400, PROGRAMS = 600, SIDE = 64, WAITING = 8, MSG_TRAY = WM_APP + 11, PAUSE = 20000 };
enum { USE_LEFT, USE_RIGHT, USE_DOUBLE, USE_MIDDLE };

typedef struct {
    uint32_t number; // 0 for a free place
    wchar_t key[24]; // its name in Windows' list
    NOTIFYICONIDENTIFIER who;
    bool promoted, gone, seen;
    uint32_t sum; // of the picture as it is in the list
    wchar_t tip[128], path[MAX_PATH];
    uint32_t *fresh, *px; // the picture that came last, and the one on the screen, which only the window's thread frees
} Icon;

typedef struct { DWORD pid; wchar_t path[MAX_PATH]; } Program;

static const wchar_t list_key[] = L"Control Panel\\NotifyIconSettings";
static Icon icons[MOST];
static SRWLOCK lock = SRWLOCK_INIT;
static uint32_t numbers;
static HANDLE thread, quit, wake;
static wchar_t (*listed)[64]; // the files of all programs in Windows' list, each once
static int listed_n;
static volatile LONG asked; // look at everything again
static uint32_t clicks[WAITING]; // the number of an icon and how it is clicked, oldest first
static int clicks_n;

// In a test only the icons of the test are shown: its number, 0 for all, -1 for none at all.
static int only(void) {
    static int pid = -2;
    if (pid == -2) { const wchar_t *s = _wgetenv(L"BLOODY_SMOOTH_TEST_PID"); pid = s ? _wtoi(s) : _wgetenv(L"BLOODY_SMOOTH_HOME") ? -1 : 0; }
    return pid;
}

static void changed(void) { PostMessageW(layer_window(), MSG_TRAY, 0, 0); }

static bool there(const NOTIFYICONIDENTIFIER *who, RECT *r) { return SUCCEEDED(Shell_NotifyIconGetRect(who, r)); }

// A picture from the list as SIDE x SIDE pixels with colours multiplied by alpha.
static uint32_t *decode(const BYTE *png, DWORD size) {
    IWICImagingFactory *f = NULL;
    IWICBitmapDecoder *d = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICFormatConverter *c = NULL;
    IWICBitmapScaler *s = NULL;
    uint32_t *px = malloc(SIDE * SIDE * 4);
    IStream *in = SHCreateMemStream(png, size);
    bool ok = px && in && SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&f))
        && SUCCEEDED(IWICImagingFactory_CreateDecoderFromStream(f, in, NULL, WICDecodeMetadataCacheOnDemand, &d))
        && SUCCEEDED(IWICBitmapDecoder_GetFrame(d, 0, &frame)) && SUCCEEDED(IWICImagingFactory_CreateFormatConverter(f, &c)) && SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(f, &s))
        && SUCCEEDED(IWICFormatConverter_Initialize(c, (IWICBitmapSource *)frame, &GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom))
        && SUCCEEDED(IWICBitmapScaler_Initialize(s, (IWICBitmapSource *)c, SIDE, SIDE, WICBitmapInterpolationModeFant))
        && SUCCEEDED(IWICBitmapScaler_CopyPixels(s, NULL, SIDE * 4, SIDE * SIDE * 4, (BYTE *)px));
    if (s) IWICBitmapScaler_Release(s);
    if (c) IWICFormatConverter_Release(c);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (d) IWICBitmapDecoder_Release(d);
    if (f) IWICImagingFactory_Release(f);
    if (in) IStream_Release(in);
    if (!ok) { free(px); px = NULL; }
    return px;
}

// The programs that run now, and a sum that is another one when the first of a program in the list has come or its last
// one has gone.
static int programs(Program *all, uint64_t *sum) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W e = { .dwSize = sizeof e };
    int n = 0;
    bool runs[ENTRIES] = { 0 };
    *sum = 0;
    if (snap == INVALID_HANDLE_VALUE) return 0;
    for (BOOL more = Process32FirstW(snap, &e); more; more = Process32NextW(snap, &e)) {
        for (int i = 0; i < listed_n; i++) if (!_wcsicmp(listed[i], e.szExeFile)) { if (!runs[i]) *sum += (uint64_t)(i + 1) * 0x9E3779B97F4A7C15u; runs[i] = true; break; }
        if (!all || n >= PROGRAMS || (only() && (int)e.th32ProcessID != only())) continue;
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID);
        DWORD len = MAX_PATH;
        if (!p) continue;
        all[n].pid = e.th32ProcessID;
        if (QueryFullProcessImageNameW(p, 0, all[n].path, &len)) n++;
        CloseHandle(p);
    }
    CloseHandle(snap);
    return n;
}

// Paths in the list may begin with the number of a folder of Windows instead of its name.
static void whole_path(wchar_t *path) {
    GUID g;
    wchar_t id[39], *dir = NULL, full[MAX_PATH];
    if (path[0] != L'{' || wcslen(path) < 39) return;
    memcpy(id, path, 76); id[38] = 0;
    if (FAILED(CLSIDFromString(id, &g)) || FAILED(SHGetKnownFolderPath(&g, 0, NULL, &dir))) return;
    if (swprintf(full, MAX_PATH, L"%ls%ls", dir, path + 38) > 0) wcscpy(path, full);
    CoTaskMemFree(dir);
}

// Finds the window of a program that an icon with this number belongs to.
static bool find_window(const Program *all, int n, const wchar_t *path, NOTIFYICONIDENTIFIER *who) {
    RECT r;
    for (int kind = 0; kind < 2; kind++) for (HWND h = NULL; (h = FindWindowExW(kind ? HWND_MESSAGE : NULL, h, NULL, NULL));) {
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        for (int i = 0; i < n; i++) if (all[i].pid == pid && !_wcsicmp(all[i].path, path)) {
            who->hWnd = h;
            if (there(who, &r)) return true;
            break;
        }
    }
    who->hWnd = NULL;
    return false;
}

static DWORD text_of(HKEY k, const wchar_t *name, wchar_t *out, DWORD cap) {
    DWORD size = cap * 2;
    out[0] = 0;
    return RegGetValueW(k, NULL, name, RRF_RT_REG_SZ, NULL, out, &size) == ERROR_SUCCESS && out[0];
}

// Goes through Windows' list and keeps what is on the taskbar now.
static void look(void) {
    static BYTE png[256 * 1024];
    HKEY root;
    uint64_t sum;
    bool news = false;
    Program *all = malloc(PROGRAMS * sizeof *all);
    if (!all) return;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, list_key, 0, KEY_READ, &root)) { free(all); return; }
    int n = programs(all, &sum);
    listed_n = 0;
    for (int i = 0; i < MOST; i++) icons[i].seen = false;
    for (DWORD at = 0; at < ENTRIES; at++) {
        wchar_t key[24], path[MAX_PATH], tip[128], guid[64];
        DWORD len = 24, uid = 0, promoted = 0, size = sizeof uid;
        HKEY k;
        LSTATUS e = RegEnumKeyExW(root, at, key, &len, NULL, NULL, NULL, NULL);
        if (e == ERROR_NO_MORE_ITEMS) break;
        if (e || RegOpenKeyExW(root, key, 0, KEY_READ, &k)) continue;
        NOTIFYICONIDENTIFIER who = { .cbSize = sizeof who };
        RECT r;
        bool here = false, runs = false;
        if (text_of(k, L"ExecutablePath", path, MAX_PATH)) {
            whole_path(path);
            const wchar_t *file = PathFindFileNameW(path);
            int i = 0;
            while (i < listed_n && _wcsicmp(listed[i], file)) i++;
            if (i == listed_n && wcslen(file) < 64) wcscpy(listed[listed_n++], file);
            for (int i = 0; i < n && !runs; i++) runs = !_wcsicmp(all[i].path, path);
        }
        if (runs) {
            if (text_of(k, L"IconGuid", guid, 64)) here = SUCCEEDED(CLSIDFromString(guid, &who.guidItem)) && there(&who, &r);
            else if (!RegGetValueW(k, NULL, L"UID", RRF_RT_REG_DWORD, NULL, &uid, &size)) { who.uID = uid; here = find_window(all, n, path, &who); }
        }
        if (here) {
            Icon *i = NULL, *room = NULL;
            for (int j = 0; j < MOST; j++) if (!icons[j].number) { if (!room) room = &icons[j]; } else if (!icons[j].gone && !wcscmp(icons[j].key, key)) i = &icons[j];
            size = sizeof promoted;
            RegGetValueW(k, NULL, L"IsPromoted", RRF_RT_REG_DWORD, NULL, &promoted, &size);
            text_of(k, L"InitialTooltip", tip, 128);
            size = sizeof png;
            uint32_t mark = 0, *px = NULL;
            if (RegGetValueW(k, NULL, L"IconSnapshot", RRF_RT_REG_BINARY, NULL, png, &size)) size = 0;
            for (DWORD b = 0; b < size; b++) mark = (mark ^ png[b]) * 16777619u;
            if (size && (!i || i->sum != mark)) px = decode(png, size);
            wchar_t *cut = wcspbrk(tip, L"\r\n");
            if (cut) *cut = 0;
            if (!tip[0] && !i) {
                // The icon for Bluetooth belongs to the taskbar itself.
                static const GUID blue = { 0x6DA68F06, 0x00F1, 0x4E6E, { 0x81, 0x58, 0x7F, 0x1F, 0xFD, 0x4F, 0x9D, 0xB9 } };
                if (IsEqualGUID(&who.guidItem, &blue)) wcscpy(tip, L"Bluetooth"); else program_name(path, tip, 128);
                wchar_t *root_part = wcsstr(tip, L".Root");
                if (root_part && !root_part[5]) *root_part = 0;
            }
            AcquireSRWLockExclusive(&lock);
            if (!i && room) {
                i = room;
                *i = (Icon){ .number = ++numbers };
                wcscpy(i->key, key);
                wcscpy(i->path, path);
                news = true;
            }
            if (i) {
                i->who = who; i->promoted = promoted; i->seen = true;
                if (tip[0] && wcscmp(i->tip, tip)) { wcscpy(i->tip, tip); news = true; }
                if (px) { free(i->fresh); i->fresh = px; px = NULL; i->sum = mark; news = true; }
            }
            ReleaseSRWLockExclusive(&lock);
            free(px);
        }
        RegCloseKey(k);
    }
    RegCloseKey(root);
    AcquireSRWLockExclusive(&lock);
    for (int i = 0; i < MOST; i++) if (icons[i].number && !icons[i].gone && !icons[i].seen) news = icons[i].gone = true;
    ReleaseSRWLockExclusive(&lock);
    free(all);
    if (news) changed();
}

// Whether all that is shown is still there. Costs a question to the taskbar for each.
static bool as_before(void) {
    RECT r;
    for (int i = 0; i < MOST; i++) if (icons[i].number && !icons[i].gone && !there(&icons[i].who, &r)) return false;
    return true;
}

static void press(const WORD *keys, int n) {
    INPUT in[8] = { 0 };
    for (int i = 0; i < n; i++) {
        in[i] = (INPUT){ .type = INPUT_KEYBOARD, .ki = { .wVk = keys[i] } };
        in[2 * n - 1 - i] = (INPUT){ .type = INPUT_KEYBOARD, .ki = { .wVk = keys[i], .dwFlags = KEYEVENTF_KEYUP } };
    }
    // Win+B is meant for Windows here, not for the hook of this program.
    for (int i = 0; i < 2 * n; i++) in[i].ki.dwExtraInfo = keys_mark;
    SendInput((UINT)(2 * n), in, sizeof *in);
}

// The oldest click that waits, or 0.
static uint32_t next_click(void) {
    AcquireSRWLockExclusive(&lock);
    uint32_t c = clicks_n ? clicks[0] : 0;
    if (clicks_n) memmove(clicks, clicks + 1, (size_t)--clicks_n * sizeof *clicks);
    ReleaseSRWLockExclusive(&lock);
    return c;
}

// Whether the next click is this one. Then it is taken.
static bool next_is(uint32_t c) {
    AcquireSRWLockExclusive(&lock);
    bool yes = clicks_n && clicks[0] == c;
    ReleaseSRWLockExclusive(&lock);
    return yes && next_click();
}

// A button that is held down while the pointer goes elsewhere would be let go in the wrong place.
static void wait_buttons(void) {
    for (int k = 0; k < 100 && ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON) | GetAsyncKeyState(VK_MBUTTON)) & 0x8000); k++) Sleep(10);
}

// The list fades out for a moment after it was closed. A click in that time would be lost.
static void close_list(HWND list) {
    press((WORD[]){ VK_ESCAPE }, 1);
    for (int k = 0; k < 80 && list && IsWindowVisible(list); k++) Sleep(15);
}

static bool in_front(const wchar_t *kind) {
    wchar_t c[64] = L"";
    GetClassNameW(GetForegroundWindow(), c, 64);
    return !wcscmp(c, kind);
}

static bool wait_front(const wchar_t *kind, DWORD most) {
    for (DWORD t = 0; t < most; t += 15) { if (in_front(kind)) return true; Sleep(15); }
    return in_front(kind);
}

// Clicks on an icon where Windows shows it: on the taskbar, or in the list of hidden ones, which is opened first.
static void click_on(const Icon *i, uint32_t how) {
    static const DWORD down[] = { MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_MIDDLEDOWN };
    static const wchar_t bar[] = L"Shell_TrayWnd", more[] = L"TopLevelWindowForOverflowXamlIsland";
    RECT r = { 0 }, last = { 0 };
    POINT old;
    wchar_t kind[64] = L"";
    // Win+B goes to the arrow beside the clock, and brings back a taskbar that hides.
    // After a click with the right button the list may still be open.
    HWND list = FindWindowW(more, NULL);
    bool open = list && IsWindowVisible(list);
    if (!open || i->promoted) {
        press((WORD[]){ VK_LWIN, 'B' }, 2);
        if (!wait_front(bar, 1000)) return;
    }
    if (!open && !i->promoted) {
        press((WORD[]){ VK_RETURN }, 1);
        if (!wait_front(more, 1500)) { if (in_front(bar)) press((WORD[]){ VK_ESCAPE }, 1); return; }
    }
    // It slides in. The place counts when it has stayed the same for a moment.
    for (int k = 0, same = 0; k < 60 && same < 4; k++) {
        if (!there(&i->who, &r)) break;
        POINT mid = { (r.left + r.right) / 2, (r.top + r.bottom) / 2 };
        same = EqualRect(&r, &last) && r.right > r.left && MonitorFromPoint(mid, MONITOR_DEFAULTTONULL) ? same + 1 : 0;
        last = r;
        Sleep(15);
    }
    POINT at = { (r.left + r.right) / 2, (r.top + r.bottom) / 2 };
    HWND under = r.right > r.left ? GetAncestor(WindowFromPoint(at), GA_ROOT) : NULL;
    if (under) GetClassNameW(under, kind, 64);
    // Nothing else may get the click.
    if (wcscmp(kind, i->promoted ? bar : more)) { if (in_front(bar) || in_front(more)) press((WORD[]){ VK_ESCAPE }, 1); return; }
    // The second half of a double click may have come in the meantime.
    if (how == USE_LEFT && next_is(i->number << 2 | USE_DOUBLE)) how = USE_DOUBLE;
    wait_buttons();
    GetCursorPos(&old);
    SetCursorPos(at.x, at.y);
    Sleep(40);
    // The way there and the click go together, so that a hand on the mouse cannot come between them.
    INPUT in[5] = { 0 };
    int n = how == USE_DOUBLE ? 5 : 3;
    int x0 = GetSystemMetrics(SM_XVIRTUALSCREEN), y0 = GetSystemMetrics(SM_YVIRTUALSCREEN), wide = GetSystemMetrics(SM_CXVIRTUALSCREEN), high = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    in[0] = (INPUT){ .type = INPUT_MOUSE, .mi = { .dx = MulDiv(at.x - x0, 65536, wide) + 32768 / wide, .dy = MulDiv(at.y - y0, 65536, high) + 32768 / high, .dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK } };
    for (int k = 1; k < n; k++) in[k] = (INPUT){ .type = INPUT_MOUSE, .mi = { .dwFlags = down[how] << (k + 1 & 1) } };
    SendInput((UINT)n, in, sizeof *in);
    // A menu opens at the pointer, which stays there for it.
    if (how == USE_RIGHT) return;
    Sleep(120);
    // Back to where it was, unless it has been moved since.
    POINT now;
    if (GetCursorPos(&now) && abs(now.x - at.x) < 3 && abs(now.y - at.y) < 3) SetCursorPos(old.x, old.y);
    if (in_front(more)) close_list(FindWindowW(more, NULL));
}

static DWORD WINAPI tray_run(void *unused) {
    (void)unused;
    HANDLE wait[2] = { quit, wake };
    uint64_t sum = 0, now;
    ULONGLONG again = 0;
    if (!listed) listed = malloc(ENTRIES * sizeof *listed);
    if (!listed) return 0;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    for (;;) {
        for (uint32_t c; (c = next_click());) {
            Icon i = { 0 };
            AcquireSRWLockShared(&lock);
            for (int k = 0; k < MOST; k++) if (icons[k].number == c >> 2 && !icons[k].gone) i = icons[k];
            ReleaseSRWLockShared(&lock);
            if (i.number) { taskbar_lend(true); click_on(&i, c & 3); taskbar_lend(false); }
        }
        bool all = InterlockedExchange(&asked, 0);
        programs(NULL, &now);
        // A program may show its icon some time after it has started, so there is a second look soon after a change.
        bool other = now != sum || !as_before();
        if (all || other || GetTickCount64() >= again) {
            look();
            programs(NULL, &sum);
            again = GetTickCount64() + (other ? PAUSE : 300000);
        }
        if (WaitForMultipleObjects(2, wait, FALSE, PAUSE) == WAIT_OBJECT_0) break;
    }
    CoUninitialize();
    return 0;
}

// Begins (1) or ends (0) showing the icons. 2 looks at once whether there are others now.
void sb_tray(uint32_t on) {
    if (on && !thread && on != 2 && only() >= 0) {
        quit = CreateEventW(NULL, TRUE, FALSE, NULL);
        wake = CreateEventW(NULL, FALSE, FALSE, NULL);
        InterlockedExchange(&asked, 1);
        thread = CreateThread(NULL, 0, tray_run, NULL, 0, NULL);
    } else if (on == 2 && thread) {
        InterlockedExchange(&asked, 1);
        SetEvent(wake);
    } else if (!on && thread) {
        SetEvent(quit);
        WaitForSingleObject(thread, 6000);
        CloseHandle(thread); CloseHandle(quit); CloseHandle(wake);
        thread = quit = wake = NULL;
        AcquireSRWLockExclusive(&lock);
        for (int i = 0; i < MOST; i++) if (icons[i].number) icons[i].gone = true;
        ReleaseSRWLockExclusive(&lock);
        changed();
    }
}

static void flat(wchar_t *s) { for (; *s; s++) if (*s == L'\t' || *s == L'\n' || *s == L'\r') *s = L' '; }

// A line for each icon: number, program, name. From here on `tray_art` has the newest pictures.
uint64_t sb_tray_news(uint8_t *out, size_t cap) {
    size_t at = 0;
    AcquireSRWLockExclusive(&lock);
    for (int k = 0; k < MOST; k++) {
        Icon *i = &icons[k];
        if (!i->number) continue;
        if (i->gone) { free(i->fresh); free(i->px); *i = (Icon){ 0 }; continue; }
        if (i->fresh) { free(i->px); i->px = i->fresh; i->fresh = NULL; }
        if (!i->px) continue;
        wchar_t name[128], u[MAX_PATH + 160];
        wcscpy(name, i->tip);
        flat(name);
        int n = swprintf(u, MAX_PATH + 160, L"%u\t%ls\t%ls\n", i->number, i->path, name);
        if (n > 0 && at + (size_t)n * 3 < cap) at += (size_t)WideCharToMultiByte(CP_UTF8, 0, u, n, (char *)out + at, (int)(cap - at), NULL, NULL);
    }
    ReleaseSRWLockExclusive(&lock);
    return at;
}

// The picture of "tray:7", for the window's thread.
const uint32_t *tray_art(const wchar_t *name) {
    uint32_t number = (uint32_t)wcstoul(name + 5, NULL, 10);
    for (int i = 0; i < MOST; i++) if (number && icons[i].number == number) return icons[i].px;
    return NULL;
}

// Clicks on an icon: 0 left, 1 right, 2 twice, 3 with the middle button.
void sb_tray_use(uint32_t number, uint32_t how) {
    if (!thread || !number || how > USE_MIDDLE) return;
    AcquireSRWLockExclusive(&lock);
    if (clicks_n < WAITING) clicks[clicks_n++] = number << 2 | how;
    ReleaseSRWLockExclusive(&lock);
    SetEvent(wake);
}
