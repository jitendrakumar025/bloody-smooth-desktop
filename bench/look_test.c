// The small pictures and the player without the program: does every file get its picture, and what does a played film leave behind?
// Blood: look shown picture copied deskview paste files find zip deflate inflate bin far store shell
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <psapi.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
void sb_thumb(int32_t x, int32_t y, int32_t size, const uint8_t *s, size_t n, uint32_t stamp);
void sb_play_run(const uint8_t *s, size_t n);
uint32_t sb_show_play(int32_t x, int32_t y, int32_t w, int32_t h);
void sb_show_state(int32_t *out, size_t n);
void sb_show_end(void);
uint32_t sb_look_into(const uint8_t *s, size_t n);
HWND layer_job(void) { return NULL; }
void layer_job_done(HWND h) { (void)h; }
bool layer_glass(void) { return false; }
bool layer_ours(HWND h) { (void)h; return false; }
void layer_front(HWND h) { (void)h; }
void layer_watch(HANDLE h) { (void)h; }
POINT desk_at(void) { return (POINT){ 0 }; }
HWND desk_under(void) { return NULL; }
uint32_t keys_snapped(void) { return 0xFFFFFFFF; }
static bool painted;
static HWND win;
static wchar_t dir[MAX_PATH];
HWND layer_window(void) { return win; }
int layer_px(int p) { return p * 3 / 2; }
bool layer_paint(int x, int y, int w, int h, const uint32_t *px, int pw, int ph, int r) { painted |= px != NULL; return true; }
static double mb(void) { PROCESS_MEMORY_COUNTERS_EX m = { .cb = sizeof m }; GetProcessMemoryInfo(GetCurrentProcess(), (void *)&m, sizeof m); return m.PrivateUsage / 1048576.0; }
static void rest(DWORD ms) { for (ULONGLONG end = GetTickCount64() + ms; GetTickCount64() < end; Sleep(5)) for (MSG m; PeekMessageW(&m, NULL, 0, 0, PM_REMOVE);) DispatchMessageW(&m); }
static uint8_t *name(const char *file) { static uint8_t o[900]; int n = WideCharToMultiByte(CP_UTF8, 0, dir, -1, (char *)o, 800, NULL, NULL); sprintf((char *)o + n - 1, "\\%s", file); return o; }
static void film(const char *file) {
    enum { W = 320, H = 180, N = 60, F = W * H * 3 };
    FILE *f = fopen((char *)name(file), "wb");
    uint32_t v;
#define P4(x) (v = (uint32_t)(x), fwrite(&v, 4, 1, f))
#define TAG(t) fwrite(t, 4, 1, f)
    uint32_t movi = 4 + N * (8 + F), hdrl = 4 + 64 + 12 + 64 + 48;
    TAG("RIFF"); P4(4 + 8 + hdrl + 8 + movi); TAG("AVI "); TAG("LIST"); P4(hdrl); TAG("hdrl");
    TAG("avih"); P4(56); P4(100000); P4(F * 10); P4(0); P4(0); P4(N); P4(0); P4(1); P4(F); P4(W); P4(H); P4(0); P4(0); P4(0); P4(0);
    TAG("LIST"); P4(4 + 64 + 48); TAG("strl"); TAG("strh"); P4(56); TAG("vids"); P4(0); P4(0); P4(0); P4(0); P4(1); P4(10); P4(0); P4(N); P4(F); P4(0); P4(0); P4(0); P4(H << 16 | W);
    TAG("strf"); P4(40); P4(40); P4(W); P4(H); P4(24 << 16 | 1); P4(0); P4(F); P4(0); P4(0); P4(0); P4(0);
    TAG("LIST"); P4(movi); TAG("movi");
    uint8_t *b = malloc(F); memset(b, 90, F);
    for (int i = 0; i < N; i++) { TAG("00db"); P4(F); fwrite(b, F, 1, f); }
    free(b); fclose(f);
}
int wmain(int argc, wchar_t **argv) {
    if (argc > 4) { char a[100]; sprintf(a, "%ls %ls %ls", argv[2], argv[3], argv[4]); sb_play_run((uint8_t *)a, strlen(a)); return 0; }
    OleInitialize(NULL);
    win = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, 0, 0, 300, 200, NULL, NULL, NULL, NULL);
    GetTempPathW(MAX_PATH, dir); wcscat(dir, L"bloody-smooth-look"); CreateDirectoryW(dir, NULL);
    char file[40]; int blank = 0, times = 0;
    const char *kinds[] = { "bin", "txt", "psd", "zzz", "dat", "wav" };
    for (int i = 0; i < 120; i++) { sprintf(file, "f%d.%s", i, kinds[i % 6]); FILE *f = fopen((char *)name(file), "wb"); fputs("\1\0\2", f); fclose(f); }
    for (int round = 0; round < (argc > 1 ? 1 : 6); round++) {
        for (int i = 0; i < 120; i++) { sprintf(file, "f%d.%s", i, kinds[i % 6]); uint8_t *p = name(file); sb_thumb(0, 0, 96, p, strlen((char *)p), (uint32_t)round); }
        for (int i = 0; i < 120; i++) {
            sprintf(file, "f%d.%s", i, kinds[i % 6]); uint8_t *p = name(file); painted = false; times++;
            for (int k = 0; k < 200 && !painted; k++) { sb_thumb(0, 0, 96, p, strlen((char *)p), (uint32_t)round); if (!painted) rest(10); }
            if (!painted && blank++ < 8) printf("  no picture: %s\n", file);
        }
    }
    printf("%d of %d small pictures missing\n", blank, times);
    if (argc > 1) goto end;
    rest(4500);
    film("t.avi");
    ShowWindow(win, SW_SHOWNOACTIVATE);
    printf("before %.1f MB\n", mb());
    for (int i = 0; i < 4; i++) {
        uint8_t *p = name("t.avi"); int32_t st[5];
        int kind = (int)sb_look_into(p, strlen((char *)p)); sb_show_play(0, 0, 200, 130); rest(1200); sb_show_state(st, 5);
        printf("film kind %d, plays %d at %d ms: %.1f MB", kind, st[0], st[1], mb());
        sb_show_end(); rest(300); printf(", closed %.1f MB\n", mb());
    }
    { uint8_t *p = name("no.avi"); int32_t st[5]; FILE *f = fopen((char *)p, "wb"); fputs("no film", f); fclose(f); sb_look_into(p, strlen((char *)p)); sb_show_play(0, 0, 200, 130); for (int k = 0; k < 40; k++) { rest(100); sb_show_state(st, 5); if (st[0]) break; } printf("what is no film says %d\n", st[0]); sb_show_end(); }
    rest(1000); printf("1 s later %.1f MB\n", mb());
end:
    for (int i = 0; i < 120; i++) { sprintf(file, "f%d.%s", i, kinds[i % 6]); remove((char *)name(file)); }
    remove((char *)name("t.avi")); remove((char *)name("no.avi")); RemoveDirectoryW(dir);
    return blank;
}
