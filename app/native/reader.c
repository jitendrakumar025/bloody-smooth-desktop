// What a screen reader is told about our windows, through UI Automation.
//
// Everything is painted by ourselves, so Windows cannot know what is in a window. When a screen reader asks, Blood is
// asked in turn (EV_READ) and lists all there is with sb_say: what it is, its name, its place and its state. The list
// is kept until something happens. Without anybody who asks nothing of this runs.
//
// Everything happens on the thread of the window: UIA_UseComThreading has Windows bring the questions there.
#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <uiautomation.h>
#include <oleacc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// For layer.c, and from there.
LRESULT reader_root(HWND h, WPARAM w, LPARAM l);
void reader_after(bool counts);
void reader_tell(HWND h);
void reader_press(HWND h, WPARAM w, LPARAM l);
void reader_gone(HWND h);
void reader_field(HWND h);
bool layer_read(HWND h);
void layer_read_soon(void);
void layer_press(HWND h, WPARAM w, LPARAM l);
void layer_tap(HWND h, int x, int y, bool twice);
void layer_see(HWND h, int id);
void layer_type(HWND h, int erase, const wchar_t *s);
bool layer_typing(void);
bool layer_bar(void);
int layer_across(int x);
int layer_down(int y);

// The same numbers are in main.blood.
enum { BUTTON, CHECK, TAB, ITEM, EDIT, SLIDER, TEXT, LIST, TABS, GROUP, HEADER, RADIO };
enum { ON = 1, HERE = 2, OFF = 4, OPEN = 8, SHUT = 16, INSIDE = 32, LIVE = 64, TWICE = 128, AWAY = 256 };
enum { TAP, TAP_TWICE, TAP_LEFT, SEE, SLIDE, WRITE };

typedef struct { int id, role, state, up, x, y, w, h, at, of; uint32_t key; size_t name, value; RECT r; } Thing;
static Thing *things;
static int count, room;
static wchar_t *words;            // the names and values, one after the other
static size_t used, words_room;
static HWND whose;                // the window that the list is about
static bool stale = true, asked, filling, awaited;

static struct {
    HMODULE lib;
    LRESULT(WINAPI *answer)(HWND, WPARAM, LPARAM, IRawElementProviderSimple *);
    HRESULT(WINAPI *host)(HWND, IRawElementProviderSimple **);
    BOOL(WINAPI *listening)(void);
    HRESULT(WINAPI *event)(IRawElementProviderSimple *, EVENTID);
    HRESULT(WINAPI *property)(IRawElementProviderSimple *, PROPERTYID, VARIANT, VARIANT);
    HRESULT(WINAPI *structure)(IRawElementProviderSimple *, enum StructureChangeType, int *, int);
    HRESULT(WINAPI *notice)(IRawElementProviderSimple *, enum NotificationKind, enum NotificationProcessing, BSTR, BSTR);
} uia;

static bool load(void) {
    static bool tried;
    if (tried) return uia.lib != NULL;
    tried = true;
    HMODULE m = LoadLibraryExW(L"uiautomationcore.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!m) return false;
    *(FARPROC *)&uia.answer = GetProcAddress(m, "UiaReturnRawElementProvider");
    *(FARPROC *)&uia.host = GetProcAddress(m, "UiaHostProviderFromHwnd");
    *(FARPROC *)&uia.listening = GetProcAddress(m, "UiaClientsAreListening");
    *(FARPROC *)&uia.event = GetProcAddress(m, "UiaRaiseAutomationEvent");
    *(FARPROC *)&uia.property = GetProcAddress(m, "UiaRaiseAutomationPropertyChangedEvent");
    *(FARPROC *)&uia.structure = GetProcAddress(m, "UiaRaiseStructureChangedEvent");
    *(FARPROC *)&uia.notice = GetProcAddress(m, "UiaRaiseNotificationEvent"); // since Windows 10 1709
    if (uia.answer && uia.host && uia.listening && uia.event && uia.property && uia.structure) uia.lib = m;
    return uia.lib != NULL;
}

// ---- The list ----

bool words_marked(const uint8_t *s, size_t n);
uint64_t sb_words(const uint8_t *s, size_t n, uint8_t *out, size_t cap);

static size_t keep(const uint8_t *s, size_t n) {
    char open[6000];
    if (words_marked(s, n)) { n = sb_words(s, n, (uint8_t *)open, sizeof open); s = (const uint8_t *)open; }
    if (n > 8000) n = 8000;
    if (used + n + 1 > words_room) {
        size_t more = (used + n + 1) * 2 + 4096;
        wchar_t *made = realloc(words, more * sizeof *words);
        if (!made) return 0;
        words = made; words_room = more;
    }
    size_t at = used;
    int k = n ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, words + used, (int)n) : 0;
    used += (size_t)k;
    words[used++] = 0;
    return at;
}

// Tells of one thing in the window at hand, in points. `key` tells lines of a list apart that take each other's place.
// `at` and `of` are the place in a list from 1 and its length, or where a slider is from 0 to 100.
void sb_say(int32_t id, uint32_t role, uint32_t state, int32_t x, int32_t y, int32_t w, int32_t h, const uint8_t *name, size_t n, const uint8_t *key, size_t k, const uint8_t *value, size_t v, int32_t at, int32_t of) {
    if (!filling) return;
    if (count == room) {
        Thing *made = realloc(things, (size_t)(room * 2 + 64) * sizeof *things);
        if (!made) return;
        things = made; room = room * 2 + 64;
    }
    if (!count) { used = 0; keep(NULL, 0); }
    Thing *t = &things[count];
    *t = (Thing){ .id = id, .role = (int)role, .state = (int)state, .up = -1, .x = x, .y = y, .w = w, .h = h, .at = at, .of = of };
    if (state & INSIDE) for (int i = count - 1; i >= 0; i--) if (!(things[i].state & INSIDE)) { t->up = i; break; }
    if (k) { t->key = 2166136261u; for (size_t i = 0; i < k; i++) t->key = (t->key ^ key[i]) * 16777619u; }
    t->name = keep(name, n);
    t->value = keep(value, v);
    t->r = (RECT){ layer_across(x), layer_down(y), layer_across(x + w), layer_down(y + h) };
    count++;
}

// Brings the list up to date. While Blood is busy, in a menu for example, the old one has to do.
static void look(HWND h) {
    if (h == whose && !stale) return;
    int had = count;
    count = 0;
    filling = true;
    bool done = layer_read(h);
    filling = false;
    if (done) { whose = h; stale = false; } else count = had;
}

static int find(HWND h, int id, uint32_t key) {
    look(h);
    if (whose != h) return -1;
    for (int i = 0; i < count; i++) if (things[i].id == id && things[i].key == key) return i;
    return -1;
}

// ---- The things as Windows wants them ----

typedef struct {
    IRawElementProviderSimple simple;
    IRawElementProviderFragment part;
    IRawElementProviderFragmentRoot root;
    IInvokeProvider invoke;
    IToggleProvider toggle;
    ISelectionItemProvider select;
    IExpandCollapseProvider expand;
    IValueProvider value;
    IRangeValueProvider range;
    IScrollItemProvider scroll;
    LONG refs;
    HWND h;
    int id;                       // -1 is the window itself
    uint32_t key;
} Node;
static Node *node(HWND h, int id, uint32_t key);

static HRESULT node_ask(Node *n, REFIID i, void **out) {
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualIID(i, &IID_IUnknown) || IsEqualIID(i, &IID_IRawElementProviderSimple)) *out = &n->simple;
    else if (IsEqualIID(i, &IID_IRawElementProviderFragment)) *out = &n->part;
    else if (n->id == -1 && IsEqualIID(i, &IID_IRawElementProviderFragmentRoot)) *out = &n->root;
    else if (IsEqualIID(i, &IID_IInvokeProvider)) *out = &n->invoke;
    else if (IsEqualIID(i, &IID_IToggleProvider)) *out = &n->toggle;
    else if (IsEqualIID(i, &IID_ISelectionItemProvider)) *out = &n->select;
    else if (IsEqualIID(i, &IID_IExpandCollapseProvider)) *out = &n->expand;
    else if (IsEqualIID(i, &IID_IValueProvider)) *out = &n->value;
    else if (IsEqualIID(i, &IID_IRangeValueProvider)) *out = &n->range;
    else if (IsEqualIID(i, &IID_IScrollItemProvider)) *out = &n->scroll;
    if (!*out) return E_NOINTERFACE;
    InterlockedIncrement(&n->refs);
    return S_OK;
}
static ULONG node_drop(Node *n) {
    LONG left = InterlockedDecrement(&n->refs);
    if (!left) free(n);
    return (ULONG)left;
}
#define OF(p, field) CONTAINING_RECORD(p, Node, field)
#define UNKNOWN(T, field) \
    static HRESULT STDMETHODCALLTYPE field##_ask(T *t, REFIID i, void **o) { return node_ask(OF(t, field), i, o); } \
    static ULONG STDMETHODCALLTYPE field##_add(T *t) { return (ULONG)InterlockedIncrement(&OF(t, field)->refs); } \
    static ULONG STDMETHODCALLTYPE field##_drop(T *t) { return node_drop(OF(t, field)); }
UNKNOWN(IRawElementProviderSimple, simple)
UNKNOWN(IRawElementProviderFragment, part)
UNKNOWN(IRawElementProviderFragmentRoot, root)
UNKNOWN(IInvokeProvider, invoke)
UNKNOWN(IToggleProvider, toggle)
UNKNOWN(ISelectionItemProvider, select)
UNKNOWN(IExpandCollapseProvider, expand)
UNKNOWN(IValueProvider, value)
UNKNOWN(IRangeValueProvider, range)
UNKNOWN(IScrollItemProvider, scroll)

// The thing that a node is about, or nothing when it is gone.
static Thing *thing(Node *n) {
    if (n->id == -1) return NULL;
    int i = find(n->h, n->id, n->key);
    return i < 0 ? NULL : &things[i];
}
static Node *node_at(HWND h, int i) { return i < 0 || i >= count ? NULL : node(h, things[i].id, things[i].key); }

// What is done is posted, because it can open a menu, and whoever asks for it must not wait for its end.
static HRESULT press(Node *n, int how, int more) {
    Thing *t = thing(n);
    if (!t) return (HRESULT)UIA_E_ELEMENTNOTAVAILABLE;
    if (t->state & OFF && how != SEE) return (HRESULT)UIA_E_ELEMENTNOTENABLED;
    PostMessageW(n->h, WM_APP + 14, (WPARAM)(uint32_t)n->id | (WPARAM)how << 32 | (WPARAM)more << 40, (LPARAM)n->key); // MSG_PRESS of layer.c
    return S_OK;
}
static wchar_t *typed; // what WRITE puts into a field

void reader_press(HWND h, WPARAM w, LPARAM l) {
    int id = (int)(uint32_t)w, how = (int)(w >> 32 & 255), more = (int)(w >> 40 & 255), i = find(h, id, (uint32_t)l);
    if (i >= 0 && (how == SEE || things[i].state & AWAY)) { layer_see(h, id); stale = true; i = find(h, id, (uint32_t)l); }
    if (i < 0 || how == SEE || things[i].state & AWAY) return;
    Thing t = things[i];
    if (how == WRITE) {
        if (!typed) return;
        if (!(t.state & HERE)) { layer_tap(h, t.x + t.w / 2, t.y + t.h / 2, false); stale = true; i = find(h, id, (uint32_t)l); if (i < 0) return; t = things[i]; }
        layer_type(h, (int)wcslen(words + t.value), typed);
        free(typed);
        typed = NULL;
        return;
    }
    // What unfolds has its sign for that at the left.
    int x = how == SLIDE ? t.x + min(t.w * more / 100 + (t.w * more % 100 != 0), t.w - 1) : how == TAP_LEFT ? t.x + min(20, t.w / 2) : t.x + t.w / 2;
    layer_tap(h, x, t.y + t.h / 2, how == TAP_TWICE);
}

static HRESULT STDMETHODCALLTYPE get_options(IRawElementProviderSimple *t, enum ProviderOptions *out) { (void)t; *out = ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading; return S_OK; }

static bool has(const Thing *t, PATTERNID p) {
    int r = t->role;
    if (p == UIA_InvokePatternId) return r == BUTTON || r == ITEM || r == HEADER;
    if (p == UIA_TogglePatternId) return r == CHECK;
    if (p == UIA_SelectionItemPatternId) return r == TAB || r == RADIO || (r == ITEM && t->state & (TWICE | ON));
    if (p == UIA_ExpandCollapsePatternId) return (t->state & (OPEN | SHUT)) != 0;
    if (p == UIA_ValuePatternId) return r == EDIT || r == SLIDER || words[t->value];
    if (p == UIA_RangeValuePatternId) return r == SLIDER;
    return p == UIA_ScrollItemPatternId && r != LIST && r != TABS && r != GROUP;
}
static HRESULT STDMETHODCALLTYPE get_pattern(IRawElementProviderSimple *s, PATTERNID p, IUnknown **out) {
    Node *n = OF(s, simple);
    Thing *t = thing(n);
    *out = NULL;
    if (!t) return n->id == -1 ? S_OK : (HRESULT)UIA_E_ELEMENTNOTAVAILABLE;
    if (!has(t, p)) return S_OK;
    *out = p == UIA_InvokePatternId ? (IUnknown *)&n->invoke : p == UIA_TogglePatternId ? (IUnknown *)&n->toggle : p == UIA_SelectionItemPatternId ? (IUnknown *)&n->select
        : p == UIA_ExpandCollapsePatternId ? (IUnknown *)&n->expand : p == UIA_ValuePatternId ? (IUnknown *)&n->value : p == UIA_RangeValuePatternId ? (IUnknown *)&n->range : (IUnknown *)&n->scroll;
    InterlockedIncrement(&n->refs);
    return S_OK;
}

static void truth(VARIANT *v, bool is) { v->vt = VT_BOOL; v->boolVal = is ? VARIANT_TRUE : VARIANT_FALSE; }
static void number(VARIANT *v, int is) { v->vt = VT_I4; v->lVal = is; }
static void text(VARIANT *v, const wchar_t *s) { v->vt = VT_BSTR; v->bstrVal = SysAllocString(s); }

static HRESULT STDMETHODCALLTYPE get_property(IRawElementProviderSimple *s, PROPERTYID p, VARIANT *v) {
    static const int kinds[] = { UIA_ButtonControlTypeId, UIA_CheckBoxControlTypeId, UIA_TabItemControlTypeId, UIA_ListItemControlTypeId, UIA_EditControlTypeId, UIA_SliderControlTypeId,
        UIA_TextControlTypeId, UIA_ListControlTypeId, UIA_TabControlTypeId, UIA_GroupControlTypeId, UIA_HeaderItemControlTypeId, UIA_RadioButtonControlTypeId };
    Node *n = OF(s, simple);
    v->vt = VT_EMPTY;
    // What the window has for itself, Windows knows.
    if (n->id == -1) return S_OK;
    Thing *t = thing(n);
    if (!t) return (HRESULT)UIA_E_ELEMENTNOTAVAILABLE;
    switch (p) {
    case UIA_ControlTypePropertyId: number(v, kinds[min(t->role, RADIO)]); break;
    case UIA_NamePropertyId: text(v, words + t->name); break;
    case UIA_AutomationIdPropertyId: { wchar_t id[16]; swprintf(id, 16, L"%d", t->id); text(v, id); break; }
    case UIA_FrameworkIdPropertyId: text(v, L"BloodySmooth"); break;
    case UIA_IsEnabledPropertyId: truth(v, !(t->state & OFF)); break;
    case UIA_HasKeyboardFocusPropertyId: truth(v, t->state & HERE && !layer_typing()); break;
    case UIA_IsKeyboardFocusablePropertyId: truth(v, t->state & HERE || t->role == ITEM || t->role == EDIT); break;
    case UIA_IsControlElementPropertyId: case UIA_IsContentElementPropertyId: truth(v, true); break;
    case UIA_IsOffscreenPropertyId: truth(v, (t->state & AWAY) != 0); break;
    case UIA_IsPasswordPropertyId: truth(v, false); break;
    case UIA_PositionInSetPropertyId: if (t->role != SLIDER && t->at > 0) number(v, t->at); break;
    case UIA_SizeOfSetPropertyId: if (t->role != SLIDER && t->at > 0) number(v, t->of); break;
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE get_host(IRawElementProviderSimple *s, IRawElementProviderSimple **out) {
    Node *n = OF(s, simple);
    *out = NULL;
    return n->id == -1 ? uia.host(n->h, out) : S_OK;
}

static HRESULT STDMETHODCALLTYPE navigate(IRawElementProviderFragment *s, enum NavigateDirection way, IRawElementProviderFragment **out) {
    Node *n = OF(s, part), *to = NULL;
    *out = NULL;
    int i = -1, first = -1, last = -1, next = -1, back = -1;
    if (n->id == -1) { look(n->h); if (whose != n->h) return S_OK; }
    else if ((i = find(n->h, n->id, n->key)) < 0) return (HRESULT)UIA_E_ELEMENTNOTAVAILABLE;
    for (int k = 0; k < count; k++) {
        if (things[k].up == i) { if (first < 0) first = k; last = k; }
        if (i >= 0 && things[k].up == things[i].up) { if (k < i) back = k; else if (k > i && next < 0) next = k; }
    }
    if (way == NavigateDirection_Parent) { if (i >= 0) to = things[i].up >= 0 ? node_at(n->h, things[i].up) : node(n->h, -1, 0); }
    else to = node_at(n->h, way == NavigateDirection_FirstChild ? first : way == NavigateDirection_LastChild ? last : way == NavigateDirection_NextSibling ? next : back);
    if (to) *out = &to->part;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE runtime_id(IRawElementProviderFragment *s, SAFEARRAY **out) {
    Node *n = OF(s, part);
    *out = NULL;
    if (n->id == -1) return S_OK;
    int all[3] = { UiaAppendRuntimeId, n->id, (int)n->key };
    SAFEARRAY *a = SafeArrayCreateVector(VT_I4, 0, 3);
    if (!a) return E_OUTOFMEMORY;
    for (LONG i = 0; i < 3; i++) SafeArrayPutElement(a, &i, &all[i]);
    *out = a;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE bounds(IRawElementProviderFragment *s, struct UiaRect *out) {
    Node *n = OF(s, part);
    *out = (struct UiaRect){ 0 };
    if (n->id == -1) return S_OK;
    Thing *t = thing(n);
    if (!t) return (HRESULT)UIA_E_ELEMENTNOTAVAILABLE;
    POINT p = { t->r.left, t->r.top };
    ClientToScreen(n->h, &p);
    if (!(t->state & AWAY)) *out = (struct UiaRect){ p.x, p.y, t->r.right - t->r.left, t->r.bottom - t->r.top };
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE embedded(IRawElementProviderFragment *s, SAFEARRAY **out) { (void)s; *out = NULL; return S_OK; }
static HRESULT STDMETHODCALLTYPE take_focus(IRawElementProviderFragment *s) { (void)s; return S_OK; }
static HRESULT STDMETHODCALLTYPE get_root(IRawElementProviderFragment *s, IRawElementProviderFragmentRoot **out) {
    Node *n = node(OF(s, part)->h, -1, 0);
    *out = n ? &n->root : NULL;
    return n ? S_OK : E_OUTOFMEMORY;
}

static HRESULT STDMETHODCALLTYPE from_point(IRawElementProviderFragmentRoot *s, double x, double y, IRawElementProviderFragment **out) {
    Node *n = OF(s, root);
    *out = NULL;
    POINT p = { (int)x, (int)y };
    ScreenToClient(n->h, &p);
    look(n->h);
    if (whose != n->h) return S_OK;
    // What lies on top comes first in the list, but what holds others comes before those.
    int hit = -1;
    for (int i = 0; i < count; i++) {
        Thing *t = &things[i];
        if (t->state & AWAY || !PtInRect(&t->r, p)) continue;
        hit = i;
        if (t->role != LIST && t->role != TABS && t->role != GROUP) break;
    }
    Node *to = node_at(n->h, hit);
    if (to) *out = &to->part;
    return S_OK;
}
static int here(void) { for (int i = 0; i < count; i++) if (things[i].state & HERE) return i; return -1; }
static HRESULT STDMETHODCALLTYPE get_focus(IRawElementProviderFragmentRoot *s, IRawElementProviderFragment **out) {
    Node *n = OF(s, root);
    *out = NULL;
    look(n->h);
    if (whose != n->h || layer_typing()) return S_OK;
    Node *to = node_at(n->h, here());
    if (to) *out = &to->part;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE do_invoke(IInvokeProvider *s) { Node *n = OF(s, invoke); Thing *t = thing(n); return press(n, t && t->state & TWICE ? TAP_TWICE : TAP, 0); }
static HRESULT STDMETHODCALLTYPE do_toggle(IToggleProvider *s) { return press(OF(s, toggle), TAP, 0); }
static HRESULT STDMETHODCALLTYPE get_toggle(IToggleProvider *s, enum ToggleState *out) { Thing *t = thing(OF(s, toggle)); *out = t && t->state & ON ? ToggleState_On : ToggleState_Off; return S_OK; }
static HRESULT STDMETHODCALLTYPE do_select(ISelectionItemProvider *s) {
    Node *n = OF(s, select);
    Thing *t = thing(n);
    // A click on what is chosen already could turn it off again.
    return t && t->state & ON ? S_OK : press(n, TAP, 0);
}
static HRESULT STDMETHODCALLTYPE no_select(ISelectionItemProvider *s) { (void)s; return (HRESULT)UIA_E_INVALIDOPERATION; }
static HRESULT STDMETHODCALLTYPE get_selected(ISelectionItemProvider *s, BOOL *out) { Thing *t = thing(OF(s, select)); *out = t && t->state & ON; return S_OK; }
static HRESULT STDMETHODCALLTYPE get_container(ISelectionItemProvider *s, IRawElementProviderSimple **out) {
    Node *n = OF(s, select), *to;
    Thing *t = thing(n);
    *out = NULL;
    if (t && t->up >= 0 && (to = node_at(n->h, t->up))) *out = &to->simple;
    return S_OK;
}
static HRESULT unfold(IExpandCollapseProvider *s, int from) { Node *n = OF(s, expand); Thing *t = thing(n); return t && !(t->state & from) ? S_OK : press(n, TAP_LEFT, 0); }
static HRESULT STDMETHODCALLTYPE do_expand(IExpandCollapseProvider *s) { return unfold(s, SHUT); }
static HRESULT STDMETHODCALLTYPE do_collapse(IExpandCollapseProvider *s) { return unfold(s, OPEN); }
static HRESULT STDMETHODCALLTYPE get_unfolded(IExpandCollapseProvider *s, enum ExpandCollapseState *out) { Thing *t = thing(OF(s, expand)); *out = t && t->state & OPEN ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed; return S_OK; }

static HRESULT STDMETHODCALLTYPE get_value(IValueProvider *s, BSTR *out) { Thing *t = thing(OF(s, value)); *out = SysAllocString(t ? words + t->value : L""); return S_OK; }
static HRESULT STDMETHODCALLTYPE get_locked(IValueProvider *s, BOOL *out) { Thing *t = thing(OF(s, value)); *out = !t || t->role != EDIT; return S_OK; }
static HRESULT STDMETHODCALLTYPE set_value(IValueProvider *s, LPCWSTR to) {
    Node *n = OF(s, value);
    Thing *t = thing(n);
    if (!t) return (HRESULT)UIA_E_ELEMENTNOTAVAILABLE;
    if (t->role != EDIT || !to || wcslen(to) > 500) return (HRESULT)UIA_E_INVALIDOPERATION;
    free(typed);
    typed = _wcsdup(to);
    return press(n, WRITE, 0);
}
static HRESULT STDMETHODCALLTYPE set_range(IRangeValueProvider *s, double to) { return to >= 0 && to <= 100 ? press(OF(s, range), SLIDE, (int)(to + 0.5)) : E_INVALIDARG; }
static HRESULT STDMETHODCALLTYPE get_range(IRangeValueProvider *s, double *out) { Thing *t = thing(OF(s, range)); *out = t ? t->at : 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE get_fixed(IRangeValueProvider *s, BOOL *out) { Thing *t = thing(OF(s, range)); *out = !t || t->state & OFF; return S_OK; }
static HRESULT STDMETHODCALLTYPE get_most(IRangeValueProvider *s, double *out) { (void)s; *out = 100; return S_OK; }
static HRESULT STDMETHODCALLTYPE get_least(IRangeValueProvider *s, double *out) { (void)s; *out = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE get_leap(IRangeValueProvider *s, double *out) { (void)s; *out = 10; return S_OK; }
static HRESULT STDMETHODCALLTYPE get_step(IRangeValueProvider *s, double *out) { (void)s; *out = 1; return S_OK; }
static HRESULT STDMETHODCALLTYPE do_scroll(IScrollItemProvider *s) { return press(OF(s, scroll), SEE, 0); }

static IRawElementProviderSimpleVtbl simple_v = { simple_ask, simple_add, simple_drop, get_options, get_pattern, get_property, get_host };
static IRawElementProviderFragmentVtbl part_v = { part_ask, part_add, part_drop, navigate, runtime_id, bounds, embedded, take_focus, get_root };
static IRawElementProviderFragmentRootVtbl root_v = { root_ask, root_add, root_drop, from_point, get_focus };
static IInvokeProviderVtbl invoke_v = { invoke_ask, invoke_add, invoke_drop, do_invoke };
static IToggleProviderVtbl toggle_v = { toggle_ask, toggle_add, toggle_drop, do_toggle, get_toggle };
static ISelectionItemProviderVtbl select_v = { select_ask, select_add, select_drop, do_select, do_select, no_select, get_selected, get_container };
static IExpandCollapseProviderVtbl expand_v = { expand_ask, expand_add, expand_drop, do_expand, do_collapse, get_unfolded };
static IValueProviderVtbl value_v = { value_ask, value_add, value_drop, set_value, get_value, get_locked };
static IRangeValueProviderVtbl range_v = { range_ask, range_add, range_drop, set_range, get_range, get_fixed, get_most, get_least, get_leap, get_step };
static IScrollItemProviderVtbl scroll_v = { scroll_ask, scroll_add, scroll_drop, do_scroll };

static Node *node(HWND h, int id, uint32_t key) {
    Node *n = calloc(1, sizeof *n);
    if (!n) return NULL;
    *n = (Node){ { &simple_v }, { &part_v }, { &root_v }, { &invoke_v }, { &toggle_v }, { &select_v }, { &expand_v }, { &value_v }, { &range_v }, { &scroll_v }, 1, h, id, key };
    return n;
}

// ---- The text field of Windows ----

// It speaks for itself, only its name has to come from us. It is said when somebody asks for the first time.
static wchar_t field[80];
static bool named = true;
void sb_edit_name(const uint8_t *s, size_t n) {
    char open[300];
    if (words_marked(s, n)) { n = sb_words(s, n, (uint8_t *)open, sizeof open); s = (const uint8_t *)open; }
    int k = MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, field, 79);
    field[max(k, 0)] = 0;
    named = false;
}
// CLSID_AccPropServices and IID_IAccPropServices, which no library that we link has.
static const GUID naming = { 0xb5f8350b, 0x0548, 0x48b1, { 0xa6, 0xee, 0x88, 0xbd, 0x00, 0xb4, 0xa5, 0xe7 } };
static const GUID names_i = { 0x6e26e776, 0x04f0, 0x495d, { 0x80, 0xe4, 0x33, 0x30, 0x35, 0x2e, 0x31, 0x69 } };
void reader_field(HWND h) {
    if (named) return;
    named = true;
    IAccPropServices *a = NULL;
    if (FAILED(CoCreateInstance(&naming, NULL, CLSCTX_INPROC_SERVER, &names_i, (void **)&a))) return;
    static const MSAAPROPID name = { 0x608d3df8, 0x8128, 0x4aa7, { 0xa4, 0x28, 0xf5, 0x5e, 0x49, 0x26, 0x72, 0x91 } }; // PROPID_ACC_NAME
    IAccPropServices_SetHwndPropStr(a, h, (DWORD)OBJID_CLIENT, CHILDID_SELF, name, field);
    IAccPropServices_Release(a);
}

// ---- Answers and news ----

// WM_GETOBJECT with UiaRootObjectId.
LRESULT reader_root(HWND h, WPARAM w, LPARAM l) {
    if (!load()) return 0;
    asked = true;
    Node *n = node(h, -1, 0);
    if (!n) return 0;
    LRESULT r = uia.answer(h, w, l, &n->simple);
    node_drop(n);
    return r;
}
void reader_gone(HWND h) { if (uia.lib && asked) uia.answer(h, 0, 0, NULL); }

// Blood is done with an event. When it `counts`, there may be news for a screen reader in a moment.
void reader_after(bool counts) {
    stale = true;
    if (!counts) return;
    // Screen readers tell Windows that they are there, so what is announced before they ask is not missed.
    BOOL runs = FALSE;
    if (!asked && SystemParametersInfoW(SPI_GETSCREENREADER, 0, &runs, 0) && runs && load()) asked = true;
    if (asked && !awaited) { awaited = true; layer_read_soon(); }
}

typedef struct { int id, role, on, at; uint32_t key; } Was;

// Compares with the last time, and tells screen readers what changed.
void reader_tell(HWND h) {
    static Was *was;
    static int was_count, focus_id = -1;
    static uint32_t focus_key;
    static HWND was_of;
    static wchar_t *said;        // what was announced last
    awaited = false;
    if (!uia.lib || !uia.listening()) { was_count = 0; focus_id = -1; return; }
    look(h);
    if (whose != h) return;
    bool other = was_of != h || was_count != count;
    for (int i = 0; i < count && !other; i++) other = was[i].id != things[i].id || was[i].key != things[i].key;
    if (other) {
        Node *n = node(h, -1, 0);
        int id[2] = { UiaAppendRuntimeId, -1 };
        if (n) { uia.structure(&n->simple, StructureChangeType_ChildrenInvalidated, id, 2); node_drop(n); }
    } else for (int i = 0; i < count; i++) {
        Thing t = things[i];
        VARIANT a = { 0 }, b = { 0 };
        if (t.role == CHECK && was[i].on != (t.state & ON)) { number(&a, was[i].on ? 1 : 0); number(&b, t.state & ON ? 1 : 0); }
        else if (t.role == SLIDER && was[i].at != t.at) { a.vt = b.vt = VT_R8; a.dblVal = was[i].at; b.dblVal = t.at; }
        else continue;
        Node *n = node(h, t.id, t.key);
        if (n) { uia.property(&n->simple, t.role == CHECK ? UIA_ToggleToggleStatePropertyId : UIA_RangeValueValuePropertyId, a, b); node_drop(n); }
    }
    // Asking for a node can bring the next question, and with it a new list. So what is needed is taken before.
    Was *made = realloc(was, (size_t)(count + 1) * sizeof *was);
    if (!made) return;
    was = made; was_count = count; was_of = h;
    for (int i = 0; i < count; i++) was[i] = (Was){ things[i].id, things[i].role, things[i].state & ON, things[i].at, things[i].key };

    wchar_t *news = NULL;
    int news_id = 0;
    for (int i = 0; i < count && !news; i++) if (things[i].state & LIVE && words[things[i].name]) { news = _wcsdup(words + things[i].name); news_id = i; }
    Node *from = news ? node_at(h, news_id) : NULL;
    int i = here();
    // A bar in the front is not needed: Alt+Tab has the keys without that.
    bool ours = !layer_typing() && (layer_bar() || GetForegroundWindow() == h);
    if (i < 0 || !ours) focus_id = -1;
    else if (things[i].id != focus_id || things[i].key != focus_key) {
        focus_id = things[i].id; focus_key = things[i].key;
        Node *n = node_at(h, i);
        if (n) { uia.event(&n->simple, UIA_AutomationFocusChangedEventId); node_drop(n); }
    }
    if (from && uia.notice && (!said || wcscmp(said, news))) {
        BSTR what = SysAllocString(news), kind = SysAllocString(L"BloodySmooth");
        uia.notice(&from->simple, NotificationKind_Other, NotificationProcessing_MostRecent, what, kind);
        SysFreeString(what); SysFreeString(kind);
    }
    if (from) node_drop(from);
    free(said);
    said = news;
}
