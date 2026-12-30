// What each program used over the days, and the rules that a program keeps after a restart. The bar looks at all processes
// now and then on a thread of its own. The task manager is another process: it reads and writes the two files, history.txt
// and rules.txt, and rings a bell after that.
#include "process.h"
#include <psapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

bool bar_folder(wchar_t *dir, bool make);
void program_name(const wchar_t *path, wchar_t *out, int cap);
uint64_t sb_recall(uint32_t which, uint8_t *out, size_t cap);
void sb_remember(uint32_t which, const uint8_t *s, size_t n);
enum { RULES = 6, HISTORY = 7, DAYS = 30, APPS = 3000 };

static uint64_t ft(FILETIME f) { return ((uint64_t)f.dwHighDateTime << 32) | f.dwLowDateTime; }

// Each folder with settings has its own bell and its own lock, so that tests stay out of the way.
static void named(wchar_t *out, const wchar_t *what) {
    wchar_t dir[MAX_PATH + 20] = { 0 };
    uint32_t h = 2166136261u;
    bar_folder(dir, true);
    for (wchar_t *c = dir; *c; c++) h = (h ^ (uint32_t)towlower(*c)) * 16777619u;
    swprintf(out, 80, L"Local\\Bloody Smooth %ls %08x", what, h);
}

// Both processes write the history, so each does it alone.
static HANDLE alone(void) {
    wchar_t name[80];
    named(name, L"history");
    HANDLE m = CreateMutexW(NULL, FALSE, name);
    if (m) WaitForSingleObject(m, 2000);
    return m;
}
static void done(HANDLE m) { if (m) { ReleaseMutex(m); CloseHandle(m); } }

static char *whole(uint32_t which) {
    for (size_t room = 65536;; room *= 2) {
        char *s = malloc(room + 1);
        if (!s) return NULL;
        size_t n = sb_recall(which, (uint8_t *)s, room);
        if (n < room || room > 32u << 20) { s[n] = 0; return s; }
        free(s);
    }
}

static uint32_t day_of(int ago) {
    FILETIME f, l;
    SYSTEMTIME t;
    GetSystemTimeAsFileTime(&f);
    FileTimeToLocalFileTime(&f, &l);
    uint64_t v = ft(l) - (uint64_t)ago * 864000000000ull;
    l.dwLowDateTime = (DWORD)v; l.dwHighDateTime = (DWORD)(v >> 32);
    FileTimeToSystemTime(&l, &t);
    return t.wYear * 10000u + t.wMonth * 100u + t.wDay;
}

// ---- The history file ----

// "day milliseconds bytes most path", with tabs. Day 0 is an order to forget the path, or with * everything, that came before it.
typedef struct { uint32_t day; uint64_t cpu, disk, most; char *path; } Line;

static Line *lines_of(char *text, int *count) {
    int n = 0, room = 0;
    Line *v = NULL;
    for (char *p = text, *e; *p; p = e) {
        e = strchr(p, '\n');
        if (!e) break; // a line without an end is not whole
        *e++ = 0;
        Line l = { .day = strtoul(p, &p, 10) };
        l.cpu = strtoull(p, &p, 10); l.disk = strtoull(p, &p, 10); l.most = strtoull(p, &p, 10);
        if (*p != '\t' || !p[1]) continue;
        l.path = p + 1;
        if (!l.day) {
            int k = 0;
            for (int i = 0; i < n; i++) if (!v[i].day || (strcmp(l.path, "*") && _stricmp(v[i].path, l.path))) v[k++] = v[i];
            n = k;
        }
        if (n == room) { room = room ? room * 2 : 256; Line *made = realloc(v, (size_t)room * sizeof *v); if (!made) break; v = made; }
        v[n++] = l;
    }
    *count = n;
    return v;
}

typedef struct { char *s; size_t n, room; } Text;
static void add(Text *t, const char *how, ...) {
    char u[3400];
    va_list v;
    va_start(v, how);
    int n = _vsnprintf_s(u, sizeof u, _TRUNCATE, how, v);
    va_end(v);
    if (n < 0) return;
    if (t->n + (size_t)n + 1 > t->room) { size_t room = t->room * 2 + (size_t)n + 1024; char *s = realloc(t->s, room); if (!s) return; t->s = s; t->room = room; }
    memcpy(t->s + t->n, u, (size_t)n);
    t->n += (size_t)n;
}

// ---- What the bar keeps in mind ----

typedef struct { char *path; uint64_t cpu, disk, most, now; } App;
static App *apps;
static int app_count, app_room;

enum { PRIORITY = 'p', EFFICIENT = 'e', CORES = 'c', LOWER = 'l', TELL = 't' };
typedef struct { char kind; uint32_t a, b; wchar_t exe[120]; } Rule;
static Rule *rules;
static int rule_count;
static uint32_t version = 1;     // goes up when the rules change

typedef struct {
    uint32_t pid;
    uint64_t created, busy, bytes;
    int app;
    bool seen, told;
    uint32_t judged;             // the version of the rules it was measured by
    uint8_t changed;             // 1 priority, 2 efficiency mode, 4 cores
    DWORD was_class;
    DWORD_PTR was_cores;
    ULONGLONG high;              // since when it is over the limit
    wchar_t exe[120];
} Seen;
static Seen *seen;
static int seen_count, seen_room;

static SRWLOCK lock = SRWLOCK_INIT;
static HANDLE bell;
static bool keeping;
static uint32_t today;
static char news[2000];

static int app_of(const char *path) {
    for (int i = 0; i < app_count; i++) if (!_stricmp(apps[i].path, path)) return i;
    if (app_count == APPS) return -1;
    if (app_count == app_room) { int room = app_room ? app_room * 2 : 128; App *made = realloc(apps, (size_t)room * sizeof *apps); if (!made) return -1; apps = made; app_room = room; }
    char *own = _strdup(path);
    if (!own) return -1;
    apps[app_count] = (App){ .path = own };
    return app_count++;
}

// Writes down what was used today, after what the file has of the days before. With `first`, today's lines are taken in.
static void save(bool first) {
    if (!keeping) return;
    HANDLE m = alone();
    char *text = whole(HISTORY);
    int n = 0;
    Line *v = text ? lines_of(text, &n) : NULL;
    uint32_t oldest = day_of(DAYS - 1);
    Text t = { 0 };
    for (int i = 0; i < n; i++) {
        if (!v[i].day) { for (int k = 0; k < app_count; k++) if (!strcmp(v[i].path, "*") || !_stricmp(v[i].path, apps[k].path)) apps[k].cpu = apps[k].disk = apps[k].most = 0; }
        else if (v[i].day == today) { int k = first ? app_of(v[i].path) : -1; if (k >= 0) { apps[k].cpu += v[i].cpu * 10000; apps[k].disk += v[i].disk; apps[k].most = max(apps[k].most, v[i].most); } }
        else if (v[i].day >= oldest) add(&t, "%u\t%llu\t%llu\t%llu\t%s\n", v[i].day, v[i].cpu, v[i].disk, v[i].most, v[i].path);
    }
    // What did next to nothing is left out.
    for (int i = 0; i < app_count; i++) if (apps[i].cpu >= 500000 || apps[i].disk >= 1048576) add(&t, "%u\t%llu\t%llu\t%llu\t%s\n", today, apps[i].cpu / 10000, apps[i].disk, apps[i].most, apps[i].path);
    if (t.n || n) sb_remember(HISTORY, (const uint8_t *)t.s, t.n);
    free(t.s); free(v); free(text);
    done(m);
}

static void read_rules(void) {
    static char *before;
    char *text = whole(RULES);
    if (text && before && !strcmp(text, before)) { free(text); return; }
    free(before);
    before = text ? _strdup(text) : NULL;
    rule_count = 0;
    for (char *p = text; p && *p;) {
        char *e = strchr(p, '\n');
        if (e) *e = 0;
        Rule r = { .kind = *p };
        char *s = p + (*p != 0);
        r.a = strtoul(s, &s, 10); r.b = strtoul(s, &s, 10);
        if (strchr("peclt", r.kind) && r.kind && *s == '\t' && MultiByteToWideChar(CP_UTF8, 0, s + 1, -1, r.exe, 120) > 1) {
            Rule *made = realloc(rules, (size_t)(rule_count + 1) * sizeof *rules);
            if (made) { rules = made; rules[rule_count++] = r; }
        }
        if (!e) break;
        p = e + 1;
    }
    free(text);
    version++;
}

// ---- Rules ----

static const DWORD classes[] = { IDLE_PRIORITY_CLASS, BELOW_NORMAL_PRIORITY_CLASS, NORMAL_PRIORITY_CLASS, ABOVE_NORMAL_PRIORITY_CLASS, HIGH_PRIORITY_CLASS };

bool process_efficient(HANDLE h, int set) {
    PROCESS_POWER_THROTTLING_STATE s = { .Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION };
    if (set < 0) return GetProcessInformation(h, ProcessPowerThrottling, &s, sizeof s) && s.StateMask & PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
    // Without it in both masks Windows decides by itself again.
    if (set) s.ControlMask = s.StateMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
    return SetProcessInformation(h, ProcessPowerThrottling, &s, sizeof s);
}

// The first half of the cores that a program may use.
DWORD_PTR half_of(DWORD_PTR all) {
    int n = 0, k = 0;
    DWORD_PTR half = 0;
    for (int i = 0; i < 64; i++) n += (int)(all >> i & 1);
    for (int i = 0; i < 64 && k < n / 2; i++) if (all >> i & 1) { half |= (DWORD_PTR)1 << i; k++; }
    return half ? half : all;
}

static HANDLE open_seen(Seen *s) {
    HANDLE h = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, s->pid);
    FILETIME c, e, k, u;
    BOOL needed = FALSE;
    if (h && (!GetProcessTimes(h, &c, &e, &k, &u) || ft(c) != s->created || (IsProcessCritical(h, &needed) && needed))) { CloseHandle(h); return NULL; }
    return h;
}

static void set_class(Seen *s, HANDLE h, DWORD to) {
    DWORD was = GetPriorityClass(h);
    if (SetPriorityClass(h, to) && !(s->changed & 1)) { s->was_class = was; s->changed |= 1; }
}

// Gives a process back what it had before the rules.
static void give_back(Seen *s) {
    if (!s->changed) return;
    HANDLE h = open_seen(s);
    if (h) {
        if (s->changed & 2) process_efficient(h, 0);
        if (s->changed & 1 && s->was_class) SetPriorityClass(h, s->was_class);
        if (s->changed & 4) SetProcessAffinityMask(h, s->was_cores);
        CloseHandle(h);
    }
    s->changed = 0;
}

static void obey(Seen *s) {
    s->judged = version;
    s->high = 0; s->told = false;
    give_back(s);
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < rule_count; i++) {
        Rule *r = &rules[i];
        // The priority comes after the efficiency mode, which has one of its own.
        if (_wcsicmp(r->exe, s->exe) || r->kind == LOWER || r->kind == TELL || (r->kind == PRIORITY) != pass) continue;
        HANDLE h = open_seen(s);
        if (!h) return;
        if (r->kind == PRIORITY && r->a < 5) set_class(s, h, classes[r->a]);
        if (r->kind == EFFICIENT) { if (process_efficient(h, 1)) s->changed |= 2; set_class(s, h, IDLE_PRIORITY_CLASS); }
        if (r->kind == CORES) { DWORD_PTR own, all; if (GetProcessAffinityMask(h, &own, &all) && own && SetProcessAffinityMask(h, half_of(all)) && !(s->changed & 4)) { s->was_cores = own; s->changed |= 4; } }
        CloseHandle(h);
    }
}

// Whether a process is over the limit of a rule for long enough. `load` is in tenths of a percent of the whole processor.
static void measure(Seen *s, uint32_t load, ULONGLONG now) {
    uint32_t over = 0;
    for (int i = 0; i < rule_count; i++) {
        Rule *r = &rules[i];
        if ((r->kind != LOWER && r->kind != TELL) || _wcsicmp(r->exe, s->exe) || load <= r->a * 10) continue;
        over++;
        if (!s->high) s->high = now;
        if (now - s->high < r->b * 1000ull || s->told) continue;
        char exe[400];
        WideCharToMultiByte(CP_UTF8, 0, s->exe, -1, exe, 400, NULL, NULL);
        if (r->kind == LOWER) {
            HANDLE h = open_seen(s);
            if (!h) continue;
            DWORD was = GetPriorityClass(h);
            // Only down: what is low already stays there.
            bool less = was != IDLE_PRIORITY_CLASS && was != BELOW_NORMAL_PRIORITY_CLASS;
            if (less) set_class(s, h, BELOW_NORMAL_PRIORITY_CLASS);
            CloseHandle(h);
            if (!less) continue;
        }
        size_t n = strlen(news);
        _snprintf_s(news + n, sizeof news - n, _TRUNCATE, "%c\t%u\t%s\n", r->kind, load / 10, exe);
    }
    // Both kinds may be there for one program, so it counts as told after all of them had a look.
    if (!over) { s->high = 0; s->told = false; }
    else for (int i = 0; i < rule_count; i++) if ((rules[i].kind == LOWER || rules[i].kind == TELL) && !_wcsicmp(rules[i].exe, s->exe) && s->high && now - s->high >= rules[i].b * 1000ull) s->told = true;
}

// ---- One look ----

static Seen *seen_of(uint32_t pid, uint64_t created, int hint) {
    // The order hardly changes from one look to the next.
    if (hint < seen_count && seen[hint].pid == pid && seen[hint].created == created) return &seen[hint];
    for (int i = 0; i < seen_count; i++) if (seen[i].pid == pid && seen[i].created == created) return &seen[i];
    if (seen_count == seen_room) { int room = seen_room ? seen_room * 2 : 256; Seen *made = realloc(seen, (size_t)room * sizeof *seen); if (!made) return NULL; seen = made; seen_room = room; }
    seen[seen_count] = (Seen){ .pid = pid, .created = created, .app = -2 };
    return &seen[seen_count++];
}

static void look(void) {
    static Ask ask;
    static uint64_t all0, began;
    static ULONG room = 512 * 1024;
    ULONG n = 0;
    LONG got;
    uint8_t *all = NULL;
    FILETIME i, k, u;
    if (!ask) ask = ask_all();
    uint32_t date = day_of(0);
    if (date != today) { if (today) save(false); today = date; for (int a = 0; a < app_count; a++) apps[a].cpu = apps[a].disk = apps[a].most = 0; }
    do { free(all); if (n) room = n + 65536; all = malloc(room); if (!all) return; } while ((got = ask(5, all, room, &n)) == (LONG)0xC0000004);
    if (got < 0) { free(all); return; }
    GetSystemTimes(&i, &k, &u);
    uint64_t total = ft(k) + ft(u), span = all0 ? total - all0 : 0;
    all0 = total;
    if (!began) { FILETIME f; GetSystemTimeAsFileTime(&f); began = ft(f); }
    ULONGLONG now = GetTickCount64();
    for (int e = 0; e < seen_count; e++) seen[e].seen = false;
    for (int a = 0; a < app_count; a++) apps[a].now = 0;
    int at = 0;
    for (Process *p = (Process *)all;; p = (Process *)((uint8_t *)p + p->next)) {
        Seen *s = p->pid ? seen_of((uint32_t)(uintptr_t)p->pid, (uint64_t)p->created.QuadPart, at++) : NULL;
        if (s) {
            uint64_t busy = (uint64_t)(p->user.QuadPart + p->kernel.QuadPart), bytes = (uint64_t)(p->read_bytes.QuadPart + p->written_bytes.QuadPart);
            bool fresh = s->app == -2;
            if (fresh) {
                wchar_t path[1024];
                DWORD len = 1024;
                char own[3072];
                HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, s->pid);
                s->app = -1;
                if (h && keeping && QueryFullProcessImageNameW(h, 0, path, &len) && WideCharToMultiByte(CP_UTF8, 0, path, -1, own, 3072, NULL, NULL)) s->app = app_of(own);
                if (h) CloseHandle(h);
                int c = min(119, p->name.bytes / 2);
                memcpy(s->exe, p->name.text, (size_t)c * 2);
                s->exe[c] = 0;
                // What ran before the first look did its work before, too.
                if (s->created < began) { s->busy = busy; s->bytes = bytes; }
            }
            uint64_t did = busy > s->busy ? busy - s->busy : 0, moved = bytes > s->bytes ? bytes - s->bytes : 0;
            s->busy = busy; s->bytes = bytes; s->seen = true;
            if (s->app >= 0) { App *a = &apps[s->app]; a->cpu += did; a->disk += moved; a->now += (uint64_t)p->private_set.QuadPart; a->most = max(a->most, a->now); }
            if (rule_count || s->changed) { if (s->judged != version) obey(s); measure(s, span ? (uint32_t)(did * 1000 / span) : 0, now); }
        }
        if (!p->next) break;
    }
    free(all);
    // The order is kept, so that each is found where it was.
    int left = 0;
    for (int e = 0; e < seen_count; e++) if (seen[e].seen) seen[left++] = seen[e];
    seen_count = left;
}

static DWORD WINAPI watch(void *unused) {
    (void)unused;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    AcquireSRWLockExclusive(&lock);
    today = day_of(0);
    read_rules();
    save(true);
    look();
    ULONGLONG saved = GetTickCount64();
    for (;;) {
        DWORD wait = rule_count ? 5000 : keeping ? 30000 : INFINITE;
        ReleaseSRWLockExclusive(&lock);
        bool rang = WaitForSingleObject(bell, wait) == WAIT_OBJECT_0;
        AcquireSRWLockExclusive(&lock);
        if (rang) read_rules();
        look();
        // After a change every process was given back what it had, so nothing is left to do for those without a rule.
        if (rang || GetTickCount64() - saved > 600000) { save(false); saved = GetTickCount64(); }
    }
    return 0;
}

// The bar begins to look, or hears whether the history is kept. Without it, what was kept is deleted.
void sb_watch_on(uint32_t history) {
    bool first = !bell, was = keeping;
    if (first) { wchar_t name[80]; named(name, L"watch"); bell = CreateEventW(NULL, FALSE, FALSE, name); }
    if (!bell || (!first && was == (history != 0))) return;
    AcquireSRWLockExclusive(&lock);
    keeping = history != 0;
    if (!keeping) {
        wchar_t path[MAX_PATH + 40];
        for (int i = 0; i < app_count; i++) free(apps[i].path);
        app_count = 0;
        for (int i = 0; i < seen_count; i++) seen[i].app = -1;
        if (bar_folder(path, false)) { wcscat(path, L"\\history.txt"); DeleteFileW(path); }
    } else for (int i = 0; i < seen_count; i++) if (seen[i].app == -1) seen[i].app = -2;
    ReleaseSRWLockExclusive(&lock);
    if (first) { HANDLE t = CreateThread(NULL, 0, watch, NULL, 0, NULL); if (t) CloseHandle(t); }
    else SetEvent(bell);
}

// The bar ends: the last minutes are written down, and every program gets back what it had before its rules.
void sb_watch_end(void) {
    if (!bell) return;
    AcquireSRWLockExclusive(&lock);
    look();
    save(false);
    for (int i = 0; i < seen_count; i++) give_back(&seen[i]);
    rule_count = 0; keeping = false;
    ReleaseSRWLockExclusive(&lock);
}

// What rules had to say since the last time: lines of l (made lower) or t (only told), percent and program.
uint64_t sb_watch_news(uint8_t *out, size_t cap) {
    if (!news[0] || !TryAcquireSRWLockExclusive(&lock)) return 0;
    size_t n = min(strlen(news), cap);
    memcpy(out, news, n);
    news[0] = 0;
    ReleaseSRWLockExclusive(&lock);
    return n;
}

// ---- For the task manager ----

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

// Lines of path, name, milliseconds of the processor, bytes on disks, and the most memory, over the last days.
uint64_t sb_history(uint32_t days, uint8_t *out, size_t cap) {
    static struct { char *path, *name; } *names;
    static int name_count;
    HANDLE m = alone();
    char *text = whole(HISTORY);
    done(m);
    int n = 0, count = 0;
    Line *v = text ? lines_of(text, &n) : NULL;
    uint32_t oldest = day_of(days ? (int)days - 1 : 0);
    Text t = { 0 };
    for (int i = 0; i < n; i++) {
        if (!v[i].day || v[i].day < oldest) continue;
        int k = 0;
        while (k < count && _stricmp(v[k].path, v[i].path)) k++;
        if (k == count) { v[k] = v[i]; count++; }
        else { v[k].cpu += v[i].cpu; v[k].disk += v[i].disk; v[k].most = max(v[k].most, v[i].most); }
    }
    for (int i = 0; i < count; i++) {
        int k = 0;
        while (k < name_count && strcmp(names[k].path, v[i].path)) k++;
        if (k == name_count) {
            wchar_t path[1024], name[200] = { 0 };
            char u[600];
            void *made = realloc(names, (size_t)(name_count + 1) * sizeof *names);
            if (!made) break;
            names = made;
            if (MultiByteToWideChar(CP_UTF8, 0, v[i].path, -1, path, 1024)) program_name(path, name, 200);
            for (wchar_t *c = name; *c; c++) if (*c < 32) *c = L' ';
            WideCharToMultiByte(CP_UTF8, 0, name, -1, u, 600, NULL, NULL);
            names[name_count].path = _strdup(v[i].path);
            names[name_count].name = _strdup(u);
            if (!names[name_count].path || !names[name_count].name) break;
            name_count++;
        }
        add(&t, "%s\t%s\t%llu\t%llu\t%llu\n", v[i].path, names[k].name, v[i].cpu, v[i].disk, v[i].most);
    }
    size_t got = min(t.n, cap);
    if (got) memcpy(out, t.s, got);
    free(t.s); free(v); free(text);
    while (got && out[got - 1] != '\n') got--;
    return got;
}

// Forgets one program, or with * all of them. The bar still has today's in mind, so it reads the order from the file.
void sb_history_forget(const uint8_t *path, size_t n) {
    HANDLE m = alone();
    char *text = whole(HISTORY);
    if (text) {
        Text t = { 0 };
        size_t k = strlen(text);
        if (k && (t.s = malloc(k + n + 64))) { t.room = k + n + 64; memcpy(t.s, text, k); t.n = k; }
        add(&t, "0\t0\t0\t0\t%.*s\n", (int)n, (const char *)path);
        sb_remember(HISTORY, (const uint8_t *)t.s, t.n);
        free(t.s); free(text);
    }
    done(m);
    sb_watch_ring();
}
