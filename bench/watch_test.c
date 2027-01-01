// Blood: watch
// Blood: store
// Blood: shell
// Blood: process far files find zip deflate inflate bin paste
// Tries the history and the rules on copies of this program, in a folder of its own. "busy" and "idle" are the copies.
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RULES = 6, HISTORY = 7 };
void sb_remember(uint32_t which, const uint8_t *s, size_t n);
void sb_watch_on(uint32_t history);
void sb_watch_end(void);
uint32_t sb_watch_ring(void);
uint64_t sb_watch_news(uint8_t *out, size_t cap);
uint64_t sb_history(uint32_t days, uint8_t *out, size_t cap);
void sb_history_forget(const uint8_t *path, size_t n);
uint64_t sb_half_of(uint64_t all);
HWND layer_window(void) { return NULL; }
HWND layer_job(void) { return NULL; }
void layer_job_done(HWND h) { (void)h; }
bool layer_glass(void) { return false; }
bool layer_ours(HWND h) { (void)h; return false; }
void layer_front(HWND h) { (void)h; }
void layer_watch(HANDLE h) { (void)h; }

static uint64_t ft(FILETIME f) { return (uint64_t)f.dwHighDateTime << 32 | f.dwLowDateTime; }
static uint32_t day_of(int ago) { SYSTEMTIME s; FILETIME f; GetLocalTime(&s); SystemTimeToFileTime(&s, &f); uint64_t t = ft(f) - ago * 864000000000ull; f.dwLowDateTime = (DWORD)t; f.dwHighDateTime = (DWORD)(t >> 32); FileTimeToSystemTime(&f, &s); return s.wYear * 10000u + s.wMonth * 100u + s.wDay; }
// The thread that looks is the only one here that gives way to others.
static HANDLE watcher(void) {
    HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0), found = NULL;
    THREADENTRY32 e = { .dwSize = sizeof e };
    for (BOOL more = Thread32First(all, &e); more && !found; more = Thread32Next(all, &e)) {
        HANDLE h = e.th32OwnerProcessID == GetCurrentProcessId() ? OpenThread(THREAD_QUERY_INFORMATION, FALSE, e.th32ThreadID) : NULL;
        if (h && GetThreadPriority(h) == THREAD_PRIORITY_BELOW_NORMAL) found = h; else if (h) CloseHandle(h);
    }
    CloseHandle(all);
    return found;
}
// Milliseconds of the processor. The times that Windows tells of a thread are too coarse for so little.
static double spent(HANDLE thread) {
    static double per_ms;
    ULONG64 n = 0, a = __rdtsc(), b;
    if (!per_ms) { ULONGLONG t = GetTickCount64(); Sleep(200); b = __rdtsc(); per_ms = (double)(b - a) / (double)(GetTickCount64() - t); }
    QueryThreadCycleTime(thread, &n);
    return (double)n / per_ms;
}
static bool efficient(HANDLE h) { PROCESS_POWER_THROTTLING_STATE s = { .Version = 1 }; return GetProcessInformation(h, ProcessPowerThrottling, &s, sizeof s) && s.StateMask & PROCESS_POWER_THROTTLING_EXECUTION_SPEED; }

static wchar_t home[MAX_PATH];
static int checks, bad;
static void check(const char *what, bool ok) { checks++; if (!ok) { bad++; printf("FAIL  %s\n", what); } }
static void file(wchar_t *p, uint32_t which) { swprintf(p, MAX_PATH + 20, L"%ls\\%ls", home, which == HISTORY ? L"history.txt" : L"rules.txt"); }

static DWORD WINAPI burn(void *x) { volatile uint64_t n = 0; (void)x; for (;;) n++; return 0; }
static wchar_t sample[MAX_PATH];
static HANDLE start(const wchar_t *how) {
    wchar_t line[MAX_PATH + 20];
    STARTUPINFOW si = { .cb = sizeof si };
    PROCESS_INFORMATION pi = { 0 };
    swprintf(line, MAX_PATH + 20, L"\"%ls\" %ls", sample, how);
    if (!CreateProcessW(sample, line, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) return NULL;
    CloseHandle(pi.hThread);
    return pi.hProcess;
}
static bool cores(HANDLE h, bool half) { DWORD_PTR own, all; return GetProcessAffinityMask(h, &own, &all) && own == (half ? sb_half_of(all) : all); }
static bool until(HANDLE h, DWORD class, DWORD ms) { for (DWORD t = 0; t < ms; t += 100) { if (GetPriorityClass(h) == class) return true; Sleep(100); } return false; }
static void set_rules(const char *s) { sb_remember(RULES, (const uint8_t *)s, strlen(s)); check("the bell is heard", sb_watch_ring() == 1); }
static char *listed(uint32_t days) { static char b[400000]; b[sb_history(days, (uint8_t *)b, sizeof b - 1)] = 0; return b; }

int wmain(int argc, wchar_t **argv) {
    if (argc > 1 && !wcscmp(argv[1], L"busy")) { CreateThread(NULL, 0, burn, NULL, 0, NULL); CreateThread(NULL, 0, burn, NULL, 0, NULL); }
    if (argc > 1) { Sleep(60000); return 0; }
    wchar_t me[MAX_PATH], p[MAX_PATH + 20];
    GetTempPathW(MAX_PATH, home); wcscat(home, L"bloody-smooth-watch-test"); CreateDirectoryW(home, NULL);
    SetEnvironmentVariableW(L"BLOODY_SMOOTH_HOME", home);
    file(p, HISTORY); DeleteFileW(p); file(p, RULES); DeleteFileW(p);
    GetModuleFileNameW(NULL, me, MAX_PATH);
    swprintf(sample, MAX_PATH, L"%ls\\harbour-sample.exe", home);
    check("the sample is there", CopyFileW(me, sample, FALSE));
    char seed[400], first[] = "p 1 0\tHarbour-Sample.exe\nc 0 0\tharbour-sample.exe\n";
    snprintf(seed, sizeof seed, "%u\t5000\t0\t1\tC:\\old.exe\n%u\t9000\t1048576\t7\tC:\\harbour old.exe\n%u\t1000\t0\t9\tC:\\Harbour OLD.exe\n%u\t70000\t0\t1\tC:\\today.exe\n", day_of(40), day_of(3), day_of(2), day_of(0));
    sb_remember(HISTORY, (const uint8_t *)seed, strlen(seed));
    sb_remember(RULES, (const uint8_t *)first, strlen(first));

    HANDLE a = start(L"idle");
    check("no bar listens yet", sb_watch_ring() == 0);
    sb_watch_on(1);
    check("a rule reaches what runs already", until(a, BELOW_NORMAL_PRIORITY_CLASS, 2000)); check("half of the cores", cores(a, true));
    HANDLE b = start(L"busy");
    check("and what starts later", until(b, BELOW_NORMAL_PRIORITY_CLASS, 6500));
    set_rules("e 0 0\tharbour-sample.exe\n");
    check("efficiency mode", until(a, IDLE_PRIORITY_CLASS, 2000) && efficient(a)); check("all cores again", cores(a, false));
    set_rules("");
    check("without rules it is as before", until(a, NORMAL_PRIORITY_CLASS, 2000) && !efficient(a) && until(b, NORMAL_PRIORITY_CLASS, 500));
    set_rules("l 4 6\tharbour-sample.exe\nt 4 6\tharbour-sample.exe\n");
    Sleep(3000);
    check("not at once", GetPriorityClass(b) == NORMAL_PRIORITY_CLASS);
    check("a busy one gets less after a while", until(b, BELOW_NORMAL_PRIORITY_CLASS, 13000)); check("an idle one does not", GetPriorityClass(a) == NORMAL_PRIORITY_CLASS);
    char said[400] = { 0 }; Sleep(100); sb_watch_news((uint8_t *)said, 399);
    check("both kinds are told once", strstr(said, "l\t") && strstr(said, "t\t") && strstr(said, "harbour-sample.exe\n"));
    Sleep(5500); check("and not again", sb_watch_news((uint8_t *)said, 399) == 0);

    sb_watch_ring(); Sleep(700);
    char *l = listed(1);
    char *mine = strstr(l, "\\harbour-sample.exe\t");
    check("what it used is in the history", mine && strtoull(strchr(strchr(mine, '\t') + 1, '\t') + 1, NULL, 10) > 5000);
    check("today's lines of before are taken along", strstr(l, "C:\\today.exe\ttoday\t70000\t") != NULL); check("one day is one day", !strstr(l, "old.exe"));
    l = listed(7); check("days are added up, whatever the case", strstr(l, "C:\\harbour old.exe\tharbour old\t10000\t1048576\t9\n") != NULL);
    check("what is too old is gone", !strstr(listed(30), "C:\\old.exe"));
    TerminateProcess(b, 0); Sleep(200);
    char path[1000]; WideCharToMultiByte(CP_UTF8, 0, sample, -1, path, 1000, NULL, NULL);
    sb_history_forget((const uint8_t *)path, strlen(path)); check("forgotten at once", !strstr(listed(30), "\\harbour-sample.exe"));
    Sleep(700); sb_watch_ring(); Sleep(700); check("and it stays so", !strstr(listed(30), "\\harbour-sample.exe") && strstr(listed(30), "C:\\today.exe"));
    sb_history_forget((const uint8_t *)"*", 1); Sleep(700); check("all of it can be forgotten", !strstr(listed(30), "today.exe") && !strstr(listed(30), "harbour"));

    HANDLE thread = watcher();
    double t0 = spent(thread);
    for (int i = 0; i < 40; i++) { sb_watch_ring(); Sleep(50); }
    printf("one look takes %.2f ms of the processor\n", (spent(thread) - t0) / 40);
    set_rules("p 0 0\tharbour-sample.exe\n"); check("low again", until(a, IDLE_PRIORITY_CLASS, 2000));
    file(p, HISTORY); check("the file is there", GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES);
    sb_watch_on(0); Sleep(500); check("switched off, the file is gone", GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES);
    sb_watch_end(); check("the end gives everything back", GetPriorityClass(a) == NORMAL_PRIORITY_CLASS);
    TerminateProcess(a, 0); Sleep(300);
    file(p, RULES); DeleteFileW(p); DeleteFileW(sample); RemoveDirectoryW(home);
    printf("%d checks, %d failed\n", checks, bad);
    return bad != 0;
}
