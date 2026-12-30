// What a bar shows, and how it gets from one arrangement to the next. Blood paints a whole picture with everything in its
// new place. This file keeps that picture and the one from before, and shows the steps in between: each island and each
// panel goes from its old place and size to the new one while its content changes over. Place, size and picture of the
// window are given to Windows together, so nobody sees one of them without the others.
#include <windows.h>
#include <dwmapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "glide.h"

void glass_use(int side);
void glass_cut(HRGN all);
void glass_raise(void);
void glass_shapes(const RECT *r, const int *round, const int *strong, int n);

enum { SIDES = 6, HELD = 100 };
// A picture and where it is on the screen. Pictures have transparency and are premultiplied.
typedef struct { HDC dc; HBITMAP bmp; HGDIOBJ none; uint32_t *px; int w, h; POINT at; } Film;
static struct Reel {
    HWND win;
    Film pic, old, now;           // what Blood painted last, what was there before, and the step that is on the screen
    Shape to[GLIDE_MOST], was[GLIDE_MOST], seen[GLIDE_MOST * 2]; // the places in these, on the screen
    int to_n, was_n, seen_n, ms;
    bool waits, runs, top;        // the new picture is not painted yet; the steps are under way; the bar is at the top
    LONGLONG last;                // when the last step was, and how long the way took until then, in milliseconds
    double gone;
    RECT soil;                    // what Blood still has to paint
    int slid;                     // how far down all is moved, because the bar goes over the edge
    RECT pane;                    // the window with the glass, which stays where it is
    bool glass;
} reels[SIDES], *at = reels;

void glide_use(int side) { at = &reels[side]; }
void glide_open(HWND win) { at->win = win; }

static void drop(Film *f) {
    if (f->dc) { SelectObject(f->dc, f->none); DeleteObject(f->bmp); DeleteDC(f->dc); }
    *f = (Film){ 0 };
}
static bool make(Film *f, POINT where, int w, int h) {
    if (f->dc && f->w == w && f->h == h) { f->at = where; return true; }
    drop(f);
    BITMAPINFO bi = { .bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB } };
    void *bits = NULL;
    HDC dc = CreateCompatibleDC(NULL);
    HBITMAP bmp = dc ? CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0) : NULL;
    if (!bmp) { if (dc) DeleteDC(dc); return false; }
    *f = (Film){ dc, bmp, SelectObject(dc, bmp), bits, w, h, where };
    return true;
}

void glide_close(void) {
    drop(&at->pic); drop(&at->old); drop(&at->now);
    *at = (struct Reel){ 0 };
}

static LONGLONG tick(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }

static bool same(const Shape *a, const Shape *b) { return a->id % HELD == b->id % HELD && a->round == b->round && EqualRect(&a->r, &b->r); }

// What Blood is going to paint has this place, size and shapes, which are inside of it. Changes that are known here go
// there in `ms`. Afterwards all has to be painted.
bool glide_place(POINT where, int w, int h, const Shape *s, int n, int ms, bool top) {
    Shape next[GLIDE_MOST];
    if (n > GLIDE_MOST) n = GLIDE_MOST;
    bool other = !at->pic.dc || at->pic.w != w || at->pic.h != h || at->pic.at.x != where.x || at->pic.at.y != where.y || n != at->to_n;
    for (int i = 0; i < n; i++) {
        next[i] = s[i];
        OffsetRect(&next[i].r, where.x, where.y);
        if (!other && !same(&next[i], &at->to[i])) other = true;
    }
    at->soil = (RECT){ 0, 0, w, h };
    if (!other) return true;
    // A picture that nobody has seen yet is no place to start from.
    if (!at->waits) {
        Film *from = at->runs ? &at->now : &at->pic, spare = at->old;
        at->old = *from;
        *from = spare;
        at->was_n = at->runs ? min(at->seen_n, GLIDE_MOST) : at->to_n;
        memcpy(at->was, at->runs ? at->seen : at->to, sizeof *at->was * (size_t)at->was_n);
    }
    at->waits = true;
    at->runs = false;
    at->ms = at->old.dc ? ms : 0;
    at->top = top;
    memcpy(at->to, next, sizeof *next * (size_t)n);
    at->to_n = n;
    return make(&at->pic, where, w, h);
}

HDC glide_dc(void) { return at->pic.dc; }
int glide_width(void) { return at->pic.w; }
void glide_soil(const RECT *r) { if (r) UnionRect(&at->soil, &at->soil, r); else at->soil = (RECT){ 0, 0, at->pic.w, at->pic.h }; }
// What has to be painted now. A new picture is always painted as a whole.
RECT glide_take(void) {
    RECT r, all = { 0, 0, at->pic.w, at->pic.h };
    if (at->waits) at->soil = all;
    IntersectRect(&r, &at->soil, &all);
    SetRectEmpty(&at->soil);
    return r;
}
// How far the inside of the final window is from the inside of the one on the screen.
POINT glide_drift(void) { return at->runs && at->now.dc ? (POINT){ at->pic.at.x - at->now.at.x, at->pic.at.y - at->now.at.y } : (POINT){ 0, 0 }; }

static void show(const Film *f, const RECT *part) {
    POINT to = { f->at.x, f->at.y + at->slid }, from = { 0, 0 };
    SIZE size = { f->w, f->h };
    BLENDFUNCTION how = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UPDATELAYEREDWINDOWINFO u = { .cbSize = sizeof u, .pptDst = &to, .psize = &size, .hdcSrc = f->dc, .pptSrc = &from, .pblend = &how, .dwFlags = ULW_ALPHA, .prcDirty = part };
    GdiFlush();
    if (!UpdateLayeredWindowIndirect(at->win, &u) && part) { u.prcDirty = NULL; UpdateLayeredWindowIndirect(at->win, &u); }
}

// ---- Glass ----


static void glass_at(const Shape *s, int n) {
    RECT r[GLIDE_MOST * 2];
    int round[GLIDE_MOST * 2], strong[GLIDE_MOST * 2];
    if (!at->glass) return;
    n = min(n, GLIDE_GLASS);
    for (int i = 0; i < n; i++) { r[i] = s[i].r; OffsetRect(&r[i], -at->pane.left, at->slid - at->pane.top); round[i] = s[i].round; strong[i] = s[i].strong; }
    glass_shapes(r, round, strong, n);
}
// The window with the glass takes the pointer where it is, so it is only where shapes are, or come by.
static void glass_room(bool on_the_way) {
    if (!at->glass) return;
    HRGN all = CreateRectRgn(0, 0, 0, 0);
    for (int k = 0; k < at->to_n + (on_the_way ? at->was_n : 0); k++) {
        RECT r = k < at->to_n ? at->to[k].r : at->was[k - at->to_n].r;
        if (on_the_way) for (int i = 0; i < at->was_n && k < at->to_n; i++) if (at->was[i].id % HELD == at->to[k].id % HELD) UnionRect(&r, &r, &at->was[i].r);
        OffsetRect(&r, -at->pane.left, at->slid - at->pane.top);
        HRGN one = CreateRectRgnIndirect(&r);
        CombineRgn(all, all, one, RGN_OR);
        DeleteObject(one);
    }
    // Only what has not gone over the edge may be seen, because the taskbar of Windows can be there.
    HRGN edge = CreateRectRgn(0, 0, at->pane.right - at->pane.left, at->pane.bottom - at->pane.top);
    CombineRgn(all, all, edge, RGN_AND);
    DeleteObject(edge);
    glass_cut(all);
}
void glide_glass(bool on, RECT pane) { at->glass = on; at->pane = pane; }

// ---- The steps in between ----

// Which column or row of a picture's shape belongs to each one on the screen. All keeps to one side, and -1 is where the
// shape has nothing, because it is smaller than what is shown. In `rim` the other end stays an end, for the outline.
static void match(int *map, int *rim, int shown, int real, int round, bool from_end) {
    int cap = min(round, min(shown, real) / 2);
    for (int i = 0; i < shown; i++) {
        int k = from_end ? shown - 1 - i : i, far_ = shown - 1 - k;
        int in = far_ < cap ? real - 1 - far_ : k < real - cap ? k : cap;
        rim[i] = from_end ? real - 1 - in : in;
        map[i] = k >= real ? -1 : from_end ? real - 1 - k : k;
    }
}

static inline uint32_t mix(uint32_t a, uint32_t b, uint32_t f) { // f of 256 parts are b
    if (a == b) return a;
    uint32_t lo = ((a & 0xFF00FF) * (256 - f) + (b & 0xFF00FF) * f) >> 8 & 0xFF00FF;
    uint32_t hi = ((a >> 8 & 0xFF00FF) * (256 - f) + (b >> 8 & 0xFF00FF) * f) & 0xFF00FF00;
    return lo | hi;
}

typedef struct { const Film *film; RECT r; int round; uint32_t plain; int *cols, *rows, *rim_cols, *rim_rows; } Part;

static Part part(const Film *f, const Shape *s, int w, int h, bool top, int *room, int most) {
    Part p = { .film = f, .r = s->r, .round = s->round, .cols = room, .rows = room + most, .rim_cols = room + 2 * most, .rim_rows = room + 3 * most };
    OffsetRect(&p.r, -f->at.x, -f->at.y);
    match(p.cols, p.rim_cols, w, p.r.right - p.r.left, s->round, false);
    match(p.rows, p.rim_rows, h, p.r.bottom - p.r.top, s->round, !top);
    // The ground of the shape, where nothing is written: just inside of the upper edge.
    int x = (p.r.left + p.r.right) / 2, y = p.r.top + 3;
    p.plain = x >= 0 && x < f->w && y >= 0 && y < f->h ? f->px[(size_t)y * f->w + x] : 0;
    return p;
}
// Whether a place in a shape belongs to its outline, or is outside of its round corners.
static inline bool outer(int i, int j, int w, int h, int q) {
    int dx = min(i, w - 1 - i), dy = min(j, h - 1 - j);
    return dx < 2 || dy < 2 || (dx < q && dy < q && (q - dx) * (q - dx) + (q - dy) * (q - dy) > (q - 2) * (q - 2));
}
// The colour of a place in the shape. `rim` is whether it belongs to the outline.
static inline uint32_t sample(const Part *p, int i, int j, bool rim) {
    int col = rim ? p->rim_cols[i] : p->cols[i], row = rim ? p->rim_rows[j] : p->rows[j];
    if (col < 0 || row < 0 || (!rim && outer(col, row, p->r.right - p->r.left, p->r.bottom - p->r.top, p->round))) return p->plain;
    int x = p->r.left + col, y = p->r.top + row;
    return (unsigned)x < (unsigned)p->film->w && (unsigned)y < (unsigned)p->film->h ? p->film->px[(size_t)y * p->film->w + x] : 0;
}

static int *maps;
static int maps_room;

// Paints a shape at its place on the way: `a` is what it was and `b` what it becomes, of which one can be missing.
static void lay(Film *on, const Shape *seen, const Film *fa, const Shape *a, const Film *fb, const Shape *b, uint32_t f, bool top) {
    RECT r = seen->r;
    int w = r.right - r.left, h = r.bottom - r.top, most = max(w, h);
    if (w <= 0 || h <= 0) return;
    if (most > maps_room) {
        int *more = realloc(maps, sizeof *maps * 8 * (size_t)most);
        if (!more) return;
        maps = more; maps_room = most;
    }
    Part pa = { 0 }, pb = { 0 };
    if (a) pa = part(fa, a, w, h, top, maps, maps_room);
    if (b) pb = part(fb, b, w, h, top, maps + 4 * maps_room, maps_room);
    if (!a) { pa = pb; f = 256; }
    if (!b) { pb = pa; f = 0; }
    uint32_t strong = (uint32_t)seen->strong * 256 / 1000;
    int q = min(seen->round, min(w, h) / 2);
    for (int j = max(0, on->at.y - r.top); j < h && r.top + j < on->at.y + on->h; j++) {
        uint32_t *row = on->px + (size_t)(r.top + j - on->at.y) * on->w + (r.left - on->at.x);
        for (int i = max(0, on->at.x - r.left); i < w && r.left + i < on->at.x + on->w; i++) {
            bool rim = outer(i, j, w, h, q);
            uint32_t c = f == 256 ? sample(&pb, i, j, rim) : f == 0 ? sample(&pa, i, j, rim) : mix(sample(&pa, i, j, rim), sample(&pb, i, j, rim), f);
            if (strong < 256) c = mix(0, c, strong);
            uint32_t d = row[i];
            if (d) { uint32_t keep = 256 - (c >> 24) * 256 / 255; c += mix(0, d, keep); }
            row[i] = c;
        }
    }
}

static int between(int a, int b, double e) { double v = a + (b - a) * e; return (int)(v < 0 ? v - 0.5 : v + 0.5); }

// The size of a shape that comes or goes, at this part of its way: a panel rises from the bar, an island opens from its middle.
static void shrink(Shape *s, double e, bool top) {
    int w = s->r.right - s->r.left, h = s->r.bottom - s->r.top;
    s->strong = (int)(1000 * e);
    if (h > w / 4 && w > 4 * s->round) { int by = (int)((1 - e) * s->round * 0.6); OffsetRect(&s->r, 0, top ? -by : by); }
    else { int by = (int)((1 - e) * w * 0.2); InflateRect(&s->r, -by, 0); }
}

// Paints the step for a moment, from 0 to 1, and says where the shapes are in it.
static void step(double t) {
    double u = 1 - t, e = 1 - u * u * u * u, over = min(1.0, t * 2.5), off = min(1.0, t * 4);
    Shape *seen = at->seen;
    int n = 0;
    memset(at->now.px, 0, (size_t)at->now.w * at->now.h * 4);
    // What goes lies below what comes.
    for (int i = 0; i < at->was_n; i++) {
        bool stays = false;
        for (int k = 0; k < at->to_n; k++) if (at->to[k].id % HELD == at->was[i].id % HELD) stays = true;
        if (stays || off >= 1) continue;
        seen[n] = at->was[i];
        int had = at->was[i].strong;
        shrink(&seen[n], 1 - off, at->top);
        seen[n].strong = seen[n].strong * had / 1000;
        lay(&at->now, &seen[n], &at->old, &at->was[i], NULL, NULL, 0, at->top);
        n++;
    }
    for (int k = 0; k < at->to_n; k++) {
        const Shape *b = &at->to[k], *a = NULL;
        for (int i = 0; i < at->was_n; i++) if (at->was[i].id % HELD == b->id % HELD) a = &at->was[i];
        seen[n] = *b;
        if (!a) shrink(&seen[n], e, at->top);
        else if (b->id < HELD) {
            seen[n].r = (RECT){ between(a->r.left, b->r.left, e), between(a->r.top, b->r.top, e), between(a->r.right, b->r.right, e), between(a->r.bottom, b->r.bottom, e) };
            seen[n].round = between(a->round, b->round, e);
            seen[n].strong = between(a->strong, 1000, e);
        }
        bool sized = a && (a->r.right - a->r.left != b->r.right - b->r.left || a->r.bottom - a->r.top != b->r.bottom - b->r.top);
        lay(&at->now, &seen[n], &at->old, sized ? a : NULL, &at->pic, b, (uint32_t)(256 * over), at->top);
        n++;
    }
    at->seen_n = n;
}

// For tests: writes how many steps there were and how long all took into the file BLOODY_SMOOTH_TEST_STEPS.
static void count(bool end) {
    static int steps;
    static LONGLONG begun;
    static const wchar_t *file = L"";
    if (file && !*file) file = _wgetenv(L"BLOODY_SMOOTH_TEST_STEPS");
    if (!file) return;
    LARGE_INTEGER f;
    if (!end) { if (!steps++) begun = tick(); return; }
    FILE *o = steps ? _wfopen(file, L"a") : NULL;
    QueryPerformanceFrequency(&f);
    if (o) { fprintf(o, "%d %d %.0f\n", steps, at->now.h, (double)(tick() - begun) * 1000 / (double)f.QuadPart); fclose(o); }
    steps = 0;
}

static void finish(void) {
    count(true);
    at->runs = false;
    for (int i = 0; i < at->to_n; i++) at->to[i].strong = 1000;
    show(&at->pic, NULL);
    glass_at(at->to, at->to_n);
    glass_room(false);
    drop(&at->old); drop(&at->now);
    at->was_n = at->seen_n = 0;
}

// Blood has painted `part`. Returns whether steps follow.
bool glide_painted(const RECT *part) {
    if (at->runs) return false;
    if (!at->waits) { if (at->pic.dc) show(&at->pic, part); return false; }
    at->waits = false;
    if (at->ms > 0) {
        POINT a = { min(at->old.at.x, at->pic.at.x), min(at->old.at.y, at->pic.at.y) };
        int right = max(at->old.at.x + at->old.w, at->pic.at.x + at->pic.w), below = max(at->old.at.y + at->old.h, at->pic.at.y + at->pic.h);
        if (make(&at->now, a, right - a.x, below - a.y)) {
            at->runs = true;
            at->last = 0; at->gone = 0;
            glass_room(true);
            return true;
        }
    }
    DwmFlush();
    finish();
    return false;
}

// The next step. It is painted first and shown right after the screen was drawn, so that window and glass get into the
// same frame. Returns whether there are more.
bool glide_step(void) {
    LARGE_INTEGER f;
    if (!at->runs) return false;
    QueryPerformanceFrequency(&f);
    // The way begins with the first step, and a computer that is busy for a moment does not jump over a part of it.
    LONGLONG now = tick();
    at->gone += at->last ? min(34.0, (double)(now - at->last) * 1000 / (double)f.QuadPart) : 12;
    at->last = now;
    double t = at->gone / at->ms;
    if (t < 1) step(t);
    DwmFlush();
    if (t >= 1) { finish(); return false; }
    show(&at->now, NULL);
    count(false);
    glass_at(at->seen, at->seen_n);
    // A window that gets the keyboard back can come in front in the meantime.
    if (at->glass) glass_raise();
    return true;
}

// Moves all of it down by so much. A way that has begun ends at once.
void glide_slide(int by) {
    if (at->slid == by) return;
    at->slid = by;
    if (at->runs) { finish(); return; }
    if (at->waits || !at->pic.dc) return;
    SetWindowPos(at->win, NULL, at->pic.at.x, at->pic.at.y + by, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    glass_at(at->to, at->to_n);
    glass_room(false);
}

// After the glass was changed or shown again.
void glide_glass_again(void) { if (at->waits) return; if (at->runs) glass_at(at->seen, at->seen_n); else { glass_at(at->to, at->to_n); glass_room(false); } }
