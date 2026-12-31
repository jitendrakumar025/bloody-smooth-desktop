// Pages from the internet: each kind is fetched on a thread that ends by itself, and read there by `fetched.blood`.
// Nothing is asked before somebody types a town or a name at GitHub, or adds a calendar in the settings.
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

HWND layer_window(void);
DWORD web_page(const wchar_t *host, const wchar_t *path, char *page, size_t cap, size_t *size);
uint64_t sb_page_read(uint32_t which, int32_t i, int32_t code, const uint8_t *key, size_t key_n, const uint8_t *page, size_t page_n, uint8_t *out, size_t cap);

enum { MSG_FEED = WM_APP + 13, PAUSE = 400, SKY = 0, TOWNS, CALENDARS, HUB, KINDS };
// How big a page may be, and what is read out of all of them.
static const size_t page_room[KINDS] = { 256 << 10, 256 << 10, 8 << 20, 4 << 20 }, news_room[KINDS] = { 8 << 10, 8 << 10, 4 << 20, 20000 };

// What was read and not taken yet.
static SRWLOCK lock = SRWLOCK_INIT;
static struct { uint8_t *text; size_t size; } box[KINDS];
static volatile LONG asking[KINDS], turn;

struct ask { uint32_t which; LONG turn; size_t key_n; uint8_t key[128]; wchar_t pages[]; };

// A test has files of its own and leaves the internet alone.
static bool sample(uint32_t which, wchar_t *file) {
    const wchar_t *at = _wgetenv(which == CALENDARS ? L"BLOODY_SMOOTH_TEST_CAL" : which == HUB ? L"BLOODY_SMOOTH_TEST_HUB" : L"BLOODY_SMOOTH_TEST_SKY");
    return at && swprintf(file, MAX_PATH, L"%ls%ls", at, which == SKY ? L"\\forecast.json" : which == TOWNS ? L"\\towns.json" : L"") > 0;
}

static DWORD page_of(uint32_t which, wchar_t *address, char *page, size_t *size) {
    wchar_t file[MAX_PATH], *path = wcschr(address, L'/'), host[256];
    if (sample(which, file)) {
        DWORD got = 0;
        HANDLE f = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (f == INVALID_HANDLE_VALUE) return 404;
        bool good = ReadFile(f, page, (DWORD)page_room[which] - 1, &got, NULL);
        CloseHandle(f);
        *size = got;
        return good ? 200 : 0;
    }
    if (!path || path - address > 255) return 0;
    wcsncpy(host, address, (size_t)(path - address))[path - address] = 0;
    return web_page(host, path, page, page_room[which], size);
}

static DWORD WINAPI run(void *arg) {
    struct ask *a = arg;
    uint32_t w = a->which;
    // Only the last of several letters typed in a row is worth asking for.
    if (w == TOWNS) { Sleep(PAUSE); if (InterlockedCompareExchange(&turn, 0, 0) != a->turn) { free(a); return 0; } }
    char *page = malloc(page_room[w]);
    uint8_t *out = malloc(news_room[w]);
    size_t n = 0;
    int i = 0;
    if (page && out) for (wchar_t *next, *line = wcstok(a->pages, L"\n", &next); line; line = wcstok(NULL, L"\n", &next), i++) {
        size_t size = 0;
        DWORD code = page_of(w, line, page, &size);
        n += sb_page_read(w, i, (int32_t)code, a->key, a->key_n, (uint8_t *)page, code == 200 ? size : 0, out + n, news_room[w] - n);
    }
    free(page);
    bool last = w != TOWNS || InterlockedCompareExchange(&turn, 0, 0) == a->turn;
    free(a);
    if (n && last) {
        uint8_t *less = realloc(out, n);
        AcquireSRWLockExclusive(&lock);
        free(box[w].text);
        box[w].text = less ? less : out; box[w].size = n;
        ReleaseSRWLockExclusive(&lock);
    } else free(out);
    InterlockedExchange(&asking[w], 0);
    if (n && last) PostMessageW(layer_window(), MSG_FEED, 0, 0);
    return 0;
}

// Fetches the pages at these addresses, one in each line without "https://", for `key`. Of towns the newest question
// counts, and one without a page only calls off the last. Of the others only one is asked at a time. Returns 0 when
// nothing was asked.
uint32_t sb_fetch(uint32_t which, const uint8_t *key, size_t key_n, const uint8_t *pages, size_t n) {
    if (which >= KINDS) return 0;
    LONG mine = which == TOWNS ? InterlockedIncrement(&turn) : 0;
    if (!n || key_n > 128 || (which != TOWNS && InterlockedExchange(&asking[which], 1))) return 0;
    struct ask *a = calloc(1, sizeof *a + (n + 1) * sizeof(wchar_t));
    HANDLE h = NULL;
    if (a) {
        a->which = which; a->turn = mine; a->key_n = key_n;
        memcpy(a->key, key, key_n);
        MultiByteToWideChar(CP_UTF8, 0, (const char *)pages, (int)n, a->pages, (int)n);
        h = CreateThread(NULL, 0, run, a, 0, NULL);
    }
    if (h) { CloseHandle(h); return 1; }
    free(a);
    InterlockedExchange(&asking[which], 0);
    return 0;
}

// How long the news of a kind are. With room for them they are taken.
uint64_t sb_fetched(uint32_t which, uint8_t *out, size_t cap) {
    if (which >= KINDS) return 0;
    AcquireSRWLockExclusive(&lock);
    size_t n = box[which].size;
    if (n && n <= cap) { memcpy(out, box[which].text, n); free(box[which].text); box[which].text = NULL; box[which].size = 0; }
    ReleaseSRWLockExclusive(&lock);
    return n;
}
