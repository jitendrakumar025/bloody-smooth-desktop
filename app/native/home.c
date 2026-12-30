// What the home panel needs from Windows: the music that plays, notifications, what was copied, and the date.
// Music and notifications are read on one thread that sleeps until something is asked or a player tells of a change.
#define COBJMACROS
#include <windows.h>
#include <roapi.h>
#include <winstring.h>
#include <wincodec.h>
#include <shellapi.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windows.media.control.h>
#include <windows.ui.notifications.management.h>

HWND layer_window(void);
HRESULT WINAPI CreateStreamOverRandomAccessStream(IUnknown *from, const IID *id, void **out);
enum { MSG_NEWS = WM_APP + 6, ART = 64 };

#define MEDIA(name) __x_ABI_CWindows_CMedia_CControl_CIGlobalSystemMediaTransportControlsSession##name
#define TOAST(name) __x_ABI_CWindows_CUI_CNotifications_C##name
#define DROP(p) do { if (p) { ((IUnknown *)(p))->lpVtbl->Release((IUnknown *)(p)); (p) = NULL; } } while (0)

static const GUID id_managers = { 0x2050c4ee, 0x11a0, 0x57de, { 0xae, 0xd7, 0xc9, 0x7c, 0x70, 0x33, 0x82, 0x45 } };
static const GUID id_listeners = { 0xff6123cf, 0x4386, 0x4aa3, { 0xb7, 0x3d, 0xb8, 0x04, 0xe5, 0xb6, 0x3b, 0x23 } };
static const GUID id_async = { 0x00000036, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID id_agile = { 0x94ea2b94, 0xe9cc, 0x49e0, { 0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90 } };
static const GUID id_told[] = {
    { 0x0f2ce2b7, 0xafa7, 0x5ed0, { 0x8c, 0xb6, 0x8c, 0x40, 0xcf, 0x9b, 0x3a, 0x5f } }, // another title
    { 0x2bdf1426, 0xd41f, 0x5896, { 0x89, 0x7f, 0xef, 0xc0, 0xb0, 0xfa, 0x73, 0x92 } }, // played or paused
    { 0x228bd0ed, 0x1fa2, 0x5e9b, { 0xa6, 0xec, 0x42, 0x56, 0x61, 0x73, 0x10, 0x3b } }, // another player
};

static HANDLE wake;
static LONG want_music, want_notes, command, drop_all;
static volatile LONG drop_ids[16];
static SRWLOCK lock = SRWLOCK_INIT;
static char *news;
static size_t news_size;
static uint32_t *art_new, *art_shown;
static bool art_changed;

// ---- Being told by players ----

typedef struct Told Told;
struct Told { const struct { HRESULT(WINAPI *ask)(Told *, const GUID *, void **); ULONG(WINAPI *add)(Told *); ULONG(WINAPI *drop)(Told *); HRESULT(WINAPI *call)(Told *, void *, void *); } *table; };
static HRESULT WINAPI told_ask(Told *me, const GUID *id, void **out) {
    bool ok = IsEqualGUID(id, &IID_IUnknown) || IsEqualGUID(id, &id_agile);
    for (int i = 0; i < 3; i++) ok |= IsEqualGUID(id, &id_told[i]) != 0;
    *out = ok ? me : NULL;
    return ok ? S_OK : E_NOINTERFACE;
}
static ULONG WINAPI told_count(Told *me) { (void)me; return 1; }
static HRESULT WINAPI told_call(Told *me, void *from, void *what) { (void)me; (void)from; (void)what; InterlockedExchange(&want_music, 1); SetEvent(wake); return S_OK; }
static const struct { HRESULT(WINAPI *ask)(Told *, const GUID *, void **); ULONG(WINAPI *add)(Told *); ULONG(WINAPI *drop)(Told *); HRESULT(WINAPI *call)(Told *, void *, void *); } told_table = { told_ask, told_count, told_count, told_call };
static Told told = { (const void *)&told_table };

// ---- Reading ----

bool rt_done(void *operation);
bool rt_factory(const wchar_t *name, const GUID *id, void *out);

typedef struct { char *s; size_t n, room; } Text;

static void add(Text *t, const wchar_t *u, int n) {
    if (n > 600) n = 600;
    if (t->n + (size_t)n * 3 + 4 > t->room) { size_t room = t->room * 2 + (size_t)n * 3 + 4096; char *s = realloc(t->s, room); if (!s) return; t->s = s; t->room = room; }
    // Marks for the direction of writing have no picture and would show as a box.
    wchar_t seen[600];
    int m = 0;
    for (int i = 0; i < n; i++) if (!((u[i] >= 0x2066 && u[i] <= 0x2069) || (u[i] >= 0x202A && u[i] <= 0x202E) || u[i] == 0x200E || u[i] == 0x200F || u[i] == 0xFEFF)) seen[m++] = u[i];
    int k = m ? WideCharToMultiByte(CP_UTF8, 0, seen, m, t->s + t->n, (int)(t->room - t->n), NULL, NULL) : 0;
    for (int i = 0; i < k; i++) if ((unsigned char)t->s[t->n + (size_t)i] < 32) t->s[t->n + (size_t)i] = ' ';
    t->n += (size_t)k;
}
static void mark(Text *t, char c) { if (t->n < t->room) t->s[t->n++] = c; }
static void add_string(Text *t, HSTRING h) { UINT32 n = 0; const wchar_t *u = h ? WindowsGetStringRawBuffer(h, &n) : L""; add(t, u, (int)n); WindowsDeleteString(h); }

// Waits for something that Windows does in its own time, at most two seconds. Nobody else waits for this thread.
bool rt_done(void *operation) {
    IAsyncInfo *info;
    AsyncStatus s = Started;
    if (!operation || FAILED(((IUnknown *)operation)->lpVtbl->QueryInterface((IUnknown *)operation, &id_async, (void **)&info))) return false;
    for (int i = 0; i < 200 && SUCCEEDED(info->lpVtbl->get_Status(info, &s)) && s == Started; i++) Sleep(i < 20 ? 2 : 10);
    info->lpVtbl->Release(info);
    return s == Completed;
}

bool rt_factory(const wchar_t *name, const GUID *id, void *out) {
    HSTRING_HEADER head;
    HSTRING s;
    return SUCCEEDED(WindowsCreateStringReference(name, (UINT32)wcslen(name), &head, &s)) && SUCCEEDED(RoGetActivationFactory(s, id, out));
}

static uint32_t *load_art(__x_ABI_CWindows_CStorage_CStreams_CIRandomAccessStreamReference *ref) {
    __FIAsyncOperation_1_Windows__CStorage__CStreams__CIRandomAccessStreamWithContentType *op = NULL;
    __x_ABI_CWindows_CStorage_CStreams_CIRandomAccessStreamWithContentType *from = NULL;
    IStream *stream = NULL;
    IWICImagingFactory *wic = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapScaler *small_one = NULL;
    IWICFormatConverter *bgra = NULL;
    IWICBitmapClipper *middle = NULL;
    uint32_t *px = NULL;
    UINT w, h;
    if (SUCCEEDED(ref->lpVtbl->OpenReadAsync(ref, &op)) && rt_done(op) && SUCCEEDED(op->lpVtbl->GetResults(op, &from)) && from
        && SUCCEEDED(CreateStreamOverRandomAccessStream((IUnknown *)from, &IID_IStream, (void **)&stream))
        && SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&wic))
        && SUCCEEDED(IWICImagingFactory_CreateDecoderFromStream(wic, stream, NULL, WICDecodeMetadataCacheOnDemand, &decoder))
        && SUCCEEDED(IWICBitmapDecoder_GetFrame(decoder, 0, &frame)) && SUCCEEDED(IWICBitmapFrameDecode_GetSize(frame, &w, &h)) && w && h
        && SUCCEEDED(IWICImagingFactory_CreateBitmapClipper(wic, &middle)) && SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(wic, &small_one)) && SUCCEEDED(IWICImagingFactory_CreateFormatConverter(wic, &bgra))) {
        UINT side = min(w, h);
        WICRect r = { (INT)(w - side) / 2, (INT)(h - side) / 2, (INT)side, (INT)side };
        px = malloc(ART * ART * 4);
        if (px && !(SUCCEEDED(IWICBitmapClipper_Initialize(middle, (IWICBitmapSource *)frame, &r))
            && SUCCEEDED(IWICBitmapScaler_Initialize(small_one, (IWICBitmapSource *)middle, ART, ART, WICBitmapInterpolationModeFant))
            && SUCCEEDED(IWICFormatConverter_Initialize(bgra, (IWICBitmapSource *)small_one, &GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom))
            && SUCCEEDED(IWICFormatConverter_CopyPixels(bgra, NULL, ART * 4, ART * ART * 4, (BYTE *)px)))) { free(px); px = NULL; }
    }
    DROP(bgra); DROP(small_one); DROP(middle); DROP(frame); DROP(decoder); DROP(wic); DROP(stream); DROP(from); DROP(op);
    return px;
}

static MEDIA(Manager) *players;
static MEDIA() *player;
static EventRegistrationToken token_title, token_play;

static void find_player(void) {
    MEDIA() *now = NULL;
    if (!players) {
        MEDIA(ManagerStatics) *all = NULL;
        __FIAsyncOperation_1_Windows__CMedia__CControl__CGlobalSystemMediaTransportControlsSessionManager *op = NULL;
        EventRegistrationToken t;
        if (rt_factory(L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager", &id_managers, &all) && SUCCEEDED(all->lpVtbl->RequestAsync(all, &op)) && rt_done(op)
            && SUCCEEDED(op->lpVtbl->GetResults(op, &players)) && players) players->lpVtbl->add_CurrentSessionChanged(players, (void *)&told, &t);
        DROP(op); DROP(all);
        if (!players) return;
    }
    players->lpVtbl->GetCurrentSession(players, &now);
    if (now == player) { DROP(now); return; }
    if (player) { player->lpVtbl->remove_MediaPropertiesChanged(player, token_title); player->lpVtbl->remove_PlaybackInfoChanged(player, token_play); DROP(player); }
    player = now;
    if (player) { player->lpVtbl->add_MediaPropertiesChanged(player, (void *)&told, &token_title); player->lpVtbl->add_PlaybackInfoChanged(player, (void *)&told, &token_play); }
}

static void read_music(Text *t) {
    static uint64_t last_art;
    __FIAsyncOperation_1_Windows__CMedia__CControl__CGlobalSystemMediaTransportControlsSessionMediaProperties *op = NULL;
    MEDIA(MediaProperties) *about = NULL;
    MEDIA(PlaybackInfo) *info = NULL;
    __x_ABI_CWindows_CMedia_CControl_CGlobalSystemMediaTransportControlsSessionPlaybackStatus status = 0;
    find_player();
    uint64_t key = 0;
    uint32_t *px = NULL;
    if (player) {
        if (SUCCEEDED(player->lpVtbl->GetPlaybackInfo(player, &info)) && info) info->lpVtbl->get_PlaybackStatus(info, &status);
        if (SUCCEEDED(player->lpVtbl->TryGetMediaPropertiesAsync(player, &op)) && rt_done(op) && SUCCEEDED(op->lpVtbl->GetResults(op, &about)) && about) {
            HSTRING title = NULL, artist = NULL;
            about->lpVtbl->get_Title(about, &title);
            about->lpVtbl->get_Artist(about, &artist);
            if (WindowsGetStringLen(title)) {
                if (t->n + 8 > t->room) { char *s = realloc(t->s, t->room + 4096); if (s) { t->s = s; t->room += 4096; } }
                mark(t, 'm'); mark(t, '\t'); mark(t, status == GlobalSystemMediaTransportControlsSessionPlaybackStatus_Playing ? '1' : '0'); mark(t, '\t');
                size_t from = t->n;
                add_string(t, title); mark(t, '\t'); add_string(t, artist);
                key = 14695981039346656037ull;
                for (size_t i = from; i < t->n; i++) key = (key ^ (uint8_t)t->s[i]) * 1099511628211ull;
                mark(t, '\n');
                if (key != last_art) {
                    __x_ABI_CWindows_CStorage_CStreams_CIRandomAccessStreamReference *ref = NULL;
                    if (SUCCEEDED(about->lpVtbl->get_Thumbnail(about, &ref)) && ref) { px = load_art(ref); DROP(ref); }
                    // Browsers give the picture a little after the title, with news of its own.
                    if (!px) key = 0;
                }
            } else { WindowsDeleteString(title); WindowsDeleteString(artist); }
        }
    }
    if (key != last_art || px) {
        AcquireSRWLockExclusive(&lock);
        if (art_new != art_shown) free(art_new); // the shown one is freed when the next takes its place
        art_new = px; art_changed = true;
        ReleaseSRWLockExclusive(&lock);
        last_art = key;
    }
    DROP(info); DROP(about); DROP(op);
}

static TOAST(Management_CIUserNotificationListener) *listener;

static void read_notes(Text *t) {
    __FIAsyncOperation_1___FIVectorView_1_Windows__CUI__CNotifications__CUserNotification *op = NULL;
    __FIVectorView_1_Windows__CUI__CNotifications__CUserNotification *all = NULL;
    TOAST(Management_CUserNotificationListenerAccessStatus) access = 0;
    UINT32 n = 0;
    if (!listener) {
        TOAST(Management_CIUserNotificationListenerStatics) *s = NULL;
        if (rt_factory(L"Windows.UI.Notifications.Management.UserNotificationListener", &id_listeners, &s)) s->lpVtbl->get_Current(s, &listener);
        DROP(s);
    }
    if (!listener || FAILED(listener->lpVtbl->GetAccessStatus(listener, &access)) || access != UserNotificationListenerAccessStatus_Allowed) return;
    if (SUCCEEDED(listener->lpVtbl->GetNotificationsAsync(listener, NotificationKinds_Toast, &op)) && rt_done(op) && SUCCEEDED(op->lpVtbl->GetResults(op, &all)) && all) {
        all->lpVtbl->get_Size(all, &n);
        FILETIME now;
        GetSystemTimeAsFileTime(&now);
        for (UINT32 i = 0; i < n && i < 60; i++) {
            TOAST(IUserNotification) *one = NULL;
            TOAST(INotification) *body = NULL;
            TOAST(INotificationVisual) *visual = NULL;
            TOAST(INotificationBinding) *binding = NULL;
            __FIVectorView_1_Windows__CUI__CNotifications__CAdaptiveNotificationText *lines = NULL;
            __x_ABI_CWindows_CApplicationModel_CIAppInfo *app = NULL;
            __x_ABI_CWindows_CApplicationModel_CIAppDisplayInfo *shown = NULL;
            __x_ABI_CWindows_CFoundation_CDateTime made = { 0 };
            HSTRING name = NULL, id = NULL, kind;
            HSTRING_HEADER head;
            UINT32 number = 0, count = 0;
            wchar_t u[64];
            if (FAILED(all->lpVtbl->GetAt(all, i, &one)) || !one) continue;
            one->lpVtbl->get_Id(one, &number);
            one->lpVtbl->get_CreationTime(one, &made);
            if (SUCCEEDED(one->lpVtbl->get_AppInfo(one, &app)) && app) {
                app->lpVtbl->get_AppUserModelId(app, &id);
                if (SUCCEEDED(app->lpVtbl->get_DisplayInfo(app, &shown)) && shown) shown->lpVtbl->get_DisplayName(shown, &name);
            }
            uint64_t age = (((uint64_t)now.dwHighDateTime << 32 | now.dwLowDateTime) - (uint64_t)made.UniversalTime) / 10000000;
            add(t, u, swprintf(u, 64, L"n"));
            mark(t, '\t'); add(t, u, swprintf(u, 64, L"%u", number)); mark(t, '\t');
            add(t, u, swprintf(u, 64, L"%llu", (unsigned long long)(age / 60))); mark(t, '\t');
            add_string(t, name); mark(t, '\t'); add_string(t, id);
            WindowsCreateStringReference(L"ToastGeneric", 12, &head, &kind);
            if (SUCCEEDED(one->lpVtbl->get_Notification(one, &body)) && body && SUCCEEDED(body->lpVtbl->get_Visual(body, &visual)) && visual && SUCCEEDED(visual->lpVtbl->GetBinding(visual, kind, &binding)) && binding
                && SUCCEEDED(binding->lpVtbl->GetTextElements(binding, &lines)) && lines) lines->lpVtbl->get_Size(lines, &count);
            for (UINT32 k = 0; k < 3; k++) {
                TOAST(IAdaptiveNotificationText) *l = NULL;
                HSTRING s = NULL;
                mark(t, k < 2 ? '\t' : ' ');
                if (k < count && SUCCEEDED(lines->lpVtbl->GetAt(lines, k, &l)) && l) l->lpVtbl->get_Text(l, &s);
                add_string(t, s);
                DROP(l);
            }
            mark(t, '\n');
            DROP(lines); DROP(binding); DROP(visual); DROP(body); DROP(shown); DROP(app); DROP(one);
        }
    }
    DROP(all); DROP(op);
}

static void send_command(LONG c) {
    __FIAsyncOperation_1_boolean *op = NULL;
    if (!player) return;
    if (c == 1) player->lpVtbl->TryTogglePlayPauseAsync(player, &op);
    else if (c == 2) player->lpVtbl->TrySkipNextAsync(player, &op);
    else player->lpVtbl->TrySkipPreviousAsync(player, &op);
    rt_done(op);
    DROP(op);
}

static DWORD WINAPI follow(void *unused) {
    (void)unused;
    static Text music, notes, last;
    RoInitialize(RO_INIT_MULTITHREADED);
    for (;;) {
        WaitForSingleObject(wake, INFINITE);
        LONG c = InterlockedExchange(&command, 0);
        if (c) send_command(c);
        if (listener) {
            if (InterlockedExchange(&drop_all, 0)) { listener->lpVtbl->ClearNotifications(listener); want_notes = 1; }
            for (int i = 0; i < 16; i++) { LONG id = InterlockedExchange(&drop_ids[i], 0); if (id) { listener->lpVtbl->RemoveNotification(listener, (UINT32)id); want_notes = 1; } }
        }
        if (InterlockedExchange(&want_music, 0)) { music.n = 0; read_music(&music); }
        if (InterlockedExchange(&want_notes, 0)) { notes.n = 0; read_notes(&notes); }
        size_t n = music.n + notes.n;
        AcquireSRWLockExclusive(&lock);
        bool same = n == last.n && !art_changed && (!music.n || !memcmp(last.s, music.s, music.n)) && (!notes.n || !memcmp(last.s + music.n, notes.s, notes.n));
        ReleaseSRWLockExclusive(&lock);
        if (same) continue;
        if (n > last.room) { char *s = realloc(last.s, n + 1024); if (!s) continue; last.s = s; last.room = n + 1024; }
        if (music.n) memcpy(last.s, music.s, music.n);
        if (notes.n) memcpy(last.s + music.n, notes.s, notes.n);
        last.n = n;
        char *copy = malloc(n + 1);
        if (!copy) continue;
        if (n) memcpy(copy, last.s, n);
        AcquireSRWLockExclusive(&lock);
        free(news); news = copy; news_size = n; art_changed = false;
        ReleaseSRWLockExclusive(&lock);
        PostMessageW(layer_window(), MSG_NEWS, 0, 0);
    }
}

// Looks for notifications, and the first time for music too. News comes as an event.
void sb_home_look(void) {
    if (!wake) {
        wake = CreateEventW(NULL, FALSE, FALSE, NULL);
        want_music = 1;
        HANDLE h = CreateThread(NULL, 0, follow, NULL, 0, NULL);
        if (h) CloseHandle(h);
    }
    InterlockedExchange(&want_notes, 1);
    SetEvent(wake);
}

// Whether Windows wrote to its list of notifications since the last call. Windows tells only packaged apps of new ones,
// and reading the list every few seconds would cost more than the rest of the bar, but the time of this file is free.
uint32_t sb_notes_changed(void) {
    static wchar_t path[400];
    static uint64_t last;
    if (!path[0]) ExpandEnvironmentStringsW(L"%LOCALAPPDATA%\\Microsoft\\Windows\\Notifications\\wpndatabase.db-wal", path, 400);
    FILETIME w = { 0 };
    HANDLE h = CreateFileW(path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { GetFileTime(h, NULL, NULL, &w); CloseHandle(h); }
    uint64_t now = (uint64_t)w.dwHighDateTime << 32 | w.dwLowDateTime;
    bool changed = now != last;
    last = now;
    return changed;
}

// Lines of music (m, playing, title, artist) and notifications (n, number, minutes ago, app, its id, title, text).
uint64_t sb_home_news(uint8_t *out, size_t cap) {
    AcquireSRWLockExclusive(&lock);
    size_t n = news_size < cap ? news_size : cap;
    if (news && n) memcpy(out, news, n);
    free(news); news = NULL; news_size = 0;
    if (art_new != art_shown) { free(art_shown); art_shown = art_new; }
    ReleaseSRWLockExclusive(&lock);
    return n;
}

// The cover of what plays, ART pixels wide, or NULL. For the window's thread.
const uint32_t *home_art(void) { return art_shown; }

uint32_t sb_home_art(void) { return art_shown != NULL; }

// 1 plays or pauses, 2 goes on to the next piece, 3 back to the one before.
void sb_media(uint32_t what) { if (wake) { InterlockedExchange(&command, (LONG)what); SetEvent(wake); } }

// Takes a notification away, or all of them for 0.
void sb_note_drop(uint32_t id) {
    if (!wake) return;
    if (!id) InterlockedExchange(&drop_all, 1);
    else for (int i = 0; i < 16; i++) if (!InterlockedCompareExchange(&drop_ids[i], (LONG)id, 0)) break;
    SetEvent(wake);
}

// Year, month, day, seconds since midnight, and seconds since Windows started.
void sb_now(int32_t *out, size_t n) {
    SYSTEMTIME t;
    if (n < 5) return;
    GetLocalTime(&t);
    out[0] = t.wYear; out[1] = t.wMonth; out[2] = t.wDay; out[3] = t.wHour * 3600 + t.wMinute * 60 + t.wSecond; out[4] = (int32_t)(GetTickCount64() / 1000);
}

void sb_chime(void) { MessageBeep(MB_ICONASTERISK); }

// Whether what is on the clipboard may be kept. Password managers and others can ask that it is not.
bool home_may_keep(void) {
    static UINT keep_out, history;
    if (!keep_out) { keep_out = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing"); history = RegisterClipboardFormatW(L"CanIncludeInClipboardHistory"); }
    if (IsClipboardFormatAvailable(keep_out)) return false;
    if (!IsClipboardFormatAvailable(history)) return true;
    // When the wish cannot be read, it counts as a no.
    if (!OpenClipboard(layer_window())) return false;
    HANDLE h = GetClipboardData(history);
    const DWORD *may = h && GlobalSize(h) >= 4 ? GlobalLock(h) : NULL;
    bool ok = may && *may;
    if (may) GlobalUnlock(h);
    CloseClipboard();
    return ok;
}

// What was just copied: t and the text, or f and the paths, one in each line. Nothing when the program that copied it
// asks, as password managers do, that it is not kept.
uint64_t sb_copied(uint8_t *out, size_t cap) {
    uint64_t n = 0;
    HANDLE h;
    bool ok = home_may_keep();
    if (!ok || cap < 8 || !OpenClipboard(layer_window())) return 0;
    if (ok && (h = GetClipboardData(CF_HDROP)) != NULL) {
        UINT files = DragQueryFileW(h, 0xFFFFFFFF, NULL, 0);
        out[n++] = 'f';
        for (UINT i = 0; i < files && n + 1600 < cap; i++) {
            wchar_t p[520];
            n += (uint64_t)WideCharToMultiByte(CP_UTF8, 0, p, (int)DragQueryFileW(h, i, p, 520), (char *)out + n, (int)(cap - n), NULL, NULL);
            out[n++] = '\n';
        }
    } else if (ok && (h = GetClipboardData(CF_UNICODETEXT)) != NULL) {
        const wchar_t *u = GlobalLock(h);
        size_t len = u ? wcslen(u) : 0;
        // A text that is too long to keep is left out, because a part of it would be of no use.
        if (len && len * 3 < cap - 1) { out[n++] = 't'; n += (uint64_t)WideCharToMultiByte(CP_UTF8, 0, u, (int)len, (char *)out + 1, (int)cap - 1, NULL, NULL); }
        if (u) GlobalUnlock(h);
    }
    CloseClipboard();
    return n;
}
