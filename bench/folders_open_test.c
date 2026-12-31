// Blood: opens
// Asks Windows to open a folder and a drive after they were taken over, and sees which program it starts. Meant for
// programs started by a packaged app, where Windows keeps what is written to the registry in a private copy, so nothing changes for the user.
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <wchar.h>
#include <objbase.h>
uint32_t sb_folders(uint32_t on);
void program_name(const wchar_t *path, wchar_t *out, int cap) { (void)path; (void)cap; *out = 0; }
#include <shellapi.h>
static wchar_t out[MAX_PATH];
static bool said(const wchar_t *want) {
    for (int i = 0; i < 50; i++, Sleep(100)) {
        FILE *f = _wfopen(out, L"rt, ccs=UTF-8"); wchar_t got[600] = L"";
        if (!f) continue;
        fgetws(got, 600, f); fclose(f);
        if (*got) { bool ok = !_wcsicmp(got, want); if (!ok) printf("got %ls\n", got); DeleteFileW(out); return ok; }
    }
    return false;
}
static bool open_it(const wchar_t *path, ULONG how) {
    SHELLEXECUTEINFOW e = { sizeof e, .fMask = SEE_MASK_FLAG_NO_UI | how, .lpFile = path, .nShow = SW_SHOWNORMAL };
    DeleteFileW(out);
    return ShellExecuteExW(&e) && said(path);
}
int wmain(int n, wchar_t **a) {
    GetTempPathW(MAX_PATH, out); wcscat(out, L"bloody-smooth-opened.txt");
    if (n == 3 && !wcscmp(a[1], L"--files")) { FILE *f = _wfopen(out, L"wt, ccs=UTF-8"); if (f) { wchar_t *q = wcschr(a[2], L'"'); if (q) *q = L'\\'; fputws(a[2], f); fclose(f); } return 0; }
    // The word is only for whoever has just checked, with a key of their own, that a program outside does not see what is written here.
    if (n != 2 || wcscmp(a[1], L"private")) { puts("say \"private\" after checking that the registry here is a private copy"); return 1; }
    SetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_CLASSES", L"Software\\Classes");
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    wchar_t dir[MAX_PATH]; GetTempPathW(MAX_PATH, dir); wcscat(dir, L"bloody-smooth-one folder"); CreateDirectoryW(dir, NULL);
    printf("taken %u\n", sb_folders(1));
    int bad = 0; const wchar_t *what[] = { dir, L"C:\\" };
    for (int i = 0; i < 2; i++) for (int how = 0; how < 2; how++) { bool ok = open_it(what[i], how ? SEE_MASK_INVOKEIDLIST : 0); bad += !ok; printf("%s %s, %s\n", ok ? "ok   " : "FAIL ", i ? "drive" : "folder", how ? "as a double click" : "as a program does it"); if (!ok) break; }
    printf("left %u\n", sb_folders(0));
    RemoveDirectoryW(dir); DeleteFileW(out);
    printf("%d failed\n", bad); return bad != 0;
}
