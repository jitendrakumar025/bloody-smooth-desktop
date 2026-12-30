// What was copied: pictures that are kept as files, putting things back, and the two shortcuts.
#define COBJMACROS
#include <windows.h>
#include <wincodec.h>
#include <shlwapi.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <wchar.h>

HWND layer_window(void);
HWND layer_before(void);
bool bar_folder(wchar_t *dir, bool make);
bool home_may_keep(void);
enum { MSG_ICON = WM_APP + 5, MSG_HOT = WM_APP + 8, MSG_CLIP = WM_APP + 9 };
enum { THUMB = 96 };

static SRWLOCK lock = SRWLOCK_INIT;
static char *news;
static size_t news_size;
static UINT ours, png;

static void formats(void) { if (!ours) { ours = RegisterClipboardFormatW(L"BloodySmoothClip"); png = RegisterClipboardFormatW(L"PNG"); } }

static bool clips_folder(wchar_t *dir, bool make) {
    if (!bar_folder(dir, make)) return false;
    wcscat(dir, L"\\clips");
    if (make) CreateDirectoryW(dir, NULL);
    return true;
}

// ---- Pictures ----

static IWICImagingFactory *factory(void) {
    IWICImagingFactory *f = NULL;
    CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&f);
    return f;
}

// Reads a picture. With a size it is made to fit into it, or with `fill` to cover it, cut off evenly at the sides.
// The colours are multiplied by alpha when `flat` is not set.
static uint32_t *read_picture(const wchar_t *path, int *w, int *h, bool fill, bool flat) {
    IWICImagingFactory *f = factory();
    IWICBitmapDecoder *d = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapScaler *scaled = NULL;
    IWICFormatConverter *c = NULL;
    uint32_t *px = NULL;
    UINT fw = 0, fh = 0;
    if (!f) return NULL;
    if (SUCCEEDED(IWICImagingFactory_CreateDecoderFromFilename(f, path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) && SUCCEEDED(IWICBitmapDecoder_GetFrame(d, 0, &frame)) &&
        SUCCEEDED(IWICBitmapFrameDecode_GetSize(frame, &fw, &fh)) && fw && fh) {
        IWICBitmapSource *from = (IWICBitmapSource *)frame;
        UINT sw = fw, sh = fh;
        WICRect cut = { 0, 0, (int)fw, (int)fh };
        if (*w > 0) {
            double a = (double)*w / fw, b = (double)*h / fh, k = fill ? max(a, b) : min(1.0, min(a, b));
            sw = max(1u, (UINT)(fw * k + 0.5)); sh = max(1u, (UINT)(fh * k + 0.5));
            if (SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(f, &scaled)) && SUCCEEDED(IWICBitmapScaler_Initialize(scaled, from, sw, sh, WICBitmapInterpolationModeFant))) from = (IWICBitmapSource *)scaled;
            else { sw = fw; sh = fh; }
            cut = (WICRect){ 0, 0, (int)sw, (int)sh };
            if (fill) { cut.Width = min(*w, (int)sw); cut.Height = min(*h, (int)sh); cut.X = ((int)sw - cut.Width) / 2; cut.Y = ((int)sh - cut.Height) / 2; }
        }
        size_t bytes = (size_t)cut.Width * (size_t)cut.Height * 4;
        if (bytes < 400u << 20 && SUCCEEDED(IWICImagingFactory_CreateFormatConverter(f, &c)) &&
            SUCCEEDED(IWICFormatConverter_Initialize(c, from, flat ? &GUID_WICPixelFormat32bppBGRA : &GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom)) && (px = malloc(bytes)) != NULL) {
            if (FAILED(IWICFormatConverter_CopyPixels(c, &cut, (UINT)cut.Width * 4, (UINT)bytes, (BYTE *)px))) { free(px); px = NULL; }
            *w = cut.Width; *h = cut.Height;
        }
    }
    if (c) IWICFormatConverter_Release(c);
    if (scaled) IWICBitmapScaler_Release(scaled);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (d) IWICBitmapDecoder_Release(d);
    IWICImagingFactory_Release(f);
    return px;
}

// A picture that covers w x h pixels, or NULL.
uint32_t *clip_read(const wchar_t *path, int w, int h) {
    int gw = w, gh = h;
    uint32_t *px = read_picture(path, &gw, &gh, true, false);
    if (px && (gw != w || gh != h)) { free(px); px = NULL; }
    return px;
}

static bool write_picture(const wchar_t *path, const uint32_t *px, int w, int h) {
    IWICImagingFactory *f = factory();
    IWICStream *s = NULL;
    IWICBitmapEncoder *e = NULL;
    IWICBitmapFrameEncode *frame = NULL;
    WICPixelFormatGUID kind = GUID_WICPixelFormat32bppBGRA;
    bool ok = f && SUCCEEDED(IWICImagingFactory_CreateStream(f, &s)) && SUCCEEDED(IWICStream_InitializeFromFilename(s, path, GENERIC_WRITE)) &&
        SUCCEEDED(IWICImagingFactory_CreateEncoder(f, &GUID_ContainerFormatPng, NULL, &e)) && SUCCEEDED(IWICBitmapEncoder_Initialize(e, (IStream *)s, WICBitmapEncoderNoCache)) &&
        SUCCEEDED(IWICBitmapEncoder_CreateNewFrame(e, &frame, NULL)) && SUCCEEDED(IWICBitmapFrameEncode_Initialize(frame, NULL)) &&
        SUCCEEDED(IWICBitmapFrameEncode_SetSize(frame, (UINT)w, (UINT)h)) && SUCCEEDED(IWICBitmapFrameEncode_SetPixelFormat(frame, &kind)) &&
        SUCCEEDED(IWICBitmapFrameEncode_WritePixels(frame, (UINT)h, (UINT)w * 4, (UINT)w * 4 * (UINT)h, (BYTE *)px)) &&
        SUCCEEDED(IWICBitmapFrameEncode_Commit(frame)) && SUCCEEDED(IWICBitmapEncoder_Commit(e));
    if (frame) IWICBitmapFrameEncode_Release(frame);
    if (e) IWICBitmapEncoder_Release(e);
    if (s) IWICStream_Release(s);
    if (f) IWICImagingFactory_Release(f);
    return ok;
}

static void thumb_path(wchar_t *to, const wchar_t *path) { wcscpy(to, path); size_t n = wcslen(to); if (n > 4) wcscpy(to + n - 4, L"-s.png"); }

typedef struct { bool png, shot; size_t n; uint8_t data[]; } Taken;

// Writes what was on the clipboard as a file, with a small one beside it, and tells of it.
static DWORD WINAPI keep(void *arg) {
    Taken *t = arg;
    wchar_t dir[MAX_PATH + 40], path[MAX_PATH + 80], tiny[MAX_PATH + 90];
    static LONG count;
    FILETIME now;
    int w = 0, h = 0;
    bool ok = false;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    GetSystemTimeAsFileTime(&now);
    if (clips_folder(dir, true)) {
        swprintf(path, MAX_PATH + 80, L"%ls\\%08lx%08lx%lx.png", dir, now.dwHighDateTime, now.dwLowDateTime, InterlockedIncrement(&count));
        if (t->png) {
            DWORD k;
            HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
            if (f != INVALID_HANDLE_VALUE) { ok = WriteFile(f, t->data, (DWORD)t->n, &k, NULL) && k == t->n; CloseHandle(f); }
            if (ok) { const uint8_t *p = t->data; w = p[16] << 24 | p[17] << 16 | p[18] << 8 | p[19]; h = p[20] << 24 | p[21] << 16 | p[22] << 8 | p[23]; }
        } else {
            const BITMAPINFO *b = (const BITMAPINFO *)t->data;
            const BITMAPINFOHEADER *i = &b->bmiHeader;
            size_t colours = i->biClrUsed ? i->biClrUsed : i->biBitCount <= 8 ? 1u << i->biBitCount : 0, at = i->biSize + colours * 4 + (i->biCompression == BI_BITFIELDS && i->biSize == sizeof *i ? 12 : 0);
            w = i->biWidth; h = abs(i->biHeight);
            BITMAPINFO to = { .bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB } };
            uint32_t *px = NULL;
            HDC dc = CreateCompatibleDC(NULL);
            HBITMAP bmp = w > 0 && h > 0 && w < 32000 && h < 32000 && at < t->n ? CreateDIBSection(dc, &to, DIB_RGB_COLORS, (void **)&px, NULL, 0) : NULL;
            if (bmp) {
                HGDIOBJ old = SelectObject(dc, bmp);
                ok = StretchDIBits(dc, 0, 0, w, h, 0, 0, w, h, t->data + at, b, DIB_RGB_COLORS, SRCCOPY) != 0;
                GdiFlush();
                for (size_t k = 0; k < (size_t)w * (size_t)h; k++) px[k] |= 0xFF000000;
                ok = ok && write_picture(path, px, w, h);
                SelectObject(dc, old); DeleteObject(bmp);
            }
            DeleteDC(dc);
        }
    }
    if (ok) {
        int tw = THUMB, th = THUMB;
        thumb_path(tiny, path);
        uint32_t *px = read_picture(path, &tw, &th, true, true);
        ok = px && write_picture(tiny, px, tw, th);
        free(px);
        if (!ok) DeleteFileW(path);
    }
    if (ok) {
        wchar_t line[MAX_PATH + 160];
        char u[1200];
        int n = swprintf(line, MAX_PATH + 160, L"%d\t%d\t%d\t%ls\n", w, h, t->shot, path);
        n = WideCharToMultiByte(CP_UTF8, 0, line, n, u, sizeof u, NULL, NULL);
        AcquireSRWLockExclusive(&lock);
        char *more = realloc(news, news_size + (size_t)n);
        if (more) { memcpy(more + news_size, u, (size_t)n); news = more; news_size += (size_t)n; }
        ReleaseSRWLockExclusive(&lock);
        PostMessageW(layer_window(), MSG_CLIP, 0, 0);
    }
    free(t);
    CoUninitialize();
    return 0;
}

static volatile DWORD snapped;
static bool from_snipping(void) {
    DWORD pid = 0, n = MAX_PATH;
    wchar_t exe[MAX_PATH] = { 0 };
    GetWindowThreadProcessId(GetClipboardOwner(), &pid);
    HANDLE p = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : NULL;
    if (p) { QueryFullProcessImageNameW(p, 0, exe, &n); CloseHandle(p); }
    return StrStrIW(exe, L"Snipping") || StrStrIW(exe, L"ScreenClipping");
}

// Keeps the picture that was just copied, on a thread of its own. The news comes as an event.
void sb_clip_picture(void) {
    formats();
    if (IsClipboardFormatAvailable(ours) || !home_may_keep()) return;
    bool shot = _wgetenv(L"BLOODY_SMOOTH_TEST_SHOT") || from_snipping() || (snapped && GetTickCount() - snapped < 3000);
    if (!OpenClipboard(layer_window())) return;
    bool is_png = IsClipboardFormatAvailable(png) != 0;
    HANDLE h = is_png ? GetClipboardData(png) : IsClipboardFormatAvailable(CF_DIB) ? GetClipboardData(CF_DIB) : NULL;
    size_t n = h ? GlobalSize(h) : 0;
    const void *from = n > 60 && n < 200u << 20 ? GlobalLock(h) : NULL;
    Taken *t = from ? malloc(sizeof *t + n) : NULL;
    if (t) { t->png = is_png; t->shot = shot; t->n = n; memcpy(t->data, from, n); }
    if (from) GlobalUnlock(h);
    CloseClipboard();
    if (t && is_png && memcmp(t->data, "\x89PNG", 4)) { free(t); return; }
    HANDLE made = t ? CreateThread(NULL, 0, keep, t, 0, NULL) : NULL;
    if (made) CloseHandle(made); else free(t);
}

// Lines of width, height, whether it is a screenshot, and the file.
uint64_t sb_clip_news(uint8_t *out, size_t cap) {
    AcquireSRWLockExclusive(&lock);
    size_t n = news_size <= cap ? news_size : 0;
    if (n) memcpy(out, news, n);
    free(news); news = NULL; news_size = 0;
    ReleaseSRWLockExclusive(&lock);
    return n;
}

static wchar_t *widen(const uint8_t *s, size_t n) {
    wchar_t *u = calloc(n + 2, sizeof *u);
    if (u && n) MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, (int)n);
    return u;
}

// Puts a kept picture on the clipboard, as a file format and as plain pixels, so that every program can take it.
void sb_clip_put(const uint8_t *s, size_t n) {
    wchar_t *path = widen(s, n);
    int w = 0, h = 0;
    uint32_t *px = path ? read_picture(path, &w, &h, false, true) : NULL;
    formats();
    if (px && OpenClipboard(layer_window())) {
        EmptyClipboard();
        SetClipboardData(ours, GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 4));
        HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        DWORD size = f != INVALID_HANDLE_VALUE ? GetFileSize(f, NULL) : 0, k;
        HGLOBAL g = size ? GlobalAlloc(GMEM_MOVEABLE, size) : NULL;
        if (g) { bool ok = ReadFile(f, GlobalLock(g), size, &k, NULL) && k == size; GlobalUnlock(g); if (!ok || !SetClipboardData(png, g)) GlobalFree(g); }
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
        size_t row = (size_t)w * 4;
        g = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + row * (size_t)h);
        BITMAPINFOHEADER *b = g ? GlobalLock(g) : NULL;
        if (b) {
            *b = (BITMAPINFOHEADER){ sizeof *b, w, h, 1, 32, BI_RGB };
            for (int y = 0; y < h; y++) memcpy((uint8_t *)(b + 1) + row * (size_t)(h - 1 - y), px + (size_t)y * (size_t)w, row);
            GlobalUnlock(g);
            if (!SetClipboardData(CF_DIB, g)) GlobalFree(g);
        }
        CloseClipboard();
    }
    free(px); free(path);
}

// Only files that this program made in its own folder are ever deleted.
static bool own_file(const wchar_t *path) {
    wchar_t dir[MAX_PATH + 40];
    size_t n = clips_folder(dir, false) ? wcslen(dir) : 0;
    return n && !_wcsnicmp(path, dir, n) && path[n] == L'\\' && !wcschr(path + n + 1, L'\\') && PathMatchSpecW(path, L"*.png");
}

void sb_clip_delete(const uint8_t *s, size_t n) {
    wchar_t *path = widen(s, n), tiny[MAX_PATH + 90];
    if (path && n < MAX_PATH + 60 && own_file(path)) { thumb_path(tiny, path); DeleteFileW(path); DeleteFileW(tiny); }
    free(path);
}

// Deletes the pictures that are not in this list, one path in each line.
void sb_clip_tidy(const uint8_t *s, size_t n) {
    wchar_t dir[MAX_PATH + 40], all[MAX_PATH + 60], path[MAX_PATH * 2 + 60], *keep_these = widen(s, n);
    WIN32_FIND_DATAW f;
    if (!keep_these || !clips_folder(dir, false)) { free(keep_these); return; }
    swprintf(all, MAX_PATH + 60, L"%ls\\*.png", dir);
    HANDLE h = FindFirstFileW(all, &f);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            wchar_t name[MAX_PATH];
            wcscpy(name, f.cFileName);
            wchar_t *tiny = wcsstr(name, L"-s.png");
            if (tiny) wcscpy(tiny, L".png");
            if (wcsstr(keep_these, name)) continue;
            swprintf(path, MAX_PATH * 2 + 60, L"%ls\\%ls", dir, f.cFileName);
            DeleteFileW(path);
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    free(keep_these);
}

// ---- Pictures on the screen ----

enum { SHOWN = 24 };
static struct Shown { wchar_t *path; int w, h, pw, ph; bool fill, ready; uint32_t *px; } shown[SHOWN];
static int shown_count;
static LONG epoch;               // counts how often all were forgotten, so that a late one is thrown away
typedef struct { wchar_t *path; int w, h; LONG epoch; } Job;

static DWORD WINAPI load(void *arg) {
    Job *j = arg;
    int w = j->w, h = j->h;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    uint32_t *px = read_picture(j->path, &w, &h, false, false);
    AcquireSRWLockExclusive(&lock);
    if (j->epoch == epoch) for (int i = 0; i < shown_count; i++) {
        struct Shown *s = &shown[i];
        if (!s->fill && !s->ready && s->w == j->w && s->h == j->h && !wcscmp(s->path, j->path)) { s->px = px; s->pw = w; s->ph = h; s->ready = true; px = NULL; break; }
    }
    ReleaseSRWLockExclusive(&lock);
    free(px); free(j->path); free(j);
    PostMessageW(layer_window(), MSG_ICON, 0, 0);
    CoUninitialize();
    return 0;
}

// Frees all pictures that were shown.
void sb_clip_forget(void) {
    AcquireSRWLockExclusive(&lock);
    for (int i = 0; i < shown_count; i++) { free(shown[i].path); free(shown[i].px); }
    shown_count = 0;
    epoch++;
    ReleaseSRWLockExclusive(&lock);
}

// For layer.c: a picture w by h pixels large at most. Small square ones come at once from the small file, large ones a
// moment later. Pictures are only freed on the window's own thread, so the caller can use one until it asks again.
const uint32_t *clip_picture(const uint8_t *s, size_t n, int w, int h, bool fill, int *pw, int *ph) {
    wchar_t *path = widen(s, n);
    const uint32_t *px = NULL;
    if (!path || w <= 0 || h <= 0 || n > MAX_PATH + 60) { free(path); return NULL; }
    AcquireSRWLockExclusive(&lock);
    int i = 0;
    while (i < shown_count && !(shown[i].w == w && shown[i].h == h && shown[i].fill == fill && !wcscmp(shown[i].path, path))) i++;
    if (i < shown_count) { px = shown[i].px; *pw = shown[i].pw; *ph = shown[i].ph; free(path); ReleaseSRWLockExclusive(&lock); return px; }
    ReleaseSRWLockExclusive(&lock);
    if (shown_count == SHOWN) sb_clip_forget();
    struct Shown made = { .path = path, .w = w, .h = h, .fill = fill, .ready = fill };
    if (fill) {
        wchar_t tiny[MAX_PATH + 90];
        thumb_path(tiny, path);
        made.pw = w; made.ph = h;
        made.px = read_picture(tiny, &made.pw, &made.ph, true, false);
        px = made.px; *pw = made.pw; *ph = made.ph;
    }
    AcquireSRWLockExclusive(&lock);
    shown[shown_count++] = made;
    Job *j = fill ? NULL : malloc(sizeof *j);
    if (j) *j = (Job){ _wcsdup(path), w, h, epoch };
    ReleaseSRWLockExclusive(&lock);
    if (j) { HANDLE t = CreateThread(NULL, 0, load, j, 0, NULL); if (t) CloseHandle(t); else { free(j->path); free(j); } }
    return px;
}

// ---- Keys ----

static void tap(WORD key) {
    INPUT i[2] = { { .type = INPUT_KEYBOARD, .ki.wVk = key }, { .type = INPUT_KEYBOARD, .ki = { .wVk = key, .dwFlags = KEYEVENTF_KEYUP } } };
    SendInput(2, i, sizeof *i);
}

// Presses Ctrl+V in the window that had the keyboard before, once it has it again and no key is held that would change
// the meaning. When another window came to the front instead, nothing is pressed.
static DWORD WINAPI press_paste(void *arg) {
    HWND to = arg;
    for (int i = 0; i < 60; i++) {
        bool held = false;
        for (int k = 0; k < 5; k++) held |= GetAsyncKeyState((int[]){ VK_CONTROL, VK_SHIFT, VK_MENU, VK_LWIN, VK_RWIN }[k]) < 0;
        if (GetForegroundWindow() == to && !held && i > 2) {
            INPUT v[4] = { { .type = INPUT_KEYBOARD, .ki.wVk = VK_CONTROL }, { .type = INPUT_KEYBOARD, .ki.wVk = 'V' }, { .type = INPUT_KEYBOARD, .ki = { .wVk = 'V', .dwFlags = KEYEVENTF_KEYUP } }, { .type = INPUT_KEYBOARD, .ki = { .wVk = VK_CONTROL, .dwFlags = KEYEVENTF_KEYUP } } };
            SendInput(4, v, sizeof *v);
            break;
        }
        Sleep(10);
    }
    return 0;
}

void sb_paste_keys(void) {
    HWND to = layer_before();
    HANDLE t = to ? CreateThread(NULL, 0, press_paste, to, 0, NULL) : NULL;
    if (t) CloseHandle(t);
}

static volatile DWORD snapped; // when the key for a picture of the screen was pressed
volatile LONG preview_drag;     // 1 while a window is dragged by its preview, 2 once Escape was pressed, see bar.c

// Which shortcuts are ours: 1 Win+V, 2 Alt+Tab, 4 Ctrl+Shift+Escape, 8 Alt+Space, 16 the Windows key, 32 the volume keys.
volatile LONG keys_taken;

bool turn_key(const KBDLLHOOKSTRUCT *k, bool down);
bool win_key(const KBDLLHOOKSTRUCT *k, bool down);
extern const ULONG_PTR keys_mark;

// Windows' Explorer holds Win+V and does not share it, so it has to be taken before Explorer sees it. Only this one
// combination and those in turn.c and keys.c are looked at, and nothing about keys is stored. Windows takes the hook away when this program ends.
static LRESULT CALLBACK keys(int code, WPARAM w, LPARAM l) {
    static bool eaten;
    const KBDLLHOOKSTRUCT *k = (const KBDLLHOOKSTRUCT *)l;
    if (code != HC_ACTION || k->dwExtraInfo == keys_mark) return CallNextHookEx(NULL, code, w, l);
    if (k->vkCode == VK_SNAPSHOT) snapped = GetTickCount() | 1;
    if (preview_drag && k->vkCode == VK_ESCAPE) { if (w == WM_KEYDOWN) preview_drag = 2; return 1; }
    if (turn_key(k, w == WM_KEYDOWN || w == WM_SYSKEYDOWN) || win_key(k, w == WM_KEYDOWN || w == WM_SYSKEYDOWN)) return 1;
    if (code == HC_ACTION && k->vkCode == 'V') {
        bool down = w == WM_KEYDOWN || w == WM_SYSKEYDOWN;
        if (!down && eaten) { eaten = false; return 1; }
        if (down && eaten) return 1;
        if (down && (keys_taken & 1) && (GetAsyncKeyState(VK_LWIN) < 0 || GetAsyncKeyState(VK_RWIN) < 0) && GetAsyncKeyState(VK_CONTROL) >= 0 && GetAsyncKeyState(VK_SHIFT) >= 0 && GetAsyncKeyState(VK_MENU) >= 0) {
            eaten = true;
            // Without another key in between, letting go of the Windows key would open Start. This one means nothing.
            tap(0xE8);
            PostMessageW(layer_window(), MSG_HOT, 1, 0);
            return 1;
        }
    }
    return CallNextHookEx(NULL, code, w, l);
}

static DWORD WINAPI listen(void *unused) {
    (void)unused;
    MSG m;
    if (SetWindowsHookExW(WH_KEYBOARD_LL, keys, GetModuleHandleW(NULL), 0)) while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}

// Takes these shortcuts, and leaves the others to Windows. All go back when the program ends. When another program
// already has Alt+Space, it stays there and this returns 0.
uint32_t sb_keys(uint32_t which) {
    static bool listening, space;
    keys_taken = (LONG)which;
    if ((which & ~8u) && !listening) {
        HANDLE t = CreateThread(NULL, 0, listen, NULL, 0, NULL);
        listening = t != NULL;
        if (t) { SetThreadPriority(t, THREAD_PRIORITY_TIME_CRITICAL); CloseHandle(t); }
    }
    if (!(which & 8)) { if (space) UnregisterHotKey(layer_window(), 2); space = false; return 1; }
    if (!space) space = RegisterHotKey(layer_window(), 2, MOD_ALT | MOD_NOREPEAT, VK_SPACE) != 0;
    return space;
}
