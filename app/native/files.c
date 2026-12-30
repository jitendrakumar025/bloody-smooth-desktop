// What a folder window does to files. Copying, moving, renaming and deleting go through Windows' own file operation,
// so progress, name conflicts, missing rights and Explorer's undo work as people know them. Each operation has a
// thread of its own, and the window stays usable meanwhile.
#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

HWND layer_job(void);
bool layer_glass(void);
void layer_front(HWND h);
bool layer_ours(HWND h);
void layer_job_done(HWND h);
HWND layer_window(void);
void find_stop(void);
bool bin_named(const wchar_t *path);
bool bin_holds(const wchar_t *path);
wchar_t *bin_origin(const wchar_t *path);
void bin_forget(const wchar_t *path);
void far_drive(wchar_t letter, wchar_t *name, size_t cap, uint64_t *left, uint64_t *size);

enum { COPY, MOVE, TRASH, RENAME, MADE, RESTORE = 7, ERASE }; // 5 and 6 are packing and unpacking in zip.c
enum { NEW, UNDO, REDO };
const wchar_t *words_wide(const char *key);
static wchar_t *widen(const uint8_t *s, size_t n) {
    wchar_t *u = calloc(n + 2, sizeof *u);
    if (u && n) MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, (int)n);
    return u;
}

// ---- What can be undone ----

// Where something is now, and where it was before. What was nowhere before goes to the Recycle Bin when that is undone.
typedef struct { PIDLIST_ABSOLUTE now; wchar_t *was; } Moved;
typedef struct Record { struct Record *next; int kind; UINT n, room; Moved *all; } Record;
enum { DEEP = 50 };
static Record *undo_top, *redo_top;
static bool partly;                  // the last undoing could not bring everything back
static SRWLOCK lock = SRWLOCK_INIT;

static void forget(Record *r) {
    if (!r) return;
    for (UINT i = 0; i < r->n; i++) { CoTaskMemFree((void *)r->all[i].now); free(r->all[i].was); }
    free(r->all); free(r);
}
static void forget_all(Record **top) { while (*top) { Record *r = *top; *top = r->next; forget(r); } }

static void keep(Record *r, int way) {
    if (!r || !r->n) { forget(r); return; }
    AcquireSRWLockExclusive(&lock);
    Record **top = way == UNDO ? &redo_top : &undo_top;
    // Something new makes it impossible to go on with what was undone.
    if (way == NEW) forget_all(&redo_top);
    r->next = *top; *top = r;
    for (int i = 1; r; r = r->next, i++) if (i == DEEP) { forget_all(&r->next); break; }
    ReleaseSRWLockExclusive(&lock);
}

static void add(Record *r, IShellItem *now, wchar_t *was) {
    PIDLIST_ABSOLUTE id = NULL;
    if (r->n == r->room) {
        Moved *more = realloc(r->all, (r->room * 2 + 8) * sizeof *more);
        if (!more) { free(was); return; }
        r->all = more; r->room = r->room * 2 + 8;
    }
    if (FAILED(SHGetIDListFromObject((IUnknown *)now, &id))) { free(was); return; }
    r->all[r->n++] = (Moved){ id, was };
}

static wchar_t *path_of(IShellItem *it) {
    wchar_t *p = NULL, *out;
    if (!it || FAILED(it->lpVtbl->GetDisplayName(it, SIGDN_DESKTOPABSOLUTEPARSING, &p))) return NULL;
    out = _wcsdup(p);
    CoTaskMemFree(p);
    return out;
}
static bool in_bin(const wchar_t *path) { return path && StrStrIW(path, L"$Recycle.Bin"); }

// ---- The operation ----

typedef struct { HWND win; int kind, way; bool same; wchar_t *paths, *to; Record *back; } Job; // paths: one per line

// Windows tells of each file here, also of those inside of folders. Only what was asked for by itself counts.
typedef struct Sink { IFileOperationProgressSink face; Record *made; wchar_t **asked; UINT count; wchar_t *there; bool lost; } Sink;

static int by_name(const void *a, const void *b) { return _wcsicmp(*(wchar_t *const *)a, *(wchar_t *const *)b); }
static void asked(Sink *s, IShellItem *it) { wchar_t *p = path_of(it); if (p) s->asked[s->count++] = p; }
static bool own(Sink *s, IShellItem *it) {
    wchar_t *p = path_of(it);
    bool found = p && bsearch(&p, s->asked, s->count, sizeof p, by_name);
    free(p);
    return found;
}
// Remembers when there already is something with the name, because replacing it cannot be undone.
static void before(Sink *s, IShellItem *it, IShellItem *to, LPCWSTR name) {
    wchar_t *dir = path_of(to), *from = path_of(it);
    free(s->there); s->there = NULL;
    if (dir && from) {
        const wchar_t *last = name && *name ? name : PathFindFileNameW(from);
        size_t n = wcslen(dir) + wcslen(last) + 2;
        wchar_t *p = calloc(n, sizeof *p);
        if (p) { swprintf(p, n, L"%ls%ls%ls", dir, *dir && dir[wcslen(dir) - 1] == L'\\' ? L"" : L"\\", last); if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) s->there = p; else free(p); }
    }
    free(dir); free(from);
}
static void after(Sink *s, IShellItem *it, IShellItem *now, HRESULT hr, bool moved) {
    if (!own(s, it)) return;
    wchar_t *p = path_of(now), *was = moved ? path_of(it) : NULL;
    if (FAILED(hr) || !now || (s->there && p && !_wcsicmp(p, s->there))) s->lost = true;
    else { if (in_bin(was)) { free(was); was = NULL; } add(s->made, now, was); was = NULL; }
    free(p); free(was);
}

#define ME Sink *s = (Sink *)me; (void)s
typedef IFileOperationProgressSink Face;
static HRESULT STDMETHODCALLTYPE ask(Face *me, REFIID id, void **out) {
    bool ok = IsEqualIID(id, &IID_IUnknown) || IsEqualIID(id, &IID_IFileOperationProgressSink);
    *out = ok ? me : NULL;
    return ok ? S_OK : E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE count(Face *me) { (void)me; return 1; }
static HRESULT STDMETHODCALLTYPE begin(Face *me) { (void)me; return S_OK; }
static HRESULT STDMETHODCALLTYPE finish(Face *me, HRESULT hr) { (void)me; (void)hr; return S_OK; }
static HRESULT STDMETHODCALLTYPE pre_rename(Face *me, DWORD f, IShellItem *it, LPCWSTR name) { ME; (void)f; (void)it; (void)name; free(s->there); s->there = NULL; return S_OK; }
static HRESULT STDMETHODCALLTYPE post_rename(Face *me, DWORD f, IShellItem *it, LPCWSTR name, HRESULT hr, IShellItem *now) { ME; (void)f; (void)name; after(s, it, now, hr, true); return S_OK; }
static HRESULT STDMETHODCALLTYPE pre_put(Face *me, DWORD f, IShellItem *it, IShellItem *to, LPCWSTR name) { ME; (void)f; if (own(s, it)) before(s, it, to, name); return S_OK; }
static HRESULT STDMETHODCALLTYPE post_move(Face *me, DWORD f, IShellItem *it, IShellItem *to, LPCWSTR name, HRESULT hr, IShellItem *now) { ME; (void)f; (void)to; (void)name; after(s, it, now, hr, true); return S_OK; }
static HRESULT STDMETHODCALLTYPE post_copy(Face *me, DWORD f, IShellItem *it, IShellItem *to, LPCWSTR name, HRESULT hr, IShellItem *now) { ME; (void)f; (void)to; (void)name; after(s, it, now, hr, false); return S_OK; }
static HRESULT STDMETHODCALLTYPE pre_delete(Face *me, DWORD f, IShellItem *it) { ME; (void)f; (void)it; free(s->there); s->there = NULL; return S_OK; }
static HRESULT STDMETHODCALLTYPE post_delete(Face *me, DWORD f, IShellItem *it, HRESULT hr, IShellItem *now) { ME; (void)f; after(s, it, now, hr, true); return S_OK; }
static HRESULT STDMETHODCALLTYPE pre_new(Face *me, DWORD f, IShellItem *to, LPCWSTR name) { (void)me; (void)f; (void)to; (void)name; return S_OK; }
static HRESULT STDMETHODCALLTYPE post_new(Face *me, DWORD f, IShellItem *to, LPCWSTR name, LPCWSTR from, DWORD a, HRESULT hr, IShellItem *now) { (void)me; (void)f; (void)to; (void)name; (void)from; (void)a; (void)hr; (void)now; return S_OK; }
static HRESULT STDMETHODCALLTYPE update(Face *me, UINT all, UINT done) { (void)me; (void)all; (void)done; return S_OK; }
static IFileOperationProgressSinkVtbl table = { ask, count, count, begin, finish, pre_rename, post_rename, pre_put, post_move, pre_put, post_copy, pre_delete, post_delete, pre_new, post_new, update, begin, begin, begin };

// ---- How far it is ----

// Windows' own progress window takes the keyboard for a moment, even when all is done at once. So the folder window shows
// how far an operation is by itself. Questions still come from Windows.
static volatile LONG running, percent, stopping, doing;
static volatile ULONGLONG since;
static volatile LONG finished;       // operations that came to their end since somebody asked
static wchar_t made_name[300];       // what the last one made

typedef IOperationsProgressDialog Meter;
static HRESULT STDMETHODCALLTYPE m_ask(Meter *me, REFIID id, void **out) {
    bool ok = IsEqualIID(id, &IID_IUnknown) || IsEqualIID(id, &IID_IOperationsProgressDialog);
    *out = ok ? me : NULL;
    return ok ? S_OK : E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE m_count(Meter *me) { (void)me; return 1; }
static HRESULT STDMETHODCALLTYPE m_start(Meter *me, HWND h, OPPROGDLGF f) { (void)me; (void)h; (void)f; return S_OK; }
static HRESULT STDMETHODCALLTYPE m_nothing(Meter *me) { (void)me; return S_OK; }
static HRESULT STDMETHODCALLTYPE m_operation(Meter *me, SPACTION a) { (void)me; (void)a; return S_OK; }
static HRESULT STDMETHODCALLTYPE m_mode(Meter *me, PDMODE m) { (void)me; (void)m; return S_OK; }
static HRESULT STDMETHODCALLTYPE m_update(Meter *me, ULONGLONG at, ULONGLONG all, ULONGLONG size, ULONGLONG sizes, ULONGLONG item, ULONGLONG items) {
    static volatile ULONGLONG told;
    (void)me; (void)item; (void)items;
    ULONGLONG now = GetTickCount64();
    percent = sizes ? (LONG)(size * 100.0 / sizes) : all ? (LONG)(at * 100.0 / all) : 0;
    if (now - told > 100) { told = now; PostMessageW(layer_window(), WM_APP + 5, 0, 0); }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE m_places(Meter *me, IShellItem *a, IShellItem *b, IShellItem *c) { (void)me; (void)a; (void)b; (void)c; return S_OK; }
static HRESULT STDMETHODCALLTYPE m_time(Meter *me, ULONGLONG *gone, ULONGLONG *left) { (void)me; if (gone) *gone = GetTickCount64() - since; if (left) *left = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE m_status(Meter *me, PDOPSTATUS *s) { (void)me; *s = stopping ? PDOPS_CANCELLED : PDOPS_RUNNING; return S_OK; }
static IOperationsProgressDialogVtbl meter_table = { m_ask, m_count, m_count, m_start, m_nothing, m_operation, m_mode, m_update, m_places, m_nothing, m_nothing, m_nothing, m_time, m_status };
static Meter meter = { &meter_table };

// How far the operation is that takes longer than a moment: its kind as in sb_undo_kind times 1000, and the percent. 0 when there is none.
uint32_t sb_progress(void) {
    if (!running || GetTickCount64() - since < 300) return 0;
    LONG p = percent;
    return (uint32_t)(doing + 1) * 1000 + (uint32_t)(p < 0 ? 0 : p > 100 ? 100 : p);
}
void sb_progress_stop(void) { stopping = 1; }
// Whether any operation is under way. Undoing has to wait for it.
uint32_t sb_busy(void) { return running > 0; }
// How many operations came to their end since the last time this was asked.
uint32_t sb_finished(void) { return (uint32_t)InterlockedExchange(&finished, 0); }

// For zip.c: its work counts as an operation like those of Windows, with the same percent, stopping and undoing. Only one at a time.
bool files_job_begin(void) { find_stop(); return InterlockedCompareExchange(&running, 1, 0) == 0; }
void files_job(int kind) { doing = kind; percent = 0; stopping = 0; since = GetTickCount64(); }
void files_far(uint64_t done, uint64_t all) { m_update(&meter, 0, 0, done, all, 0, 0); }
bool files_stopped(void) { return stopping; }
void files_job_end(const wchar_t *made) {
    IShellItem *it;
    Record *r = made ? calloc(1, sizeof *r) : NULL;
    if (r && SUCCEEDED(SHCreateItemFromParsingName(made, NULL, &IID_IShellItem, (void **)&it))) { r->kind = MADE; add(r, it, NULL); it->lpVtbl->Release(it); }
    if (r) keep(r, NEW);
    AcquireSRWLockExclusive(&lock);
    if (made) wcsncpy(made_name, PathFindFileNameW(made), 299);
    ReleaseSRWLockExclusive(&lock);
    InterlockedDecrement(&running);
    InterlockedIncrement(&finished);
}
// The name of what the last operation made, once.
uint64_t sb_made(uint8_t *out, size_t cap) {
    AcquireSRWLockExclusive(&lock);
    int n = *made_name ? WideCharToMultiByte(CP_UTF8, 0, made_name, (int)wcslen(made_name), (char *)out, (int)cap, NULL, NULL) : 0;
    *made_name = 0;
    ReleaseSRWLockExclusive(&lock);
    return (uint64_t)n;
}

static wchar_t *folder_of(const wchar_t *path) {
    wchar_t *p = _wcsdup(path), *slash = p ? wcsrchr(p, L'\\') : NULL;
    if (slash) slash[slash - p <= 2] = 0;
    return p;
}

// Asks for one thing of a record to be put back. The last one that was changed goes first.
static bool put_back(IFileOperation *op, Sink *s, const Moved *m) {
    IShellItem *it = NULL, *to = NULL;
    bool ok = false;
    if (FAILED(SHCreateItemFromIDList(m->now, &IID_IShellItem, (void **)&it))) return false;
    wchar_t *now = path_of(it), *dir = m->was ? folder_of(m->was) : NULL, *here = now ? folder_of(now) : NULL;
    if (now && GetFileAttributesW(now) != INVALID_FILE_ATTRIBUTES) {
        if (!m->was) ok = SUCCEEDED(op->lpVtbl->DeleteItem(op, it, NULL));
        else if (dir && here && !_wcsicmp(dir, here)) ok = SUCCEEDED(op->lpVtbl->RenameItem(op, it, PathFindFileNameW(m->was), NULL));
        else if (dir && SUCCEEDED(SHCreateItemFromParsingName(dir, NULL, &IID_IShellItem, (void **)&to))) ok = SUCCEEDED(op->lpVtbl->MoveItem(op, it, to, PathFindFileNameW(m->was), NULL));
    }
    if (to) to->lpVtbl->Release(to);
    if (ok) asked(s, it);
    it->lpVtbl->Release(it);
    free(now); free(dir); free(here);
    return ok;
}

// Lets the bin on the desktop look full or empty. Neither the headers nor the libraries of Windows have this one.
static void show_bin_icon(void) {
    void(WINAPI *show)(void) = (void(WINAPI *)(void))(void *)GetProcAddress(GetModuleHandleW(L"shell32.dll"), "SHUpdateRecycleBinIcon");
    if (show) show();
}

// Asks for something in the bin to go back to where it was. The folder it was in is made again when it is gone.
static HRESULT restore(IFileOperation *op, IShellItem *it, const wchar_t *path) {
    wchar_t *was = bin_origin(path), *dir = was ? folder_of(was) : NULL;
    IShellItem *to = NULL;
    HRESULT hr = E_FAIL;
    if (dir) {
        SHCreateDirectoryExW(NULL, dir, NULL);
        hr = SHCreateItemFromParsingName(dir, NULL, &IID_IShellItem, (void **)&to);
        if (SUCCEEDED(hr)) { hr = op->lpVtbl->MoveItem(op, it, to, PathFindFileNameW(was), NULL); to->lpVtbl->Release(to); }
    }
    free(was); free(dir);
    return hr;
}

// The bar never has the keyboard, so the windows with which Windows shows the progress and asks what to do would stay behind
// all others. This brings each of them to the front once, unless another window was opened in the meantime.
static DWORD WINAPI forward(void *end) {
    HWND seen[8] = { 0 }, from = GetForegroundWindow();
    int n = 0, tries = 0;
    while (WaitForSingleObject(end, 60) == WAIT_TIMEOUT) {
        HWND h = NULL;
        while ((h = FindWindowExW(NULL, h, L"OperationStatusWindow", NULL))) {
            DWORD pid;
            int i = 0;
            GetWindowThreadProcessId(h, &pid);
            if (pid != GetCurrentProcessId() || !IsWindowVisible(h)) continue;
            while (i < n && seen[i] != h) i++;
            if (i < n || n == 8) continue;
            HWND now = GetForegroundWindow();
            if (now == h) { seen[n++] = h; tries = 0; }
            else if ((!now || now == from || layer_ours(now)) && tries++ < 20) layer_front(h);
        }
    }
    return 0;
}

static DWORD WINAPI work(void *arg) {
    Job *j = arg;
    IFileOperation *op = NULL;
    IShellItem *to = NULL;
    Sink s = { .face = { &table } };
    bool bin = !j->back && (j->kind == RESTORE || j->kind == ERASE);
    wchar_t *from_bin = bin ? _wcsdup(j->paths) : NULL;
    doing = j->kind; percent = 0; stopping = 0; since = GetTickCount64();
    UINT many = j->back ? j->back->n : 1;
    DWORD cookie = 0;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (!j->back) for (wchar_t *p = j->paths; *p; p++) many += *p == L'\n';
    s.asked = calloc(many, sizeof *s.asked);
    s.made = calloc(1, sizeof *s.made);
    bool ok = s.asked && s.made && SUCCEEDED(CoCreateInstance(&CLSID_FileOperation, NULL, CLSCTX_ALL, &IID_IFileOperation, (void **)&op));
    if (ok) {
        DWORD flags = FOF_ALLOWUNDO | FOFX_ADDUNDORECORD | FOF_NOCONFIRMMKDIR;
        if (j->same) flags |= FOF_RENAMEONCOLLISION;
        // Into the Recycle Bin without a question, but with one where a drive has no bin and the file would be gone.
        if (j->kind == TRASH || j->back) flags |= FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING;
        // For good, and only what was asked about in the window before.
        if (bin && j->kind == ERASE) flags = FOF_NOCONFIRMATION;
        s.made->kind = j->kind;
        op->lpVtbl->SetOperationFlags(op, flags);
        op->lpVtbl->SetOwnerWindow(op, j->win);
        // The bar has no place for that, so there Windows shows its own.
        if (!layer_glass()) op->lpVtbl->SetProgressDialog(op, &meter);
        op->lpVtbl->Advise(op, &s.face, &cookie);
        if (!j->back && (j->kind == COPY || j->kind == MOVE)) ok = SUCCEEDED(SHCreateItemFromParsingName(j->to, NULL, &IID_IShellItem, (void **)&to));
    }
    if (ok && j->back) for (UINT i = many; i--;) if (!put_back(op, &s, &j->back->all[i])) s.lost = true;
    // Renaming has a new name for each path.
    if (!j->back) for (wchar_t *p = j->paths, *name = j->to; ok && *p;) {
        wchar_t *e = wcschr(p, L'\n'), *next = j->kind == RENAME ? wcschr(name, L'\n') : NULL;
        IShellItem *it;
        if (e) *e = 0;
        if (next) *next = 0;
        if (*p && (!bin || bin_holds(p)) && SUCCEEDED(SHCreateItemFromParsingName(p, NULL, &IID_IShellItem, (void **)&it))) {
            HRESULT hr = j->kind == COPY ? op->lpVtbl->CopyItem(op, it, to, NULL, NULL) : j->kind == MOVE ? op->lpVtbl->MoveItem(op, it, to, NULL, NULL)
                : j->kind == RESTORE ? restore(op, it, p) : j->kind == TRASH || j->kind == ERASE ? op->lpVtbl->DeleteItem(op, it, NULL) : op->lpVtbl->RenameItem(op, it, name, NULL);
            if (SUCCEEDED(hr)) asked(&s, it);
            it->lpVtbl->Release(it);
        }
        if (!e || (j->kind == RENAME && !next)) break;
        p = e + 1;
        if (next) name = next + 1;
    }
    if (s.count) {
        HANDLE end = layer_glass() ? CreateEventW(NULL, TRUE, FALSE, NULL) : NULL, t = end ? CreateThread(NULL, 0, forward, end, 0, NULL) : NULL;
        qsort(s.asked, s.count, sizeof *s.asked, by_name);
        op->lpVtbl->PerformOperations(op);
        if (t) { SetEvent(end); WaitForSingleObject(t, INFINITE); CloseHandle(t); }
        if (end) CloseHandle(end);
    }
    if (op) { if (cookie) op->lpVtbl->Unadvise(op, cookie); op->lpVtbl->Release(op); }
    for (UINT i = 0; i < s.count; i++) free(s.asked[i]);
    if (to) to->lpVtbl->Release(to);
    if (from_bin) {
        for (wchar_t *p = from_bin, *e; *p; p = e + 1) { e = wcschr(p, L'\n'); if (e) *e = 0; bin_forget(p); if (!e) break; }
        free(from_bin);
    }
    if (bin) show_bin_icon();
    if (j->back) partly = s.lost || !ok;
    keep(s.made, j->way);
    InterlockedDecrement(&running);
    InterlockedIncrement(&finished);
    free(s.asked); free(s.there);
    CoUninitialize();
    layer_job_done(j->win);
    forget(j->back); free(j->paths); free(j->to); free(j);
    return 0;
}

static uint32_t begin_job(Job job) {
    Job *j = malloc(sizeof *j);
    HANDLE t = NULL;
    find_stop();
    InterlockedIncrement(&running);
    if (j) { *j = job; j->win = layer_job(); t = CreateThread(NULL, 0, work, j, 0, NULL); if (!t) layer_job_done(j->win); }
    if (!t) { InterlockedDecrement(&running); forget(job.back); free(job.paths); free(job.to); free(j); return 0; }
    CloseHandle(t);
    return 1;
}
static uint32_t start(int kind, wchar_t *paths, wchar_t *to, bool same) {
    if (!paths || !to) { free(paths); free(to); return 0; }
    return begin_job((Job){ .kind = kind, .same = same, .paths = paths, .to = to });
}

// What the next undoing (0) or doing again (1) is about: 0 for nothing, or else copying 1, moving 2, deleting 3, renaming 4, making 5.
uint32_t sb_undo_kind(uint32_t again) {
    AcquireSRWLockShared(&lock);
    Record *r = again ? redo_top : undo_top;
    uint32_t kind = r ? (uint32_t)r->kind + 1 : 0;
    ReleaseSRWLockShared(&lock);
    return kind;
}
// Undoes the last thing this window did to files (0), or does again what was undone (1).
uint32_t sb_undo(uint32_t again) {
    AcquireSRWLockExclusive(&lock);
    Record **top = again ? &redo_top : &undo_top, *r = *top;
    if (r) *top = r->next;
    partly = false;
    ReleaseSRWLockExclusive(&lock);
    return r ? begin_job((Job){ .kind = r->kind, .way = again ? REDO : UNDO, .back = r }) : 0;
}
// Whether something of the last undoing could not be brought back. It is told once.
uint32_t sb_undo_partly(void) { bool was = partly; partly = false; return was; }

// For drop.c: files that were dropped on a folder.
void files_take(wchar_t *paths, wchar_t *to, bool move, bool same) { start(to && bin_named(to) ? TRASH : move ? MOVE : COPY, paths, to, same); }

// Moves the files, one path per line, to the Recycle Bin.
uint32_t sb_trash(const uint8_t *paths, size_t n) { return start(TRASH, widen(paths, n), widen(NULL, 0), false); }

// Puts things in the Recycle Bin back to where they were (0), or deletes them for good (1). Each path is one in the bin.
uint32_t sb_bin_do(uint32_t what, const uint8_t *paths, size_t n) { return start(what ? ERASE : RESTORE, widen(paths, n), widen(NULL, 0), false); }

// Renames files, a line with the path and one with the new name for each, as one operation. Those that make room for others come first.
uint32_t sb_rename(const uint8_t *path, size_t n, const uint8_t *name, size_t m) { return start(RENAME, widen(path, n), widen(name, m), false); }

// Makes a new folder (0) or an empty text file (1) with a name that is still free, and writes that name.
uint64_t sb_create(const uint8_t *dir, size_t n, uint32_t text, uint8_t *out, size_t cap) {
    wchar_t *d = widen(dir, n), p[1200], name[64];
    size_t k = d ? wcslen(d) : 0;
    uint64_t made = 0;
    for (int i = 1; k && k < 1000 && i < 1000 && !made; i++) {
        const wchar_t *what = text ? words_wide("New text document") : words_wide("New folder"), *end = text ? L".txt" : L"";
        if (i == 1) swprintf(name, 64, L"%ls%ls", what, end); else swprintf(name, 64, L"%ls (%d)%ls", what, i, end);
        swprintf(p, 1200, L"%ls%ls%ls", d, d[k - 1] == L'\\' ? L"" : L"\\", name);
        bool ok;
        if (text) {
            HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
            ok = h != INVALID_HANDLE_VALUE;
            if (ok) CloseHandle(h);
        } else ok = CreateDirectoryW(p, NULL);
        if (ok) {
            IShellItem *it;
            // Explorer would find out by itself, but sometimes only seconds later.
            SHChangeNotify(text ? SHCNE_CREATE : SHCNE_MKDIR, SHCNF_PATHW | SHCNF_FLUSHNOWAIT, p, NULL);
            made = (uint64_t)WideCharToMultiByte(CP_UTF8, 0, name, -1, (char *)out, (int)cap, NULL, NULL) - 1;
            Record *r = calloc(1, sizeof *r);
            if (r && SUCCEEDED(SHCreateItemFromParsingName(p, NULL, &IID_IShellItem, (void **)&it))) { r->kind = MADE; add(r, it, NULL); it->lpVtbl->Release(it); }
            keep(r, NEW);
        }
        else if (GetLastError() != ERROR_ALREADY_EXISTS && GetLastError() != ERROR_FILE_EXISTS) break;
    }
    free(d);
    return made;
}

static HGLOBAL block(const void *data, size_t n) {
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, n);
    void *p = g ? GlobalLock(g) : NULL;
    if (p) { memcpy(p, data, n); GlobalUnlock(g); }
    return g;
}

static void put(UINT format, HGLOBAL g) { if (g && !SetClipboardData(format, g)) GlobalFree(g); }

uint32_t files_put(wchar_t *paths, bool cut);

// Puts files on the clipboard the way Explorer does, to be copied or moved where they are pasted.
uint32_t sb_put(const uint8_t *paths, size_t n, uint32_t cut) {
    return files_put(widen(paths, n), cut);
}
uint32_t files_put(wchar_t *u, bool cut) {
    if (!u) return 0;
    size_t k = wcslen(u);
    for (size_t i = 0; i < k; i++) if (u[i] == L'\n') u[i] = 0;
    size_t bytes = sizeof(DROPFILES) + (k + 2) * sizeof *u;
    DROPFILES *d = calloc(1, bytes);
    uint32_t ok = 0;
    if (d && k && OpenClipboard(layer_window())) {
        DWORD effect = cut ? DROPEFFECT_MOVE : DROPEFFECT_COPY;
        d->pFiles = sizeof *d;
        d->fWide = TRUE;
        memcpy(d + 1, u, k * sizeof *u);
        EmptyClipboard();
        put(CF_HDROP, block(d, bytes));
        put(RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT), block(&effect, sizeof effect));
        CloseClipboard();
        ok = 1;
    }
    free(d); free(u);
    return ok;
}

void sb_put_text(const uint8_t *s, size_t n) {
    wchar_t *u = widen(s, n);
    if (u && OpenClipboard(layer_window())) {
        EmptyClipboard();
        put(CF_UNICODETEXT, block(u, (wcslen(u) + 1) * sizeof *u));
        CloseClipboard();
    }
    free(u);
}

uint32_t sb_can_paste(void) { return IsClipboardFormatAvailable(CF_HDROP) != 0; }

// The files on the clipboard, a line for each, whether they were cut, and whether they are in the folder already. With `take`
// they are about to be pasted.
static wchar_t *from_clipboard(wchar_t *to, bool *cut, bool *same, bool take) {
    wchar_t *paths = NULL;
    if (!OpenClipboard(layer_window())) return NULL;
    HDROP drop = (HDROP)GetClipboardData(CF_HDROP);
    HGLOBAL g = GetClipboardData(RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT));
    DWORD *effect = g ? GlobalLock(g) : NULL;
    if (effect) { *cut = (*effect & DROPEFFECT_MOVE) && !(*effect & DROPEFFECT_COPY); GlobalUnlock(g); }
    if (drop) {
        UINT count = DragQueryFileW(drop, 0xFFFFFFFF, NULL, 0);
        size_t room = 1, at = 0, k = wcslen(to);
        while (k > 3 && to[k - 1] == L'\\') to[--k] = 0;
        for (UINT i = 0; i < count; i++) room += DragQueryFileW(drop, i, NULL, 0) + 1;
        paths = calloc(room + 1, sizeof *paths);
        for (UINT i = 0; paths && i < count; i++) {
            UINT got = DragQueryFileW(drop, i, paths + at, (UINT)(room - at));
            const wchar_t *slash = wcsrchr(paths + at, L'\\');
            size_t dir_len = slash ? (size_t)(slash - (paths + at)) : 0;
            if (dir_len == 2) dir_len = 3;
            if (dir_len == k && !_wcsnicmp(paths + at, to, k)) *same = true;
            at += got;
            paths[at++] = L'\n';
        }
    }
    // What was cut can be pasted once. Cut files that already are where they are pasted stay as they are.
    if (paths && *cut && !*same && take) EmptyClipboard();
    CloseClipboard();
    return paths;
}

// Copies or moves the files on the clipboard into a folder. Returns 1 when an operation started.
uint32_t sb_paste(const uint8_t *dir, size_t n) {
    wchar_t *to = widen(dir, n);
    bool cut = false, same = false;
    wchar_t *paths = to ? from_clipboard(to, &cut, &same, true) : NULL;
    if (!paths || (cut && same)) { free(paths); free(to); return 0; }
    return start(cut ? MOVE : COPY, paths, to, same);
}

// One line per drive with a disk in it: path, label, bytes free, bytes in all, and 1 for the drive with Windows.
uint64_t sb_drives(uint8_t *out, size_t cap) {
    wchar_t all[256], home[MAX_PATH];
    size_t at = 0;
    DWORD mode;
    if (!GetLogicalDriveStringsW(256, all) || !GetWindowsDirectoryW(home, MAX_PATH)) return 0;
    SetThreadErrorMode(SEM_FAILCRITICALERRORS, &mode);
    for (wchar_t *d = all; *d; d += wcslen(d) + 1) {
        wchar_t label[MAX_PATH] = { 0 };
        char u[MAX_PATH * 3];
        ULARGE_INTEGER left, size;
        UINT type = GetDriveTypeW(d);
        // A computer that does not answer would hold this up for a long time.
        if (type == DRIVE_REMOTE) { uint64_t a = 0, b = 0; far_drive(d[0], label, MAX_PATH, &a, &b); left.QuadPart = a; size.QuadPart = b; }
        else if (!GetDiskFreeSpaceExW(d, &left, &size, NULL)) continue;
        else GetVolumeInformationW(d, label, MAX_PATH, NULL, NULL, NULL, NULL, 0);
        if (!*label) wcscpy(label, type == DRIVE_REMOVABLE ? L"\016USB drive\017" : L"\016Local Disk\017");
        WideCharToMultiByte(CP_UTF8, 0, label, -1, u, sizeof u, NULL, NULL);
        int k = snprintf((char *)out + at, cap - at, "%c:\\\t%s\t%llu\t%llu\t%d\n", (char)d[0], u, left.QuadPart, size.QuadPart, type == DRIVE_REMOTE ? 2 : d[0] == home[0]);
        if (k < 0 || (size_t)k >= cap - at) break;
        at += (size_t)k;
    }
    SetThreadErrorMode(mode, NULL);
    return at;
}

// The folders of the side pane, a line for each in the order Desktop, Downloads, Pictures, Documents, Music, Videos and
// OneDrive. Windows says where they are, because they can be moved, to OneDrive for example. A line is empty without one.
uint64_t sb_places(uint8_t *out, size_t cap) {
    const GUID *ids[] = { &FOLDERID_Desktop, &FOLDERID_Downloads, &FOLDERID_Pictures, &FOLDERID_Documents, &FOLDERID_Music, &FOLDERID_Videos, &FOLDERID_SkyDrive };
    size_t at = 0;
    for (int i = 0; i < 7; i++) {
        PWSTR p = NULL;
        if (SUCCEEDED(SHGetKnownFolderPath(ids[i], 0, NULL, &p)) && cap - at > wcslen(p) * 3 + 8 && *p) at += (size_t)WideCharToMultiByte(CP_UTF8, 0, p, (int)wcslen(p), (char *)out + at, (int)(cap - at), NULL, NULL);
        CoTaskMemFree(p);
        if (at < cap) out[at++] = '\n';
    }
    return at;
}

// ---- What is pinned to Quick access ----

static char *volatile pins;
static volatile LONG pins_asked;

// Windows needs a tenth of a second or more for this list, so it is read on a thread. A line for each: D or F, whether
// it is pinned (folders that are used often are in the list too), and the path.
static DWORD WINAPI pins_read(void *unused) {
    (void)unused;
    const size_t cap = 65536;
    char *s = malloc(cap);
    size_t at = 0;
    bool ok = false;
    wchar_t test[MAX_PATH];
    if (s && GetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_PINS", test, MAX_PATH)) {
        FILE *f = _wfopen(test, L"rb");
        if (f) { at = fread(s, 1, cap - 2, f); fclose(f); ok = true; }
    } else if (s && SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED))) {
        static const PROPERTYKEY key = { { 0x30c8eef4, 0xa832, 0x41e2, { 0xab, 0x32, 0xe3, 0xc3, 0xca, 0x28, 0xfd, 0x29 } }, 4 }; // System.Home.IsPinned
        IShellItem *quick = NULL, *i;
        IEnumShellItems *e = NULL;
        ok = SUCCEEDED(SHCreateItemFromParsingName(L"shell:::{679f85cb-0220-4080-b29b-5540cc05aab6}", NULL, &IID_IShellItem, (void **)&quick))
            && SUCCEEDED(IShellItem_BindToHandler(quick, NULL, &BHID_EnumItems, &IID_IEnumShellItems, (void **)&e));
        while (ok && IEnumShellItems_Next(e, 1, &i, NULL) == S_OK) {
            IShellItem2 *more;
            BOOL pinned = FALSE;
            SFGAOF is = 0;
            PWSTR p = NULL;
            if (SUCCEEDED(IShellItem_QueryInterface(i, &IID_IShellItem2, (void **)&more))) { IShellItem2_GetBool(more, &key, &pinned); IShellItem2_Release(more); }
            IShellItem_GetAttributes(i, SFGAO_FOLDER | SFGAO_STREAM, &is);
            // A ZIP archive is both, and a file here.
            bool dir = (is & SFGAO_FOLDER) && !(is & SFGAO_STREAM);
            if ((dir || pinned) && SUCCEEDED(IShellItem_GetDisplayName(i, SIGDN_FILESYSPATH, &p)) && cap - at > wcslen(p) * 3 + 8) {
                at += (size_t)snprintf(s + at, cap - at, "%c\t%d\t", dir ? 'D' : 'F', pinned != 0);
                at += (size_t)WideCharToMultiByte(CP_UTF8, 0, p, (int)wcslen(p), s + at, (int)(cap - at), NULL, NULL);
                s[at++] = '\n';
            }
            CoTaskMemFree(p);
            IShellItem_Release(i);
        }
        if (e) IEnumShellItems_Release(e);
        if (quick) IShellItem_Release(quick);
        CoUninitialize();
    }
    if (ok) {
        s[at] = 0;
        free(InterlockedExchangePointer((void *volatile *)&pins, s));
        PostMessageW(layer_window(), WM_APP + 13, 0, 0); // MSG_FEED
    } else free(s);
    InterlockedExchange(&pins_asked, 0);
    return 0;
}
void sb_pins_ask(void) {
    if (InterlockedExchange(&pins_asked, 1)) return;
    HANDLE t = CreateThread(NULL, 0, pins_read, NULL, 0, NULL);
    if (t) CloseHandle(t); else pins_asked = 0;
}
// The list with a line break in front, or nothing when there is no new one.
uint64_t sb_pins_news(uint8_t *out, size_t cap) {
    char *s = InterlockedExchangePointer((void *volatile *)&pins, NULL);
    if (!s) return 0;
    size_t n = min(strlen(s), cap - 1);
    out[0] = '\n';
    memcpy(out + 1, s, n);
    free(s);
    return n + 1;
}

void sb_terminal(const uint8_t *dir, size_t n) {
    wchar_t *d = widen(dir, n);
    if (d && (INT_PTR)ShellExecuteW(NULL, NULL, L"wt.exe", L"-d .", d, SW_SHOWNORMAL) <= 32) ShellExecuteW(NULL, NULL, L"powershell.exe", NULL, d, SW_SHOWNORMAL);
    free(d);
}

void sb_properties(const uint8_t *path, size_t n) {
    wchar_t *p = widen(path, n);
    if (p) SHObjectProperties(layer_window(), SHOP_FILEPATH, p, NULL);
    free(p);
}

// Asks which program shall open a file. Windows' own window for that waits for an answer, so it has a thread.
static DWORD WINAPI open_with(void *arg) {
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    OPENASINFO i = { .pcszFile = arg, .oaifInFlags = OAIF_ALLOW_REGISTRATION | OAIF_REGISTER_EXT | OAIF_EXEC };
    SHOpenWithDialog(NULL, &i);
    CoUninitialize();
    free(arg);
    return 0;
}
void sb_open_with(const uint8_t *path, size_t n) {
    wchar_t *p = widen(path, n);
    HANDLE t = p && *p ? CreateThread(NULL, 0, open_with, p, 0, NULL) : NULL;
    if (t) CloseHandle(t); else free(p);
}

// ---- Shortcuts ----

typedef struct { HWND win; wchar_t *paths, *to; } Links;

static bool link_to(const wchar_t *path, const wchar_t *dir, Record *r) {
    wchar_t name[MAX_PATH], p[1300];
    const wchar_t *last = PathFindFileNameW(path), *end = wcsrchr(last, L'.');
    bool link = end && !_wcsicmp(end, L".lnk"), ok = false;
    // A drive has no name of its own.
    if (wcslen(path) <= 3) swprintf(name, MAX_PATH, L"%ls %lc", words_wide("Drive"), path[0]); else wcsncpy(name, last, 200)[200] = 0;
    if (link) name[wcslen(name) - 4] = 0;
    size_t k = wcslen(dir);
    IShellLinkW *l = NULL;
    IPersistFile *f = NULL;
    if (k > 1000 || FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&l))) return false;
    if (!link && SUCCEEDED(l->lpVtbl->SetPath(l, path)) && SUCCEEDED(l->lpVtbl->QueryInterface(l, &IID_IPersistFile, (void **)&f))) {
        wchar_t *in = GetFileAttributesW(path) & FILE_ATTRIBUTE_DIRECTORY ? NULL : folder_of(path);
        if (in) l->lpVtbl->SetWorkingDirectory(l, in);
        free(in);
    }
    for (int i = 1; (link || f) && i < 1000 && !ok; i++) {
        wchar_t more[16] = L"";
        if (i > 1) swprintf(more, 16, L" (%d)", i);
        swprintf(p, 1300, L"%ls%ls%ls - Shortcut%ls.lnk", dir, k && dir[k - 1] == L'\\' ? L"" : L"\\", name, more);
        // A shortcut to a shortcut is a copy of it.
        if (link) { ok = CopyFileW(path, p, TRUE); if (!ok && GetLastError() != ERROR_FILE_EXISTS) break; }
        else {
            HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
            if (h == INVALID_HANDLE_VALUE) { if (GetLastError() != ERROR_FILE_EXISTS) break; continue; }
            CloseHandle(h);
            ok = SUCCEEDED(f->lpVtbl->Save(f, p, TRUE));
            if (!ok) { DeleteFileW(p); break; }
        }
    }
    if (f) f->lpVtbl->Release(f);
    l->lpVtbl->Release(l);
    IShellItem *it;
    if (ok && SUCCEEDED(SHCreateItemFromParsingName(p, NULL, &IID_IShellItem, (void **)&it))) { add(r, it, NULL); it->lpVtbl->Release(it); }
    return ok;
}

static DWORD WINAPI make_links(void *arg) {
    Links *j = arg;
    Record *r = calloc(1, sizeof *r);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (r) r->kind = MADE;
    for (wchar_t *p = j->paths; r && *p;) {
        wchar_t *e = wcschr(p, L'\n');
        if (e) *e = 0;
        if (*p) link_to(p, j->to, r);
        if (!e) break;
        p = e + 1;
    }
    if (r) keep(r, NEW);
    InterlockedDecrement(&running);
    InterlockedIncrement(&finished);
    CoUninitialize();
    layer_job_done(j->win);
    free(j->paths); free(j->to); free(j);
    return 0;
}

// Makes shortcuts in a folder, to files or, without any, to those on the clipboard.
uint32_t sb_links(const uint8_t *paths, size_t n, const uint8_t *dir, size_t m) {
    bool cut = false, same = false;
    Links *j = calloc(1, sizeof *j);
    if (!j) return 0;
    j->to = widen(dir, m);
    j->paths = n ? widen(paths, n) : j->to ? from_clipboard(j->to, &cut, &same, false) : NULL;
    HANDLE t = NULL;
    if (j->to && j->paths) {
        j->win = layer_job();
        InterlockedIncrement(&running);
        t = CreateThread(NULL, 0, make_links, j, 0, NULL);
        if (!t) { InterlockedDecrement(&running); layer_job_done(j->win); }
    }
    if (!t) { free(j->paths); free(j->to); free(j); return 0; }
    CloseHandle(t);
    return 1;
}
