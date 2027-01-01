// Undoing and doing again without a window: every operation on throwaway files, there and back twice.
// Blood: bin files find zip deflate inflate paste far
#define _CRT_SECURE_NO_WARNINGS
#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
void files_take(const wchar_t *paths, const wchar_t *to, bool move, bool same);
uint32_t sb_trash(const uint8_t *s, size_t n);
uint32_t sb_rename(const uint8_t *s, size_t n, const uint8_t *t, size_t m);
uint32_t sb_bin_do(uint32_t what, const uint8_t *s, size_t n);
uint64_t sb_create(const uint8_t *s, size_t n, uint32_t text, uint8_t *out, size_t cap);
uint32_t sb_undo(uint32_t again);
uint32_t sb_undo_kind(uint32_t again);
uint32_t sb_undo_partly(void);
static HANDLE done;
HWND layer_job(void) { return NULL; }
void layer_job_done(HWND h) { (void)h; SetEvent(done); }
HWND layer_window(void) { return NULL; }
bool layer_glass(void) { return false; }
bool layer_ours(HWND h) { (void)h; return false; }
void layer_front(HWND h) { (void)h; }
void layer_watch(HANDLE h) { (void)h; }
enum { COPY, MOVE, TRASH, RENAME };
static wchar_t *widen(const void *s, size_t n) { (void)s; (void)n; return calloc(2, 2); }
static uint8_t *narrow(const wchar_t *u, size_t *n) { uint8_t *s = malloc(8000); *n = (size_t)WideCharToMultiByte(CP_UTF8, 0, u, -1, (char *)s, 8000, NULL, NULL) - 1; return s; }
static void start(int kind, wchar_t *paths, wchar_t *to, bool same) {
    size_t n, m; uint8_t *p = narrow(paths, &n), *t = narrow(to, &m);
    if (kind == TRASH) sb_trash(p, n); else if (kind == RENAME) sb_rename(p, n, t, m); else files_take(paths, to, kind == MOVE, same);
    free(p); free(t); free(paths); free(to);
}
static wchar_t dir[MAX_PATH];
static int bad;
static wchar_t *at(const wchar_t *name) { static wchar_t p[8][600]; static int k; wchar_t *o = p[k = (k + 1) % 8]; swprintf(o, 600, L"%ls\\%ls", dir, name); return o; }
static bool is(const wchar_t *name) { return GetFileAttributesW(at(name)) != INVALID_FILE_ATTRIBUTES; }
static long size(const wchar_t *name) { FILE *f = _wfopen(at(name), L"rb"); long n = -1; if (f) { fseek(f, 0, SEEK_END); n = ftell(f); fclose(f); } return n; }
static void file(const wchar_t *name) { FILE *f = _wfopen(at(name), L"wb"); fputs("x", f); fclose(f); }
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
static void ready(void) { ULONGLONG t = GetTickCount64(); WaitForSingleObject(done, 20000); if (getenv("TIMES")) printf("  %llu ms\n", GetTickCount64() - t); }
static wchar_t *lines(const wchar_t *a, const wchar_t *b) { wchar_t *o = calloc(1300, 2); swprintf(o, 1300, L"%ls%ls%ls", at(a), b ? L"\n" : L"", b ? at(b) : L""); return o; }
static void back(void) { bool any = sb_undo(0); if (any) ready(); check("  something to undo", any); }
static void again(void) { bool any = sb_undo(1); if (any) ready(); check("  something to do again", any); }
int wmain(int argc, wchar_t **argv) {
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    done = CreateEventW(NULL, FALSE, FALSE, NULL);
    GetTempPathW(MAX_PATH, dir); wcscat(dir, L"bloody-smooth-undo");
    if (!CreateDirectoryW(dir, NULL)) { puts("the folder is there already"); return 1; }
    CreateDirectoryW(at(L"d"), NULL); CreateDirectoryW(at(L"to"), NULL); file(L"d\\in.txt"); file(L"a.txt"); file(L"b.txt");
    start(TRASH, lines(L"d", L"a.txt"), widen(NULL, 0), false); ready();
    check("deleted", !is(L"d") && !is(L"a.txt"));
    for (int i = 0; i < 2; i++) { back(); check("deleting undone", is(L"d\\in.txt") && is(L"a.txt")); again(); check("deleted again", !is(L"d") && !is(L"a.txt")); }
    back();
    start(MOVE, lines(L"d", L"a.txt"), wcscpy(calloc(600, 2), at(L"to")), false); ready();
    for (int i = 0; i < 2; i++) { check("moved", is(L"to\\d\\in.txt") && is(L"to\\a.txt") && !is(L"a.txt")); back(); check("moving undone", is(L"d\\in.txt") && is(L"a.txt") && !is(L"to\\a.txt")); again(); }
    back();
    start(COPY, lines(L"d", L"a.txt"), wcscpy(calloc(600, 2), at(L"to")), false); ready();
    for (int i = 0; i < 2; i++) { check("copied", is(L"to\\d\\in.txt") && is(L"to\\a.txt") && is(L"a.txt")); back(); check("copying undone", is(L"a.txt") && !is(L"to\\a.txt") && !is(L"to\\d")); again(); }
    back();
    start(RENAME, lines(L"a.txt", NULL), wcscpy(calloc(600, 2), L"c.txt"), false); ready();
    for (int i = 0; i < 2; i++) { check("renamed", is(L"c.txt") && !is(L"a.txt")); back(); check("renaming undone", is(L"a.txt") && !is(L"c.txt")); again(); }
    back();
    // Gone meanwhile
    start(MOVE, lines(L"b.txt", NULL), wcscpy(calloc(600, 2), at(L"to")), false); ready(); DeleteFileW(at(L"to\\b.txt"));
    back(); check("what is gone is told of", sb_undo_partly() && !sb_undo_partly());
    // Making something new makes it impossible to go on with what was undone.
    start(RENAME, lines(L"a.txt", NULL), wcscpy(calloc(600, 2), L"c.txt"), false); ready(); back();
    uint8_t name[300], where[900]; int n = WideCharToMultiByte(CP_UTF8, 0, dir, -1, (char *)where, 900, NULL, NULL) - 1;
    check("made", sb_create(where, (size_t)n, 1, name, 300) > 0 && sb_undo_kind(0) == 5 && !sb_undo_kind(1));
    back(); check("making undone", !is(L"New text document.txt"));
    // Many at once, where each makes room for the next, as one step that is undone.
    file(L"p1.txt"); file(L"p2.txt"); file(L"p3.txt"); { FILE *f = _wfopen(at(L"p1.txt"), L"wb"); fputs("first", f); fclose(f); }
    { wchar_t *all = calloc(2000, 2); swprintf(all, 2000, L"%ls\n%ls\n%ls", at(L"p3.txt"), at(L"p2.txt"), at(L"p1.txt")); start(RENAME, all, wcscpy(calloc(600, 2), L"p4.txt\np3.txt\np2.txt"), false); } ready();
    for (int i = 0; i < 2; i++) {
        
        check("many renamed", is(L"p4.txt") && is(L"p3.txt") && !is(L"p1.txt") && size(L"p2.txt") == 5);
        back(); check("many undone at once", is(L"p1.txt") && is(L"p2.txt") && is(L"p3.txt") && !is(L"p4.txt") && size(L"p1.txt") == 5); again();
    }
    printf("%d failed\n", bad);
    return bad;
}
