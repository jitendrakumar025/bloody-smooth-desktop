// What the task manager shows and does: processes, the load of processor, memory, disks, networks and graphics cards,
// programs that start with Windows, and services. All that is measured is read on a thread of its own.
#define COBJMACROS
#include <winsock2.h>
#include <windows.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <dwmapi.h>
#include <dxgi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <psapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <wtsapi32.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "process.h"

HWND layer_window(void);
bool process_efficient(HANDLE h, int set);
uint64_t sb_half_of(uint64_t all);
enum { MSG_NEWS = WM_APP + 6 };

static SRWLOCK lock = SRWLOCK_INIT;
static char *news;
static size_t news_size;

typedef struct { char *s; size_t n, room; } Text;

static void add(Text *t, const wchar_t *how, ...) {
    wchar_t u[4000];
    va_list v;
    va_start(v, how);
    int n = _vsnwprintf_s(u, 4000, _TRUNCATE, how, v);
    va_end(v);
    if (n < 0) return;
    if (t->n + (size_t)n * 3 + 1 > t->room) { size_t room = t->room * 2 + (size_t)n * 3 + 1; char *s = realloc(t->s, room); if (!s) return; t->s = s; t->room = room; }
    t->n += (size_t)WideCharToMultiByte(CP_UTF8, 0, u, n, t->s + t->n, (int)(t->room - t->n), NULL, NULL);
}
static void flat(wchar_t *s) { for (; *s; s++) if (*s == L'\t' || *s == L'\n' || *s == L'\r') *s = L' '; }
static int widen(const uint8_t *s, size_t n, wchar_t *u, int cap) {
    int k = n && n < (size_t)cap ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, cap - 1) : 0;
    u[k] = 0;
    return k;
}
static uint64_t ft(FILETIME f) { return ((uint64_t)f.dwHighDateTime << 32) | f.dwLowDateTime; }

// ---- Processes ----

typedef struct {
    uint32_t pid;
    uint64_t created, busy, bytes;
    uint32_t cpu, gpu;           // in tenths of a percent
    uint64_t rate;
    bool seen, known, window;
    wchar_t *path, *about, *user;
} Info;
static Info *infos;
static int info_count, info_room;

static Info *info_of(uint32_t pid, uint64_t created) {
    for (int i = 0; i < info_count; i++) if (infos[i].pid == pid && infos[i].created == created) return &infos[i];
    if (info_count == info_room) { int room = info_room ? info_room * 2 : 512; Info *made = realloc(infos, (size_t)room * sizeof *infos); if (!made) return NULL; infos = made; info_room = room; }
    infos[info_count] = (Info){ .pid = pid, .created = created };
    return &infos[info_count++];
}

static wchar_t *about_file(const wchar_t *path) {
    DWORD zero, n = GetFileVersionInfoSizeW(path, &zero);
    void *data = n ? malloc(n) : NULL;
    wchar_t *found = NULL;
    if (data && GetFileVersionInfoW(path, 0, n, data)) {
        struct { WORD language, page; } *lang;
        UINT k;
        wchar_t what[80], *s;
        if (VerQueryValueW(data, L"\\VarFileInfo\\Translation", (void **)&lang, &k) && k >= sizeof *lang) {
            swprintf(what, 80, L"\\StringFileInfo\\%04x%04x\\FileDescription", lang->language, lang->page);
            if (VerQueryValueW(data, what, (void **)&s, &k) && k > 1 && *s && *s != L' ') { found = _wcsdup(s); if (found) flat(found); }
        }
    }
    free(data);
    return found;
}

static wchar_t *user_of(HANDLE p) {
    static struct { BYTE sid[SECURITY_MAX_SID_SIZE]; wchar_t name[120]; } names[16];
    static int count;
    HANDLE t;
    union { TOKEN_USER user; BYTE room[256]; } u;
    DWORD n;
    wchar_t *found = NULL;
    if (!OpenProcessToken(p, TOKEN_QUERY, &t)) return NULL;
    if (GetTokenInformation(t, TokenUser, &u, sizeof u, &n)) {
        int i = 0;
        while (i < count && !EqualSid(names[i].sid, u.user.User.Sid)) i++;
        if (i == count && count < 16) {
            wchar_t domain[120];
            DWORD a = 120, b = 120;
            SID_NAME_USE use;
            CopySid(SECURITY_MAX_SID_SIZE, names[i].sid, u.user.User.Sid);
            if (!LookupAccountSidW(NULL, u.user.User.Sid, names[i].name, &a, domain, &b, &use)) names[i].name[0] = 0;
            count++;
        }
        if (i < count) found = _wcsdup(names[i].name);
    }
    CloseHandle(t);
    return found;
}

// Looks up the file, its description and the user. That reads files, so it is done once for each process.
static void learn(Info *f) {
    wchar_t path[1024];
    DWORD n = 1024;
    f->known = true;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, f->pid);
    if (!p) return;
    if (QueryFullProcessImageNameW(p, 0, path, &n)) {
        f->path = _wcsdup(path);
        for (int i = 0; i < info_count; i++) if (&infos[i] != f && infos[i].path && infos[i].about && !_wcsicmp(infos[i].path, path)) { f->about = _wcsdup(infos[i].about); break; }
        if (!f->about) f->about = about_file(path);
    }
    f->user = user_of(p);
    CloseHandle(p);
}

static BOOL CALLBACK child_of_frame(HWND h, LPARAM p) {
    DWORD pid, frame;
    GetWindowThreadProcessId(h, &pid);
    GetWindowThreadProcessId(GetAncestor(h, GA_ROOT), &frame);
    if (pid != frame) { *(DWORD *)p = pid; return FALSE; }
    return TRUE;
}

static BOOL CALLBACK each_window(HWND h, LPARAM unused) {
    (void)unused;
    LONG ex = GetWindowLongW(h, GWL_EXSTYLE);
    int cloaked = 0;
    wchar_t class[40] = { 0 };
    if (!IsWindowVisible(h) || !GetWindowTextLengthW(h)) return TRUE;
    if (!(ex & WS_EX_APPWINDOW) && (GetWindow(h, GW_OWNER) || (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)))) return TRUE;
    DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked);
    if (cloaked) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    GetClassNameW(h, class, 40);
    if (!wcscmp(class, L"ApplicationFrameWindow")) EnumChildWindows(h, child_of_frame, (LPARAM)&pid);
    for (int i = 0; i < info_count; i++) if (infos[i].pid == pid) infos[i].window = true;
    return TRUE;
}

// ---- Counters ----

static PDH_HQUERY query;
static PDH_HCOUNTER speed, disk_idle, disk_read, disk_write, gpu_use, gpu_memory, gpu_shared;
static uint8_t *items;
static DWORD items_room;

static PDH_FMT_COUNTERVALUE_ITEM_W *values(PDH_HCOUNTER c, DWORD *count) {
    DWORD n = items_room;
    PDH_STATUS s = PdhGetFormattedCounterArrayW(c, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &n, count, (PDH_FMT_COUNTERVALUE_ITEM_W *)items);
    if (s == (PDH_STATUS)PDH_MORE_DATA) {
        uint8_t *made = realloc(items, n + 4096);
        if (!made) return NULL;
        items = made; items_room = n = n + 4096;
        s = PdhGetFormattedCounterArrayW(c, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &n, count, (PDH_FMT_COUNTERVALUE_ITEM_W *)items);
    }
    return s == ERROR_SUCCESS ? (PDH_FMT_COUNTERVALUE_ITEM_W *)items : NULL;
}

enum { DISKS = 16, CARDS = 8, ENGINES = 128, SHARES = 256 };
static struct { wchar_t name[80]; double busy, read, write; } disks[DISKS];
static int disk_count;
static struct { LUID id; wchar_t name[128]; uint64_t memory, all; bool own; double use; } cards[CARDS];
static int card_count;

static void find_cards(void) {
    IDXGIFactory1 *f;
    IDXGIAdapter1 *a;
    if (FAILED(CreateDXGIFactory1(&IID_IDXGIFactory1, (void **)&f))) return;
    for (UINT i = 0; card_count < CARDS && IDXGIFactory1_EnumAdapters1(f, i, &a) == S_OK; i++) {
        DXGI_ADAPTER_DESC1 d;
        if (SUCCEEDED(IDXGIAdapter1_GetDesc1(a, &d)) && !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
            int k = 0;
            while (k < card_count && memcmp(&cards[k].id, &d.AdapterLuid, sizeof(LUID))) k++;
            if (k == card_count) { cards[k].id = d.AdapterLuid; wcscpy(cards[k].name, d.Description); flat(cards[k].name); cards[k].own = d.DedicatedVideoMemory > 512u << 20; cards[k].all = cards[k].own ? d.DedicatedVideoMemory : d.DedicatedVideoMemory + d.SharedSystemMemory; card_count++; }
        }
        IDXGIAdapter1_Release(a);
    }
    IDXGIFactory1_Release(f);
}

static int card_of(const wchar_t *s) {
    const wchar_t *at = wcsstr(s, L"luid_0x");
    unsigned hi, lo;
    if (at && swscanf(at, L"luid_0x%x_0x%x", &hi, &lo) == 2) for (int i = 0; i < card_count; i++) if ((unsigned)cards[i].id.HighPart == hi && cards[i].id.LowPart == lo) return i;
    return -1;
}

static void read_counters(void) {
    DWORD n = 0;
    PDH_FMT_COUNTERVALUE_ITEM_W *v;
    PdhCollectQueryData(query);
    disk_count = 0;
    if ((v = values(disk_idle, &n))) for (DWORD i = 0; i < n && disk_count < DISKS; i++) if (wcscmp(v[i].szName, L"_Total")) {
        wcsncpy(disks[disk_count].name, v[i].szName, 79);
        disks[disk_count].read = disks[disk_count].write = 0;
        disks[disk_count++].busy = max(0.0, min(100.0, 100 - v[i].FmtValue.doubleValue));
    }
    for (int w = 0; w < 2; w++) if ((v = values(w ? disk_write : disk_read, &n))) for (DWORD i = 0; i < n; i++) for (int k = 0; k < disk_count; k++) if (!wcscmp(disks[k].name, v[i].szName)) { if (w) disks[k].write = v[i].FmtValue.doubleValue; else disks[k].read = v[i].FmtValue.doubleValue; }
    // An engine of a card is as busy as all processes on it together, and a card as its busiest engine.
    static struct { int card; unsigned engine; double use; } engines[ENGINES];
    int count = 0;
    for (int i = 0; i < card_count; i++) cards[i].use = 0, cards[i].memory = 0;
    for (int i = 0; i < info_count; i++) infos[i].gpu = 0;
    if (card_count && (v = values(gpu_use, &n))) for (DWORD i = 0; i < n; i++) {
        double use = v[i].FmtValue.doubleValue;
        if (use < 0.05) continue;
        unsigned pid = 0, engine = 0;
        const wchar_t *e = wcsstr(v[i].szName, L"_eng_");
        if (swscanf(v[i].szName, L"pid_%u", &pid) != 1 || !e || swscanf(e, L"_eng_%u", &engine) != 1) continue;
        int card = card_of(v[i].szName), k = 0;
        while (k < count && (engines[k].card != card || engines[k].engine != engine)) k++;
        if (k < ENGINES) { if (k == count) { engines[k].card = card; engines[k].engine = engine; engines[k].use = 0; count++; } engines[k].use += use; }
        for (int j = 0; j < info_count; j++) if (infos[j].pid == pid) infos[j].gpu = max(infos[j].gpu, (uint32_t)(min(use, 100.0) * 10));
    }
    for (int k = 0; k < count; k++) if (engines[k].card >= 0) cards[engines[k].card].use = max(cards[engines[k].card].use, min(100.0, engines[k].use));
    // A card without memory of its own takes a share of the ordinary memory.
    for (int w = 0; w < 2; w++) if (card_count && (v = values(w ? gpu_shared : gpu_memory, &n))) for (DWORD i = 0; i < n; i++) { int c = card_of(v[i].szName); if (c >= 0 && !(w && cards[c].own)) cards[c].memory += (uint64_t)v[i].FmtValue.doubleValue; }
}

static void open_counters(void) {
    if (PdhOpenQueryW(NULL, 0, &query)) return;
    PdhAddEnglishCounterW(query, L"\\Processor Information(_Total)\\% Processor Performance", 0, &speed);
    PdhAddEnglishCounterW(query, L"\\PhysicalDisk(*)\\% Idle Time", 0, &disk_idle);
    PdhAddEnglishCounterW(query, L"\\PhysicalDisk(*)\\Disk Read Bytes/sec", 0, &disk_read);
    PdhAddEnglishCounterW(query, L"\\PhysicalDisk(*)\\Disk Write Bytes/sec", 0, &disk_write);
    PdhAddEnglishCounterW(query, L"\\GPU Engine(*)\\Utilization Percentage", 0, &gpu_use);
    PdhAddEnglishCounterW(query, L"\\GPU Adapter Memory(*)\\Dedicated Usage", 0, &gpu_memory);
    PdhAddEnglishCounterW(query, L"\\GPU Adapter Memory(*)\\Shared Usage", 0, &gpu_shared);
    PdhCollectQueryData(query);
}

// ---- One look at everything ----

static struct { wchar_t name[80]; DWORD mhz; int cores, threads; } processor;

static void learn_processor(void) {
    DWORD n = sizeof processor.name, k = sizeof processor.mhz;
    const wchar_t *key = L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
    RegGetValueW(HKEY_LOCAL_MACHINE, key, L"ProcessorNameString", RRF_RT_REG_SZ, NULL, processor.name, &n);
    RegGetValueW(HKEY_LOCAL_MACHINE, key, L"~MHz", RRF_RT_REG_DWORD, NULL, &processor.mhz, &k);
    flat(processor.name);
    processor.threads = (int)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    static SYSTEM_LOGICAL_PROCESSOR_INFORMATION l[256];
    DWORD bytes = sizeof l;
    if (GetLogicalProcessorInformation(l, &bytes)) for (DWORD i = 0; i < bytes / sizeof *l; i++) processor.cores += l[i].Relationship == RelationProcessorCore;
}

static uint8_t *all;
static ULONG all_room;
static double seconds;           // since the look before
static uint32_t whole_cpu;       // tenths of a percent

static bool look(void) {
    static Ask ask;
    static uint64_t idle0, all0;
    static LARGE_INTEGER before;
    LARGE_INTEGER now, f;
    ULONG n = 0;
    LONG s;
    if (!ask) ask = ask_all();
    while ((s = ask(5, all, all_room, &n)) == (LONG)0xC0000004) { uint8_t *made = realloc(all, n + 65536); if (!made) return false; all = made; all_room = n + 65536; }
    if (s < 0) return false;
    QueryPerformanceCounter(&now); QueryPerformanceFrequency(&f);
    seconds = before.QuadPart ? (double)(now.QuadPart - before.QuadPart) / (double)f.QuadPart : 0;
    before = now;
    FILETIME i, k, u;
    GetSystemTimes(&i, &k, &u);
    uint64_t idle = ft(i), total = ft(k) + ft(u), span = total - all0;
    whole_cpu = all0 && span ? (uint32_t)((span - (idle - idle0)) * 1000 / span) : 0;
    bool first = !all0;
    idle0 = idle; all0 = total;
    for (int e = 0; e < info_count; e++) infos[e].seen = infos[e].window = false;
    for (Process *p = (Process *)all;; p = (Process *)((uint8_t *)p + p->next)) {
        uint64_t busy = (uint64_t)(p->user.QuadPart + p->kernel.QuadPart), bytes = (uint64_t)(p->read_bytes.QuadPart + p->written_bytes.QuadPart);
        Info *e = p->pid ? info_of((uint32_t)(uintptr_t)p->pid, (uint64_t)p->created.QuadPart) : NULL;
        if (e) {
            bool known = e->busy || e->bytes;
            e->cpu = !first && known && span && busy >= e->busy ? (uint32_t)((busy - e->busy) * 1000 / span) : 0;
            e->rate = !first && known && seconds > 0 && bytes >= e->bytes ? (uint64_t)((double)(bytes - e->bytes) / seconds) : 0;
            e->busy = busy; e->bytes = bytes; e->seen = true;
        }
        if (!p->next) break;
    }
    for (int e = 0; e < info_count;) { if (infos[e].seen) { e++; continue; } free(infos[e].path); free(infos[e].about); free(infos[e].user); infos[e] = infos[--info_count]; }
    EnumWindows(each_window, 0);
    if (query) read_counters();
    return true;
}

static void networks(Text *t) {
    static struct { NET_LUID id; uint64_t in, out; } old[24];
    static int count;
    MIB_IF_TABLE2 *m;
    if (GetIfTable2(&m) != NO_ERROR) return;
    for (ULONG i = 0; i < m->NumEntries; i++) {
        MIB_IF_ROW2 *r = &m->Table[i];
        if (r->OperStatus != IfOperStatusUp || !r->InterfaceAndOperStatusFlags.HardwareInterface || r->InterfaceAndOperStatusFlags.FilterInterface || (r->Type != IF_TYPE_ETHERNET_CSMACD && r->Type != IF_TYPE_IEEE80211)) continue;
        int k = 0;
        while (k < count && old[k].id.Value != r->InterfaceLuid.Value) k++;
        if (k == 24) continue;
        if (k == count) { old[k].id = r->InterfaceLuid; old[k].in = r->InOctets; old[k].out = r->OutOctets; count++; }
        uint64_t in = seconds > 0 ? (uint64_t)((double)(r->InOctets - old[k].in) / seconds) : 0, out = seconds > 0 ? (uint64_t)((double)(r->OutOctets - old[k].out) / seconds) : 0;
        old[k].in = r->InOctets; old[k].out = r->OutOctets;
        flat(r->Alias); flat(r->Description);
        add(t, L"n\t%ls\t%ls\t%llu\t%llu\t%llu\n", r->Alias, r->Description, in, out, (unsigned long long)r->ReceiveLinkSpeed);
    }
    FreeMibTable(m);
}

static void users(Text *t) {
    WTS_SESSION_INFOW *s;
    DWORD n;
    if (!WTSEnumerateSessionsW(WTS_CURRENT_SERVER_HANDLE, 0, 1, &s, &n)) return;
    for (DWORD i = 0; i < n; i++) {
        wchar_t *name = NULL;
        DWORD k;
        if (WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, s[i].SessionId, WTSUserName, &name, &k) && name && *name) add(t, L"u\t%lu\t%ls\t%ls\n", s[i].SessionId, name, s[i].State == WTSActive ? L"\016Active\017" : L"\016Disconnected\017");
        if (name) WTSFreeMemory(name);
    }
    WTSFreeMemory(s);
}

static void tell(bool with_networks) {
    static Text nets;            // kept, because asking twice in a row would give no rate
    Text t = { 0 };
    PERFORMANCE_INFORMATION p = { .cb = sizeof p };
    PDH_FMT_COUNTERVALUE v = { 0 };
    wchar_t win[MAX_PATH];
    UINT win_n = GetWindowsDirectoryW(win, MAX_PATH);
    GetPerformanceInfo(&p, sizeof p);
    double mhz = processor.mhz;
    if (speed && PdhGetFormattedCounterValue(speed, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, NULL, &v) == ERROR_SUCCESS && v.doubleValue > 0) mhz = mhz * v.doubleValue / 100;
    uint64_t z = p.PageSize;
    add(&t, L"s\t%u\t%u\t%lu\t%lu\t%lu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\n", whole_cpu, (unsigned)mhz, p.ProcessCount, p.ThreadCount, p.HandleCount, GetTickCount64() / 1000,
        (p.PhysicalTotal - p.PhysicalAvailable) * z, p.PhysicalTotal * z, p.CommitTotal * z, p.CommitLimit * z, p.SystemCache * z, p.KernelPaged * z, p.KernelNonpaged * z);
    add(&t, L"i\t%ls\t%lu\t%d\t%d\n", processor.name, processor.mhz, processor.cores, processor.threads);
    for (int i = 0; i < disk_count; i++) add(&t, L"d\t%ls\t%u\t%llu\t%llu\n", disks[i].name, (unsigned)(disks[i].busy * 10), (unsigned long long)disks[i].read, (unsigned long long)disks[i].write);
    if (with_networks) { nets.n = 0; networks(&nets); }
    if (nets.n) { char *s = realloc(t.s, t.n + nets.n + 65536); if (s) { t.s = s; t.room = t.n + nets.n + 65536; memcpy(t.s + t.n, nets.s, nets.n); t.n += nets.n; } }
    for (int i = 0; i < card_count; i++) add(&t, L"g\t%ls\t%u\t%llu\t%llu\n", cards[i].name, (unsigned)(cards[i].use * 10), cards[i].memory, cards[i].all);
    users(&t);
    for (Process *q = (Process *)all;; q = (Process *)((uint8_t *)q + q->next)) {
        Info *e = q->pid ? info_of((uint32_t)(uintptr_t)q->pid, (uint64_t)q->created.QuadPart) : NULL;
        if (e) {
            // A program is asleep when all of its threads wait because Windows stopped them.
            Thread *w = (Thread *)(q + 1);
            bool asleep = q->threads > 0;
            for (ULONG i = 0; i < q->threads && asleep; i++) asleep = w[i].state == 5 && w[i].reason == 5;
            wchar_t name[260];
            int n = min(259, q->name.bytes / 2);
            memcpy(name, q->name.text, (size_t)n * 2);
            name[n] = 0;
            flat(name);
            bool own = !e->path || (!_wcsnicmp(e->path, win, win_n) && e->path[win_n] == L'\\');
            add(&t, L"p\t%u\t%llu\t%lu\t%u\t%llu\t%llu\t%u\t%lu\t%lu\t%c\t%d\t%u\t%ls\t%ls\t%ls\t%ls\n", e->pid, e->created, q->session, e->cpu, (unsigned long long)q->private_set.QuadPart, e->rate, e->gpu, q->threads, q->handles,
                e->window ? L'a' : own ? L'w' : L'b', asleep, (uint32_t)(uintptr_t)q->parent, e->user ? e->user : q->session == 0 ? L"SYSTEM" : L"", name, e->about ? e->about : L"", e->path ? e->path : L"");
        }
        if (!q->next) break;
    }
    AcquireSRWLockExclusive(&lock);
    free(news); news = t.s; news_size = t.n;
    ReleaseSRWLockExclusive(&lock);
    PostMessageW(layer_window(), MSG_NEWS, 0, 0);
}

static HANDLE wanted;

static DWORD WINAPI work(void *unused) {
    (void)unused;
    bool ready = false;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    learn_processor();
    while (WaitForSingleObject(wanted, INFINITE) == WAIT_OBJECT_0) {
        if (!look()) continue;
        bool more = false;
        for (int i = 0; i < info_count; i++) more |= !infos[i].known;
        // The first list is there before the names of files are looked up, which takes longer.
        if (more && !ready) tell(true);
        ULONGLONG began = GetTickCount64();
        if (more) for (int i = 0; i < info_count; i++) if (!infos[i].known) learn(&infos[i]);
        if (!ready) {
            // The load is a difference between two looks, so the second one comes at once.
            ULONGLONG took = GetTickCount64() - began;
            if (took < 200) Sleep((DWORD)(200 - took));
            look();
        }
        tell(true);
        if (!ready) { ready = true; find_cards(); open_counters(); }
    }
    return 0;
}

// Asks for a look at everything. The news comes as an event. While the window is minimised there is none.
void sb_tasks_ask(void) {
    if (!wanted) {
        wanted = CreateEventW(NULL, FALSE, FALSE, NULL);
        HANDLE t = CreateThread(NULL, 0, work, NULL, 0, NULL);
        if (t) CloseHandle(t);
    }
    if (!IsIconic(layer_window())) SetEvent(wanted);
}

uint64_t sb_tasks_news(uint8_t *out, size_t cap) {
    AcquireSRWLockExclusive(&lock);
    size_t n = min(news_size, cap);
    if (n) memcpy(out, news, n);
    free(news); news = NULL; news_size = 0;
    ReleaseSRWLockExclusive(&lock);
    while (n && out[n - 1] != '\n') n--;
    return n;
}

// ---- What can be done to a process ----

// Opens the process of a line "number created", if it still is the same one.
static HANDLE same(char **p, DWORD rights) {
    DWORD pid = strtoul(*p, p, 10);
    uint64_t created = strtoull(*p, p, 10);
    while (**p && (**p < '0' || **p > '9')) (*p)++;
    HANDLE h = pid ? OpenProcess(rights | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : NULL;
    FILETIME c, e, k, u;
    if (h && (!GetProcessTimes(h, &c, &e, &k, &u) || ft(c) != created)) { CloseHandle(h); SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    return h;
}

// Ends processes. Returns 0 when all ended or were gone, 1 when Windows did not allow one, 2 when Windows itself needs one.
uint32_t sb_tasks_end(const uint8_t *s, size_t n) {
    char *text = malloc(n + 1), *p = text;
    uint32_t bad = 0;
    if (!text) return 1;
    memcpy(text, s, n); text[n] = 0;
    while (*p) {
        HANDLE h = same(&p, PROCESS_TERMINATE);
        BOOL needed = FALSE;
        if (!h) { if (GetLastError() == ERROR_ACCESS_DENIED) bad = max(bad, 1u); continue; }
        // Without such a process Windows stops at once with a blue screen.
        if (IsProcessCritical(h, &needed) && needed) bad = 2;
        else if (!TerminateProcess(h, 1)) bad = max(bad, 1u);
        CloseHandle(h);
    }
    free(text);
    return bad;
}

static const DWORD classes[] = { IDLE_PRIORITY_CLASS, BELOW_NORMAL_PRIORITY_CLASS, NORMAL_PRIORITY_CLASS, ABOVE_NORMAL_PRIORITY_CLASS, HIGH_PRIORITY_CLASS };

// From 0, low, to 4, high.
uint32_t sb_tasks_urgency(const uint8_t *s, size_t n, uint32_t level) {
    char *text = malloc(n + 1), *p = text;
    uint32_t bad = 0;
    if (!text) return 1;
    memcpy(text, s, n); text[n] = 0;
    while (*p) {
        HANDLE h = same(&p, PROCESS_SET_INFORMATION);
        if (!h) { if (GetLastError() == ERROR_ACCESS_DENIED) bad = 1; continue; }
        if (level > 4 || !SetPriorityClass(h, classes[level])) bad = 1;
        CloseHandle(h);
    }
    free(text);
    return bad;
}

// Turns something on or off: 0 efficiency mode, 1 only half of the cores, 2 stopped until it is let go on.
// Returns 0 when it is done, 1 when Windows did not allow it for one, 2 when it is better left alone.
uint32_t sb_tasks_mode(const uint8_t *s, size_t n, uint32_t what, uint32_t on) {
    LONG(WINAPI *stop)(HANDLE) = (LONG(WINAPI *)(HANDLE))(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), on ? "NtSuspendProcess" : "NtResumeProcess");
    wchar_t me[MAX_PATH], path[1024];
    char *text = malloc(n + 1), *p = text;
    uint32_t bad = 0;
    if (!text) return 1;
    GetModuleFileNameW(NULL, me, MAX_PATH);
    memcpy(text, s, n); text[n] = 0;
    while (*p) {
        HANDLE h = same(&p, what == 2 ? PROCESS_SUSPEND_RESUME : PROCESS_SET_INFORMATION);
        BOOL needed = FALSE, ok;
        DWORD k = 1024;
        if (!h) { if (GetLastError() == ERROR_ACCESS_DENIED) bad = max(bad, 1u); continue; }
        // Windows waits for some programs, and this one listens to every key, so neither may stand still.
        if (what == 2 && on && ((IsProcessCritical(h, &needed) && needed) || (QueryFullProcessImageNameW(h, 0, path, &k) && !_wcsicmp(path, me)))) { bad = 2; CloseHandle(h); continue; }
        if (what == 0) ok = process_efficient(h, on != 0) && SetPriorityClass(h, on ? IDLE_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS);
        else if (what == 1) { DWORD_PTR own, all; ok = GetProcessAffinityMask(h, &own, &all) && all && SetProcessAffinityMask(h, on ? (DWORD_PTR)sb_half_of(all) : all); }
        else ok = stop && stop(h) >= 0;
        if (!ok) bad = max(bad, 1u);
        CloseHandle(h);
    }
    free(text);
    return bad;
}

// How the first process of a list is set: its priority from 0 to 4, or 7, and 8 for efficiency mode, 16 for fewer cores.
uint32_t sb_tasks_state(const uint8_t *s, size_t n) {
    char text[80], *p = text;
    n = min(n, sizeof text - 1);
    memcpy(text, s, n); text[n] = 0;
    HANDLE h = same(&p, 0);
    if (!h) return 7;
    uint32_t got = 7;
    DWORD class = GetPriorityClass(h);
    DWORD_PTR own, all;
    for (uint32_t i = 0; i < 5; i++) if (classes[i] == class) got = i;
    if (process_efficient(h, -1)) got |= 8;
    if (GetProcessAffinityMask(h, &own, &all) && own && own != all) got |= 16;
    CloseHandle(h);
    return got;
}

// Puts the line that a process was started with on the clipboard. Returns 0 when Windows does not tell it.
uint32_t sb_tasks_command(const uint8_t *s, size_t n) {
    LONG(WINAPI *ask)(HANDLE, int, void *, ULONG, ULONG *) = (LONG(WINAPI *)(HANDLE, int, void *, ULONG, ULONG *))(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess");
    char text[80], *p = text;
    n = min(n, sizeof text - 1);
    memcpy(text, s, n); text[n] = 0;
    HANDLE h = same(&p, 0);
    uint32_t ok = 0;
    if (!h) return 0;
    struct { USHORT bytes, room; wchar_t *text; } *line = malloc(70000);
    if (line && ask && ask(h, 60, line, 70000, NULL) >= 0 && line->bytes) {
        HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, line->bytes + 2u);
        if (g) {
            memcpy(GlobalLock(g), line->text, line->bytes);
            GlobalUnlock(g);
            if (OpenClipboard(layer_window())) { EmptyClipboard(); ok = SetClipboardData(CF_UNICODETEXT, g) != NULL; CloseClipboard(); }
            if (!ok) GlobalFree(g);
        }
    }
    free(line);
    CloseHandle(h);
    return ok;
}

// Shows a file in its folder.
void sb_tasks_find(const uint8_t *s, size_t n) {
    wchar_t path[1024], how[1100];
    if (!widen(s, n, path, 1024)) return;
    swprintf(how, 1100, L"/select,\"%ls\"", path);
    ShellExecuteW(NULL, NULL, L"explorer.exe", how, NULL, SW_SHOWNORMAL);
}

// Opens the task manager, or brings the one that is open to the front.
void sb_tasks_open(void) {
    HWND h = NULL;
    // Its title depends on the language.
    while ((h = FindWindowExW(NULL, h, L"BloodySmooth", NULL)) && !GetPropW(h, L"BloodySmoothTasks")) {}
    if (h) { if (IsIconic(h)) ShowWindowAsync(h, SW_RESTORE); SetForegroundWindow(h); return; }
    wchar_t me[MAX_PATH], cmd[MAX_PATH + 20];
    GetModuleFileNameW(NULL, me, MAX_PATH);
    swprintf(cmd, MAX_PATH + 20, L"\"%ls\" --tasks", me);
    STARTUPINFOW si = { .cb = sizeof si };
    PROCESS_INFORMATION pi;
    if (CreateProcessW(me, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}

// ---- Programs that start with Windows ----

static const struct { HKEY root; const wchar_t *run, *approved; DWORD view; char id; } places[] = {
    { HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Run", 0, 'u' },
    { HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Run", KEY_WOW64_64KEY, 'm' },
    { HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Run32", KEY_WOW64_32KEY, 'w' },
    { HKEY_CURRENT_USER, NULL, L"StartupFolder", 0, 'f' },
    { HKEY_LOCAL_MACHINE, NULL, L"StartupFolder", 0, 'c' },
};
#define APPROVED L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\"

static bool starts(int i, const wchar_t *name) {
    wchar_t key[200];
    BYTE data[64];
    DWORD n = sizeof data;
    swprintf(key, 200, APPROVED L"%ls", places[i].approved);
    return RegGetValueW(places[i].root, key, name, RRF_RT_REG_BINARY | RRF_SUBKEY_WOW6464KEY, NULL, data, &n) || !n || !(data[0] & 1);
}

// The program file in a command line.
static void file_of(const wchar_t *command, wchar_t *out) {
    wchar_t u[1024];
    if (!ExpandEnvironmentStringsW(command, u, 1024)) { *out = 0; return; }
    wchar_t *s = u, *e;
    if (*s == L'"') { s++; if ((e = wcschr(s, L'"'))) *e = 0; }
    else for (e = wcschr(s, L' '); e; e = wcschr(e + 1, L' ')) { *e = 0; if (GetFileAttributesW(s) != INVALID_FILE_ATTRIBUTES && wcschr(s, L'.')) break; *e = L' '; }
    wcscpy(out, s);
}

static wchar_t *maker(const wchar_t *path) {
    DWORD zero, n = GetFileVersionInfoSizeW(path, &zero);
    void *data = n ? malloc(n) : NULL;
    wchar_t *found = NULL, what[80], *s;
    struct { WORD language, page; } *lang;
    UINT k;
    if (data && GetFileVersionInfoW(path, 0, n, data) && VerQueryValueW(data, L"\\VarFileInfo\\Translation", (void **)&lang, &k) && k >= sizeof *lang) {
        swprintf(what, 80, L"\\StringFileInfo\\%04x%04x\\CompanyName", lang->language, lang->page);
        if (VerQueryValueW(data, what, (void **)&s, &k) && k > 1) { found = _wcsdup(s); if (found) flat(found); }
    }
    free(data);
    return found;
}

static void startup_line(Text *t, int i, const wchar_t *name, const wchar_t *file) {
    wchar_t *about = about_file(file), *who = maker(file);
    add(t, L"%c\t%ls\t%d\t%ls\t%ls\t%ls\n", places[i].id, name, starts(i, name), about ? about : name, who ? who : L"", file);
    free(about); free(who);
}

#define PACKAGES L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\CurrentVersion\\AppModel\\SystemAppData"

// Lines of place, name, whether it starts, description, maker and file. The place x is an app from the Store.
uint64_t sb_startup(uint8_t *out, size_t cap) {
    Text t = { 0 };
    for (int i = 0; i < 5; i++) {
        wchar_t file[1100];
        if (places[i].run) {
            HKEY k;
            if (RegOpenKeyExW(places[i].root, places[i].run, 0, KEY_READ | places[i].view, &k)) continue;
            for (DWORD v = 0;; v++) {
                wchar_t name[300], command[1024];
                DWORD a = 300, b = sizeof command - 2, type;
                LSTATUS s = RegEnumValueW(k, v, name, &a, NULL, &type, (BYTE *)command, &b);
                if (s == ERROR_MORE_DATA) continue;
                if (s) break;
                if (!a || (type != REG_SZ && type != REG_EXPAND_SZ)) continue;
                command[b / 2] = 0;
                file_of(command, file);
                startup_line(&t, i, name, file);
            }
            RegCloseKey(k);
        } else {
            wchar_t dir[MAX_PATH], find[MAX_PATH + 4];
            WIN32_FIND_DATAW f;
            if (FAILED(SHGetFolderPathW(NULL, places[i].id == 'f' ? CSIDL_STARTUP : CSIDL_COMMON_STARTUP, NULL, 0, dir))) continue;
            swprintf(find, MAX_PATH + 4, L"%ls\\*", dir);
            HANDLE h = FindFirstFileW(find, &f);
            if (h == INVALID_HANDLE_VALUE) continue;
            do {
                if (f.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN) || !_wcsicmp(f.cFileName, L"desktop.ini")) continue;
                swprintf(file, 1100, L"%ls\\%ls", dir, f.cFileName);
                startup_line(&t, i, f.cFileName, file);
            } while (FindNextFileW(h, &f));
            FindClose(h);
        }
    }
    HKEY all_packages;
    if (!RegOpenKeyExW(HKEY_CURRENT_USER, PACKAGES, 0, KEY_READ, &all_packages)) {
        for (DWORD i = 0;; i++) {
            wchar_t package[260], task[260];
            DWORD n = 260;
            HKEY k;
            if (RegEnumKeyExW(all_packages, i, package, &n, NULL, NULL, NULL, NULL)) break;
            if (RegOpenKeyExW(all_packages, package, 0, KEY_READ, &k)) continue;
            for (DWORD j = 0; n = 260, !RegEnumKeyExW(k, j, task, &n, NULL, NULL, NULL, NULL); j++) {
                DWORD state, b = sizeof state;
                if (RegGetValueW(k, task, L"State", RRF_RT_REG_DWORD, NULL, &state, &b) || state > 4) continue;
                // "Maker.Name_8wekyb3d8bbwe": the name is what stands before the line, without the maker.
                wchar_t name[260];
                wcscpy(name, package);
                wchar_t *e = wcsrchr(name, L'_'), *s;
                if (e) *e = 0;
                s = wcschr(name, L'.');
                add(&t, L"x\t%ls\\%ls\t%d\t%ls\t\t\n", package, task, state == 2 || state == 4, s ? s + 1 : name);
            }
            RegCloseKey(k);
        }
        RegCloseKey(all_packages);
    }
    size_t n = min(t.n, cap);
    if (n) memcpy(out, t.s, n);
    free(t.s);
    while (n && out[n - 1] != '\n') n--;
    return n;
}

// Runs a tool of Windows as administrator. Windows asks the person first.
static uint32_t as_admin(const wchar_t *tool, const wchar_t *how) {
    wchar_t path[MAX_PATH + 20];
    UINT k = GetSystemDirectoryW(path, MAX_PATH);
    path[k] = L'\\';
    wcscpy(path + k + 1, tool);
    SHELLEXECUTEINFOW e = { .cbSize = sizeof e, .fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI, .hwnd = layer_window(), .lpVerb = L"runas", .lpFile = path, .lpParameters = how, .nShow = SW_HIDE };
    return ShellExecuteExW(&e) ? 2 : 1;
}

// Names go into a command line, so those with anything unusual are refused there.
static bool plain(const wchar_t *s) { for (; *s; s++) if (*s < 32 || wcschr(L"\"%^&|<>\\", *s)) return false; return true; }

// "place name" is turned on or off. Returns 0 when it is done, 1 when not, 2 when it goes on as administrator.
uint32_t sb_startup_set(const uint8_t *s, size_t n, uint32_t on) {
    wchar_t u[600], key[700];
    if (widen(s, n, u, 600) < 3) return 1;
    const wchar_t *name = u + 2;
    if (*u == L'x') {
        DWORD state = on ? 2 : 1;
        swprintf(key, 700, PACKAGES L"\\%ls", name);
        return RegSetKeyValueW(HKEY_CURRENT_USER, key, L"State", REG_DWORD, &state, sizeof state) != 0;
    }
    int i = 0;
    while (i < 5 && places[i].id != (char)*u) i++;
    if (i == 5) return 1;
    // Windows' own form: 2 or 3, and the time when it was turned off.
    BYTE data[12] = { on ? 2 : 3 };
    if (!on) GetSystemTimeAsFileTime((FILETIME *)(data + 4));
    swprintf(key, 700, APPROVED L"%ls", places[i].approved);
    HKEY k;
    LSTATUS got = RegCreateKeyExW(places[i].root, key, 0, NULL, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, NULL, &k, NULL);
    if (!got) { got = RegSetValueExW(k, name, 0, REG_BINARY, data, sizeof data); RegCloseKey(k); return got != 0; }
    if (got != ERROR_ACCESS_DENIED || !plain(name)) return 1;
    wchar_t how[1400], hex[25];
    for (int b = 0; b < 12; b++) swprintf(hex + b * 2, 3, L"%02x", data[b]);
    swprintf(how, 1400, L"add \"HKLM\\%ls\" /v \"%ls\" /t REG_BINARY /d %ls /f /reg:64", key, name, hex);
    return as_admin(L"reg.exe", how);
}

// ---- Services ----

// Lines of name, shown name, whether it runs (1) or changes (2), process, and how it starts.
uint64_t sb_services(uint8_t *out, size_t cap) {
    static struct { wchar_t *name; DWORD how; } *known;
    static DWORD known_count;
    Text t = { 0 };
    DWORD need = 0, count = 0, from = 0;
    SC_HANDLE m = OpenSCManagerW(NULL, NULL, SC_MANAGER_ENUMERATE_SERVICE | SC_MANAGER_CONNECT);
    if (!m) return 0;
    EnumServicesStatusExW(m, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL, NULL, 0, &need, &count, &from, NULL);
    DWORD room = need + 8192;
    ENUM_SERVICE_STATUS_PROCESSW *s = malloc(room);
    from = 0;
    if (s && EnumServicesStatusExW(m, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_STATE_ALL, (BYTE *)s, room, &need, &count, &from, NULL)) {
        if (!known) known = calloc(2000, sizeof *known);
        for (DWORD i = 0; i < count; i++) {
            DWORD k = 0, how = 9;
            while (known && k < known_count && wcscmp(known[k].name, s[i].lpServiceName)) k++;
            if (known && k < known_count) how = known[k].how;
            else {
                SC_HANDLE h = OpenServiceW(m, s[i].lpServiceName, SERVICE_QUERY_CONFIG);
                union { QUERY_SERVICE_CONFIGW c; BYTE room[8192]; } c;
                if (h && QueryServiceConfigW(h, &c.c, sizeof c, &need)) how = c.c.dwStartType;
                if (h) CloseServiceHandle(h);
                if (known && known_count < 2000 && (known[known_count].name = _wcsdup(s[i].lpServiceName))) known[known_count++].how = how;
            }
            DWORD state = s[i].ServiceStatusProcess.dwCurrentState;
            flat(s[i].lpDisplayName);
            add(&t, L"%ls\t%ls\t%d\t%lu\t%ls\n", s[i].lpServiceName, s[i].lpDisplayName, state == SERVICE_RUNNING ? 1 : state == SERVICE_STOPPED ? 0 : 2, s[i].ServiceStatusProcess.dwProcessId,
                how == SERVICE_AUTO_START ? L"\016Automatic\017" : how == SERVICE_DEMAND_START ? L"\016Manual\017" : how == SERVICE_DISABLED ? L"\016Disabled\017" : L"");
        }
    }
    free(s);
    CloseServiceHandle(m);
    size_t n = min(t.n, cap);
    if (n) memcpy(out, t.s, n);
    free(t.s);
    while (n && out[n - 1] != '\n') n--;
    return n;
}

// Starts (1) or stops (0) a service. Returns 0 when Windows does it, 1 when not, 2 when it goes on as administrator.
uint32_t sb_service_do(const uint8_t *s, size_t n, uint32_t start) {
    wchar_t name[300], how[400];
    if (!widen(s, n, name, 300)) return 1;
    SC_HANDLE m = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT), h = m ? OpenServiceW(m, name, start ? SERVICE_START : SERVICE_STOP) : NULL;
    DWORD why = h ? 0 : GetLastError();
    SERVICE_STATUS now;
    bool ok = h && (start ? StartServiceW(h, 0, NULL) : ControlService(h, SERVICE_CONTROL_STOP, &now));
    if (h) CloseServiceHandle(h);
    if (m) CloseServiceHandle(m);
    if (ok) return 0;
    if (why != ERROR_ACCESS_DENIED || !plain(name)) return 1;
    swprintf(how, 400, L"%ls \"%ls\"", start ? L"start" : L"stop", name);
    return as_admin(L"sc.exe", how);
}
