// Blood: opens
// Checks that taking folders over and giving them back leaves the registry exactly as it was. Works only in a place of its
// own, never on the entries that Windows uses.
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <shellapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

void program_name(const wchar_t *path, wchar_t *out, int cap) { (void)path; (void)cap; *out = 0; }
#define MARK L"BloodySmooth"
uint32_t sb_folders(uint32_t on);
static bool there(const wchar_t *p) { HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, p, 0, KEY_READ, &k)) return false; RegCloseKey(k); return true; }
static bool word(const wchar_t *p, const wchar_t *name, wchar_t *out, DWORD cap) { DWORD n = cap * 2; return !RegGetValueW(HKEY_CURRENT_USER, p, name, RRF_RT_REG_SZ, NULL, out, &n); }

#define PLACE L"Software\\Bloody Smooth Test Classes"
#define BEFORE L"Software\\Bloody Smooth Test Before"
static int bad, all;
static void check(const char *what, bool ok) { all++; if (!ok) { bad++; printf("FAIL  %s\n", what); } }

// Everything below a key as one text: names, types and bytes.
static void dump(HKEY root, const wchar_t *path, wchar_t *out) {
    HKEY k;
    if (RegOpenKeyExW(root, path, 0, KEY_READ, &k)) { wcscat(out, L"(none)"); return; }
    wchar_t name[300];
    BYTE data[2000];
    for (DWORD i = 0;; i++) {
        DWORD n = 300, size = sizeof data, type;
        if (RegEnumValueW(k, i, name, &n, NULL, &type, data, &size)) break;
        swprintf(out + wcslen(out), 400, L"[%ls %lu ", name, type);
        for (DWORD b = 0; b < size; b++) swprintf(out + wcslen(out), 4, L"%02x", data[b]);
        wcscat(out, L"]");
    }
    for (DWORD i = 0;; i++) {
        DWORD n = 300;
        if (RegEnumKeyExW(k, i, name, &n, NULL, NULL, NULL, NULL)) break;
        swprintf(out + wcslen(out), 400, L"{%ls: ", name);
        dump(k, name, out);
        wcscat(out, L"}");
    }
    RegCloseKey(k);
}
static wchar_t *now(void) { wchar_t *s = calloc(200000, 2); dump(HKEY_CURRENT_USER, PLACE, s); return s; }
static void set(const wchar_t *path, const wchar_t *name, DWORD type, const void *data, DWORD size) { wchar_t p[300]; swprintf(p, 300, PLACE L"\\%ls", path); RegSetKeyValueW(HKEY_CURRENT_USER, p, name, type, data, size); }
static void text(const wchar_t *path, const wchar_t *name, const wchar_t *s) { set(path, name, REG_SZ, s, (DWORD)(wcslen(s) + 1) * 2); }
static void clear(void) { RegDeleteTreeW(HKEY_CURRENT_USER, PLACE); RegDeleteTreeW(HKEY_CURRENT_USER, BEFORE); }
static void round_trip(const char *what) {
    char say[200];
    wchar_t *a = now();
    snprintf(say, 200, "%s: taken", what); check(say, sb_folders(1) == 1);
    snprintf(say, 200, "%s: taking twice is the same", what); { wchar_t *b = now(); sb_folders(1); wchar_t *c = now(); check(say, !wcscmp(b, c)); free(b); free(c); }
    snprintf(say, 200, "%s: something changed", what); { wchar_t *b = now(); check(say, wcscmp(a, b) != 0); free(b); }
    snprintf(say, 200, "%s: given back", what); check(say, sb_folders(0) == 0);
    wchar_t *b = now();
    snprintf(say, 200, "%s: exactly as before", what); check(say, !wcscmp(a, b));
    if (wcscmp(a, b)) printf("before %ls\nafter  %ls\n", a, b);
    snprintf(say, 200, "%s: nothing is left of what was kept", what); check(say, !there(BEFORE));
    sb_folders(0); wchar_t *c = now();
    snprintf(say, 200, "%s: giving back twice changes nothing", what); check(say, !wcscmp(a, c));
    free(a); free(b); free(c);
}

static bool ours(const wchar_t *kind) { wchar_t p[300], a[1200], b[1200]; swprintf(p, 300, PLACE L"\\%ls\\shell\\open", kind); if (!word(p, MARK, a, 1200)) return false; wcscat(p, L"\\command"); return word(p, NULL, b, 1200) && !wcscmp(a, b); }

int wmain(int argc, wchar_t **argv) {
    SetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_CLASSES", PLACE);
    if (_wgetenv(L"BLOODY_SMOOTH_TEST_CLASSES") && wcscmp(_wgetenv(L"BLOODY_SMOOTH_TEST_CLASSES"), PLACE)) { puts("no place of its own, not started"); return 1; }
    clear();
    // The place itself is always there in Windows.
    { HKEY k; RegCreateKeyExW(HKEY_CURRENT_USER, PLACE, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL); RegCloseKey(k); }
    round_trip("nothing there at all");
    text(L"Directory\\shell\\WarpTab", NULL, L"Open tab here"); text(L"Directory\\shell\\WarpTab\\command", NULL, L"x \"%V\"");
    { HKEY k; RegCreateKeyExW(HKEY_CURRENT_USER, PLACE L"\\Drive\\shell", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL); RegCloseKey(k); }
    round_trip("like on this laptop");
    text(L"Directory\\shell\\open", NULL, L"&Open"); text(L"Directory\\shell\\open", L"Icon", L"other.exe,1"); text(L"Directory\\shell\\open\\command", NULL, L"\"C:\\Other\\other.exe\" \"%1\"");
    text(L"Directory\\shell\\open\\command", L"DelegateExecute", L""); text(L"Directory\\shell\\open\\ddeexec\\topic", NULL, L"AppProperties");
    { DWORD d = 7; BYTE b[5] = { 1, 0, 255, 3, 9 }; set(L"Directory\\shell\\open", L"Number", REG_DWORD, &d, 4); set(L"Directory\\shell\\open\\command", L"Bytes", REG_BINARY, b, 5); set(L"Directory\\shell\\open\\command", L"Path", REG_EXPAND_SZ, L"%TEMP%\\x", 18); }
    round_trip("another program opens folders");
    text(L"Drive\\shell", NULL, L"openinother"); text(L"Drive\\shell\\openinother\\command", NULL, L"other \"%1\"");
    round_trip("another program has an action of its own");
    text(L"Drive\\shell", NULL, L"none"); text(L"Directory\\shell", NULL, L"");
    round_trip("no first action, said in so many words");
    text(L"Drive\\shell", NULL, L"open");
    round_trip("open is the first action already");
    RegDeleteTreeW(HKEY_CURRENT_USER, PLACE L"\\Drive"); RegDeleteKeyValueW(HKEY_CURRENT_USER, PLACE L"\\Directory\\shell", NULL);
    sb_folders(1);
    { wchar_t w[300]; check("open is named first for folders", word(PLACE L"\\Directory\\shell", NULL, w, 300) && !wcscmp(w, L"open")); check("and for drives", word(PLACE L"\\Drive\\shell", NULL, w, 300) && !wcscmp(w, L"open")); }
    // As a version up to 0.28 left it: taken, but without a first action
    RegDeleteKeyValueW(HKEY_CURRENT_USER, PLACE L"\\Directory\\shell", NULL); RegDeleteKeyValueW(HKEY_CURRENT_USER, PLACE L"\\Drive\\shell", NULL);
    sb_folders(1);
    { wchar_t w[300]; check("an older version is put right", word(PLACE L"\\Drive\\shell", NULL, w, 300) && !wcscmp(w, L"open")); }
    sb_folders(0); { wchar_t w[300]; check("and goes away with the rest", !word(PLACE L"\\Directory\\shell", NULL, w, 300) && !there(PLACE L"\\Drive") && !there(BEFORE)); }
    // The program ended without giving anything back, and is asked again
    wchar_t *a = now();
    sb_folders(1); text(L"Directory\\shell\\open\\command", NULL, L"\"D:\\old place\\bloody-smooth.exe\" --files \"%1\""); text(L"Directory\\shell\\open", MARK, L"\"D:\\old place\\bloody-smooth.exe\" --files \"%1\"");
    check("the program was moved: taken again", sb_folders(1) == 1); sb_folders(0);
    wchar_t *b = now(); check("and what was there first comes back", !wcscmp(a, b)); free(b);
    // Another program writes over it in the meantime
    sb_folders(1); text(L"Directory\\shell\\open\\command", NULL, L"newer.exe \"%1\"");
    check("written over by another program", !ours(L"Directory")); sb_folders(0);
    { wchar_t w[300]; word(PLACE L"\\Directory\\shell\\open\\command", NULL, w, 300); check("which keeps its place", !wcscmp(w, L"newer.exe \"%1\"")); check("the other kind is given back", !ours(L"Drive")); check("and nothing stays behind", !there(BEFORE)); }
    free(a);
    clear();
    check("the test cleans up", !there(PLACE) && !there(BEFORE));
    printf("%d checks, %d failed\n", all, bad);
    return bad != 0;
}
