// Glass behind the bar: shapes with round ends that show the blurred desktop, drawn by Windows' own compositor.
// They are in a window of their own, right behind the one layer.c paints, because Windows puts
// such shapes over whatever their own window paints. Nothing here uses the graphics card from this process.
#define COBJMACROS
#include <windows.h>
#include <roapi.h>
#include <winstring.h>
#include <dwmapi.h>
#include <stdint.h>
#include <windows.ui.composition.h>

#define UIC(name) __x_ABI_CWindows_CUI_CComposition_C##name
typedef struct __x_ABI_CWindows_CFoundation_CNumerics_CVector2 Vec2;
typedef struct __x_ABI_CWindows_CFoundation_CNumerics_CVector3 Vec3;

static const GUID id_compositor = { 0xb403ca50, 0x7f8c, 0x4e83, { 0x98, 0x5f, 0xcc, 0x45, 0x06, 0x00, 0x36, 0xd8 } };
static const GUID id_compositor3 = { 0xc9dd8ef0, 0x6eb1, 0x4e3c, { 0xa6, 0x58, 0x67, 0x5d, 0x9c, 0x64, 0xd4, 0xab } };
static const GUID id_compositor5 = { 0x48ea31ad, 0x7fcd, 0x4076, { 0xa7, 0x9c, 0x90, 0xcc, 0x4b, 0x85, 0x2c, 0x9b } };
static const GUID id_compositor6 = { 0x7a38b2bd, 0xcec8, 0x4eeb, { 0x83, 0x0f, 0xd8, 0xd0, 0x7a, 0xed, 0xeb, 0xc3 } };
static const GUID id_wallpaper = { 0x0d8fb190, 0xf122, 0x5b8d, { 0x9f, 0xdd, 0x54, 0x3b, 0x0d, 0x8e, 0xb7, 0xf3 } };
static const GUID id_target = { 0xa1bea8ba, 0xd726, 0x4663, { 0x81, 0x29, 0x6b, 0x5e, 0x79, 0x27, 0xff, 0xa6 } };
static const GUID id_visual = { 0x117e202d, 0xa859, 0x4c89, { 0x87, 0x3b, 0xc2, 0xaa, 0x56, 0x67, 0x88, 0xe3 } };
static const GUID id_geometry = { 0xe985217c, 0x6a17, 0x4207, { 0xab, 0xd8, 0x5f, 0xd3, 0xdd, 0x61, 0x2a, 0x9d } };
static const GUID id_clip = { 0x1ccd2a52, 0xcfc7, 0x4ace, { 0x99, 0x83, 0x14, 0x6b, 0xb8, 0xeb, 0x6a, 0x3c } };
static const GUID id_brush = { 0xab0d7608, 0x30c0, 0x40e9, { 0xb5, 0x68, 0xb6, 0x0a, 0x6b, 0xd1, 0xfb, 0x46 } };
static const GUID id_interop = { 0x29e691fa, 0x4567, 0x4dca, { 0xb3, 0x19, 0xd0, 0xf2, 0x07, 0xeb, 0x68, 0x07 } };

typedef struct Interop Interop; // ICompositorDesktopInterop, which its header only describes for C++
struct Interop { struct { HRESULT(WINAPI *QueryInterface)(Interop *, const GUID *, void **); ULONG(WINAPI *AddRef)(Interop *); ULONG(WINAPI *Release)(Interop *);
    HRESULT(WINAPI *CreateDesktopWindowTarget)(Interop *, HWND, BOOL, IUnknown **); } *lpVtbl; };
typedef struct { DWORD size; int thread, apartment; } QueueOptions;

enum { SHAPES = 24, SIDES = 6 };
static UIC(ICompositor) *comp;
static UIC(ICompositor5) *comp5;
static UIC(ICompositor6) *comp6;
static Interop *interop;
static UIC(ICompositionBrush) *blur, *live, *paper;
// Each screen has a window of its own with glass, and `at` is the one that all of this is about.
static struct Pane {
    HWND win;
    IUnknown *window_target;
    UIC(IVisualCollection) *children;
    struct { UIC(IVisual) *visual; UIC(ISpriteVisual) *sprite; UIC(ICompositionRoundedRectangleGeometry) *shape; } shapes[SHAPES];
    int count;
} panes[SIDES], *at = panes;

#define ASK(from, id, to) ((IUnknown *)(from))->lpVtbl->QueryInterface((IUnknown *)(from), &(id), (void **)(to))
#define TRY(call) do { if (FAILED(call)) return false; } while (0)

void glass_use(int side) { at = &panes[side]; }

// Makes what all windows share.
static bool begin(void) {
    static IUnknown *queue;
    HMODULE core = LoadLibraryExW(L"CoreMessaging.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    HRESULT(WINAPI *make)(QueueOptions, IUnknown **) = (HRESULT(WINAPI *)(QueueOptions, IUnknown **))(void *)GetProcAddress(core, "CreateDispatcherQueueController");
    if (!make) return false;
    TRY(make((QueueOptions){ sizeof(QueueOptions), 2, 0 }, &queue)); // for the current thread
    static const wchar_t name[] = L"Windows.UI.Composition.Compositor";
    HSTRING_HEADER head;
    HSTRING s;
    IInspectable *made;
    TRY(WindowsCreateStringReference(name, ARRAYSIZE(name) - 1, &head, &s));
    TRY(RoActivateInstance(s, &made));
    UIC(ICompositor3) *comp3;
    UIC(ICompositionBackdropBrush) *backdrop;
    TRY(ASK(made, id_compositor, &comp));
    TRY(ASK(made, id_compositor3, &comp3));
    TRY(ASK(made, id_compositor5, &comp5));
    TRY(ASK(made, id_compositor6, &comp6));
    TRY(ASK(made, id_interop, &interop));
    TRY(comp3->lpVtbl->CreateHostBackdropBrush(comp3, &backdrop));
    TRY(ASK(backdrop, id_brush, &live));
    blur = live;
    return true;
}

bool glass_open(HWND above) {
    WNDCLASSW c = { .lpfnWndProc = DefWindowProcW, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"BloodySmoothGlass" };
    RegisterClassW(&c);
    at->win = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, c.lpszClassName, L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, c.hInstance, NULL);
    if (!at->win) return false;
    if (!live && !begin()) return false;
    UIC(IContainerVisual) *root;
    UIC(IVisual) *root_visual;
    UIC(ICompositionTarget) *target;
    BOOL on = TRUE;
    TRY(DwmSetWindowAttribute(at->win, 17, &on, sizeof on)); // DWMWA_USE_HOSTBACKDROPBRUSH
    TRY(interop->lpVtbl->CreateDesktopWindowTarget(interop, at->win, FALSE, &at->window_target));
    TRY(ASK(at->window_target, id_target, &target));
    TRY(comp->lpVtbl->CreateContainerVisual(comp, &root));
    TRY(ASK(root, id_visual, &root_visual));
    TRY(target->lpVtbl->put_Root(target, root_visual));
    TRY(root->lpVtbl->get_Children(root, &at->children));
    target->lpVtbl->Release(target); root_visual->lpVtbl->Release(root_visual); root->lpVtbl->Release(root);
    SetWindowLongPtrW(above, GWLP_HWNDPARENT, (LONG_PTR)at->win); // an owned window always stays in front of its owner
    return true;
}

// Ends the glass of a screen that is gone. The bar in front of it goes with it, because this window owns it.
void glass_close(void) {
    for (int i = 0; i < at->count; i++) {
        at->shapes[i].shape->lpVtbl->Release(at->shapes[i].shape);
        at->shapes[i].sprite->lpVtbl->Release(at->shapes[i].sprite);
        at->shapes[i].visual->lpVtbl->Release(at->shapes[i].visual);
    }
    if (at->children) at->children->lpVtbl->Release(at->children);
    if (at->window_target) at->window_target->lpVtbl->Release(at->window_target);
    if (at->win) DestroyWindow(at->win);
    *at = (struct Pane){ 0 };
}

static bool add(void) {
    UIC(ISpriteVisual) *sprite;
    UIC(ICompositionGeometry) *geometry;
    UIC(ICompositionGeometricClip) *cut;
    UIC(ICompositionClip) *clip;
    TRY(comp->lpVtbl->CreateSpriteVisual(comp, &sprite));
    TRY(sprite->lpVtbl->put_Brush(sprite, blur));
    TRY(ASK(sprite, id_visual, &at->shapes[at->count].visual));
    TRY(comp5->lpVtbl->CreateRoundedRectangleGeometry(comp5, &at->shapes[at->count].shape));
    TRY(ASK(at->shapes[at->count].shape, id_geometry, &geometry));
    TRY(comp6->lpVtbl->CreateGeometricClipWithGeometry(comp6, geometry, &cut));
    TRY(ASK(cut, id_clip, &clip));
    TRY(at->shapes[at->count].visual->lpVtbl->put_Clip(at->shapes[at->count].visual, clip));
    TRY(at->children->lpVtbl->InsertAtTop(at->children, at->shapes[at->count].visual));
    clip->lpVtbl->Release(clip); cut->lpVtbl->Release(cut); geometry->lpVtbl->Release(geometry);
    at->shapes[at->count].sprite = sprite;
    at->count++;
    return true;
}

// Shows what is behind (0) or the wallpaper (1), both blurred by Windows. Returns whether Windows can.
bool glass_kind(int kind) {
    if (!live) return false;
    if (kind && !paper) {
        UIC(ICompositorWithBlurredWallpaperBackdropBrush) *maker;
        UIC(ICompositionBackdropBrush) *made = NULL;
        if (FAILED(ASK(comp, id_wallpaper, &maker))) return false;
        maker->lpVtbl->TryCreateBlurredWallpaperBackdropBrush(maker, &made);
        maker->lpVtbl->Release(maker);
        if (!made) return false;
        TRY(ASK(made, id_brush, &paper));
        made->lpVtbl->Release(made);
    }
    blur = kind ? paper : live;
    for (struct Pane *p = panes; p < panes + SIDES; p++) for (int i = 0; i < p->count; i++) p->shapes[i].sprite->lpVtbl->put_Brush(p->shapes[i].sprite, blur);
    return true;
}

void glass_place(int x, int y, int w, int h) { SetWindowPos(at->win, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW); }

// The bar comes along, because this window owns it.
void glass_raise(void) { SetWindowPos(at->win, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE); }

void glass_hide(void) { if (at->win) ShowWindow(at->win, SW_HIDE); }

// Takes over the region.
void glass_cut(HRGN all) { SetWindowRgn(at->win, all, FALSE); }

// Puts the shapes at these places, with corners as round as this in pixels, and as strong as this, up to 1000.
void glass_shapes(const RECT *r, const int *corner, const int *strong, int n) {
    if (!blur) return;
    while (at->count < n && at->count < SHAPES) if (!add()) return;
    for (int i = 0; i < at->count; i++) {
        UIC(IVisual) *v = at->shapes[i].visual;
        v->lpVtbl->put_IsVisible(v, i < n);
        if (i >= n) continue;
        Vec2 size = { (float)(r[i].right - r[i].left), (float)(r[i].bottom - r[i].top) }, round = { (float)corner[i], (float)corner[i] };
        v->lpVtbl->put_Offset(v, (Vec3){ (float)r[i].left, (float)r[i].top, 0 });
        v->lpVtbl->put_Size(v, size);
        v->lpVtbl->put_Opacity(v, (float)strong[i] / 1000);
        at->shapes[i].shape->lpVtbl->put_Size(at->shapes[i].shape, size);
        at->shapes[i].shape->lpVtbl->put_CornerRadius(at->shapes[i].shape, round);
    }
}
