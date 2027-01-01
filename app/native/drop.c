// Files that are dragged onto the bar, and files that are dragged out of it. Only their places are kept. A folder window
// copies or moves what is dropped on it.
#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <ole2.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

HWND layer_here(void);
bool layer_glass(void);
void files_take(const wchar_t *paths, const wchar_t *to, bool move, bool same);
bool layer_drag(int screen_x, int screen_y, int how);

static wchar_t *dropped;    // one path in each line
static bool files, outward; // whether files are over the bar, and whether they come from the bar itself

static HRESULT STDMETHODCALLTYPE ask(IDropTarget *me, REFIID id, void **out) {
    bool ok = IsEqualIID(id, &IID_IUnknown) || IsEqualIID(id, &IID_IDropTarget);
    *out = ok ? me : NULL;
    return ok ? S_OK : E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE count(IDropTarget *me) { (void)me; return 1; }

// ---- Onto a folder window ----

static wchar_t *carried;        // what is dragged over it, one path in each line
static wchar_t aim[1024];       // the folder under the pointer, as Blood says
static ULONGLONG aimed;         // since when it is that one
static IDropTargetHelper *shade; // draws what Windows shows beside the pointer

static wchar_t *paths_in(IDataObject *d) {
    FORMATETC f = { CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    STGMEDIUM m;
    if (FAILED(IDataObject_GetData(d, &f, &m))) return NULL;
    HDROP h = m.hGlobal;
    UINT n = DragQueryFileW(h, 0xFFFFFFFF, NULL, 0);
    size_t room = 1, at = 0;
    for (UINT i = 0; i < n; i++) room += DragQueryFileW(h, i, NULL, 0) + 2;
    wchar_t *all = malloc(room * sizeof *all);
    if (all) {
        for (UINT i = 0; i < n; i++) { at += DragQueryFileW(h, i, all + at, (UINT)(room - at)); all[at++] = L'\n'; }
        all[at] = 0;
    }
    ReleaseStgMedium(&m);
    return all;
}

// The folder that dragged files would go to, or none. Returns for how many milliseconds it has been that one.
uint32_t sb_aim(const uint8_t *s, size_t n) {
    wchar_t to[1024];
    to[n && n < 3000 ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, to, 1023) : 0] = 0;
    if (wcscmp(to, aim) || !aimed) { wcscpy(aim, to); aimed = GetTickCount64(); }
    return (uint32_t)(GetTickCount64() - aimed);
}

// Copying or moving, as in Windows: moving on the same drive and copying to another, unless a key says otherwise.
static DWORD choose(DWORD keys, DWORD may, bool *same) {
    size_t k = wcslen(aim);
    bool all_here = true, move;
    *same = false;
    if (!carried || !*carried || !k) return DROPEFFECT_NONE;
    if (!wcscmp(aim, L"::bin")) return may & DROPEFFECT_MOVE ? DROPEFFECT_MOVE : DROPEFFECT_NONE;
    if (k > 3 && aim[k - 1] == L'\\') k--;
    move = keys & MK_CONTROL ? false : keys & MK_SHIFT ? true : !_wcsnicmp(carried, aim, 2) && aim[1] == L':';
    if (!(may & DROPEFFECT_MOVE)) move = false; else if (!(may & DROPEFFECT_COPY)) move = true;
    for (wchar_t *p = carried, *e; (e = wcschr(p, L'\n')); p = e + 1) {
        size_t n = (size_t)(e - p), dir = n;
        // A folder cannot go into itself.
        if (n <= k && !_wcsnicmp(p, aim, n) && (n == k || aim[n] == L'\\')) return DROPEFFECT_NONE;
        while (dir && p[dir - 1] != L'\\') dir--;
        if (dir > 3) dir--;
        if (dir == k && !_wcsnicmp(p, aim, k)) *same = true; else all_here = false;
    }
    if (move && all_here) return DROPEFFECT_NONE;
    return move ? DROPEFFECT_MOVE : DROPEFFECT_COPY;
}

static HRESULT STDMETHODCALLTYPE f_over(IDropTarget *me, DWORD keys, POINTL p, DWORD *e) {
    (void)me;
    bool same;
    if (carried) layer_drag(p.x, p.y, 1);
    *e = choose(keys, *e, &same);
    if (shade) IDropTargetHelper_DragOver(shade, (&(POINT){ p.x, p.y }), *e);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE f_enter(IDropTarget *me, IDataObject *d, DWORD keys, POINTL p, DWORD *e) {
    DWORD may = *e;
    free(carried);
    carried = paths_in(d);
    if (!shade) CoCreateInstance(&CLSID_DragDropHelper, NULL, CLSCTX_INPROC_SERVER, &IID_IDropTargetHelper, (void **)&shade);
    if (shade) IDropTargetHelper_DragEnter(shade, layer_here(), d, (&(POINT){ p.x, p.y }), may);
    return f_over(me, keys, p, e);
}
static void f_end(void) { free(carried); carried = NULL; *aim = 0; aimed = 0; layer_drag(0, 0, 0); }
static HRESULT STDMETHODCALLTYPE f_leave(IDropTarget *me) { (void)me; if (shade) IDropTargetHelper_DragLeave(shade); f_end(); return S_OK; }
static HRESULT STDMETHODCALLTYPE f_drop(IDropTarget *me, IDataObject *d, DWORD keys, POINTL p, DWORD *e) {
    (void)me;
    bool same;
    if (carried) layer_drag(p.x, p.y, 1);
    *e = choose(keys, *e, &same);
    if (shade) IDropTargetHelper_Drop(shade, d, (&(POINT){ p.x, p.y }), *e);
    if (*e != DROPEFFECT_NONE) {
        bool move = *e == DROPEFFECT_MOVE;
        wchar_t *to = _wcsdup(aim);
        size_t k = to ? wcslen(to) : 0;
        if (k > 3 && to[k - 1] == L'\\') to[k - 1] = 0;
        if (to) files_take(carried, to, move, same);
        free(to); free(carried);
        carried = NULL;
        // The files are moved here, so the program they come from must not delete them. It is told that nothing was moved.
        if (move) {
            HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DWORD));
            FORMATETC f = { (CLIPFORMAT)RegisterClipboardFormatW(CFSTR_PERFORMEDDROPEFFECT), NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
            STGMEDIUM m = { .tymed = TYMED_HGLOBAL, .hGlobal = g };
            if (g && FAILED(IDataObject_SetData(d, &f, &m, TRUE))) GlobalFree(g);
            *e = DROPEFFECT_NONE;
        }
    }
    f_end();
    return S_OK;
}
static IDropTargetVtbl f_table = { ask, count, count, f_enter, f_over, f_leave, f_drop };
static IDropTarget f_target = { &f_table };

// ---- Onto the bar ----

static DWORD effect(DWORD may) { return !files || outward ? DROPEFFECT_NONE : may & DROPEFFECT_COPY ? DROPEFFECT_COPY : may & DROPEFFECT_LINK; }

static HRESULT STDMETHODCALLTYPE enter(IDropTarget *me, IDataObject *d, DWORD keys, POINTL p, DWORD *e) {
    (void)me; (void)keys;
    FORMATETC f = { CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    files = IDataObject_QueryGetData(d, &f) == S_OK;
    *e = effect(*e);
    if (*e) layer_drag(p.x, p.y, 1);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE over(IDropTarget *me, DWORD keys, POINTL p, DWORD *e) { (void)me; (void)keys; *e = effect(*e); if (*e) layer_drag(p.x, p.y, 1); return S_OK; }
static HRESULT STDMETHODCALLTYPE leave(IDropTarget *me) { (void)me; if (files && !outward) layer_drag(0, 0, 0); files = false; return S_OK; }
static HRESULT STDMETHODCALLTYPE drop(IDropTarget *me, IDataObject *d, DWORD keys, POINTL p, DWORD *e) {
    (void)me; (void)keys;
    FORMATETC f = { CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    STGMEDIUM m;
    *e = effect(*e);
    files = false;
    if (!*e || FAILED(IDataObject_GetData(d, &f, &m))) return S_OK;
    HDROP h = m.hGlobal;
    UINT n = DragQueryFileW(h, 0xFFFFFFFF, NULL, 0);
    size_t room = 1, at = 0;
    for (UINT i = 0; i < n; i++) room += DragQueryFileW(h, i, NULL, 0) + 2;
    free(dropped);
    dropped = malloc(room * sizeof *dropped);
    if (dropped) {
        for (UINT i = 0; i < n; i++) { at += DragQueryFileW(h, i, dropped + at, (UINT)(room - at)); dropped[at++] = L'\n'; }
        dropped[at] = 0;
    }
    ReleaseStgMedium(&m);
    layer_drag(p.x, p.y, 2);
    return S_OK;
}
static IDropTargetVtbl table = { ask, count, count, enter, over, leave, drop };
static IDropTarget target = { &table };

void drop_open(HWND h) { RegisterDragDrop(h, layer_glass() ? &target : &f_target); }
void drop_close(HWND h) { RevokeDragDrop(h); }

uint64_t sb_dropped(uint8_t *out, size_t cap) {
    uint64_t n = 0;
    // Too many paths for the room there is are cut at the end of a line.
    if (dropped) for (wchar_t *p = dropped, *e; (e = wcschr(p, L'\n')); p = e + 1) {
        int k = WideCharToMultiByte(CP_UTF8, 0, p, (int)(e - p + 1), (char *)out + n, (int)(cap - n), NULL, NULL);
        if (k <= 0) break;
        n += (uint64_t)k;
    }
    free(dropped); dropped = NULL;
    return n;
}

static uint32_t drag(const uint8_t *paths, size_t n, DWORD may) {
    wchar_t *u = calloc(n + 2, sizeof *u);
    UINT got = 0, most = 1;
    DWORD e = 0;
    IShellItemArray *all = NULL;
    IDataObject *d = NULL;
    for (size_t i = 0; i < n; i++) most += paths[i] == '\n';
    PIDLIST_ABSOLUTE *ids = calloc(most, sizeof *ids);
    if (!u || !ids) { free(u); free(ids); return 0; }
    if (n) MultiByteToWideChar(CP_UTF8, 0, (const char *)paths, (int)n, u, (int)n);
    for (wchar_t *p = u; *p && got < most;) {
        wchar_t *end = wcspbrk(p, L"\r\n");
        if (end) *end = 0;
        if (*p && SUCCEEDED(SHParseDisplayName(p, NULL, &ids[got], 0, NULL))) got++;
        if (!end) break;
        p = end + 1;
    }
    if (got && SUCCEEDED(SHCreateShellItemArrayFromIDLists(got, (PCIDLIST_ABSOLUTE_ARRAY)ids, &all)) && SUCCEEDED(IShellItemArray_BindToHandler(all, NULL, &BHID_DataObject, &IID_IDataObject, (void **)&d))) {
        outward = layer_glass();
        ReleaseCapture();
        if (SHDoDragDrop(layer_here(), d, NULL, may, &e) != DRAGDROP_S_DROP) e = 0;
        outward = false;
    }
    if (d) IDataObject_Release(d);
    if (all) IShellItemArray_Release(all);
    for (UINT i = 0; i < got; i++) CoTaskMemFree((void *)ids[i]);
    free(ids); free(u);
    return e != 0;
}
// Drags files, one path in each line, out of the bar until the button is let go. Returns 1 when something took them.
// They are only copied or linked, never moved, because the panel keeps their places.
uint32_t sb_drag_out(const uint8_t *paths, size_t n) { return drag(paths, n, DROPEFFECT_COPY | DROPEFFECT_LINK); }

// The same out of a folder window. It starts once Blood waits for the next event, because the files can also be dropped
// on the window itself, which has to be painted meanwhile.
bool drop_due;
static uint8_t *due;
static size_t due_n;
void sb_drag_files(const uint8_t *paths, size_t n) {
    free(due);
    due = malloc(n + 1);
    due_n = n;
    if (due) { memcpy(due, paths, n); drop_due = true; }
}
void drop_run(void) {
    drop_due = false;
    drag(due, due_n, DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK);
    free(due); due = NULL;
    layer_drag(0, 0, 3);
}
