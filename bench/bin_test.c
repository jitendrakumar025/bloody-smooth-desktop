// The Recycle Bin without a window: a made-up one with notes of both versions and broken ones, putting back, deleting for
// good. With "real" it only counts what Windows has and what we read, and puts one sample file of its own back.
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
uint64_t sb_bin_list(uint8_t *out, size_t cap);
static int bad;
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) bad++; }
static wchar_t root[MAX_PATH], bin[MAX_PATH];
static wchar_t *at(const wchar_t *dir, const wchar_t *name) { static wchar_t p[8][700]; static int k; wchar_t *o = p[k = (k + 1) % 8]; swprintf(o, 700, L"%ls\\%ls", dir, name); return o; }
static bool is(const wchar_t *p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static void put_file(const wchar_t *p, const void *d, size_t n) { FILE *f = _wfopen(p, L"wb"); if (f) { fwrite(d, 1, n, f); fclose(f); } }
static void note(const wchar_t *id, int version, uint64_t size, const wchar_t *was, uint32_t claim) {
    uint8_t b[2000] = { 0 };
    uint64_t v = (uint64_t)version;
    FILETIME t;
    uint32_t n = (uint32_t)wcslen(was) + 1;
    GetSystemTimeAsFileTime(&t);
    memcpy(b, &v, 8); memcpy(b + 8, &size, 8); memcpy(b + 16, &t, 8);
    if (claim) n = claim;
    if (version == 2) memcpy(b + 24, &n, 4);
    memcpy(b + (version == 2 ? 28 : 24), was, (wcslen(was) + 1) * 2);
    wchar_t name[100]; swprintf(name, 100, L"$I%ls", id);
    put_file(at(bin, name), b, version == 2 ? 28 + (wcslen(was) + 1) * 2 : 544);
}
static char list[4000000];
static int lines(void) { uint64_t n = sb_bin_list((uint8_t *)list, sizeof list - 1); int k = -1; list[n] = 0; for (char *p = list; *p; p++) k += *p == '\n'; return k; }
static void run(uint32_t what, const wchar_t *paths) {
    char u[4000];
    int n = WideCharToMultiByte(CP_UTF8, 0, paths, -1, u, sizeof u, NULL, NULL) - 1;
    ResetEvent(done);
    if (sb_bin_do(what, (uint8_t *)u, (size_t)n)) WaitForSingleObject(done, 20000);
}
static int real(void) {
    static wchar_t p[700], f[700];
    IShellItem *it; IEnumShellItems *e; int theirs = 0;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    ULONGLONG t = GetTickCount64();
    if (SUCCEEDED(SHGetKnownFolderItem(&FOLDERID_RecycleBinFolder, 0, NULL, &IID_IShellItem, (void **)&it)) && SUCCEEDED(it->lpVtbl->BindToHandler(it, NULL, &BHID_EnumItems, &IID_IEnumShellItems, (void **)&e))) { IShellItem *x; while (e->lpVtbl->Next(e, 1, &x, NULL) == S_OK) { theirs++; x->lpVtbl->Release(x); } }
    printf("Windows counts %d in %llu ms\n", theirs, GetTickCount64() - t);
    t = GetTickCount64();
    int ours = lines();
    printf("we read %d in %llu ms\n", ours, GetTickCount64() - t);
    check("the same number", ours == theirs);
    GetTempPathW(400, p); wcscat(p, L"bloody-smooth-bin"); CreateDirectoryW(p, NULL); wcscpy(f, at(p, L"harbour sample 4711.txt")); put_file(f, "x", 1);
    char u[1500]; int n = WideCharToMultiByte(CP_UTF8, 0, f, -1, u, sizeof u, NULL, NULL) - 1;
    // The way files take that are dropped on the bin in the side pane.
    (void)n; ResetEvent(done); files_take(_wcsdup(f), _wcsdup(L"::bin"), false, false); WaitForSingleObject(done, 20000);
    check("our sample is in the bin", !is(f) && lines() == ours + 1);
    char *mine = strstr(list, "\\harbour sample 4711.txt");
    check("and in our list", mine != NULL);
    if (mine) {
        char *start = mine; while (start[-1] != '\t') start--;
        wchar_t w[700] = { 0 }; MultiByteToWideChar(CP_UTF8, 0, start, (int)(mine - start), w, 699);
        run(0, w); check("put back where it was", is(f)); check("and the bin is as before", lines() == ours);
    }
    DeleteFileW(f); RemoveDirectoryW(p);
    printf("%d failed\n", bad);
    return bad;
}
int wmain(int n, wchar_t **a) {
    done = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (n > 1 && !wcscmp(a[1], L"real")) return real();
    GetTempPathW(200, root); wcscat(root, L"bloody-smooth-bin");
    if (is(root)) { printf("it is there already\n"); return 1; }
    CreateDirectoryW(root, NULL); wcscpy(bin, at(root, L"$Recycle.Bin")); CreateDirectoryW(bin, NULL); wcscpy(bin, at(bin, L"test")); CreateDirectoryW(bin, NULL);
    SetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_BIN", bin);
    check("an empty bin", lines() == 0);
    put_file(at(bin, L"$RAAAA01.txt"), "one", 3); note(L"AAAA01.txt", 2, 3, at(root, L"one.txt"), 0);
    put_file(at(bin, L"$RAAAA02.txt"), "two", 3); note(L"AAAA02.txt", 1, 3, at(root, L"gone\\far\\two \u00e4\u65e5.txt"), 0);
    CreateDirectoryW(at(bin, L"$RAAAA03"), NULL); put_file(at(bin, L"$RAAAA03\\in.txt"), "in", 2); note(L"AAAA03", 2, 2, at(root, L"a folder"), 0);
    put_file(at(bin, L"$RAAAA04.txt"), "four", 4);
    put_file(at(bin, L"$RAAAA05.txt"), "five", 4); note(L"AAAA05.txt", 2, 4, at(root, L"five.txt"), 0x7FFFFFFF);
    put_file(at(bin, L"$RAAAA06.txt"), "six", 3); note(L"AAAA06.txt", 2, 3, L"C:\\x\\..\\..\\evil.txt", 0);
    put_file(at(bin, L"$RAAAA07.txt"), "sev", 3); note(L"AAAA07.txt", 2, 3, L"relative.txt", 0);
    put_file(at(bin, L"$RAAAA08.txt"), "eig", 3); note(L"AAAA08.txt", 9, 3, at(root, L"eight.txt"), 0);
    put_file(at(bin, L"$RAAAA09.txt"), "nin", 3); put_file(at(bin, L"$IAAAA09.txt"), "short", 5);
    put_file(at(bin, L"desktop.ini"), "x", 1); note(L"AAAA10.txt", 2, 3, at(root, L"without a file.txt"), 0);
    int k = lines();
    printf("%d lines\n", k);
    check("only what can be read is listed", k == 4 && strstr(list, "one.txt") && strstr(list, "a folder") && strstr(list, "five.txt") && !strstr(list, "evil") && !strstr(list, "eight"));
    check("with the folder it was in", strstr(list, "\\gone\\far\n") != NULL);
    uint8_t tight[60]; check("too little room is told", sb_bin_list(tight, sizeof tight) > sizeof tight);
    put_file(at(root, L"$Rkeep.txt"), "keep", 4); put_file(at(root, L"keep.txt"), "keep", 4);
    wchar_t two[2000]; swprintf(two, 2000, L"%ls\n%ls\n%ls", at(root, L"$Rkeep.txt"), at(root, L"keep.txt"), at(bin, L"desktop.ini")); run(1, two);
    check("nothing outside the bin is deleted", is(at(root, L"$Rkeep.txt")) && is(at(root, L"keep.txt")) && is(at(bin, L"desktop.ini")));
    run(0, at(bin, L"$RAAAA01.txt")); check("a file is back", is(at(root, L"one.txt")) && !is(at(bin, L"$RAAAA01.txt")) && !is(at(bin, L"$IAAAA01.txt")));
    swprintf(two, 2000, L"%ls\n%ls", at(bin, L"$RAAAA02.txt"), at(bin, L"$RAAAA03")); run(0, two);
    check("its folder is made again", is(at(root, L"gone\\far\\two \u00e4\u65e5.txt"))); check("a folder with what is in it", is(at(root, L"a folder\\in.txt")) && !is(at(bin, L"$IAAAA03")));
    check("one is left", lines() == 1);
    run(1, at(bin, L"$RAAAA05.txt")); check("deleted for good, with its note", !is(at(bin, L"$RAAAA05.txt")) && !is(at(bin, L"$IAAAA05.txt")) && lines() == 0);
    check("all else is still there", is(at(bin, L"$RAAAA04.txt")) && is(at(bin, L"$RAAAA06.txt")) && is(at(root, L"keep.txt")));
    // Many at once, for the time it takes.
    for (int i = 0; i < 3000; i++) { wchar_t id[40], r[40]; swprintf(id, 40, L"B%05d.txt", i); swprintf(r, 40, L"$R%ls", id); put_file(at(bin, r), "x", 1); note(id, 2, 1, at(root, id), 0); }
    lines(); ULONGLONG t = GetTickCount64(); k = lines(); printf("%d in %llu ms\n", k, GetTickCount64() - t); check("3000 at once", k == 3000);
    printf("%d failed\n", bad);
    return bad;
}
