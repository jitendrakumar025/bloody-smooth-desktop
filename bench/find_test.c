// Sizes of folders and the search further down, without a window: compared with a plain count, and stopped half-way.
// find_test DIR TEXT [show|once]
#include "../app/native/find.c"
#include <stdio.h>
HWND layer_window(void) { return NULL; }
bool files_job_begin(void) { return true; } void files_job(int k) { (void)k; } void files_far(uint64_t a, uint64_t b) { (void)a; (void)b; } bool files_stopped(void) { return false; } void files_job_end(const wchar_t *m) { (void)m; }
uint32_t files_put(wchar_t *p, bool c) { (void)p; (void)c; return 0; } HWND layer_job(void) { return NULL; } void layer_job_done(HWND h) { (void)h; }
uint64_t sb_list(const uint8_t *path, size_t n, uint8_t *out, size_t cap);
static uint8_t text[8 << 20], names[1 << 20];
static ULONGLONG wait(uint32_t what) { ULONGLONG t = GetTickCount64(); while (sb_find_state(what) & 1) Sleep(1); return GetTickCount64() - t; }
static size_t u8(const wchar_t *w, uint8_t *o, int cap) { return (size_t)WideCharToMultiByte(CP_UTF8, 0, w, (int)wcslen(w), (char *)o, cap, NULL, NULL); }
int wmain(int n, wchar_t **a) {
    setvbuf(stdout, NULL, _IONBF, 0);
    uint8_t dir[2000], part[200];
    if (n < 3) return 2;
    size_t d = u8(a[1], dir, 2000), p = u8(a[2], part, 200), m = 0;
    uint64_t k = sb_list(dir, d, text, sizeof text);
    for (uint8_t *l = text; l < text + k;) { uint8_t *e = memchr(l, '\n', (size_t)(text + k - l)); if (*l == 'D') { uint8_t *t = e; while (t[-1] != '\t') t--; if (m) names[m++] = '\n'; memcpy(names + m, t, (size_t)(e - t)); m += (size_t)(e - t); } l = e + 1; }
    sb_find(0, dir, d, names, m);
    ULONGLONG ms = wait(0);
    k = sb_find_news(0, text, sizeof text);
    uint64_t sum = 0; int rows = 0;
    for (uint8_t *l = text; l < text + k; l = (uint8_t *)memchr(l, '\n', (size_t)(text + k - l)) + 1) { sum += strtoull((char *)l + 2, NULL, 10); rows++; }
    printf("sizes: %d folders, %llu bytes, %llu ms\n", rows, sum, ms);
    sb_find(1, dir, d, part, p);
    ms = wait(1);
    k = sb_find_news(1, text, sizeof text);
    rows = 0; for (uint64_t i = 0; i < k; i++) rows += text[i] == '\n';
    printf("found: %d, %llu ms\n", rows, ms);
    if (n > 3 && !wcscmp(a[3], L"once")) return 0;
    if (n > 3) printf("%.*s", (int)k, text);
    // Asked again and again, only the last one counts.
    for (int i = 0; i < 300; i++) { sb_find(1, dir, d, (uint8_t *)"zzzz-not-there", 14); sb_find(0, dir, d, names, m); if (i % 7 == 0) Sleep(1); }
    sb_find(1, dir, d, part, p); wait(1); wait(0);
    uint64_t same = sb_find_news(1, text, sizeof text);
    printf("%s after 600 stops\n", same == k ? "ok   the same" : "FAIL something else");
    return same != k;
}
