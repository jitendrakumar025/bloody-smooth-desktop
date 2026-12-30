// Asks one of our windows what a screen reader would ask, through Windows' own interface for that. No screen reader runs.
// TITLE is the title of the window, or * for the first one that has any.
//   read_client PID TITLE tree                all there is in the window
//   read_client PID TITLE press NAME          presses, switches or chooses what has a name that begins like this
//   read_client PID TITLE open|shut NAME      unfolds or folds
//   read_client PID TITLE set NAME VALUE      a number for a slider, a text for a field
//   read_client PID TITLE see NAME            brings into sight
//   read_client PID TITLE focus               what has the keyboard, as the window says
//   read_client PID TITLE at X Y              what is at a point of the screen
//   read_client PID TITLE listen SECONDS      prints what the process tells by itself
// Only what belongs to the process PID is ever printed.
#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <uiautomation.h>
#include <stdio.h>
#include <stdlib.h>
#include <io.h>
#include <fcntl.h>

static DWORD pid;
static HWND win;
static const wchar_t *title;
static IUIAutomation *ui;

static BOOL CALLBACK each(HWND h, LPARAM l) {
    (void)l;
    DWORD p = 0;
    wchar_t t[300] = L"";
    GetWindowThreadProcessId(h, &p);
    GetWindowTextW(h, t, 300);
    if (p == pid && IsWindowVisible(h) && *t && (!wcscmp(title, L"*") || !wcscmp(t, title))) { win = h; return FALSE; }
    return TRUE;
}
static const wchar_t *kind(int k) {
    switch (k) {
    case UIA_ButtonControlTypeId: return L"button"; case UIA_CheckBoxControlTypeId: return L"check"; case UIA_TabItemControlTypeId: return L"tab";
    case UIA_ListItemControlTypeId: return L"item"; case UIA_EditControlTypeId: return L"edit"; case UIA_SliderControlTypeId: return L"slider";
    case UIA_TextControlTypeId: return L"text"; case UIA_ListControlTypeId: return L"list"; case UIA_GroupControlTypeId: return L"group";
    case UIA_HeaderItemControlTypeId: return L"header"; case UIA_RadioButtonControlTypeId: return L"radio"; case UIA_WindowControlTypeId: return L"window"; case UIA_PaneControlTypeId: return L"pane";
    }
    return L"other";
}
static void *pattern(IUIAutomationElement *e, int id, REFIID i) { void *p = NULL; IUIAutomationElement_GetCurrentPatternAs(e, id, i, &p); return p; }

static void print(IUIAutomationElement *e, int deep) {
    int p = 0, k = 0;
    if (FAILED(IUIAutomationElement_get_CurrentProcessId(e, &p)) || (DWORD)p != pid) { wprintf(L"(not ours)\n"); return; }
    BSTR name = NULL;
    BOOL on = TRUE, focus = FALSE, away = FALSE;
    RECT r = { 0 };
    IUIAutomationElement_get_CurrentControlType(e, &k);
    IUIAutomationElement_get_CurrentName(e, &name);
    IUIAutomationElement_get_CurrentIsEnabled(e, &on);
    IUIAutomationElement_get_CurrentHasKeyboardFocus(e, &focus);
    IUIAutomationElement_get_CurrentIsOffscreen(e, &away);
    IUIAutomationElement_get_CurrentBoundingRectangle(e, &r);
    wprintf(L"%*s%ls \"%ls\"", deep * 2, L"", kind(k), name ? name : L"");
    SysFreeString(name);
    IUIAutomationTogglePattern *t = pattern(e, UIA_TogglePatternId, &IID_IUIAutomationTogglePattern);
    if (t) { enum ToggleState s = 0; IUIAutomationTogglePattern_get_CurrentToggleState(t, &s); wprintf(s ? L" on" : L" off"); IUIAutomationTogglePattern_Release(t); }
    IUIAutomationSelectionItemPattern *c = pattern(e, UIA_SelectionItemPatternId, &IID_IUIAutomationSelectionItemPattern);
    if (c) { BOOL s = FALSE; IUIAutomationSelectionItemPattern_get_CurrentIsSelected(c, &s); if (s) wprintf(L" chosen"); IUIAutomationSelectionItemPattern_Release(c); }
    IUIAutomationExpandCollapsePattern *x = pattern(e, UIA_ExpandCollapsePatternId, &IID_IUIAutomationExpandCollapsePattern);
    if (x) { enum ExpandCollapseState s = 0; IUIAutomationExpandCollapsePattern_get_CurrentExpandCollapseState(x, &s); wprintf(s ? L" unfolded" : L" folded"); IUIAutomationExpandCollapsePattern_Release(x); }
    IUIAutomationRangeValuePattern *g = pattern(e, UIA_RangeValuePatternId, &IID_IUIAutomationRangeValuePattern);
    if (g) { double v = -1; IUIAutomationRangeValuePattern_get_CurrentValue(g, &v); wprintf(L" at=%d", (int)v); IUIAutomationRangeValuePattern_Release(g); }
    IUIAutomationValuePattern *v = pattern(e, UIA_ValuePatternId, &IID_IUIAutomationValuePattern);
    if (v) { BSTR s = NULL; IUIAutomationValuePattern_get_CurrentValue(v, &s); wprintf(L" value=\"%ls\"", s ? s : L""); SysFreeString(s); IUIAutomationValuePattern_Release(v); }
    VARIANT at = { 0 }, of = { 0 };
    IUIAutomationElement_GetCurrentPropertyValue(e, UIA_PositionInSetPropertyId, &at);
    IUIAutomationElement_GetCurrentPropertyValue(e, UIA_SizeOfSetPropertyId, &of);
    if (at.vt == VT_I4 && at.lVal > 0) wprintf(L" %d/%d", at.lVal, of.lVal);
    if (!on) wprintf(L" disabled");
    if (focus) wprintf(L" FOCUS");
    if (away) wprintf(L" away");
    wprintf(L" [%d,%d,%d,%d]\n", r.left, r.top, r.right, r.bottom);
}

static IUIAutomationElement *found;
static int all_count;
static void walk(IUIAutomationTreeWalker *w, IUIAutomationElement *e, int deep, const wchar_t *name) {
    if (all_count++ > 3000 || found) return;
    if (!name) print(e, deep);
    else if (deep) {
        BSTR n = NULL;
        IUIAutomationElement_get_CurrentName(e, &n);
        // The buttons in the title bar belong to Windows. "=NAME" is the whole name.
        BSTR made = NULL;
        IUIAutomationElement_get_CurrentFrameworkId(e, &made);
        bool own = made && !wcscmp(made, L"BloodySmooth");
        SysFreeString(made);
        if (own && n && (*name == L'=' ? !wcscmp(n, name + 1) : !wcsncmp(n, name, wcslen(name)))) { found = e; IUIAutomationElement_AddRef(e); }
        SysFreeString(n);
    }
    IUIAutomationElement *c = NULL;
    IUIAutomationTreeWalker_GetFirstChildElement(w, e, &c);
    while (c) {
        IUIAutomationElement *next = NULL;
        walk(w, c, deep + 1, name);
        IUIAutomationTreeWalker_GetNextSiblingElement(w, c, &next);
        IUIAutomationElement_Release(c);
        c = next;
    }
}

// ---- Listening ----

static CRITICAL_SECTION one;
static bool ours(IUIAutomationElement *e) { int p = 0; return e && SUCCEEDED(IUIAutomationElement_get_CurrentProcessId(e, &p)) && (DWORD)p == pid; }
static HRESULT ask(void *me, REFIID want, REFIID mine, void **o) { if (IsEqualIID(want, mine) || IsEqualIID(want, &IID_IUnknown)) { *o = me; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT STDMETHODCALLTYPE f_ask(IUIAutomationFocusChangedEventHandler *t, REFIID i, void **o) { return ask(t, i, &IID_IUIAutomationFocusChangedEventHandler, o); }
static ULONG STDMETHODCALLTYPE f_ref(IUIAutomationFocusChangedEventHandler *t) { (void)t; return 1; }
static HRESULT STDMETHODCALLTYPE f_told(IUIAutomationFocusChangedEventHandler *t, IUIAutomationElement *e) {
    (void)t;
    if (!ours(e)) return S_OK;
    EnterCriticalSection(&one); wprintf(L"focus: "); print(e, 0); fflush(stdout); LeaveCriticalSection(&one);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE n_ask(IUIAutomationNotificationEventHandler *t, REFIID i, void **o) { return ask(t, i, &IID_IUIAutomationNotificationEventHandler, o); }
static ULONG STDMETHODCALLTYPE n_ref(IUIAutomationNotificationEventHandler *t) { (void)t; return 1; }
static HRESULT STDMETHODCALLTYPE n_told(IUIAutomationNotificationEventHandler *t, IUIAutomationElement *e, enum NotificationKind k, enum NotificationProcessing p, BSTR s, BSTR id) {
    (void)t; (void)k; (void)p; (void)id;
    if (!ours(e)) return S_OK;
    EnterCriticalSection(&one); wprintf(L"news: %ls\n", s ? s : L""); fflush(stdout); LeaveCriticalSection(&one);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE p_ask(IUIAutomationPropertyChangedEventHandler *t, REFIID i, void **o) { return ask(t, i, &IID_IUIAutomationPropertyChangedEventHandler, o); }
static ULONG STDMETHODCALLTYPE p_ref(IUIAutomationPropertyChangedEventHandler *t) { (void)t; return 1; }
static HRESULT STDMETHODCALLTYPE p_told(IUIAutomationPropertyChangedEventHandler *t, IUIAutomationElement *e, PROPERTYID id, VARIANT v) {
    (void)t; (void)id; (void)v;
    if (!ours(e)) return S_OK;
    EnterCriticalSection(&one); wprintf(L"change: "); print(e, 0); fflush(stdout); LeaveCriticalSection(&one);
    return S_OK;
}
static IUIAutomationFocusChangedEventHandlerVtbl f_v = { f_ask, f_ref, f_ref, f_told };
static IUIAutomationNotificationEventHandlerVtbl n_v = { n_ask, n_ref, n_ref, n_told };
static IUIAutomationPropertyChangedEventHandlerVtbl p_v = { p_ask, p_ref, p_ref, p_told };

int wmain(int n, wchar_t **a) {
    _setmode(_fileno(stdout), _O_U8TEXT);
    if (n < 4) return 2;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    pid = wcstoul(a[1], NULL, 10);
    title = a[2];
    EnumWindows(each, 0);
    if (!win) { wprintf(L"no such window\n"); return 1; }
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    InitializeCriticalSection(&one);
    if (FAILED(CoCreateInstance(&CLSID_CUIAutomation8, NULL, CLSCTX_INPROC_SERVER, &IID_IUIAutomation, (void **)&ui))) return 3;
    IUIAutomationElement *root = NULL;
    if (FAILED(IUIAutomation_ElementFromHandle(ui, win, &root)) || !root) { wprintf(L"no answer\n"); return 1; }
    IUIAutomationTreeWalker *w = NULL;
    IUIAutomation_get_ControlViewWalker(ui, &w);
    HRESULT r = S_OK;
    if (!wcscmp(a[3], L"tree")) walk(w, root, 0, NULL);
    else if (!wcscmp(a[3], L"focus")) {
        IUIAutomationElement *e = NULL;
        IUIAutomation_GetFocusedElement(ui, &e);
        if (ours(e)) print(e, 0); else wprintf(L"(not ours)\n");
    } else if (!wcscmp(a[3], L"at") && n > 5) {
        IUIAutomationElement *e = NULL;
        POINT p = { _wtoi(a[4]), _wtoi(a[5]) };
        IUIAutomation_ElementFromPoint(ui, p, &e);
        if (ours(e)) print(e, 0); else wprintf(L"(not ours)\n");
    } else if (!wcscmp(a[3], L"listen") && n > 4) {
        IUIAutomationFocusChangedEventHandler f = { &f_v };
        IUIAutomationNotificationEventHandler t = { &n_v };
        IUIAutomationPropertyChangedEventHandler p = { &p_v };
        IUIAutomation_AddFocusChangedEventHandler(ui, NULL, &f);
        PROPERTYID ids[2] = { UIA_ToggleToggleStatePropertyId, UIA_RangeValueValuePropertyId };
        IUIAutomation_AddPropertyChangedEventHandlerNativeArray(ui, root, TreeScope_Subtree, NULL, &p, ids, 2);
        IUIAutomation5 *five = NULL;
        IUIAutomation_QueryInterface(ui, &IID_IUIAutomation5, (void **)&five);
        if (five) IUIAutomation5_AddNotificationEventHandler(five, root, TreeScope_Subtree, NULL, &t);
        wprintf(L"listening\n"); fflush(stdout);
        Sleep((DWORD)_wtoi(a[4]) * 1000);
        IUIAutomation_RemoveAllEventHandlers(ui);
    } else if (n > 4) {
        walk(w, root, 0, a[4]);
        if (!found) { wprintf(L"nothing is called that\n"); return 1; }
        r = E_NOINTERFACE;
        void *p;
        if (!wcscmp(a[3], L"press")) {
            if ((p = pattern(found, UIA_TogglePatternId, &IID_IUIAutomationTogglePattern))) r = IUIAutomationTogglePattern_Toggle((IUIAutomationTogglePattern *)p);
            else if ((p = pattern(found, UIA_InvokePatternId, &IID_IUIAutomationInvokePattern))) r = IUIAutomationInvokePattern_Invoke((IUIAutomationInvokePattern *)p);
            else if ((p = pattern(found, UIA_SelectionItemPatternId, &IID_IUIAutomationSelectionItemPattern))) r = IUIAutomationSelectionItemPattern_Select((IUIAutomationSelectionItemPattern *)p);
        } else if (!wcscmp(a[3], L"choose")) { if ((p = pattern(found, UIA_SelectionItemPatternId, &IID_IUIAutomationSelectionItemPattern))) r = IUIAutomationSelectionItemPattern_Select((IUIAutomationSelectionItemPattern *)p); }
        else if (!wcscmp(a[3], L"open")) { if ((p = pattern(found, UIA_ExpandCollapsePatternId, &IID_IUIAutomationExpandCollapsePattern))) r = IUIAutomationExpandCollapsePattern_Expand((IUIAutomationExpandCollapsePattern *)p); }
        else if (!wcscmp(a[3], L"shut")) { if ((p = pattern(found, UIA_ExpandCollapsePatternId, &IID_IUIAutomationExpandCollapsePattern))) r = IUIAutomationExpandCollapsePattern_Collapse((IUIAutomationExpandCollapsePattern *)p); }
        else if (!wcscmp(a[3], L"see")) { if ((p = pattern(found, UIA_ScrollItemPatternId, &IID_IUIAutomationScrollItemPattern))) r = IUIAutomationScrollItemPattern_ScrollIntoView((IUIAutomationScrollItemPattern *)p); }
        else if (!wcscmp(a[3], L"set") && n > 5) {
            if ((p = pattern(found, UIA_RangeValuePatternId, &IID_IUIAutomationRangeValuePattern))) r = IUIAutomationRangeValuePattern_SetValue((IUIAutomationRangeValuePattern *)p, _wtof(a[5]));
            else if ((p = pattern(found, UIA_ValuePatternId, &IID_IUIAutomationValuePattern))) { BSTR s = SysAllocString(a[5]); r = IUIAutomationValuePattern_SetValue((IUIAutomationValuePattern *)p, s); SysFreeString(s); }
        }
        wprintf(FAILED(r) ? L"failed %08lx\n" : L"done\n", (unsigned long)r);
    }
    return FAILED(r) ? 1 : 0;
}
