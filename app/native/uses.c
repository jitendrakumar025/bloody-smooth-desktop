// Which programs use the microphone or the camera. Windows writes that down in the registry and tells when it changes, so
// nothing is looked at while nothing happens.
#include <windows.h>
#include <tlhelp32.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

void program_name(const wchar_t *path, wchar_t *out, int cap);

static HKEY root;
static HANDLE bell;

static bool listen(void) { return !RegNotifyChangeKeyValue(root, TRUE, REG_NOTIFY_CHANGE_NAME | REG_NOTIFY_CHANGE_LAST_SET, bell, TRUE); }

// Whether something may be different since the last time.
uint32_t sb_uses_changed(void) {
    if (!root) {
        const wchar_t *test = _wgetenv(L"BLOODY_SMOOTH_TEST_USES");
        if (bell) return 0;
        bell = CreateEventW(NULL, FALSE, FALSE, NULL);
        if (RegOpenKeyExW(HKEY_CURRENT_USER, test ? test : L"Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore", 0, KEY_READ, &root)) { root = NULL; return 0; }
        listen();
        return 1;
    }
    if (WaitForSingleObject(bell, 0) != WAIT_OBJECT_0) return 0;
    listen();
    return 1;
}

static bool runs(const wchar_t *path) {
    PROCESSENTRY32W e = { .dwSize = sizeof e };
    const wchar_t *file = wcsrchr(path, L'\\');
    bool found = false;
    HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (all == INVALID_HANDLE_VALUE || !file) return true;
    for (BOOL more = Process32FirstW(all, &e); more && !found; more = Process32NextW(all, &e)) found = !_wcsicmp(e.szExeFile, file + 1);
    CloseHandle(all);
    return found;
}

// Lines of m or c, and the name of a program that uses it right now.
static size_t look(HKEY from, char kind, bool files, uint8_t *out, size_t cap) {
    size_t n = 0;
    wchar_t key[600], name[200], line[260];
    ULARGE_INTEGER now;
    FILETIME f;
    GetSystemTimeAsFileTime(&f);
    now.LowPart = f.dwLowDateTime; now.HighPart = f.dwHighDateTime;
    ULONGLONG booted = now.QuadPart - GetTickCount64() * 10000;
    for (DWORD i = 0;; i++) {
        ULONGLONG start = 0, stop = 1;
        DWORD size = 8, k = 600;
        LSTATUS e = RegEnumKeyExW(from, i, key, &k, NULL, NULL, NULL, NULL);
        if (e == ERROR_MORE_DATA) continue; // no program has a name that long
        if (e) break;
        if (RegGetValueW(from, key, L"LastUsedTimeStop", RRF_RT_REG_QWORD, NULL, &stop, &size) || stop) continue;
        size = 8;
        // What was cut off when the computer went down never got an end.
        if (RegGetValueW(from, key, L"LastUsedTimeStart", RRF_RT_REG_QWORD, NULL, &start, &size) || start < booted) continue;
        if (files) {
            for (wchar_t *c = key; *c; c++) if (*c == L'#') *c = L'\\';
            if (!runs(key)) continue;
            program_name(key, name, 200);
        } else {
            // "Microsoft.WindowsCamera_8wekyb3d8bbwe"
            wchar_t *cut = wcschr(key, L'_'), *dot;
            if (cut) *cut = 0;
            dot = wcsrchr(key, L'.');
            swprintf(name, 200, L"%.150ls", dot ? dot + 1 : key);
        }
        int len = swprintf(line, 260, L"%c\t%.200ls\n", kind, name);
        int got = len > 0 ? WideCharToMultiByte(CP_UTF8, 0, line, len, (char *)out + n, (int)(cap - n), NULL, NULL) : 0;
        if (got > 0) n += (size_t)got;
    }
    return n;
}

uint64_t sb_uses(uint8_t *out, size_t cap) {
    size_t n = 0;
    HKEY k;
    for (int i = 0; root && i < 4; i++) {
        const wchar_t *names[] = { L"microphone", L"microphone\\NonPackaged", L"webcam", L"webcam\\NonPackaged" };
        if (RegOpenKeyExW(root, names[i], 0, KEY_READ, &k)) continue;
        n += look(k, i < 2 ? 'm' : 'c', i & 1, out + n, cap - n);
        RegCloseKey(k);
    }
    return n;
}
