// New versions of the program: asks GitHub for the latest release, loads it next to the program file, and puts it in place.
// Nothing is replaced before size and SHA-256 are those that GitHub names and the new file has started once and told its
// version. The change itself is made by a second copy of the old program, which waits for the bar to end, and which puts
// the old file back when the new bar does not come up.
#include <windows.h>
#include <bcrypt.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

HWND layer_window(void);
bool bar_folder(wchar_t *dir, bool make);
DWORD web_page(const wchar_t *host, const wchar_t *path, char *page, size_t cap, size_t *size);

#define HOME "/jitendrakumar025/bloody-smooth-desktop/releases/download/"
#define LATEST L"/repos/jitendrakumar025/bloody-smooth-desktop/releases/latest"
#define FILE_NAME "bloody-smooth.exe"

enum { MSG_FEED = WM_APP + 13, PAGE = 1 << 20, BIGGEST = 64 << 20, LONG_PATH = MAX_PATH + 40 };
// What came of asking, as in `update.blood`.
enum { NEWEST = 2, READY = 3, NO_ANSWER = 4, WRONG = 5, NO_ROOM = 6, FAILED = 7 };

static volatile LONG asking, answer;
static volatile LONG found;     // the version that was found, as a number
static uint32_t mine;           // the version of this program

// "0.30.1" or "v0.30.1" as 30001: a thousand for each part. 0 when it is something else.
static uint32_t number(const char *s) {
    uint32_t v = 0;
    if (*s == 'v') s++;
    for (int part = 0; part < 3; part++) {
        uint32_t n = 0;
        int k = 0;
        for (; *s >= '0' && *s <= '9' && k < 4; s++, k++) n = n * 10 + (uint32_t)(*s - '0');
        if (!k || n > 999 || (part < 2 && *s++ != '.')) return 0;
        v = v * 1000 + n;
    }
    return *s ? 0 : v;
}

static bool me(wchar_t *path) { DWORD n = GetModuleFileNameW(NULL, path, MAX_PATH); return n && n < MAX_PATH; }

// The sample that a test looks at instead of GitHub. With "github" it is the real release after all.
static const wchar_t *chosen(void) { return _wgetenv(L"BLOODY_SMOOTH_TEST_RELEASE"); }
static const wchar_t *sample(void) { const wchar_t *s = chosen(); return s && wcscmp(s, L"github") ? s : NULL; }

// ---- The version that did not start ----

static bool skip_file(wchar_t *path) { wchar_t dir[LONG_PATH]; return bar_folder(dir, true) && swprintf(path, LONG_PATH, L"%ls\\update.txt", dir) > 0; }

static uint32_t skipped(void) {
    wchar_t path[LONG_PATH];
    char s[20] = "";
    DWORD n = 0;
    HANDLE f = skip_file(path) ? CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL) : INVALID_HANDLE_VALUE;
    if (f == INVALID_HANDLE_VALUE) return 0;
    if (!ReadFile(f, s, 19, &n, NULL)) n = 0;
    s[n] = 0;
    CloseHandle(f);
    return (uint32_t)strtoul(s, NULL, 10);
}

static void skip(uint32_t version) {
    wchar_t path[LONG_PATH];
    char s[20];
    DWORD k;
    int n = snprintf(s, 20, "%u", version);
    HANDLE f = skip_file(path) ? CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL) : INVALID_HANDLE_VALUE;
    if (f == INVALID_HANDLE_VALUE) return;
    WriteFile(f, s, (DWORD)n, &k, NULL);
    CloseHandle(f);
}

// ---- Reading what GitHub says ----

// The place after "name": from here on. A quotation mark inside a text has a backslash before it, so texts are never taken for names.
static const char *after(const char *p, const char *name) {
    char mark[40];
    snprintf(mark, sizeof mark, "\"%s\"", name);
    while (p && (p = strstr(p, mark))) {
        p += strlen(mark);
        const char *q = p + strspn(p, " \t\r\n");
        if (*q == ':') return q + 1 + strspn(q + 1, " \t\r\n");
    }
    return NULL;
}

static bool text(const char *p, char *out, size_t cap) {
    size_t n = 0;
    if (!p || *p++ != '"') return false;
    for (; *p && *p != '"' && *p != '\\' && n + 1 < cap; p++) out[n++] = *p;
    out[n] = 0;
    return *p == '"';
}

typedef struct { uint32_t version; size_t size; uint8_t sum[32]; char url[300]; } Release;

// Whether the release has a program at all. One may be published before its file is there, or without it.
static bool has_file(const char *page) {
    char s[300];
    const char *a = after(page, "assets");
    while ((a = after(a, "name"))) if (text(a, s, sizeof s) && !strcmp(s, FILE_NAME)) return true;
    return false;
}

// Takes the program out of the release. False when something of it is missing or not as it should be.
static bool read_release(const char *page, Release *r) {
    char s[300];
    if (!text(after(page, "tag_name"), s, sizeof s) || !(r->version = number(s))) return false;
    const char *a = after(page, "assets");
    for (; (a = after(a, "name")); ) if (text(a, s, sizeof s) && !strcmp(s, FILE_NAME)) break;
    if (!a) return false;
    // What follows belongs to this file up to the name of the next one.
    const char *end = after(a, "name"), *size = after(a, "size"), *sum = after(a, "digest"), *url = after(a, "browser_download_url");
    if (!size || !sum || !url || (end && (size > end || sum > end || url > end))) return false;
    r->size = strtoul(size, NULL, 10);
    if (r->size < 1024 || r->size > BIGGEST || !text(sum, s, sizeof s) || strncmp(s, "sha256:", 7) || strlen(s) != 71) return false;
    for (int i = 0; i < 32; i++) {
        unsigned v;
        if (!strchr("0123456789abcdefABCDEF", s[7 + i * 2]) || !strchr("0123456789abcdefABCDEF", s[8 + i * 2]) || sscanf(s + 7 + i * 2, "%2x", &v) != 1) return false;
        r->sum[i] = (uint8_t)v;
    }
    // Only a file of this one repository is loaded, whatever the answer says.
    return text(url, r->url, sizeof r->url) && !strncmp(r->url, "https://github.com" HOME, 18 + sizeof HOME - 1) && !strstr(r->url, "..");
}

static bool right(const uint8_t *b, size_t n, const uint8_t *sum) {
    uint8_t is[32];
    HMODULE m = LoadLibraryExW(L"bcrypt.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    typeof(&BCryptHash) hash = m ? (typeof(&BCryptHash))(void *)GetProcAddress(m, "BCryptHash") : NULL;
    return hash && !hash(BCRYPT_SHA256_ALG_HANDLE, NULL, 0, (PUCHAR)b, (ULONG)n, is, 32) && !memcmp(is, sum, 32);
}

// ---- Loading it ----

static DWORD from_disk(const wchar_t *path, char *out, size_t cap, size_t *size) {
    DWORD n = 0;
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    bool ok = ReadFile(f, out, (DWORD)(cap - 1), &n, NULL);
    CloseHandle(f);
    *size = n;
    return ok ? 200 : 0;
}

// Lets the new file start and say its version, which it does with the number it ends with.
static bool says(const wchar_t *file, uint32_t version) {
    wchar_t line[LONG_PATH + 20];
    STARTUPINFOW si = { .cb = sizeof si };
    PROCESS_INFORMATION pi;
    DWORD code = 0;
    swprintf(line, LONG_PATH + 20, L"\"%ls\" --version", file);
    UINT was = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    bool ok = CreateProcessW(file, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    SetErrorMode(was);
    if (!ok) return false;
    if (WaitForSingleObject(pi.hProcess, 20000)) TerminateProcess(pi.hProcess, 0);
    else GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return code == version;
}

static LONG get(void) {
    static uint32_t ready;      // this one waits next to the program already
    wchar_t path[MAX_PATH], fresh[LONG_PATH], url[300], near_it[MAX_PATH];
    LONG is = NO_ANSWER;
    size_t n = 0;
    Release r = { 0 };
    char *page = malloc(PAGE), *file = NULL;
    if (!page || !me(path)) { free(page); return NO_ANSWER; }
    DWORD code = sample() ? from_disk(sample(), page, PAGE, &n) : web_page(L"api.github.com", LATEST, page, PAGE, &n);
    page[n] = 0;
    // Without a release there is nothing newer.
    if (code == 404) is = NEWEST;
    else if (code == 200) {
        char tag[40];
        uint32_t there = text(after(page, "tag_name"), tag, sizeof tag) ? number(tag) : 0;
        // Without a file there is nothing to install, so this one is still the newest.
        if (there && (there <= mine || !has_file(page))) is = NEWEST;
        else if (there && there == skipped()) { found = (LONG)there; is = FAILED; }
        else if (!read_release(page, &r)) is = WRONG;
        else {
            found = (LONG)r.version;
            swprintf(fresh, LONG_PATH, L"%ls.new", path);
            if (ready == r.version && GetFileAttributesW(fresh) != INVALID_FILE_ATTRIBUTES) is = READY;
            else if ((file = malloc(r.size + 2))) {
                n = 0;
                if (sample()) {
                    wcscpy_s(near_it, MAX_PATH, sample());
                    PathRemoveFileSpecW(near_it);
                    PathAppendW(near_it, TEXT(FILE_NAME));
                    code = from_disk(near_it, file, r.size + 2, &n);
                } else {
                    MultiByteToWideChar(CP_UTF8, 0, r.url + 18, -1, url, 300);
                    code = web_page(L"github.com", url, file, r.size + 2, &n);
                }
                if (code != 200) is = NO_ANSWER;
                else if (n != r.size || !right((uint8_t *)file, n, r.sum)) is = WRONG;
                else {
                    DWORD k = 0;
                    HANDLE f = CreateFileW(fresh, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
                    bool ok = f != INVALID_HANDLE_VALUE && WriteFile(f, file, (DWORD)n, &k, NULL) && k == n && FlushFileBuffers(f);
                    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
                    is = !ok ? NO_ROOM : says(fresh, r.version) ? READY : WRONG;
                    if (is == READY) ready = r.version; else DeleteFileW(fresh);
                }
            }
        }
    }
    free(file); free(page);
    return is;
}

static DWORD WINAPI ask(void *arg) {
    (void)arg;
    answer = get();
    InterlockedExchange(&asking, 0);
    PostMessageW(layer_window(), MSG_FEED, 0, 0);
    return 0;
}

// Looks for a new version than this one, on a thread. Returns 0 when that is not possible now. In a test, which has a folder
// of its own, only a sample is looked at, so that no test ever changes itself.
uint32_t sb_update_ask(const uint8_t *version, size_t n) {
    char s[20] = "";
    if (n >= sizeof s || (!chosen() && GetEnvironmentVariableW(L"BLOODY_SMOOTH_HOME", NULL, 0))) return 0;
    memcpy(s, version, n);
    if (!(mine = number(s)) || InterlockedExchange(&asking, 1)) return 0;
    HANDLE h = CreateThread(NULL, 0, ask, NULL, 0, NULL);
    if (h) { CloseHandle(h); return 1; }
    InterlockedExchange(&asking, 0);
    return 0;
}

// What came of it, once, and the version it is about.
uint32_t sb_update_news(uint32_t *version) {
    *version = (uint32_t)found;
    return (uint32_t)InterlockedExchange(&answer, 0);
}

// Whether nobody would notice a change now: two minutes without a key or the mouse, and nothing over the whole screen.
uint32_t sb_update_quiet(void) {
    LASTINPUTINFO in = { .cbSize = sizeof in };
    QUERY_USER_NOTIFICATION_STATE now;
    const wchar_t *t = _wgetenv(L"BLOODY_SMOOTH_TEST_IDLE");
    if (!GetLastInputInfo(&in) || GetTickCount() - in.dwTime < (t ? (DWORD)_wtoi(t) : 120) * 1000) return 0;
    return SUCCEEDED(SHQueryUserNotificationState(&now)) && (now == QUNS_ACCEPTS_NOTIFICATIONS || now == QUNS_QUIET_TIME || now == QUNS_NOT_PRESENT);
}

// ---- Putting it in place ----

// For trying the program beside the taskbar: settings of its own, and at first no keys, so that nothing of Windows or of
// the installed one is touched. With a folder of its own the program also leaves updates and tray icons alone.
void sb_try(void) {
    wchar_t dir[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH);
    if (!n || n > MAX_PATH - 40) return;
    wcscat(dir, L"\\Bloody Smooth");
    CreateDirectoryW(dir, NULL);
    wcscat(dir, L"\\try");
    CreateDirectoryW(dir, NULL);
    SetEnvironmentVariableW(L"BLOODY_SMOOTH_HOME", dir);
    wcscat(dir, L"\\settings.txt");
    static const char first[] = "win_key=0\nalt_tab=0\nalt_space=0\nwin_v=0\nvolume_keys=0\nwin_e=0\nown_tasks=0\n";
    HANDLE f = CreateFileW(dir, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD put;
    WriteFile(f, first, sizeof first - 1, &put, NULL);
    CloseHandle(f);
}

// Asks the bar that runs to end, as Quit in the settings does, and waits for that.
void sb_quit(void) {
    HWND bar = FindWindowW(L"BloodySmooth", L"Bloody Smooth bar");
    if (!bar) return;
    PostMessageW(bar, WM_CLOSE, 0, 0);
    for (int i = 0; i < 100 && IsWindow(bar); i++) Sleep(50);
}

// Ends the program with its version as a number. A file that was just loaded is asked this way.
void sb_update_say(const uint8_t *version, size_t n) {
    char s[20] = "";
    if (n < sizeof s) memcpy(s, version, n);
    ExitProcess(number(s));
}

// Starts the copy that makes the change. After that this program has to end.
uint32_t sb_update_take(void) {
    wchar_t path[MAX_PATH], line[LONG_PATH + 60];
    STARTUPINFOW si = { .cb = sizeof si };
    PROCESS_INFORMATION pi;
    if (!me(path)) return 0;
    swprintf(line, LONG_PATH + 60, L"\"%ls\" --swap %lu %lu", path, GetCurrentProcessId(), (unsigned long)found);
    if (!CreateProcessW(path, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return 0;
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return 1;
}

// A program that checks files for viruses may hold them for a moment.
static bool move_it(const wchar_t *from, const wchar_t *to) {
    for (int i = 0; i < 50; i++) { if (MoveFileExW(from, to, 0)) return true; Sleep(100); }
    return false;
}

static bool start(const wchar_t *file, HANDLE *proc) {
    wchar_t line[LONG_PATH];
    STARTUPINFOW si = { .cb = sizeof si };
    PROCESS_INFORMATION pi;
    swprintf(line, LONG_PATH, L"\"%ls\"", file);
    if (!CreateProcessW(file, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return false;
    CloseHandle(pi.hThread);
    if (proc) *proc = pi.hProcess; else CloseHandle(pi.hProcess);
    return true;
}

// "PID VERSION": waits for the bar to end, changes the files, and starts the new one.
void sb_update_swap(const uint8_t *s, size_t n) {
    wchar_t path[MAX_PATH], fresh[LONG_PATH], old[LONG_PATH], name[60];
    char t[40] = "";
    unsigned long pid = 0, version = 0;
    if (n >= sizeof t || !me(path)) return;
    memcpy(t, s, n);
    if (sscanf(t, "%lu %lu", &pid, &version) != 2) return;
    HANDLE bar = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (bar) { WaitForSingleObject(bar, INFINITE); CloseHandle(bar); }
    swprintf(fresh, LONG_PATH, L"%ls.new", path);
    // A folder window may still run from the file that was put aside the last time.
    for (int i = 1; ; i++) {
        swprintf(old, LONG_PATH, L"%ls.old%d", path, i);
        if (DeleteFileW(old) || GetLastError() == ERROR_FILE_NOT_FOUND || i == 9) break;
    }
    if (GetFileAttributesW(fresh) == INVALID_FILE_ATTRIBUTES || !move_it(path, old)) { start(path, NULL); return; }
    if (!move_it(fresh, path)) { move_it(old, path); start(path, NULL); return; }
    swprintf(name, 60, L"Local\\Bloody Smooth up %lu", GetCurrentProcessId());
    HANDLE up = CreateEventW(NULL, TRUE, FALSE, name), proc = NULL;
    SetEnvironmentVariableW(L"BLOODY_SMOOTH_UP", name);
    bool ok = start(path, &proc);
    SetEnvironmentVariableW(L"BLOODY_SMOOTH_UP", NULL);
    // It has to tell that its bar is there, and then still be running a moment later.
    HANDLE both[] = { up, proc };
    ok = ok && up && WaitForMultipleObjects(2, both, FALSE, 20000) == WAIT_OBJECT_0 && WaitForSingleObject(proc, 4000) == WAIT_TIMEOUT;
    if (!ok) {
        if (proc) { TerminateProcess(proc, 1); WaitForSingleObject(proc, 5000); }
        skip((uint32_t)version);
        for (int i = 0; i < 50 && !DeleteFileW(path) && GetLastError() != ERROR_FILE_NOT_FOUND; i++) Sleep(100);
        if (move_it(old, path)) start(path, NULL);
    }
    if (proc) CloseHandle(proc);
    if (up) CloseHandle(up);
}

// The bar is there. Returns 1 when it is the first start of a new version.
uint32_t sb_update_up(void) {
    wchar_t name[60];
    DWORD n = GetEnvironmentVariableW(L"BLOODY_SMOOTH_UP", name, 60);
    if (!n || n >= 60) return 0;
    // Programs that are started from the bar need not know.
    SetEnvironmentVariableW(L"BLOODY_SMOOTH_UP", NULL);
    HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, name);
    if (e) { SetEvent(e); CloseHandle(e); }
    return e != NULL;
}

// Deletes the files of earlier versions, unless one still runs.
void sb_update_tidy(void) {
    wchar_t path[MAX_PATH], old[LONG_PATH];
    if (!me(path)) return;
    for (int i = 1; i < 10; i++) { swprintf(old, LONG_PATH, L"%ls.old%d", path, i); DeleteFileW(old); }
}
