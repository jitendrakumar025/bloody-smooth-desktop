// What the desktop shows: which files are under the pointer, how large the icons are and how they are sorted. All of it is
// asked from Explorer, which can take a moment, so only threads of their own come here, never the bar or the mouse.
#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <exdisp.h>
#include <oleacc.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

HWND desk_under(void);
POINT desk_at(void);
enum { ARRANGE = 1, SNAP = 2, HIDDEN = 4 };

static SRWLOCK lock = SRWLOCK_INIT;
static struct { int32_t view, size, flags, sort, down, count; wchar_t *files; } seen; // files: "d" or "f", a tab and the path, one per line

static const wchar_t *test_dir(void) { static wchar_t d[MAX_PATH]; return GetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_DESK_DIR", d, MAX_PATH) ? d : NULL; }
static bool pretend(void) { return GetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_DESK", NULL, 0) != 0; }

// The view of the desktop. In a test it is the one of the folder window that stands for the desktop.
static IFolderView2 *view_of(void) {
    IShellWindows *all = NULL;
    IDispatch *d = NULL;
    IFolderView2 *v = NULL;
    if (FAILED(CoCreateInstance(&CLSID_ShellWindows, NULL, CLSCTX_ALL, &IID_IShellWindows, (void **)&all))) return NULL;
    if (!pretend()) {
        VARIANT where = { .vt = VT_I4, .lVal = CSIDL_DESKTOP }, none = { .vt = VT_EMPTY };
        long h = 0;
        if (IShellWindows_FindWindowSW(all, &where, &none, SWC_DESKTOP, &h, SWFO_NEEDDISPATCH, &d) != S_OK) d = NULL;
    } else {
        long n = 0;
        IShellWindows_get_Count(all, &n);
        for (long i = 0; i < n && !d; i++) {
            VARIANT at = { .vt = VT_I4, .lVal = i };
            IDispatch *one = NULL;
            IWebBrowser2 *b = NULL;
            SHANDLE_PTR h = 0;
            if (IShellWindows_Item(all, at, &one) != S_OK || !one) continue;
            if (SUCCEEDED(IDispatch_QueryInterface(one, &IID_IWebBrowser2, (void **)&b))) { IWebBrowser2_get_HWND(b, &h); IWebBrowser2_Release(b); }
            if ((HWND)h == desk_under()) d = one; else IDispatch_Release(one);
        }
    }
    IShellWindows_Release(all);
    if (!d) return NULL;
    IServiceProvider *p = NULL;
    IShellBrowser *b = NULL;
    IShellView *s = NULL;
    if (SUCCEEDED(IDispatch_QueryInterface(d, &IID_IServiceProvider, (void **)&p)) && SUCCEEDED(IServiceProvider_QueryService(p, &SID_STopLevelBrowser, &IID_IShellBrowser, (void **)&b))
        && SUCCEEDED(IShellBrowser_QueryActiveShellView(b, &s))) IShellView_QueryInterface(s, &IID_IFolderView2, (void **)&v);
    if (s) IShellView_Release(s);
    if (b) IShellBrowser_Release(b);
    if (p) IServiceProvider_Release(p);
    IDispatch_Release(d);
    return v;
}

// ---- What is there ----

static const PROPERTYKEY columns[] = { // name, size, type and date
    { { 0xB725F130, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 10 }, { { 0xB725F130, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 12 },
    { { 0xB725F130, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 4 }, { { 0xB725F130, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 14 } };

static int sorted(IFolderView2 *v, bool *down) {
    SORTCOLUMN c = { 0 };
    *down = false;
    if (FAILED(IFolderView2_GetSortColumns(v, &c, 1))) return 0;
    *down = c.direction == SORT_DESCENDING;
    for (int i = 0; i < 4; i++) if (c.propkey.pid == columns[i].pid && IsEqualGUID(&c.propkey.fmtid, &columns[i].fmtid)) return i + 1;
    return 0;
}

// Whether a file lies on the desktop itself. Icons like that of the user's folder have a path too, but one of a folder
// that nobody means to rename or delete from here.
static bool lies_here(const wchar_t *path) {
    const wchar_t *test = test_dir(), *slash = wcsrchr(path, L'\\');
    size_t k = slash ? (size_t)(slash - path) : 0;
    if (!k) return false;
    if (test) return wcslen(test) == k && !_wcsnicmp(path, test, k);
    const GUID *own[] = { &FOLDERID_Desktop, &FOLDERID_PublicDesktop };
    bool here = false;
    for (int i = 0; i < 2 && !here; i++) {
        wchar_t *p = NULL;
        if (SUCCEEDED(SHGetKnownFolderPath(own[i], 0, NULL, &p))) here = wcslen(p) == k && !_wcsnicmp(path, p, k);
        CoTaskMemFree(p);
    }
    return here;
}

// The picked files, when all of them lie on the desktop and the one that was clicked is among them.
static wchar_t *picked(IFolderView2 *v, const wchar_t *clicked, int32_t *count) {
    IShellItemArray *all = NULL;
    DWORD n = 0;
    *count = 0;
    if (IFolderView2_GetSelection(v, FALSE, &all) != S_OK || !all) return NULL;
    IShellItemArray_GetCount(all, &n);
    size_t room = 1, at = 0;
    wchar_t *out = NULL;
    bool good = n > 0 && n <= 1000, among = false;
    for (DWORD i = 0; i < n && good; i++) {
        IShellItem *it = NULL;
        wchar_t *path = NULL, *name = NULL;
        SFGAOF is = 0;
        good = SUCCEEDED(IShellItemArray_GetItemAt(all, i, &it)) && SUCCEEDED(IShellItem_GetDisplayName(it, SIGDN_FILESYSPATH, &path)) && lies_here(path);
        if (good) {
            if (SUCCEEDED(IShellItem_GetDisplayName(it, SIGDN_NORMALDISPLAY, &name)) && !wcscmp(name, clicked)) among = true;
            DWORD a = GetFileAttributesW(path);
            is = a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_DIRECTORY;
            size_t k = wcslen(path) + 4;
            wchar_t *more = realloc(out, (room + k) * sizeof *out);
            if (more) { out = more; room += k; at += (size_t)swprintf(out + at, room - at, L"%ls%lc\t%ls", at ? L"\n" : L"", is ? L'd' : L'f', path); } else good = false;
        }
        CoTaskMemFree(path); CoTaskMemFree(name);
        if (it) IShellItem_Release(it);
    }
    IShellItemArray_Release(all);
    if (!good || !among) { free(out); return NULL; }
    *count = (int32_t)n;
    return out;
}

// What is at the place of the click: 0 for nothing but the desktop, 1 for files the menu is for, 2 for anything else, which
// is left to Windows. A file that was not picked is picked, as with a click on it.
int desk_find(void) {
    HMODULE m = LoadLibraryExW(L"oleacc.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    HRESULT(WINAPI *from_point)(POINT, IAccessible **, VARIANT *) = m ? (HRESULT(WINAPI *)(POINT, IAccessible **, VARIANT *))(void *)GetProcAddress(m, "AccessibleObjectFromPoint") : NULL;
    IAccessible *a = NULL;
    VARIANT child = { 0 }, role = { 0 }, state = { 0 };
    int what = 2;
    if (from_point && SUCCEEDED(from_point(desk_at(), &a, &child)) && a) {
        bool known = SUCCEEDED(IAccessible_get_accRole(a, child, &role)) && role.vt == VT_I4;
        // The picture and the name of a file can be parts of their own.
        IAccessible *cur = a;
        IAccessible_AddRef(cur);
        for (int i = 0; i < 2 && known && child.vt == VT_I4 && child.lVal == CHILDID_SELF && role.lVal != ROLE_SYSTEM_LISTITEM; i++) {
            IDispatch *d = NULL;
            IAccessible *up = NULL;
            VARIANT r = { 0 };
            if (IAccessible_get_accParent(cur, &d) != S_OK || !d) break;
            IDispatch_QueryInterface(d, &IID_IAccessible, (void **)&up);
            IDispatch_Release(d);
            if (!up) break;
            IAccessible_Release(cur);
            cur = up;
            if (SUCCEEDED(IAccessible_get_accRole(up, child, &r)) && r.vt == VT_I4 && r.lVal == ROLE_SYSTEM_LISTITEM) { IAccessible_Release(a); a = up; IAccessible_AddRef(a); role = r; }
        }
        IAccessible_Release(cur);
        if (known) what = role.lVal == ROLE_SYSTEM_LISTITEM ? 1 : 0;
    }
    IFolderView2 *v = what == 2 ? NULL : view_of();
    wchar_t *files = NULL;
    int32_t count = 0;
    if (what == 1) {
        BSTR name = NULL;
        bool ok = v && SUCCEEDED(IAccessible_get_accName(a, child, &name)) && name;
        if (ok && !(SUCCEEDED(IAccessible_get_accState(a, child, &state)) && state.vt == VT_I4 && state.lVal & STATE_SYSTEM_SELECTED)) ok = SUCCEEDED(IAccessible_accSelect(a, SELFLAG_TAKEFOCUS | SELFLAG_TAKESELECTION, child));
        for (int i = 0; ok && i < 12 && !(files = picked(v, name, &count)); i++) Sleep(15);
        SysFreeString(name);
        if (!files) what = 2;
    } else if (what == 0 && v) IFolderView2_SelectItem(v, -1, SVSI_DESELECTOTHERS);
    if (a) IAccessible_Release(a);
    if (m) FreeLibrary(m);
    int32_t size = 0, flags = 0, sort = 0;
    bool down = false;
    if (v && what != 2) {
        FOLDERVIEWMODE mode;
        DWORD f = 0;
        IFolderView2_GetViewModeAndIconSize(v, &mode, (int *)&size);
        IFolderView2_GetCurrentFolderFlags(v, &f);
        flags = (f & FWF_AUTOARRANGE ? ARRANGE : 0) | (f & FWF_SNAPTOGRID ? SNAP : 0) | (f & FWF_NOICONS ? HIDDEN : 0);
        sort = sorted(v, &down);
    }
    AcquireSRWLockExclusive(&lock);
    free(seen.files);
    seen.view = v != NULL; seen.size = size; seen.flags = flags; seen.sort = sort; seen.down = down; seen.count = count; seen.files = files;
    ReleaseSRWLockExclusive(&lock);
    if (v) IFolderView2_Release(v);
    return what;
}

// What the last click found: whether the view is known, the size of the icons, 1 for arranged by themselves, 2 for a grid
// and 4 for no icons, the column they are sorted by from 1, whether from the end, and how many files are picked.
void sb_desk_about(int32_t *out, size_t n) {
    AcquireSRWLockShared(&lock);
    int32_t all[] = { seen.view, seen.size, seen.flags, seen.sort, seen.down, seen.count };
    ReleaseSRWLockShared(&lock);
    memcpy(out, all, (n < 6 ? n : 6) * sizeof *out);
}
uint64_t sb_desk_files(uint8_t *out, size_t cap) {
    AcquireSRWLockShared(&lock);
    int n = seen.files ? WideCharToMultiByte(CP_UTF8, 0, seen.files, (int)wcslen(seen.files), (char *)out, (int)cap, NULL, NULL) : 0;
    ReleaseSRWLockShared(&lock);
    return (uint64_t)n;
}

// ---- Changing it ----

typedef struct { uint32_t what; int32_t value; wchar_t name[300]; } Wish;
enum { ICONS = 1, FLAG, SORT, REFRESH, RENAME, NAME_NEW };

// The child of the desktop's folder with a name.
static PIDLIST_RELATIVE child_of(const wchar_t *name) {
    IShellFolder *f = NULL;
    PIDLIST_RELATIVE id = NULL;
    const wchar_t *test = test_dir();
    if (test) {
        PIDLIST_ABSOLUTE dir = NULL;
        if (SUCCEEDED(SHParseDisplayName(test, NULL, &dir, 0, NULL))) SHBindToObject(NULL, dir, NULL, &IID_IShellFolder, (void **)&f);
        ILFree(dir);
    } else SHGetDesktopFolder(&f);
    if (!f) return NULL;
    if (FAILED(IShellFolder_ParseDisplayName(f, NULL, NULL, (wchar_t *)name, NULL, &id, NULL))) id = NULL;
    IShellFolder_Release(f);
    return id;
}

// The number of the item with a name in the view, or -1. New ones are at the end.
static int index_of(IFolderView2 *v, const wchar_t *name) {
    int n = 0, at = -1;
    IFolderView2_ItemCount(v, SVGIO_ALLVIEW, &n);
    for (int i = n - 1; i >= 0 && at < 0; i--) {
        IShellItem *one = NULL;
        wchar_t *s = NULL;
        if (FAILED(IFolderView2_GetItem(v, i, &IID_IShellItem, (void **)&one))) continue;
        if (SUCCEEDED(IShellItem_GetDisplayName(one, SIGDN_PARENTRELATIVEPARSING, &s)) && !_wcsicmp(s, name)) at = i;
        CoTaskMemFree(s);
        IShellItem_Release(one);
    }
    return at;
}

// Puts what was just made where the click was and lets a name be typed. Explorer hears of new files a little later.
static void name_new(IFolderView2 *v, const wchar_t *name) {
    IShellView *s = NULL;
    HWND h = NULL;
    POINT p = desk_at(), step = { 0 };
    PIDLIST_RELATIVE id = child_of(name);
    if (SUCCEEDED(IFolderView2_QueryInterface(v, &IID_IShellView, (void **)&s))) { IShellView_GetWindow(s, &h); IShellView_Release(s); }
    if (h) ScreenToClient(h, &p);
    IFolderView2_GetSpacing(v, &step);
    p.x -= step.x / 2; p.y -= step.y / 3;
    if (p.x < 0) p.x = 0;
    if (p.y < 0) p.y = 0;
    for (int i = 0; id && i < 40; i++) {
        PCUITEMID_CHILD one = (PCUITEMID_CHILD)id;
        if (index_of(v, name) >= 0) {
            if (h) IFolderView2_SelectAndPositionItems(v, 1, &one, &p, SVSI_POSITIONITEM);
            IFolderView2_SelectAndPositionItems(v, 1, &one, NULL, SVSI_SELECT | SVSI_DESELECTOTHERS | SVSI_FOCUSED | SVSI_ENSUREVISIBLE | SVSI_EDIT);
            break;
        }
        Sleep(50);
    }
    ILFree((PIDLIST_RELATIVE)id);
}

static DWORD WINAPI change(void *arg) {
    Wish *w = arg;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IFolderView2 *v = view_of();
    if (v) {
        DWORD f = 0;
        if (w->what == ICONS) IFolderView2_SetViewModeAndIconSize(v, FVM_ICON, w->value);
        else if (w->what == FLAG) {
            DWORD bit = w->value == ARRANGE ? FWF_AUTOARRANGE : w->value == SNAP ? FWF_SNAPTOGRID : FWF_NOICONS;
            if (SUCCEEDED(IFolderView2_GetCurrentFolderFlags(v, &f))) IFolderView2_SetCurrentFolderFlags(v, bit, ~f & bit);
        } else if (w->what == SORT && w->value >= 1 && w->value <= 4) {
            bool down;
            int was = sorted(v, &down);
            // Large and new ones come first. The same column again turns the order around.
            down = was == w->value ? !down : w->value == 2 || w->value == 4;
            SORTCOLUMN c = { columns[w->value - 1], down ? SORT_DESCENDING : SORT_ASCENDING };
            IFolderView2_SetSortColumns(v, &c, 1);
        } else if (w->what == REFRESH) {
            IShellView *s = NULL;
            if (SUCCEEDED(IFolderView2_QueryInterface(v, &IID_IShellView, (void **)&s))) { IShellView_Refresh(s); IShellView_Release(s); }
        } else if (w->what == RENAME) IFolderView2_DoRename(v);
        // Without icons there is nothing to see of a field for the name, and keys would go into it.
        else if (w->what == NAME_NEW && SUCCEEDED(IFolderView2_GetCurrentFolderFlags(v, &f)) && !(f & FWF_NOICONS)) name_new(v, w->name);
        IFolderView2_Release(v);
    }
    CoUninitialize();
    free(w);
    return 0;
}

// The size of the icons (1), turning a flag around (2), a column to sort by (3), reading all again (4), a new name for what
// is picked (5), or for what was just made and has this name (6).
void sb_desk_do(uint32_t what, int32_t value, const uint8_t *name, size_t n) {
    Wish *w = calloc(1, sizeof *w);
    if (!w) return;
    w->what = what; w->value = value;
    if (n && n < 299) MultiByteToWideChar(CP_UTF8, 0, (const char *)name, (int)n, w->name, 299);
    HANDLE t = CreateThread(NULL, 0, change, w, 0, NULL);
    if (t) CloseHandle(t); else free(w);
}
