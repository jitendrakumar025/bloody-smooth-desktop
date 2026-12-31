// What `watch.blood` needs from Windows: all processes at once, what may be changed of one, the thread that looks at them now and
// then, and the bell by which the task manager, which is another process, tells of new rules.
#include "process.h"
#include <psapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

bool bar_folder(wchar_t *dir, bool make);
void sb_watch_work(void);

enum { RANG = 1, KEEPS = 2, FORGETS = 4, ENDS = 8 };        // as in watch.blood
static HANDLE bell, thread;
static volatile LONG keeping, forgets, ends;
static SRWLOCK lock = SRWLOCK_INIT;
static char news[2000];
static size_t news_size;

static uint64_t ft(FILETIME f) { return ((uint64_t)f.dwHighDateTime << 32) | f.dwLowDateTime; }

// Each folder with settings has its own bell and its own lock, so that tests stay out of the way.
static void named(wchar_t *out, const wchar_t *what) {
    wchar_t dir[MAX_PATH + 20] = { 0 };
    uint32_t h = 2166136261u;
    bar_folder(dir, true);
    for (wchar_t *c = dir; *c; c++) h = (h ^ (uint32_t)towlower(*c)) * 16777619u;
    swprintf(out, 80, L"Local\\Bloody Smooth %ls %08x", what, h);
}

uint64_t sb_watch_hold(void) {
    wchar_t name[80];
    named(name, L"history");
    HANDLE m = CreateMutexW(NULL, FALSE, name);
    if (m) WaitForSingleObject(m, 2000);
    return (uint64_t)(uintptr_t)m;
}
void sb_watch_release(uint64_t h) { HANDLE m = (HANDLE)(uintptr_t)h; if (m) { ReleaseMutex(m); CloseHandle(m); } }

void sb_watch_forget_file(void) { wchar_t path[MAX_PATH + 40]; if (bar_folder(path, false)) { wcscat(path, L"\\history.txt"); DeleteFileW(path); } }

// Rings the bell of the bar. Returns 0 when no bar listens.
uint32_t sb_watch_ring(void) {
    wchar_t name[80];
    named(name, L"watch");
    HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, name);
    if (!e) return 0;
    SetEvent(e);
    CloseHandle(e);
    return 1;
}

uint32_t sb_watch_wait(uint32_t ms) {
    uint32_t rang = WaitForSingleObject(bell, ms) == WAIT_OBJECT_0 ? RANG : 0;
    return rang | (keeping ? KEEPS : 0) | (InterlockedExchange(&forgets, 0) ? FORGETS : 0) | (ends ? ENDS : 0);
}

// ---- Processes ----

// For each its number, the bytes of its name, when it began, the time it had, the bytes it read and wrote, its memory, and its name.
uint64_t sb_watch_processes(uint8_t *out, size_t cap) {
    static Ask ask;                 // only the one thread comes here
    static ULONG room = 512 * 1024;
    uint8_t *all = NULL;
    ULONG n = 0;
    LONG got;
    size_t at = 0;
    if (!ask) ask = ask_all();
    do { free(all); if (n) room = n + 65536; all = malloc(room); if (!all) return 0; } while ((got = ask(5, all, room, &n)) == (LONG)0xC0000004);
    for (Process *p = (Process *)all; got >= 0; p = (Process *)((uint8_t *)p + p->next)) {
        char name[800];
        int k = p->name.bytes ? WideCharToMultiByte(CP_UTF8, 0, p->name.text, p->name.bytes / 2, name, 800, NULL, NULL) : 0;
        struct { uint32_t pid, name; uint64_t created, busy, bytes, memory; } one = {
            (uint32_t)(uintptr_t)p->pid, (uint32_t)k, (uint64_t)p->created.QuadPart, (uint64_t)(p->user.QuadPart + p->kernel.QuadPart),
            (uint64_t)(p->read_bytes.QuadPart + p->written_bytes.QuadPart), (uint64_t)p->private_set.QuadPart };
        if (at + sizeof one + (size_t)k <= cap) { memcpy(out + at, &one, sizeof one); memcpy(out + at + sizeof one, name, (size_t)k); }
        at += sizeof one + (size_t)k;
        if (!p->next) break;
    }
    free(all);
    return at;
}

uint64_t sb_watch_total(void) { FILETIME i, k, u; return GetSystemTimes(&i, &k, &u) ? ft(k) + ft(u) : 0; }

uint64_t sb_watch_path(uint32_t pid, uint8_t *out, size_t cap) {
    wchar_t path[1024];
    DWORD len = 1024;
    int k = 0;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (h && QueryFullProcessImageNameW(h, 0, path, &len)) k = WideCharToMultiByte(CP_UTF8, 0, path, (int)len, (char *)out, (int)cap, NULL, NULL);
    if (h) CloseHandle(h);
    return (uint64_t)max(k, 0);
}

bool process_efficient(HANDLE h, int set) {
    PROCESS_POWER_THROTTLING_STATE s = { .Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION };
    if (set < 0) return GetProcessInformation(h, ProcessPowerThrottling, &s, sizeof s) && s.StateMask & PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
    // Without it in both masks Windows decides by itself again.
    if (set) s.ControlMask = s.StateMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
    return SetProcessInformation(h, ProcessPowerThrottling, &s, sizeof s);
}

// Numbers of processes are used again, so it has to have begun at the same time. Those that Windows needs are left alone.
static HANDLE open_it(uint32_t pid, uint64_t created) {
    HANDLE h = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    FILETIME c, e, k, u;
    BOOL needed = FALSE;
    if (h && (!GetProcessTimes(h, &c, &e, &k, &u) || ft(c) != created || (IsProcessCritical(h, &needed) && needed))) { CloseHandle(h); return NULL; }
    return h;
}
#define WITH(what) HANDLE h = open_it(pid, created); if (!h) return 0; uint32_t r = (what); CloseHandle(h); return r
uint32_t sb_watch_class(uint32_t pid, uint64_t created) { WITH(GetPriorityClass(h)); }
uint32_t sb_watch_set_class(uint32_t pid, uint64_t created, uint32_t to) { WITH(SetPriorityClass(h, to) != 0); }
uint32_t sb_watch_efficient(uint32_t pid, uint64_t created, uint32_t on) { WITH(process_efficient(h, on != 0)); }
uint32_t sb_watch_cores(uint32_t pid, uint64_t created, uint64_t *out, size_t n) { DWORD_PTR own = 0, all = 0; WITH(n > 1 && GetProcessAffinityMask(h, &own, &all) && (out[0] = own, out[1] = all, true)); }
uint32_t sb_watch_set_cores(uint32_t pid, uint64_t created, uint64_t to) { WITH(SetProcessAffinityMask(h, (DWORD_PTR)to) != 0); }

// ---- The thread, and what the bar asks of it ----

static DWORD WINAPI watch(void *unused) {
    (void)unused;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    sb_watch_work();
    return 0;
}

// The bar begins to look, or hears whether the history is kept. Without it, what was kept is deleted.
void sb_watch_on(uint32_t history) {
    bool first = !bell, was = keeping != 0;
    if (first) { wchar_t name[80]; named(name, L"watch"); bell = CreateEventW(NULL, FALSE, FALSE, name); }
    if (!bell || (!first && was == (history != 0))) return;
    keeping = history != 0;
    if (!history) forgets = 1;
    if (first) thread = CreateThread(NULL, 0, watch, NULL, 0, NULL); else SetEvent(bell);
}

// The bar ends, and waits until the last minutes are written down and every program has back what it had before its rules.
void sb_watch_end(void) {
    if (!thread) return;
    ends = 1;
    SetEvent(bell);
    WaitForSingleObject(thread, 3000);
    CloseHandle(thread);
    thread = NULL;
}

void sb_watch_tell(const uint8_t *line, size_t n) {
    AcquireSRWLockExclusive(&lock);
    if (news_size + n <= sizeof news) { memcpy(news + news_size, line, n); news_size += n; }
    ReleaseSRWLockExclusive(&lock);
}
// What rules had to say since the last time: lines of l (made lower) or t (only told), percent and program.
uint64_t sb_watch_news(uint8_t *out, size_t cap) {
    if (!news_size) return 0;
    AcquireSRWLockExclusive(&lock);
    size_t n = min(news_size, cap);
    memcpy(out, news, n);
    news_size = 0;
    ReleaseSRWLockExclusive(&lock);
    return n;
}
