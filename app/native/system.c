// Small questions to Windows for the Blood code, on any thread: the registry, the user, drives, programs and the clock. What
// the answers mean is decided in `bin.blood`, `uses.blood`, `opens.blood`, `gather.blood` and `watch.blood`.
#include <windows.h>
#include <sddl.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

void program_name(const wchar_t *path, wchar_t *out, int cap);

enum { PATH = 1200, LONG_TEXT = 4096 };

static wchar_t *widen(const uint8_t *s, size_t n, wchar_t *u, int cap) {
    int k = n && n < (size_t)cap * 3 ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, cap - 1) : 0;
    u[k] = 0;
    return u;
}
// The bytes it needs. With too little room nothing is written.
static uint64_t narrow(const wchar_t *u, uint8_t *out, size_t cap) {
    int n = (int)wcslen(u), k = n ? WideCharToMultiByte(CP_UTF8, 0, u, n, NULL, 0, NULL, NULL) : 0;
    if (k > 0 && (size_t)k <= cap) WideCharToMultiByte(CP_UTF8, 0, u, n, (char *)out, k, NULL, NULL);
    return (uint64_t)k;
}

// ---- The registry: keys of the user, or of the whole computer with `all`. An empty name is the value without one. ----

static HKEY root(uint32_t all) { return all ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER; }
#define PLACE wchar_t p_[PATH], n_[300]; const wchar_t *p = widen(path, n, p_, PATH), *what = m ? widen(name, m, n_, 300) : NULL

// The bytes of a text, or -1 when there is none.
int64_t sb_reg_text(uint32_t all, const uint8_t *path, size_t n, const uint8_t *name, size_t m, uint8_t *out, size_t cap) {
    PLACE;
    wchar_t text[LONG_TEXT];
    DWORD size = sizeof text;
    if (RegGetValueW(root(all), p, what, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, NULL, text, &size)) return -1;
    return (int64_t)narrow(text, out, cap);
}
uint32_t sb_reg_number(const uint8_t *path, size_t n, const uint8_t *name, size_t m, uint64_t *out, size_t room) {
    PLACE;
    uint64_t v = 0;
    DWORD size = sizeof v;
    if (!room || RegGetValueW(HKEY_CURRENT_USER, p, what, RRF_RT_REG_DWORD | RRF_RT_REG_QWORD, NULL, &v, &size)) return 0;
    out[0] = v;
    return 1;
}
// Whether there is a key, or a value of any kind.
uint32_t sb_reg_key(const uint8_t *path, size_t n) {
    wchar_t p[PATH];
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, widen(path, n, p, PATH), 0, KEY_READ, &k)) return 0;
    RegCloseKey(k);
    return 1;
}
uint32_t sb_reg_value(const uint8_t *path, size_t n, const uint8_t *name, size_t m) { PLACE; return !RegGetValueW(HKEY_CURRENT_USER, p, what, RRF_RT_ANY, NULL, NULL, NULL); }
// The names of all keys in one, each with a 0 at its end. Returns the bytes they need.
uint64_t sb_reg_keys(const uint8_t *path, size_t n, uint8_t *out, size_t cap) {
    wchar_t p[PATH], name[300];
    uint64_t at = 0;
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, widen(path, n, p, PATH), 0, KEY_READ, &k)) return 0;
    for (DWORD i = 0, size = 300; !RegEnumKeyExW(k, i, name, &size, NULL, NULL, NULL, NULL); i++, size = 300) {
        at += narrow(name, out + min(at, cap), cap - min(at, cap)) + 1;
        if (at <= cap) out[at - 1] = 0;
    }
    RegCloseKey(k);
    return at;
}
uint32_t sb_reg_put(const uint8_t *path, size_t n, const uint8_t *name, size_t m, const uint8_t *s, size_t len) {
    PLACE;
    wchar_t text[LONG_TEXT];
    widen(s, len, text, LONG_TEXT);
    return !RegSetKeyValueW(HKEY_CURRENT_USER, p, what, REG_SZ, text, (DWORD)(wcslen(text) + 1) * 2);
}
uint32_t sb_reg_put_number(const uint8_t *path, size_t n, const uint8_t *name, size_t m, uint32_t v) { PLACE; return !RegSetKeyValueW(HKEY_CURRENT_USER, p, what, REG_DWORD, &v, sizeof v); }
void sb_reg_drop(const uint8_t *path, size_t n, const uint8_t *name, size_t m) { PLACE; RegDeleteKeyValueW(HKEY_CURRENT_USER, p, what); }
// Deletes a key with all that is in it. An empty path deletes nothing.
void sb_reg_drop_tree(const uint8_t *path, size_t n) { wchar_t p[PATH]; if (*widen(path, n, p, PATH)) RegDeleteTreeW(HKEY_CURRENT_USER, p); }
// Deletes a key that has nothing in it.
void sb_reg_drop_empty(const uint8_t *path, size_t n) {
    wchar_t p[PATH];
    HKEY k;
    DWORD keys = 1, values = 1;
    if (!*widen(path, n, p, PATH) || RegOpenKeyExW(HKEY_CURRENT_USER, p, 0, KEY_READ, &k)) return;
    RegQueryInfoKeyW(k, NULL, NULL, NULL, &keys, NULL, NULL, &values, NULL, NULL, NULL, NULL);
    RegCloseKey(k);
    if (!keys && !values) RegDeleteKeyW(HKEY_CURRENT_USER, p);
}
// Copies a key with all that is in it.
uint32_t sb_reg_copy(const uint8_t *from, size_t n, const uint8_t *to, size_t m) {
    wchar_t p[PATH], q[PATH];
    HKEY a, b;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, widen(from, n, p, PATH), 0, KEY_READ, &a)) return 0;
    bool ok = !RegCreateKeyExW(HKEY_CURRENT_USER, widen(to, m, q, PATH), 0, NULL, 0, KEY_ALL_ACCESS, NULL, &b, NULL);
    if (ok) { ok = !RegCopyTreeW(a, NULL, b); RegCloseKey(b); }
    RegCloseKey(a);
    return ok;
}

// ---- The user, the drives and the programs ----

uint64_t sb_sys_env(const uint8_t *name, size_t n, uint8_t *out, size_t cap) {
    wchar_t what[100], text[PATH];
    DWORD k = GetEnvironmentVariableW(widen(name, n, what, 100), text, PATH);
    return k && k < PATH ? narrow(text, out, cap) : 0;
}
// The number by which Windows knows this user, "S-1-5-…".
uint64_t sb_sys_user(uint8_t *out, size_t cap) {
    union { TOKEN_USER user; BYTE room[256]; } u;
    uint64_t k = 0;
    DWORD got;
    HANDLE t;
    LPWSTR s;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return 0;
    if (GetTokenInformation(t, TokenUser, &u, sizeof u, &got) && ConvertSidToStringSidW(u.user.User.Sid, &s)) { k = narrow(s, out, cap); LocalFree(s); }
    CloseHandle(t);
    return k;
}
// The drives of this computer, A is 1, B is 2, C is 4 and so on. Those of a network and for discs are not among them.
uint32_t sb_sys_drives(void) {
    uint32_t all = GetLogicalDrives(), own = 0;
    for (int i = 0; i < 26; i++) if (all >> i & 1) { UINT type = GetDriveTypeW((wchar_t[]){ (wchar_t)(L'A' + i), L':', L'\\', 0 }); if (type == DRIVE_FIXED || type == DRIVE_REMOVABLE) own |= 1u << i; }
    return own;
}
uint64_t sb_sys_me(uint8_t *out, size_t cap) { wchar_t me[MAX_PATH]; DWORD n = GetModuleFileNameW(NULL, me, MAX_PATH); return n && n < MAX_PATH ? narrow(me, out, cap) : 0; }

// Whether a program with this file name runs. When Windows does not tell, it counts as a yes.
uint32_t sb_sys_runs(const uint8_t *file, size_t n) {
    PROCESSENTRY32W e = { .dwSize = sizeof e };
    wchar_t name[300];
    bool found = false;
    HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (all == INVALID_HANDLE_VALUE) return 1;
    widen(file, n, name, 300);
    for (BOOL more = Process32FirstW(all, &e); more && !found; more = Process32NextW(all, &e)) found = !_wcsicmp(e.szExeFile, name);
    CloseHandle(all);
    return found;
}
// The name that a program gives itself. Reading it takes a while, so it is only done once for each.
uint64_t sb_sys_name(const uint8_t *path, size_t n, uint8_t *out, size_t cap) {
    static struct { wchar_t *path, *name; } known[1000];
    static int count;
    static SRWLOCK lock = SRWLOCK_INIT;
    wchar_t p[PATH], name[200] = { 0 };
    widen(path, n, p, PATH);
    AcquireSRWLockExclusive(&lock);
    int i = 0;
    while (i < count && wcscmp(known[i].path, p)) i++;
    if (i < count) wcscpy(name, known[i].name);
    else {
        program_name(p, name, 200);
        name[199] = 0;
        for (wchar_t *c = name; *c; c++) if (*c < 32) *c = L' ';
        if (count < 1000 && (known[count].path = _wcsdup(p)) && (known[count].name = _wcsdup(name))) count++;
    }
    ReleaseSRWLockExclusive(&lock);
    return narrow(name, out, cap);
}

// Now, in UTC, as Windows counts it for processes, and the milliseconds since the computer was started.
uint64_t sb_sys_now(void) { FILETIME f; GetSystemTimeAsFileTime(&f); return (uint64_t)f.dwHighDateTime << 32 | f.dwLowDateTime; }
uint64_t sb_sys_clock(void) { return GetTickCount64(); }

// Folders and drives are opened by another program from now on, so Windows looks it up again.
void sb_opens_told(void) { SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL); }
