// What the islands for screen time, GitHub and the wallpaper need: which program is in front, the public page with
// somebody's contributions, and pictures for the desktop, small enough to choose from.
#define COBJMACROS
#include <windows.h>
#include <winhttp.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

HWND layer_window(void);
uint32_t *clip_read(const wchar_t *path, int w, int h);

enum { MSG_ICON = WM_APP + 5, SMALL = 64 };

static int widen(const uint8_t *s, size_t n, wchar_t *u, int cap) {
    int k = n ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, cap - 1) : 0;
    u[k] = 0;
    return k;
}

// ---- Wallpaper ----

// Small pictures, loaded on a thread of their own. Only the window's thread adds and frees them.
enum { FREE, WANTED, LOADING, READY };
static struct { wchar_t *path; int w, h, state; uint32_t number, *px; ULONGLONG used; } small_ones[SMALL];
static SRWLOCK small_lock = SRWLOCK_INIT;
static bool small_thread;

static DWORD WINAPI load_small(void *unused) {
    (void)unused;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    for (;;) {
        wchar_t path[MAX_PATH + 20];
        uint32_t number = 0;
        int w = 0, h = 0;
        AcquireSRWLockExclusive(&small_lock);
        for (int i = 0; i < SMALL && !number; i++) if (small_ones[i].state == WANTED) {
            small_ones[i].state = LOADING;
            number = small_ones[i].number; w = small_ones[i].w; h = small_ones[i].h;
            wcscpy(path, small_ones[i].path);
        }
        if (!number) small_thread = false;
        ReleaseSRWLockExclusive(&small_lock);
        if (!number) break;
        wchar_t *star = wcschr(path, L'*');
        if (star) *star = 0;
        uint32_t *px = clip_read(path, w, h);
        AcquireSRWLockExclusive(&small_lock);
        for (int i = 0; i < SMALL; i++) if (small_ones[i].state == LOADING && small_ones[i].number == number) { small_ones[i].px = px; small_ones[i].state = READY; px = NULL; }
        ReleaseSRWLockExclusive(&small_lock);
        free(px);
        PostMessageW(layer_window(), MSG_ICON, 0, 0);
    }
    CoUninitialize();
    return 0;
}

static void drop_small(int i) { free(small_ones[i].path); free(small_ones[i].px); memset(&small_ones[i], 0, sizeof small_ones[i]); }

// The picture w x h pixels large, or NULL when it is not there yet.
const uint32_t *wall_picture(const uint8_t *s, size_t n, int w, int h) {
    static uint32_t numbers;
    wchar_t path[MAX_PATH + 20];
    const uint32_t *px = NULL;
    if (n >= MAX_PATH + 20 || !widen(s, n, path, MAX_PATH + 20)) return NULL;
    AcquireSRWLockExclusive(&small_lock);
    int i = 0, old = 0;
    while (i < SMALL && !(small_ones[i].state && small_ones[i].w == w && small_ones[i].h == h && !wcscmp(small_ones[i].path, path))) i++;
    if (i == SMALL) {
        for (i = 0; i < SMALL && small_ones[i].state; i++) if (small_ones[i].used < small_ones[old].used) old = i;
        if (i == SMALL) { i = old; drop_small(i); }
        small_ones[i].path = _wcsdup(path);
        small_ones[i].w = w; small_ones[i].h = h; small_ones[i].number = ++numbers;
        small_ones[i].state = small_ones[i].path ? WANTED : FREE;
        if (!small_thread) {
            HANDLE t = CreateThread(NULL, 0, load_small, NULL, 0, NULL);
            small_thread = t != NULL;
            if (t) CloseHandle(t);
        }
    }
    small_ones[i].used = GetTickCount64();
    px = small_ones[i].px;
    ReleaseSRWLockExclusive(&small_lock);
    return px;
}

// Frees all small pictures except the one of this path.
void sb_walls_forget(const uint8_t *s, size_t n) {
    wchar_t keep[MAX_PATH + 20] = { 0 };
    if (n < MAX_PATH + 20) widen(s, n, keep, MAX_PATH + 20);
    AcquireSRWLockExclusive(&small_lock);
    for (int i = 0; i < SMALL; i++) if (small_ones[i].state && wcscmp(small_ones[i].path, keep)) drop_small(i);
    ReleaseSRWLockExclusive(&small_lock);
}
