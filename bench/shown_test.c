// Looks at all files of a folder the way the program does and writes down what it got: pictures, texts, kinds, and what is
// kept of copied pictures. Two versions of the program can be compared by it. It has a clipboard of its own.
// Blood: look shown picture copied deskview paste files find zip deflate inflate bin far store shell
#define _CRT_SECURE_NO_WARNINGS
#define COBJMACROS
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static uint64_t painted; static int pw_, ph_, rad;
static uint64_t hash(const void *s, size_t n) { const uint8_t *p = s; uint64_t h = 14695981039346656037u; for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 1099511628211u; return h; }
HWND layer_window(void) { return NULL; }
HWND layer_job(void) { return NULL; }
void layer_job_done(HWND h) { (void)h; }
bool layer_glass(void) { return false; }
bool layer_ours(HWND h) { (void)h; return false; }
void layer_front(HWND h) { (void)h; }
void layer_watch(HANDLE h) { (void)h; }
POINT desk_at(void) { return (POINT){ 0 }; }
HWND desk_under(void) { return NULL; }
int layer_px(int p) { return p; }
static const uint32_t *last_px;
bool layer_paint(int x, int y, int w, int h, const uint32_t *px, int pw, int ph, int radius) { (void)x; (void)y; (void)w; (void)h; if (px) { painted = hash(px, (size_t)pw * ph * 4); last_px = px; pw_ = pw; ph_ = ph; rad = radius; } return true; }
uint32_t keys_snapped(void) { return 0xFFFFFFFF; }
void sb_thumb(int32_t x, int32_t y, int32_t size, const uint8_t *s, size_t n, uint32_t stamp);
void sb_show_paint(int32_t x, int32_t y, int32_t w, int32_t h);
void sb_show_state(int32_t *out, size_t n);
void sb_show_end(void);
uint32_t sb_look_into(const uint8_t *s, size_t n);
uint64_t sb_show_text(uint8_t *out, size_t cap);
const uint32_t *wall_picture(const uint8_t *s, size_t n, int w, int h);
const uint32_t *clip_picture(const uint8_t *s, size_t n, int w, int h, bool fill, int32_t *size, size_t two);
void sb_clip_picture(void);
uint64_t sb_clip_news(uint8_t *out, size_t cap);
void sb_clip_put(const uint8_t *s, size_t n);
void sb_clip_delete(const uint8_t *s, size_t n);
void sb_clip_tidy(const uint8_t *s, size_t n);
static const uint32_t *shown_picture(const char *u, int w, int h, bool fill, int *pw, int *ph) { int32_t size[2] = { 0 }; const uint32_t *p = clip_picture((const uint8_t *)u, strlen(u), w, h, fill, size, 2); *pw = size[0]; *ph = size[1]; return p; }
static LARGE_INTEGER t0, hz;
static double since(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return (t.QuadPart - t0.QuadPart) * 1000.0 / hz.QuadPart; }
static void go(void) { QueryPerformanceCounter(&t0); }
#define WAIT(cond) for (int i_ = 0; i_ < 400 && !(cond); i_++) Sleep(5)

static uint8_t text[300000];
static void say_file(const char *what, const wchar_t *path) {
    HANDLE f = CreateFileW(path, GENERIC_READ, 7, NULL, OPEN_EXISTING, 0, NULL); DWORD n = 0; uint8_t *b = malloc(8 << 20);
    if (f != INVALID_HANDLE_VALUE) { ReadFile(f, b, 8 << 20, &n, NULL); CloseHandle(f); }
    printf("  %s %lu bytes %016llx\n", what, n, hash(b, n)); free(b);
}
// Copies points in one of Windows' forms and tells what is kept of them.
static void copied(int bits, int w, int h, bool masks) {
    int colours = bits <= 8 ? 1 << bits : 0, row = (w * bits + 31) / 32 * 4, rows = abs(h);
    size_t n = 40 + colours * 4 + (masks ? 12 : 0) + (size_t)row * rows;
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, n); uint8_t *p = GlobalLock(g);
    *(BITMAPINFOHEADER *)p = (BITMAPINFOHEADER){ 40, w, h, 1, (WORD)bits, masks ? BI_BITFIELDS : BI_RGB };
    uint8_t *q = p + 40;
    if (masks) { ((DWORD *)q)[0] = bits == 16 ? 0xF800 : 0xFF0000; ((DWORD *)q)[1] = bits == 16 ? 0x7E0 : 0xFF00; ((DWORD *)q)[2] = bits == 16 ? 0x1F : 0xFF; q += 12; }
    for (int i = 0; i < colours; i++, q += 4) { q[0] = (uint8_t)(i * 37); q[1] = (uint8_t)(i * 91 + 5); q[2] = (uint8_t)(255 - i); }
    for (size_t i = 0; i < (size_t)row * rows; i++) q[i] = (uint8_t)(i * 7 + i / row * 3);
    GlobalUnlock(g);
    OpenClipboard(NULL); EmptyClipboard(); SetClipboardData(CF_DIB, g); CloseClipboard();
    sb_clip_picture();
    uint64_t k = 0; WAIT((k = sb_clip_news(text, sizeof text)) > 0); text[k] = 0;
    char *path = strrchr((char *)text, '\t'); printf("copied %d bits %dx%d%s: %.*s\n", bits, w, h, masks ? " with masks" : "", path ? (int)(path - (char *)text) : 0, text);
    if (!path) return;
    path++; path[strcspn(path, "\n")] = 0;
    wchar_t u[500], s[500]; MultiByteToWideChar(CP_UTF8, 0, path, -1, u, 500); wcscpy(s, u); wcscpy(s + wcslen(s) - 4, L"-s.png");
    say_file("file", u); say_file("small", s);
    int a, b; const uint32_t *px = shown_picture(path, 96, 96, true, &a, &b); printf("  tile %dx%d %016llx\n", a, b, px ? hash(px, (size_t)a * b * 4) : 0);
    sb_clip_put((const uint8_t *)path, strlen(path));
    OpenClipboard(NULL); HANDLE d = GetClipboardData(CF_DIB); if (d) { printf("  back %016llx", hash(GlobalLock(d), 40 + (size_t)w * rows * 4)); GlobalUnlock(d); }
    d = GetClipboardData(RegisterClipboardFormatW(L"PNG")); printf(" png %llu ours %d\n", d ? (uint64_t)GlobalSize(d) : 0, IsClipboardFormatAvailable(RegisterClipboardFormatW(L"BloodySmoothClip"))); CloseClipboard();
    sb_clip_picture(); Sleep(50); printf("  again %llu\n", sb_clip_news(text, sizeof text));
    if (bits == 24) sb_clip_tidy((const uint8_t *)path, strlen(path)); else if (bits == 8) sb_clip_tidy((const uint8_t *)"x", 1); else sb_clip_delete((const uint8_t *)path, strlen(path));
    printf("  there %d %d\n", GetFileAttributesW(u) != ~0u, GetFileAttributesW(s) != ~0u);
}

int wmain(int n, wchar_t **a) {
    if (n < 2) return 2;
    QueryPerformanceFrequency(&hz); fprintf(stderr, "code page %u, dpi %u\n", GetACP(), GetDpiForSystem());
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    wchar_t all[1000]; WIN32_FIND_DATAW f; swprintf(all, 1000, L"%ls\\*", a[1]);
    double spent[5] = { 0 };
    HANDLE h = FindFirstFileW(all, &f);
    do {
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        wchar_t path[1000]; char u[2000], name[300]; int32_t st[5]; int w, hh;
        swprintf(path, 1000, L"%ls\\%ls", a[1], f.cFileName);
        WideCharToMultiByte(CP_UTF8, 0, path, -1, u, 2000, NULL, NULL); WideCharToMultiByte(CP_UTF8, 0, f.cFileName, -1, name, 300, NULL, NULL);
        const uint8_t *s = (const uint8_t *)u; size_t k = strlen(u);
        uint32_t kind = sb_look_into(s, k);
        printf("%s: kind %u\n", name, kind);
        if (kind == 2) { go(); uint64_t got = sb_show_text(text, 200000); spent[0] += since(); printf("  text %llu %016llx\n", got, hash(text, got)); }
        if (kind == 1) for (int i = 0; i < 2; i++) {
            painted = 0; go(); WAIT((sb_show_paint(0, 0, i ? 300 : 800, i ? 500 : 600), painted)); spent[1] += since();
            Sleep(30); sb_show_paint(0, 0, i ? 300 : 800, i ? 500 : 600);
            sb_show_state(st, 5); printf("  look %dx%d round %d of %dx%d %016llx\n", pw_, ph_, rad, st[3], st[4], painted);
        }
        sb_show_end();
        if (kind == 1) {
            for (int size = 32; size <= 256; size *= 2) { painted = 0; go(); WAIT((sb_thumb(0, 0, size, s, k, 7), painted)); spent[2] += since(); printf("  tile %dx%d %016llx\n", pw_, ph_, painted); }
            const uint32_t *px = NULL; char star[2000]; sprintf(star, "%s*1", u);
            go(); WAIT((px = wall_picture((const uint8_t *)star, strlen(star), 320, 180)) != NULL || (i_ > 60 && !strstr(name, "way") && !strstr(name, "plain"))); spent[3] += since(); printf("  wall %016llx\n", px ? hash(px, 320 * 180 * 4) : 0);
            px = NULL; go(); WAIT((px = shown_picture(u, 400, 300, false, &w, &hh)) != NULL || i_ > 60); spent[4] += since(); printf("  fit %dx%d %016llx\n", px ? w : 0, px ? hh : 0, px ? hash(px, (size_t)w * hh * 4) : 0);
            px = shown_picture(u, 96, 64, true, &w, &hh); printf("  small %dx%d %016llx\n", px ? w : 0, px ? hh : 0, px ? hash(px, (size_t)w * hh * 4) : 0);
        }
    } while (FindNextFileW(h, &f));
    fprintf(stderr, "texts %.1f ms, looks %.0f, tiles %.0f, wallpapers %.0f, copied %.0f\n", spent[0], spent[1], spent[2], spent[3], spent[4]);
    // A clipboard that nobody else sees.
    HWINSTA own = CreateWindowStationW(NULL, 0, WINSTA_ALL_ACCESS, NULL);
    if (!own || !SetProcessWindowStation(own)) { printf("no clipboard of its own\n"); return 1; }
    copied(32, 120, 80, false); copied(32, 120, -80, true); copied(24, 121, 83, false); copied(8, 130, 70, false); copied(4, 33, 21, false); copied(1, 50, 40, false); copied(16, 91, 60, false); copied(16, 91, 60, true);
    fflush(stdout);
    return 0;
}
