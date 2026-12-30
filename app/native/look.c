// Pictures of files for the folder window: small ones for the tiles, and the look into one file with the space bar.
// Everything is read on threads of its own, so a slow file never holds up the window.
#define COBJMACROS
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wincodec.h>
#include <mfplay.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

HWND layer_window(void);
int layer_px(int p);
bool layer_paint(int x, int y, int w, int h, const uint32_t *px, int pw, int ph, int radius);
enum { MSG_ICON = WM_APP + 5 };

static wchar_t *widen(const uint8_t *s, size_t n) {
    wchar_t *u = calloc(n + 2, sizeof *u);
    if (u && n) MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, (int)n);
    return u;
}

// What Windows shows for a file: its thumbnail, or the icon where it has none. At most `size` pixels wide and high.
static uint32_t *shell_picture(const wchar_t *path, int size, int *w, int *h) {
    IShellItemImageFactory *f;
    HBITMAP b = NULL;
    BITMAP info;
    uint32_t *px = NULL;
    if (FAILED(SHCreateItemFromParsingName(path, NULL, &IID_IShellItemImageFactory, (void **)&f))) return NULL;
    HRESULT hr = IShellItemImageFactory_GetImage(f, ((SIZE){ size, size }), SIIGBF_RESIZETOFIT, &b);
    IShellItemImageFactory_Release(f);
    if (FAILED(hr) || !b) return NULL;
    if (GetObjectW(b, sizeof info, &info) && info.bmWidth > 0 && info.bmHeight && info.bmWidth <= 2 * size && abs(info.bmHeight) <= 2 * size) {
        *w = info.bmWidth; *h = abs(info.bmHeight);
        size_t n = (size_t)*w * (size_t)*h;
        px = malloc(n * 4);
        if (px) {
            BITMAPINFO bi = { .bmiHeader = { .biSize = sizeof(BITMAPINFOHEADER), .biWidth = *w, .biHeight = -*h, .biPlanes = 1, .biBitCount = 32 } };
            HDC dc = GetDC(NULL);
            GetDIBits(dc, b, 0, (UINT)*h, px, &bi, DIB_RGB_COLORS);
            ReleaseDC(NULL, dc);
            uint32_t any = 0;
            for (size_t i = 0; i < n; i++) any |= px[i];
            // Some makers of thumbnails leave the alpha out.
            if (!(any >> 24)) for (size_t i = 0; i < n; i++) px[i] |= 0xFF000000;
        }
    }
    DeleteObject(b);
    return px;
}

// ---- The tiles ----

enum { THUMBS = 320, FREE = 0, WANTED, LOADING, READY };
static struct Thumb { wchar_t *path; uint32_t stamp; int size, state, w, h; uint32_t number; uint64_t used; uint32_t *px; } thumbs[THUMBS];
static SRWLOCK lock = SRWLOCK_INIT;
static CONDITION_VARIABLE more = CONDITION_VARIABLE_INIT;
static int loaders;
static uint64_t uses;

static void drop(struct Thumb *t) { free(t->path); free(t->px); memset(t, 0, sizeof *t); }

static DWORD WINAPI load_thumbs(void *unused) {
    (void)unused;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    AcquireSRWLockExclusive(&lock);
    for (;;) {
        // What was painted last is what can be seen now.
        int at = -1;
        for (int i = 0; i < THUMBS; i++) if (thumbs[i].state == WANTED && (at < 0 || thumbs[i].used > thumbs[at].used)) at = i;
        if (at < 0) {
            // Without work for a while the thread ends, so that nothing of it stays behind.
            if (SleepConditionVariableSRW(&more, &lock, 4000, 0)) continue;
            break;
        }
        struct Thumb *t = &thumbs[at];
        uint32_t number = t->number;
        int size = t->size, w = 0, h = 0;
        wchar_t *path = _wcsdup(t->path);
        t->state = LOADING;
        ReleaseSRWLockExclusive(&lock);
        uint32_t *px = path ? shell_picture(path, size, &w, &h) : NULL;
        // Right after the start of the program Windows sometimes has no icon to give yet.
        for (int k = 1; path && !px && k < 5 && PathFileExistsW(path); k++) { Sleep(40 * k); px = shell_picture(path, size, &w, &h); }
        free(path);
        AcquireSRWLockExclusive(&lock);
        if (t->number == number && t->state == LOADING) { t->px = px; t->w = w; t->h = h; t->state = READY; PostMessageW(layer_window(), MSG_ICON, 0, 0); }
        else free(px);
    }
    loaders--;
    ReleaseSRWLockExclusive(&lock);
    CoUninitialize();
    return 0;
}

// The picture of a file in the middle of a square. The stamp is a number that changes with the file.
void sb_thumb(int32_t x, int32_t y, int32_t size, const uint8_t *s, size_t n, uint32_t stamp) {
    static uint32_t numbers;
    int want = layer_px(size);
    if (!layer_paint(x, y, size, size, NULL, 0, 0, 0)) return;
    wchar_t *path = widen(s, n);
    if (!path) return;
    AcquireSRWLockExclusive(&lock);
    // Large pictures need more room each, so fewer of them are kept, but always more than a window shows.
    int i = 0, old = -1, most = want > 200 ? 72 : want > 110 ? 160 : THUMBS, kept = 0;
    while (i < THUMBS && !(thumbs[i].state && thumbs[i].stamp == stamp && thumbs[i].size == want && !wcscmp(thumbs[i].path, path))) i++;
    if (i == THUMBS) {
        for (int k = 0; k < THUMBS; k++) kept += thumbs[k].state != FREE;
        for (; kept >= most; kept--) {
            old = -1;
            for (int k = 0; k < THUMBS; k++) if (thumbs[k].state && (old < 0 || thumbs[k].used < thumbs[old].used)) old = k;
            drop(&thumbs[old]);
        }
        for (i = 0; thumbs[i].state; i++) {}
        thumbs[i] = (struct Thumb){ .path = path, .stamp = stamp, .size = want, .state = WANTED, .number = ++numbers };
        path = NULL;
        if (loaders < 2) {
            HANDLE t = CreateThread(NULL, 0, load_thumbs, NULL, 0, NULL);
            if (t) { loaders++; CloseHandle(t); }
        }
        WakeConditionVariable(&more);
    }
    thumbs[i].used = ++uses;
    if (thumbs[i].px) layer_paint(x, y, size, size, thumbs[i].px, thumbs[i].w, thumbs[i].h, 0);
    ReleaseSRWLockExclusive(&lock);
    free(path);
}

// ---- Pictures of any size ----

static uint32_t big16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t big32(const uint8_t *p) { return big16(p) << 16 | big16(p + 2); }

// Photoshop files keep the finished picture at their end, one colour after the other. That is all that is read here.
static uint32_t *photoshop(const uint8_t *p, size_t n, int bw, int bh, int *tw, int *th) {
    if (n < 30 || memcmp(p, "8BPS", 4)) return NULL;
    uint32_t large = big16(p + 4) == 2, planes = big16(p + 12), h = big32(p + 14), w = big32(p + 18), depth = big16(p + 22), mode = big16(p + 24);
    uint32_t need = mode == 1 ? 1 : mode == 3 ? 3 : mode == 4 ? 4 : 0;
    if (!need || planes < need || planes > 56 || (depth != 8 && depth != 16) || !w || !h || w > 30000 || h > 30000) return NULL;
    size_t at = 26;
    for (int k = 0; k < 3; k++) {
        size_t wide = large && k == 2 ? 8 : 4;
        if (n - at < wide) return NULL;
        uint64_t skip = wide == 8 ? (uint64_t)big32(p + at) << 32 | big32(p + at + 4) : big32(p + at);
        at += wide;
        if (skip > n - at) return NULL;
        at += (size_t)skip;
    }
    if (n - at < 2) return NULL;
    uint32_t packed = big16(p + at), bytes = depth / 8;
    at += 2;
    if (packed > 1) return NULL;
    double k = min(1.0, min((double)bw / w, (double)bh / h));
    uint32_t ow = max(1u, (uint32_t)(w * k)), oh = max(1u, (uint32_t)(h * k));
    size_t line = (size_t)w * bytes, count = packed ? (size_t)planes * h * (large ? 4 : 2) : 0, sizes = at;
    if (count > n - at) return NULL;
    at += count;
    uint32_t *sum = calloc((size_t)ow * oh * need, sizeof *sum), *px = malloc((size_t)ow * oh * 4), *hits = calloc((size_t)ow + oh, sizeof *hits);
    uint8_t *row = malloc(line);
    bool ok = sum && px && row && hits;
    for (uint32_t x = 0; ok && x < w; x++) hits[(uint64_t)x * ow / w]++;
    for (uint32_t y = 0; ok && y < h; y++) hits[ow + (uint64_t)y * oh / h]++;
    for (uint32_t c = 0; ok && c < need; c++) for (uint32_t y = 0; y < h; y++) {
        const uint8_t *from;
        if (packed) {
            size_t i = (size_t)c * h + y, size = large ? big32(p + sizes + i * 4) : big16(p + sizes + i * 2), end, o = 0;
            if (size > n - at) { ok = false; break; }
            end = at + size;
            while (at < end && o < line) {
                int run = (int8_t)p[at++];
                size_t len = run >= 0 ? (size_t)run + 1 : run == -128 ? 0 : (size_t)(1 - run);
                len = min(len, line - o);
                if (run >= 0) { len = min(len, end - at); memcpy(row + o, p + at, len); at += len; }
                else if (len && at < end) memset(row + o, p[at++], len);
                o += len;
            }
            memset(row + o, 0, line - o);
            at = end;
            from = row;
        } else {
            if (line > n - at) { ok = false; break; }
            from = p + at;
            at += line;
        }
        uint32_t *to = sum + ((size_t)((uint64_t)y * oh / h) * ow) * need + c;
        for (uint32_t x = 0; x < w; x++) to[(size_t)((uint64_t)x * ow / w) * need] += from[(size_t)x * bytes];
    }
    for (uint32_t y = 0; ok && y < oh; y++) for (uint32_t x = 0; x < ow; x++) {
        const uint32_t *v = sum + ((size_t)y * ow + x) * need;
        uint32_t of = max(1u, hits[x] * hits[ow + y]), r = v[0] / of, g = need > 1 ? v[1] / of : r, b = need > 1 ? v[2] / of : r;
        if (need == 4) { uint32_t dark = v[3] / of; r = r * dark / 255; g = g * dark / 255; b = b * dark / 255; }
        px[(size_t)y * ow + x] = 0xFF000000 | r << 16 | g << 8 | b;
    }
    free(sum); free(row); free(hits);
    if (!ok) { free(px); return NULL; }
    *tw = (int)ow; *th = (int)oh;
    return px;
}

static uint32_t *photoshop_file(const wchar_t *path, int bw, int bh, int *w, int *h) {
    uint32_t *px = NULL;
    LARGE_INTEGER size = { 0 };
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    HANDLE m = GetFileSizeEx(f, &size) && size.QuadPart > 30 ? CreateFileMappingW(f, NULL, PAGE_READONLY, 0, 0, NULL) : NULL;
    const uint8_t *p = m ? MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : NULL;
    if (p) { px = photoshop(p, (size_t)size.QuadPart, bw, bh, w, h); UnmapViewOfFile(p); }
    if (m) CloseHandle(m);
    CloseHandle(f);
    return px;
}

// A picture made to fit, the way up that the camera was held. `real` gets its size in the file.
static uint32_t *decode(const wchar_t *path, int bw, int bh, int *w, int *h, int *real) {
    IWICImagingFactory *f = NULL;
    IWICBitmapDecoder *d = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapScaler *scaled = NULL;
    IWICBitmapFlipRotator *turned = NULL;
    IWICFormatConverter *c = NULL;
    IWICMetadataQueryReader *q = NULL;
    uint32_t *px = NULL;
    UINT fw = 0, fh = 0, way = 1;
    if (FAILED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&f))) return NULL;
    if (SUCCEEDED(IWICImagingFactory_CreateDecoderFromFilename(f, path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) && SUCCEEDED(IWICBitmapDecoder_GetFrame(d, 0, &frame)) &&
        SUCCEEDED(IWICBitmapFrameDecode_GetSize(frame, &fw, &fh)) && fw && fh) {
        PROPVARIANT v = { 0 };
        if (SUCCEEDED(IWICBitmapFrameDecode_GetMetadataQueryReader(frame, &q))) {
            if ((SUCCEEDED(IWICMetadataQueryReader_GetMetadataByName(q, L"/app1/ifd/{ushort=274}", &v)) || SUCCEEDED(IWICMetadataQueryReader_GetMetadataByName(q, L"/ifd/{ushort=274}", &v))) && v.vt == VT_UI2 && v.uiVal <= 8) way = v.uiVal;
            PropVariantClear(&v);
            IWICMetadataQueryReader_Release(q);
        }
        bool side = way >= 5;
        double k = min(1.0, min((double)(side ? bh : bw) / fw, (double)(side ? bw : bh) / fh));
        UINT sw = max(1u, (UINT)(fw * k + 0.5)), sh = max(1u, (UINT)(fh * k + 0.5));
        IWICBitmapSource *from = (IWICBitmapSource *)frame;
        if (SUCCEEDED(IWICImagingFactory_CreateFormatConverter(f, &c)) && SUCCEEDED(IWICFormatConverter_Initialize(c, from, &GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom))) {
            from = (IWICBitmapSource *)c;
            if (k < 1 && SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(f, &scaled)) && SUCCEEDED(IWICBitmapScaler_Initialize(scaled, from, sw, sh, WICBitmapInterpolationModeFant))) from = (IWICBitmapSource *)scaled;
            static const BYTE ways[] = { 0, 0, WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate180, WICBitmapTransformFlipVertical,
                WICBitmapTransformRotate270 | WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate90, WICBitmapTransformRotate90 | WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate270 };
            IWICBitmap *held = NULL;
            // Turning asks for single points, so the small picture is finished first.
            if (way > 1 && SUCCEEDED(IWICImagingFactory_CreateBitmapFromSource(f, from, WICBitmapCacheOnLoad, &held)) && SUCCEEDED(IWICImagingFactory_CreateBitmapFlipRotator(f, &turned)) &&
                SUCCEEDED(IWICBitmapFlipRotator_Initialize(turned, (IWICBitmapSource *)held, ways[way]))) from = (IWICBitmapSource *)turned;
            UINT ow = 0, oh = 0;
            IWICBitmapSource_GetSize(from, &ow, &oh);
            size_t bytes = (size_t)ow * oh * 4;
            px = bytes && bytes < 200u << 20 ? malloc(bytes) : NULL;
            if (px && FAILED(IWICBitmapSource_CopyPixels(from, NULL, ow * 4, (UINT)bytes, (BYTE *)px))) { free(px); px = NULL; }
            *w = (int)ow; *h = (int)oh;
            real[0] = (int)(side ? fh : fw); real[1] = (int)(side ? fw : fh);
            if (held) IWICBitmap_Release(held);
        }
    }
    if (turned) IWICBitmapFlipRotator_Release(turned);
    if (scaled) IWICBitmapScaler_Release(scaled);
    if (c) IWICFormatConverter_Release(c);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (d) IWICBitmapDecoder_Release(d);
    IWICImagingFactory_Release(f);
    return px;
}

// ---- The look into one file ----

enum { NOTHING, PICTURE, TEXT, VIDEO, SOUND, OTHER, FOLDER };
static struct { wchar_t *path; int kind, w, h, asked_w, asked_h, real[2]; uint32_t *px; uint32_t epoch; bool ready; } show;
typedef struct { wchar_t *path; int kind, w, h; uint32_t epoch; } Ask;

static DWORD WINAPI load_show(void *arg) {
    Ask *a = arg;
    int w = 0, h = 0, real[2] = { 0 };
    uint32_t *px = NULL;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (a->kind == PICTURE) {
        px = decode(a->path, a->w, a->h, &w, &h, real);
        if (!px) px = photoshop_file(a->path, a->w, a->h, &w, &h);
    }
    if (!px) px = shell_picture(a->path, min(min(a->w, a->h), layer_px(a->kind == PICTURE ? 480 : 256)), &w, &h);
    AcquireSRWLockExclusive(&lock);
    if (a->epoch == show.epoch) { free(show.px); show.px = px; show.w = w; show.h = h; show.real[0] = real[0]; show.real[1] = real[1]; show.ready = true; px = NULL; PostMessageW(layer_window(), MSG_ICON, 0, 0); }
    ReleaseSRWLockExclusive(&lock);
    free(px); free(a->path); free(a);
    CoUninitialize();
    return 0;
}

// The picture of the file that is looked at, in the middle of a box. It is asked for when it is painted first.
void sb_show_paint(int32_t x, int32_t y, int32_t w, int32_t h) {
    int bw = layer_px(w), bh = layer_px(h);
    AcquireSRWLockExclusive(&lock);
    if (show.path && (show.asked_w != bw || show.asked_h != bh)) {
        show.asked_w = bw; show.asked_h = bh; show.epoch++;
        Ask *a = malloc(sizeof *a);
        if (a) {
            *a = (Ask){ _wcsdup(show.path), show.kind, bw, bh, show.epoch };
            HANDLE t = a->path ? CreateThread(NULL, 0, load_show, a, 0, NULL) : NULL;
            if (t) CloseHandle(t); else { free(a->path); free(a); }
        }
    }
    if (show.px) layer_paint(x, y, w, h, show.px, show.w, show.h, show.kind == PICTURE ? layer_px(4) : 0);
    ReleaseSRWLockExclusive(&lock);
}

// ---- Music and films ----

// Windows' player leaves about 100 MB behind in the process that used it, for good. So it runs in a process of its own,
// "--play", which is ended together with the look. The two share a little memory; the film is shown in a window of ours.
typedef struct {
    volatile LONG playing, at, all, failed;         // written by the player
    volatile LONG toggles, seek, redraw;            // written by the folder window; seek is one more than the thousandths
    LONG muted;
    uint32_t screen;
    wchar_t path[32768];
} Shared;
static Shared *shared;
static HANDLE player, wake;
static HWND screen;     // where the film is shown
static bool started;

static HRESULT STDMETHODCALLTYPE p_ask(IMFPMediaPlayerCallback *me, REFIID id, void **out) {
    static const GUID callback = { 0x766C8FFB, 0x5FDB, 0x4FEA, { 0xA2, 0x8D, 0xB9, 0x12, 0x99, 0x6F, 0x51, 0xBD } };
    bool ok = IsEqualIID(id, &IID_IUnknown) || IsEqualIID(id, &callback);
    *out = ok ? me : NULL;
    return ok ? S_OK : E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE p_count(IMFPMediaPlayerCallback *me) { (void)me; return 1; }
static void STDMETHODCALLTYPE p_event(IMFPMediaPlayerCallback *me, MFP_EVENT_HEADER *e) { (void)me; if (FAILED(e->hrEvent)) shared->failed = 1; }

// The process that plays. Its handles come from the folder window: the shared memory, that process, and what wakes it.
int32_t sb_play_run(void) {
    static IMFPMediaPlayerCallbackVtbl table = { p_ask, p_count, p_count, p_event };
    IMFPMediaPlayerCallback told = { &table };
    int n = 0;
    wchar_t **arg = CommandLineToArgvW(GetCommandLineW(), &n);
    if (!arg || n < 5) return 1;
    HANDLE map = (HANDLE)(uintptr_t)_wcstoui64(arg[2], NULL, 16), on[2] = { (HANDLE)(uintptr_t)_wcstoui64(arg[3], NULL, 16), (HANDLE)(uintptr_t)_wcstoui64(arg[4], NULL, 16) };
    shared = MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof *shared);
    if (!shared) return 1;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    HMODULE lib = LoadLibraryExW(L"mfplay.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    HRESULT(WINAPI *make)(LPCWSTR, BOOL, DWORD, IMFPMediaPlayerCallback *, HWND, IMFPMediaPlayer **) =
        lib ? (HRESULT(WINAPI *)(LPCWSTR, BOOL, DWORD, IMFPMediaPlayerCallback *, HWND, IMFPMediaPlayer **))(void *)GetProcAddress(lib, "MFPCreateMediaPlayer") : NULL;
    IMFPMediaPlayer *pl = NULL;
    HWND to = (HWND)(uintptr_t)shared->screen;
    if (!make || FAILED(make(shared->path, TRUE, 0, &told, to, &pl)) || !pl) { shared->failed = 1; return 1; }
    if (shared->muted) IMFPMediaPlayer_SetMute(pl, TRUE);
    while (!shared->failed) {
        MFP_MEDIAPLAYER_STATE st = MFP_MEDIAPLAYER_STATE_EMPTY;
        PROPVARIANT v = { 0 };
        IMFPMediaPlayer_GetState(pl, &st);
        for (LONG k = InterlockedExchange(&shared->toggles, 0); k > 0; k--) if (st == MFP_MEDIAPLAYER_STATE_PLAYING) IMFPMediaPlayer_Pause(pl); else IMFPMediaPlayer_Play(pl);
        if (SUCCEEDED(IMFPMediaPlayer_GetDuration(pl, &MFP_POSITIONTYPE_100NS, &v))) {
            shared->all = (LONG)(v.hVal.QuadPart / 10000);
            LONG seek = InterlockedExchange(&shared->seek, 0);
            if (seek) {
                PROPVARIANT where = { .vt = VT_I8 };
                where.hVal.QuadPart = v.hVal.QuadPart / 1000 * (seek - 1);
                IMFPMediaPlayer_SetPosition(pl, &MFP_POSITIONTYPE_100NS, &where);
            }
        }
        if (SUCCEEDED(IMFPMediaPlayer_GetPosition(pl, &MFP_POSITIONTYPE_100NS, &v))) shared->at = (LONG)(v.hVal.QuadPart / 10000);
        IMFPMediaPlayer_GetState(pl, &st);
        shared->playing = st == MFP_MEDIAPLAYER_STATE_PLAYING;
        if (InterlockedExchange(&shared->redraw, 0) && to) IMFPMediaPlayer_UpdateVideo(pl);
        if (MsgWaitForMultipleObjects(2, on, FALSE, 100, QS_ALLINPUT) == WAIT_OBJECT_0) break;
        for (MSG m; PeekMessageW(&m, NULL, 0, 0, PM_REMOVE);) DispatchMessageW(&m);
    }
    // Ending the process takes everything along.
    return 0;
}

static LRESULT CALLBACK screen_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) {
        PAINTSTRUCT p;
        HDC dc = BeginPaint(h, &p);
        if (!started) FillRect(dc, &p.rcPaint, GetStockObject(BLACK_BRUSH));
        EndPaint(h, &p);
        if (shared && started) { shared->redraw = 1; SetEvent(wake); }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void quiet(void) {
    if (player) { TerminateProcess(player, 0); CloseHandle(player); player = NULL; }
    if (shared) { UnmapViewOfFile(shared); shared = NULL; }
    if (wake) { CloseHandle(wake); wake = NULL; }
    if (screen) { DestroyWindow(screen); screen = NULL; }
    started = false;
}

static bool start_player(HANDLE map, HANDLE me) {
    wchar_t exe[MAX_PATH], line[MAX_PATH + 100];
    HANDLE pass[3] = { map, me, wake };
    SIZE_T size = 0;
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    swprintf(line, MAX_PATH + 100, L"\"%ls\" --play %llx %llx %llx", exe, (unsigned long long)(uintptr_t)map, (unsigned long long)(uintptr_t)me, (unsigned long long)(uintptr_t)wake);
    InitializeProcThreadAttributeList(NULL, 1, 0, &size);
    STARTUPINFOEXW si = { .StartupInfo = { .cb = sizeof si, .dwFlags = STARTF_FORCEOFFFEEDBACK }, .lpAttributeList = malloc(size) };
    PROCESS_INFORMATION pi = { 0 };
    // Only these three handles go along, and nothing else that happens to be open.
    bool ok = si.lpAttributeList && InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &size);
    if (ok) {
        ok = UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, pass, sizeof pass, NULL, NULL) &&
             CreateProcessW(exe, line, NULL, NULL, TRUE, EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW, NULL, NULL, &si.StartupInfo, &pi);
        DeleteProcThreadAttributeList(si.lpAttributeList);
    }
    free(si.lpAttributeList);
    if (ok) { CloseHandle(pi.hThread); player = pi.hProcess; }
    return ok;
}

// Plays the file that is looked at. A film is shown in the box, which can be moved by calling this again. Returns 0 when it cannot be played.
uint32_t sb_show_play(int32_t x, int32_t y, int32_t w, int32_t h) {
    if (player) { if (screen) MoveWindow(screen, layer_px(x), layer_px(y), layer_px(w), layer_px(h), TRUE); return 1; }
    if (!show.path || wcslen(show.path) >= 32768) return 0;
    SECURITY_ATTRIBUTES along = { sizeof along, NULL, TRUE };
    HANDLE me = NULL, map = CreateFileMappingW(INVALID_HANDLE_VALUE, &along, PAGE_READWRITE, 0, sizeof(Shared), NULL);
    shared = map ? MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)) : NULL;
    wake = CreateEventW(&along, FALSE, FALSE, NULL);
    bool ok = shared && wake && DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &me, SYNCHRONIZE, TRUE, 0);
    if (ok) {
        wcscpy(shared->path, show.path);
        // A test that plays something does not have to be heard.
        shared->muted = _wgetenv(L"BLOODY_SMOOTH_SILENT") != NULL;
        if (show.kind == VIDEO) {
            WNDCLASSW c = { .lpfnWndProc = screen_proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"BloodySmoothScreen" };
            RegisterClassW(&c);
            screen = CreateWindowExW(0, c.lpszClassName, L"", WS_CHILD | WS_VISIBLE, layer_px(x), layer_px(y), layer_px(w), layer_px(h), layer_window(), NULL, c.hInstance, NULL);
            shared->screen = (uint32_t)(uintptr_t)screen;
        }
        ok = start_player(map, me);
    }
    if (me) CloseHandle(me);
    if (map) CloseHandle(map);
    if (!ok) quiet();
    return ok;
}

void sb_show_toggle(void) { if (shared) { InterlockedIncrement(&shared->toggles); SetEvent(wake); } }
void sb_show_seek(uint32_t thousandths) { if (shared) { shared->seek = (LONG)min(thousandths, 1000u) + 1; SetEvent(wake); } }

// Writes 1 while it plays and -1 when it turns out that it cannot be played, where it is and how long it is in milliseconds, and the size of the picture in the file.
void sb_show_state(int32_t *out, size_t n) {
    if (n < 5) return;
    memset(out, 0, n * sizeof *out);
    AcquireSRWLockShared(&lock);
    out[3] = show.real[0]; out[4] = show.real[1];
    ReleaseSRWLockShared(&lock);
    if (!shared) return;
    if (shared->failed || WaitForSingleObject(player, 0) == WAIT_OBJECT_0) { quiet(); out[0] = -1; return; }
    out[0] = shared->playing; out[1] = shared->at; out[2] = shared->all;
    if (out[0] && !started) { started = true; if (screen) InvalidateRect(screen, NULL, FALSE); }
}

// ---- What kind of file it is ----

static size_t read_start(const wchar_t *path, uint8_t *to, size_t cap) {
    DWORD n = 0;
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    ReadFile(f, to, (DWORD)cap, &n, NULL);
    CloseHandle(f);
    return n;
}
static bool is_text(const uint8_t *p, size_t n) {
    if (n >= 2 && ((p[0] == 0xFF && p[1] == 0xFE) || (p[0] == 0xFE && p[1] == 0xFF))) return true;
    for (size_t i = 0; i < n; i++) if (p[i] < 32 && p[i] != '\t' && p[i] != '\r' && p[i] != '\n' && p[i] != '\f' && p[i] != 27) return false;
    return true;
}

void sb_show_end(void) {
    quiet();
    AcquireSRWLockExclusive(&lock);
    free(show.path); free(show.px);
    uint32_t next = show.epoch + 1;
    memset(&show, 0, sizeof show);
    show.epoch = next;
    ReleaseSRWLockExclusive(&lock);
}

// Looks into a file from now on. Returns what it is: one of the kinds above.
uint32_t sb_look_into(const uint8_t *s, size_t n) {
    sb_show_end();
    wchar_t *path = widen(s, n);
    if (!path || !*path) { free(path); return NOTHING; }
    DWORD a = GetFileAttributesW(path);
    int kind = OTHER;
    if (a == INVALID_FILE_ATTRIBUTES) { free(path); return NOTHING; }
    if (a & FILE_ATTRIBUTE_DIRECTORY) kind = FOLDER;
    else {
        PERCEIVED p = PERCEIVED_TYPE_UNSPECIFIED;
        PERCEIVEDFLAG flag;
        const wchar_t *ext = PathFindExtensionW(path);
        uint8_t start[4096];
        if (*ext) AssocGetPerceivedType(ext, &p, &flag, NULL);
        // Files that are only in the cloud are not fetched for a look.
        bool here = !(a & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS));
        if (!here) kind = OTHER;
        else if (!_wcsicmp(ext, L".psd") || !_wcsicmp(ext, L".psb") || (p == PERCEIVED_TYPE_IMAGE && _wcsicmp(ext, L".svg"))) kind = PICTURE;
        else if (p == PERCEIVED_TYPE_VIDEO && _wcsicmp(ext, L".ts")) kind = VIDEO;
        else if (p == PERCEIVED_TYPE_AUDIO) kind = SOUND;
        else if (is_text(start, read_start(path, start, sizeof start))) kind = TEXT;
    }
    AcquireSRWLockExclusive(&lock);
    show.path = path; show.kind = kind;
    ReleaseSRWLockExclusive(&lock);
    return (uint32_t)kind;
}

// The start of a text file as UTF-8, whatever it was written in.
uint64_t sb_show_text(uint8_t *out, size_t cap) {
    enum { MOST = 128 * 1024 };
    uint8_t *p = show.path && show.kind == TEXT ? malloc(MOST) : NULL;
    size_t n = p ? read_start(show.path, p, MOST) : 0;
    uint64_t made = 0;
    if (n) {
        wchar_t *u = malloc((n + 1) * sizeof *u);
        int k = 0;
        if (u && n >= 2 && (p[0] ^ p[1]) == 1 && (p[0] & p[1]) == 0xFE) {
            bool turned = p[0] == 0xFE;
            for (size_t i = 2; i + 1 < n; i += 2) u[k++] = (wchar_t)(turned ? p[i] << 8 | p[i + 1] : p[i + 1] << 8 | p[i]);
        } else if (u) {
            size_t skip = n >= 3 && !memcmp(p, "\xEF\xBB\xBF", 3) ? 3 : 0, end = n;
            // The end can be in the middle of a letter.
            if (n == MOST) while (end > skip && (p[end - 1] & 0xC0) == 0x80) end--;
            if (n == MOST && end > skip) end--;
            k = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)p + skip, (int)(end - skip), u, (int)n);
            if (!k) k = MultiByteToWideChar(CP_ACP, 0, (const char *)p + skip, (int)(n - skip), u, (int)n);
        }
        // What does not fit is cut at the end.
        while (k > 0 && !(made = (uint64_t)WideCharToMultiByte(CP_UTF8, 0, u, k, (char *)out, (int)cap, NULL, NULL))) k = k * 3 / 4;
        free(u);
    }
    free(p);
    return made;
}
