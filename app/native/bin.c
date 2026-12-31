// The Recycle Bin for the folder window. Windows keeps what was deleted in a folder on each drive: a file $R... with what
// it was, and beside it a note $I... with the size, the time and the place it was at. Reading the notes is much faster than
// asking Windows for each thing. What is done with them is an operation of files.c.
#include <windows.h>
#include <sddl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>


enum { BINS = 27, PLACE = 32768 };
static wchar_t bins[BINS][300]; // written by the thread of the window only, read by operations too
static int bin_count;
static SRWLOCK lock = SRWLOCK_INIT;

// The folders with what this user deleted. Drives can come and go, so they are looked up each time the bin is read. A
// test names a folder of its own, so that the real bin is left alone.
static void look_for_bins(void) {
    static wchar_t me[200];
    wchar_t all[256];
    bin_count = 0;
    DWORD n = GetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_BIN", bins[0], 300);
    if (n) { if (n < 300) bin_count = 1; return; }
    if (!*me) {
        HANDLE t;
        union { TOKEN_USER user; BYTE room[256]; } u;
        DWORD got;
        LPWSTR s;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return;
        if (GetTokenInformation(t, TokenUser, &u, sizeof u, &got) && ConvertSidToStringSidW(u.user.User.Sid, &s)) { if (wcslen(s) < 200) wcscpy(me, s); LocalFree(s); }
        CloseHandle(t);
    }
    if (!*me || !GetLogicalDriveStringsW(256, all)) return;
    for (wchar_t *d = all; *d && bin_count < BINS; d += wcslen(d) + 1) {
        UINT type = GetDriveTypeW(d);
        if (type != DRIVE_FIXED && type != DRIVE_REMOVABLE) continue;
        swprintf(bins[bin_count], 300, L"%ls$Recycle.Bin\\%ls", d, me);
        DWORD a = GetFileAttributesW(bins[bin_count]);
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) bin_count++;
    }
}

static void find_bins(void) { AcquireSRWLockExclusive(&lock); look_for_bins(); ReleaseSRWLockExclusive(&lock); }

bool bin_named(const wchar_t *path) { return !wcscmp(path, L"::bin"); }

// The folder in which a change of the bin can be seen: that of the drive with Windows, which is the first one mostly.
bool bin_watched(wchar_t *out, size_t room) {
    wchar_t home[MAX_PATH] = { 0 };
    int at = 0;
    find_bins();
    if (!bin_count) return false;
    GetWindowsDirectoryW(home, MAX_PATH);
    for (int i = 0; i < bin_count; i++) if (bins[i][0] == home[0]) { at = i; break; }
    if (wcslen(bins[at]) >= room) return false;
    wcscpy(out, bins[at]);
    return true;
}

// Whether a path is something that lies in the bin itself. Nothing else is ever put back or deleted for good.
bool bin_holds(const wchar_t *path) {
    const wchar_t *slash = wcsrchr(path, L'\\');
    if (!slash || wcsncmp(slash + 1, L"$R", 2) || !slash[3]) return false;
    size_t n = (size_t)(slash - path);
    bool found = false;
    AcquireSRWLockShared(&lock);
    for (int i = 0; i < bin_count; i++) if (wcslen(bins[i]) == n && !_wcsnicmp(bins[i], path, n)) found = true;
    ReleaseSRWLockShared(&lock);
    return found;
}

// The note beside something in the bin.
static bool note_of(const wchar_t *path, wchar_t *out, size_t room) {
    const wchar_t *slash = wcsrchr(path, L'\\');
    if (!slash || wcslen(path) >= room) return false;
    wcscpy(out, path);
    out[slash - path + 2] = L'I';
    return true;
}

// Reads a note: version 1 has the place in a field of 260 letters, version 2 tells how long it is.
static bool read_note(const wchar_t *path, uint64_t *size, FILETIME *when, wchar_t *was, size_t room) {
    uint8_t b[28 + PLACE * 2];
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    DWORD n = 0;
    if (h == INVALID_HANDLE_VALUE) return false;
    bool ok = ReadFile(h, b, sizeof b, &n, NULL);
    CloseHandle(h);
    if (!ok || n < 28) return false;
    uint64_t version, time;
    uint32_t len = 260;
    memcpy(&version, b, 8); memcpy(size, b + 8, 8); memcpy(&time, b + 16, 8);
    if (version != 1 && version != 2) return false;
    size_t at = version == 2 ? 28 : 24;
    if (version == 2) memcpy(&len, b + 24, 4);
    if (len > (n - at) / 2) len = (uint32_t)((n - at) / 2);
    if (len >= room) return false;
    memcpy(was, b + at, len * sizeof *was);
    was[len] = 0;
    when->dwLowDateTime = (DWORD)time; when->dwHighDateTime = (DWORD)(time >> 32);
    // A whole path from a drive or a network, without anything that could break the lines of the list.
    size_t k = wcslen(was);
    if (k < 4 || !((was[1] == L':' && was[2] == L'\\') || (was[0] == L'\\' && was[1] == L'\\')) || was[k - 1] == L'\\') return false;
    for (size_t i = 0; i < k; i++) if (was[i] < 32) return false;
    return !wcsstr(was, L"\\..\\");
}

// Where something in the bin was before. The caller frees it.
wchar_t *bin_origin(const wchar_t *path) {
    wchar_t note[600], *was = malloc(PLACE * sizeof *was);
    uint64_t size;
    FILETIME when;
    if (was && bin_holds(path) && note_of(path, note, 600) && read_note(note, &size, &when, was, PLACE)) return was;
    free(was);
    return NULL;
}

// Takes away the note of something that is not in the bin any more.
void bin_forget(const wchar_t *path) {
    wchar_t note[600];
    if (bin_holds(path) && GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES && note_of(path, note, 600)) DeleteFileW(note);
}

// All that is in the bin, a line for each like those of folders, but without the date to show. The time is when it was deleted, the name is its path in
// the bin with its real name behind that, and one more field has the folder it was in.
uint64_t sb_bin_list(uint8_t *out, size_t cap) {
    wchar_t p[600], *name = malloc(PLACE * 2 * sizeof *name), *was = malloc(PLACE * sizeof *was);
    size_t at = 0;
    if (!name || !was || !cap) { free(name); free(was); return 0; }
    out[at++] = '\n';
    find_bins();
    for (int i = 0; i < bin_count; i++) {
        WIN32_FIND_DATAW f;
        swprintf(p, 600, L"%ls\\$R*", bins[i]);
        HANDLE h = FindFirstFileExW(p, FindExInfoBasic, &f, FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            wchar_t note[600];
            uint64_t size;
            FILETIME when, local;
            swprintf(p, 600, L"%ls\\%ls", bins[i], f.cFileName);
            if (!note_of(p, note, 600) || !read_note(note, &size, &when, was, PLACE)) continue;
            wchar_t *last = wcsrchr(was, L'\\');
            swprintf(name, PLACE * 2, L"%ls\\%ls", p, last + 1);
            FileTimeToLocalFileTime(&when, &local);
            size_t k = wcslen(name);
            if (at + k * 3 + 60 > cap) at += k * 3 + 60;
            else {
                at += (size_t)snprintf((char *)out + at, 60, "%c\t%llu\t%llu\t\t", f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ? 'D' : 'F', (unsigned long long)size, (unsigned long long)local.dwHighDateTime << 32 | local.dwLowDateTime);
                at += (size_t)WideCharToMultiByte(CP_UTF8, 0, name, (int)k, (char *)out + at, (int)(cap - at), NULL, NULL) + 1;
            }
            last[last - was <= 2] = 0;
            size_t n = wcslen(was);
            if (at + n * 3 + 2 > cap) { at += n * 3 + 2; continue; }
            out[at - 1] = '\t';
            at += (size_t)WideCharToMultiByte(CP_UTF8, 0, was, (int)n, (char *)out + at, (int)(cap - at), NULL, NULL);
            out[at++] = '\n';
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    free(name); free(was);
    return at;
}
