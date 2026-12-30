// Folders and drives open in the folder window from here instead of Explorer, for as long as the bar runs and the switch is on.
// For that Windows has a place in the part of the registry that belongs to the user. What was there before is kept beside it
// and comes back exactly as it was. Only folders and drives themselves are taken: the Control Panel, the Recycle Bin and other
// things that merely look like folders stay with Windows.
#include <windows.h>
#include <shlobj.h>
#include <stdint.h>
#include <stdio.h>
#include <wchar.h>

enum { WAS_OPEN = 1, WAS_SHELL = 2, WAS_KIND = 4, WAS_WORD = 8, SAVED = 16 };
#define MARK L"BloodySmooth"
static const wchar_t *const kinds[] = { L"Directory", L"Drive" };

// A test names a place of its own, so that nothing in Windows changes.
static const wchar_t *place(void) {
    static wchar_t p[200];
    if (!*p && !GetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_CLASSES", p, 180)) wcscpy(p, L"Software\\Classes");
    return p;
}
static bool test(void) { return GetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_CLASSES", NULL, 0) != 0; }
static void path_of(wchar_t *out, const wchar_t *kind, const wchar_t *rest) { swprintf(out, 300, L"%ls\\%ls%ls", place(), kind, rest); }
static void kept_at(wchar_t *out, const wchar_t *kind, const wchar_t *rest) { swprintf(out, 300, L"%ls%ls%ls", test() ? L"Software\\Bloody Smooth Test Before\\" : L"Software\\Bloody Smooth\\Before\\", kind, rest); }

static bool there(const wchar_t *path) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_READ, &k)) return false;
    RegCloseKey(k);
    return true;
}
static bool word(const wchar_t *path, const wchar_t *name, wchar_t *out, DWORD chars) {
    DWORD n = chars * 2;
    *out = 0;
    return RegGetValueW(HKEY_CURRENT_USER, path, name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, NULL, out, &n) == ERROR_SUCCESS;
}
static bool write(const wchar_t *path, const wchar_t *name, const wchar_t *text) { return !RegSetKeyValueW(HKEY_CURRENT_USER, path, name, REG_SZ, text, (DWORD)(wcslen(text) + 1) * 2); }
static bool copy(const wchar_t *from, const wchar_t *to) {
    HKEY a, b;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, from, 0, KEY_READ, &a)) return false;
    bool ok = !RegCreateKeyExW(HKEY_CURRENT_USER, to, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &b, NULL);
    if (ok) { ok = !RegCopyTreeW(a, NULL, b); RegCloseKey(b); }
    RegCloseKey(a);
    return ok;
}
// Removes a key that has nothing in it.
static void drop_empty(const wchar_t *path) {
    HKEY k;
    DWORD keys = 1, values = 1;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_READ, &k)) return;
    RegQueryInfoKeyW(k, NULL, NULL, NULL, &keys, NULL, NULL, &values, NULL, NULL, NULL, NULL);
    RegCloseKey(k);
    if (!keys && !values) RegDeleteKeyW(HKEY_CURRENT_USER, path);
}

// Whether what opens this kind now is from here. Another program may have written over it since.
static bool ours(const wchar_t *kind) {
    wchar_t open[300], line[300], mark[600], now[600];
    path_of(open, kind, L"\\shell\\open"); path_of(line, kind, L"\\shell\\open\\command");
    return word(open, MARK, mark, 600) && word(line, NULL, now, 600) && !wcscmp(mark, now);
}

// Windows itself names "none" as the first action of folders and drives, and then goes on to Explorer's entry for everything
// that looks like a folder. So "open" has to be named here, and what was named before is kept.
static bool lead(const wchar_t *shell, const wchar_t *kept, DWORD *was) {
    wchar_t first[200];
    if (word(shell, NULL, first, 200)) {
        if (!write(kept, L"Word", first)) return false;
        *was |= WAS_WORD;
    } else if (!RegGetValueW(HKEY_CURRENT_USER, shell, NULL, RRF_RT_ANY, NULL, NULL, NULL)) return false;
    return !RegSetKeyValueW(HKEY_CURRENT_USER, kept, L"Was", REG_DWORD, was, sizeof *was);
}

static bool take(const wchar_t *kind) {
    wchar_t open[300], line[300], shell[300], base[300], kept[300], kept_open[300], me[MAX_PATH], cmd[600], now[600], first[200];
    path_of(open, kind, L"\\shell\\open"); path_of(line, kind, L"\\shell\\open\\command"); path_of(shell, kind, L"\\shell"); path_of(base, kind, L"");
    kept_at(kept, kind, L""); kept_at(kept_open, kind, L"\\open");
    DWORD n = GetModuleFileNameW(NULL, me, MAX_PATH);
    if (!n || n >= MAX_PATH) return false;
    swprintf(cmd, 600, L"\"%ls\" --files \"%%1\"", me);
    if (ours(kind)) {
        // Versions up to 0.28 did not name the first action.
        DWORD was = 0, size = sizeof was;
        bool led = !word(shell, NULL, first, 200) || _wcsicmp(first, L"open");
        if (led) {
            if (RegGetValueW(HKEY_CURRENT_USER, kept, L"Was", RRF_RT_REG_DWORD, NULL, &was, &size)) was = SAVED | WAS_SHELL | WAS_KIND;
            led = lead(shell, kept, &was) && write(shell, NULL, L"open");
        }
        // The program may have been moved to another folder.
        if (word(line, NULL, now, 600) && !wcscmp(now, cmd)) return led;
        return write(line, NULL, cmd) && write(open, MARK, cmd);
    }
    // First what is there now is kept, and only when that has worked something changes.
    RegDeleteTreeW(HKEY_CURRENT_USER, kept);
    DWORD was = SAVED | (there(open) ? WAS_OPEN : 0) | (there(shell) ? WAS_SHELL : 0) | (there(base) ? WAS_KIND : 0);
    if (was & WAS_OPEN && !copy(open, kept_open)) return false;
    if (!lead(shell, kept, &was)) return false;
    if (was & WAS_OPEN) RegDeleteTreeW(HKEY_CURRENT_USER, open);
    write(shell, NULL, L"open");
    write(open, MARK, cmd);
    // Without this value Windows would look for one in its own entry and use Explorer after all.
    write(line, L"DelegateExecute", L"");
    write(line, NULL, cmd);
    return true;
}

static bool put_back(const wchar_t *kind) {
    wchar_t open[300], shell[300], base[300], kept[300], kept_open[300], first[200], now[200];
    path_of(open, kind, L"\\shell\\open"); path_of(shell, kind, L"\\shell"); path_of(base, kind, L"");
    kept_at(kept, kind, L""); kept_at(kept_open, kind, L"\\open");
    DWORD was = 0, n = sizeof was;
    bool known = !RegGetValueW(HKEY_CURRENT_USER, kept, L"Was", RRF_RT_REG_DWORD, NULL, &was, &n), mine = ours(kind);
    if (!known && !mine) return false;
    // What another program has written since then is not touched.
    if (mine) {
        RegDeleteTreeW(HKEY_CURRENT_USER, open);
        if (was & WAS_OPEN && !copy(kept_open, open)) return false;
        if (word(shell, NULL, now, 200) && !wcscmp(now, L"open")) {
            if (!(was & WAS_WORD)) RegDeleteKeyValueW(HKEY_CURRENT_USER, shell, NULL);
            else if (word(kept, L"Word", first, 200)) write(shell, NULL, first);
        }
        if (known && !(was & WAS_SHELL)) drop_empty(shell);
        if (known && !(was & WAS_KIND)) drop_empty(base);
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, kept);
    return mine;
}

// Folders open here (1) or where they did before (0). Returns whether they open here now.
uint32_t sb_folders(uint32_t on) {
    // A bar with a home of its own is one of the tests, and those never change what the user has chosen.
    if (!test() && GetEnvironmentVariableW(L"BLOODY_SMOOTH_HOME", NULL, 0)) return 0;
    bool changed = false;
    for (int i = 0; i < 2; i++) changed |= on ? take(kinds[i]) : put_back(kinds[i]);
    if (!on) {
        wchar_t p[300];
        kept_at(p, L"", L"");
        p[wcslen(p) - 1] = 0;
        drop_empty(p);
        if (!test()) drop_empty(L"Software\\Bloody Smooth");
    }
    if (changed && !_wcsicmp(place(), L"Software\\Classes")) SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    return ours(kinds[0]) && ours(kinds[1]);
}
