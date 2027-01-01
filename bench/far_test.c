// Blood: bin files find zip deflate inflate paste far
// Tests `app/far.blood` without a window: a made-up network, what would be started as administrator, and details of files.
// Nothing is started as administrator, and no other computer is asked for anything. far_test.exe <empty folder>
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
HWND layer_job(void) { return NULL; }
void layer_job_done(HWND h) { (void)h; }
bool layer_glass(void) { return false; }
bool layer_ours(HWND h) { (void)h; return false; }
void layer_front(HWND h) { (void)h; }
#include <shlwapi.h>
void sb_far_ask(const uint8_t *path, size_t n, uint32_t sign);
void sb_far_watch(void);
uint32_t sb_far_state(void);
uint64_t sb_far_news(uint8_t *out, size_t cap);
uint32_t sb_far(const uint8_t *path, size_t n);
void sb_admin(uint32_t what, const uint8_t *path, size_t n);
void sb_detail(const uint8_t *path, size_t n);
uint32_t sb_detail_news(uint64_t *out, size_t n);
enum { FINE, SILENT, DENIED, GIVEN_UP };
#include <wincodec.h>
static int bad;
static void check(const char *what, bool ok) { printf("%s  %s\n", ok ? "ok   " : "FAIL ", what); bad += !ok; }
HWND layer_window(void) { return NULL; }
static HANDLE watching = INVALID_HANDLE_VALUE;
void layer_watch(HANDLE w) { watching = w; }
static char text[1 << 20];
static uint32_t ask(const char *path, uint32_t sign) {
    sb_far_ask((const uint8_t *)path, strlen(path), sign);
    for (int i = 0; i < 600 && (sb_far_state() & 1); i++) Sleep(10);
    uint32_t s = sb_far_state();
    text[sb_far_news((uint8_t *)text, sizeof text - 1)] = 0;
    return s >> 4;
}
static void put(const wchar_t *dir, const wchar_t *name, const char *what) {
    wchar_t p[1100]; swprintf(p, 1100, L"%ls\\%ls", dir, name);
    FILE *f = _wfopen(p, L"wb"); fputs(what, f); fclose(f);
}
static void picture(const wchar_t *path, UINT w, UINT h) {
    IWICImagingFactory *f; IWICStream *s; IWICBitmapEncoder *e; IWICBitmapFrameEncode *b; GUID g = GUID_WICPixelFormat24bppBGR;
    CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_ALL, &IID_IWICImagingFactory, (void **)&f);
    IWICImagingFactory_CreateStream(f, &s); IWICStream_InitializeFromFilename(s, path, GENERIC_WRITE);
    IWICImagingFactory_CreateEncoder(f, &GUID_ContainerFormatPng, NULL, &e); IWICBitmapEncoder_Initialize(e, (IStream *)s, WICBitmapEncoderNoCache);
    IWICBitmapEncoder_CreateNewFrame(e, &b, NULL); IWICBitmapFrameEncode_Initialize(b, NULL); IWICBitmapFrameEncode_SetSize(b, w, h); IWICBitmapFrameEncode_SetPixelFormat(b, &g);
    uint8_t *px = calloc(h, w * 3); IWICBitmapFrameEncode_WritePixels(b, h, w * 3, w * 3 * h, px); free(px);
    IWICBitmapFrameEncode_Commit(b); IWICBitmapEncoder_Commit(e); IWICBitmapFrameEncode_Release(b); IWICBitmapEncoder_Release(e); IWICStream_Release(s); IWICImagingFactory_Release(f);
}
static bool details(const wchar_t *path, uint64_t *out) {
    char u[3000]; int k = WideCharToMultiByte(CP_UTF8, 0, path, -1, u, sizeof u, NULL, NULL) - 1;
    sb_detail((uint8_t *)u, (size_t)k);
    for (int i = 0; i < 500; i++) { if (sb_detail_news(out, 4)) return true; Sleep(10); }
    return false;
}
// What PowerShell would get for a folder, as the test file for starts tells it.
static bool admin_place(const wchar_t *dir, wchar_t *how, size_t cap) {
    wchar_t adm[1100], row[4000] = { 0 }; char u[4000];
    GetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_ADMIN", adm, 1100); DeleteFileW(adm);
    sb_admin(1, (const uint8_t *)u, (size_t)WideCharToMultiByte(CP_UTF8, 0, dir, -1, u, sizeof u, NULL, NULL) - 1); Sleep(300);
    FILE *f = _wfopen(adm, L"rt, ccs=UTF-8"); if (!f) return false;
    fgetws(row, 4000, f); fclose(f);
    wchar_t *from = wcsstr(row, L"-NoExit"), *to = from ? wcschr(from, L'\t') : NULL;
    if (!to) return false;
    *to = 0; wcsncpy(how, from, cap); return true;
}
// Whether PowerShell, started in the ordinary way, really gets to a folder with this name.
static bool gets_there(const wchar_t *work, const wchar_t *name) {
    wchar_t dir[1100], how[3000], cmd[3400], out[1100], back[1100] = { 0 };
    swprintf(dir, 1100, L"%ls\\%ls", work, name); swprintf(out, 1100, L"%ls\\where.txt", work);
    CreateDirectoryW(dir, NULL); DeleteFileW(out);
    if (!admin_place(dir, how, 2400)) return false;
    how[wcslen(how) - 1] = 0; // the last quote; more follows
    swprintf(cmd, 3400, L"powershell.exe -NoProfile %ls; [IO.File]::WriteAllText('%ls', (Get-Location).ProviderPath, [Text.Encoding]::Unicode); exit\"", how, out);
    STARTUPINFOW si = { .cb = sizeof si }; PROCESS_INFORMATION pi;
    if (!CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, work, &si, &pi)) return false;
    if (WaitForSingleObject(pi.hProcess, 30000)) TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    FILE *f = _wfopen(out, L"rb"); if (!f) return false;
    size_t n = fread(back, 2, 1099, f); fclose(f); back[n] = 0;
    return !wcscmp(back[0] == 0xFEFF ? back + 1 : back, dir);
}
int wmain(int n, wchar_t **a) {
    if (n < 2) return 2;
    wchar_t net[1100], adm[1100], p[1100]; char row[2000]; uint64_t d[4];
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    swprintf(p, 1100, L"%ls\\films", a[1]); CreateDirectoryW(p, NULL); put(p, L"one.txt", "1"); put(p, L"two.txt", "22"); wcscat(p, L"\\old"); CreateDirectoryW(p, NULL); put(p, L"three.txt", "3");
    snprintf(row, sizeof row, "ALPHA\nBETA!\nGAMMA?\nALPHA\\Films=%ls\\films\nALPHA\\Gone=%ls\\nowhere\n", a[1], a[1]); put(a[1], L"net.txt", row);
    swprintf(net, 1100, L"%ls\\net.txt", a[1]); swprintf(adm, 1100, L"%ls\\admin.txt", a[1]); DeleteFileW(adm);
    SetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_NET", net); SetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_ADMIN", adm);
    check("computers are listed", ask("", 0) == FINE && !strcmp(text, "\nD\t0\t0\t\tALPHA\nD\t0\t0\t\tBETA\nD\t0\t0\t\tGAMMA\n"));
    check("what a computer shares, in any case", ask("\\\\alpha", 0) == FINE && !strcmp(text, "\nD\t0\t0\t\tFilms\nD\t0\t0\t\tGone\n"));
    check("a folder there", ask("\\\\ALPHA\\Films", 0) == FINE && strstr(text, "one.txt") && strstr(text, "two.txt"));
    check("a folder further in", ask("\\\\ALPHA\\Films\\old", 0) == FINE && strstr(text, "three.txt") && !strstr(text, "one.txt"));
    sb_far_watch(); check("a folder that is read again is not watched twice", watching == INVALID_HANDLE_VALUE);
    ask("\\\\ALPHA\\Films", 1); sb_far_watch(); check("a folder that is opened is watched", watching != INVALID_HANDLE_VALUE);
    swprintf(p, 1100, L"%ls\\films", a[1]); put(p, L"new.txt", "n"); check("and tells of something new", WaitForSingleObject(watching, 2000) == WAIT_OBJECT_0);
    check("a name that only starts the same is another", ask("\\\\ALPHA\\Film", 0) != FINE && ask("\\\\ALPH", 0) != FINE);
    check("a folder that is gone", ask("\\\\ALPHA\\Gone", 0) == SILENT && !*text);
    check("one that wants a password", ask("\\\\BETA", 0) == DENIED && !*text);
    uint64_t t = GetTickCount64(); sb_far_ask((const uint8_t *)"\\\\GAMMA", 7, 0);
    check("asking one that does not answer takes no time", GetTickCount64() - t < 50 && (sb_far_state() & 1));
    check("and the next answer is the one that counts", ask("\\\\ALPHA", 0) == FINE && strstr(text, "Films"));
    Sleep(3200);
    check("also when the old one comes after it", !(sb_far_state() & 2) && sb_far_state() >> 4 == FINE);
    sb_far_ask(NULL, 0, 2); check("it can be left", sb_far_state() == 0);
    SetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_NET", NULL);
    check("this computer's own shares can be read", ask("\\\\127.0.0.1", 0) == FINE); SetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_NET", net);
    check("which paths are far", sb_far((const uint8_t *)"\\\\a\\b", 5) && !sb_far((const uint8_t *)"\\\\?\\C:\\", 7) && !sb_far((const uint8_t *)"C:\\x", 4) && !sb_far((const uint8_t *)"", 0));

    const char *prog = "C:\\Some folder\\it's.exe", *dir = "C:\\a'b; calc $(x)";
    sb_admin(0, (const uint8_t *)prog, strlen(prog)); Sleep(300); sb_admin(1, (const uint8_t *)dir, strlen(dir)); Sleep(300);
    FILE *f = _wfopen(adm, L"rt, ccs=UTF-8"); wchar_t one[2000] = { 0 }, two[2000] = { 0 };
    if (f) { fgetws(one, 2000, f); fgetws(two, 2000, f); fclose(f); }
    check("a program goes through Windows' question", !wcscmp(one, L"runas\tC:\\Some folder\\it's.exe\t\tC:\\Some folder\\\n"));
    check("PowerShell is the one of Windows and only gets the folder", !wcsncmp(two, L"runas\t", 6) && StrStrIW(two, L"\\system32\\WindowsPowerShell\\v1.0\\powershell.exe\t-NoExit -Command \"Set-Location -LiteralPath 'C:\\a''b; calc $(x)'\"\t\n"));
    check("a quote cannot end the command", !admin_place(L"C:\\a\"b", one, 2000));
    check("PowerShell gets to a plain folder", gets_there(a[1], L"plain name"));
    check("to one with signs that mean something", gets_there(a[1], L"it's; exit $(1) `n & #[x]"));
    check("to one with curved quotes", gets_there(a[1], L"a\x2018 b\x2019 c\x201A d\x201B; exit"));

    swprintf(p, 1100, L"%ls\\wide.png", a[1]); picture(p, 640, 360);
    check("the size of a picture", details(p, d) && d[2] == 640 && d[3] == 360 && d[1] > 0 && d[0] > 0);
    check("a text has none", (swprintf(p, 1100, L"%ls\\films\\two.txt", a[1]), details(p, d)) && !d[2] && !d[3] && d[1] == 2);
    check("a folder has a date", details(a[1], d) && d[0] > 0);
    for (int i = 0; i < 200; i++) sb_detail((const uint8_t *)"C:\\", 3);
    swprintf(p, 1100, L"%ls\\wide.png", a[1]);
    check("after many in a row the last one counts", details(p, d) && d[2] == 640);
    printf("%d failed\n", bad);
    return bad;
}
