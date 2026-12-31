// The threads on which `find.blood` adds up the sizes of folders and looks for names, and what they found out so far. Each of
// the two has one thread at a time, which stops when something else is asked for.
#include <windows.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

HWND layer_window(void);
void sb_find_work(uint32_t what, uint32_t turn, const uint8_t *dir, size_t n, const uint8_t *text, size_t m);

enum { SIZES, FOUND, KINDS, MSG_FEED = WM_APP + 13 };

typedef struct { uint32_t what; LONG turn; size_t n, m; uint8_t text[]; } Ask;
static volatile LONG turns[KINDS];
static volatile LONG walkers;       // threads that may have a folder open
static SRWLOCK lock = SRWLOCK_INIT;
static struct { uint8_t *text; size_t n, room; bool busy, news; ULONGLONG told; } got[KINDS];

// Whether nobody wants to know this any more.
uint32_t sb_find_over(uint32_t what, uint32_t turn) { return turns[what] != (LONG)turn; }

// Adds a line to what was found out, and tells the window now and then.
void sb_find_tell(uint32_t what, uint32_t turn, const uint8_t *line, size_t n) {
    bool now = false;
    AcquireSRWLockExclusive(&lock);
    if (!sb_find_over(what, turn)) {
        if (got[what].n + n > got[what].room) {
            uint8_t *more = realloc(got[what].text, (got[what].room + n) * 2);
            if (more) { got[what].text = more; got[what].room = (got[what].room + n) * 2; }
        }
        if (got[what].n + n <= got[what].room) { memcpy(got[what].text + got[what].n, line, n); got[what].n += n; }
        now = GetTickCount64() - got[what].told > 150;
        if (now) got[what].told = GetTickCount64();
        got[what].news = true;
    }
    ReleaseSRWLockExclusive(&lock);
    if (now) PostMessageW(layer_window(), MSG_FEED, 0, 0);
}

static DWORD WINAPI work(void *arg) {
    Ask *a = arg;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    sb_find_work(a->what, (uint32_t)a->turn, a->text, a->n, a->text + a->n, a->m);
    AcquireSRWLockExclusive(&lock);
    bool mine = !sb_find_over(a->what, (uint32_t)a->turn);
    if (mine) { got[a->what].busy = false; got[a->what].news = true; }
    ReleaseSRWLockExclusive(&lock);
    if (mine) PostMessageW(layer_window(), MSG_FEED, 0, 0);
    free(a);
    InterlockedDecrement(&walkers);
    return 0;
}

// Asks for the sizes of folders in `dir`, a line with the name of each (0), or for what is below it with `text` in its name (1).
// Without a text it only stops what is under way.
void sb_find(uint32_t what, const uint8_t *dir, size_t n, const uint8_t *text, size_t m) {
    if (what >= KINDS) return;
    AcquireSRWLockExclusive(&lock);
    LONG turn = InterlockedIncrement(&turns[what]);
    got[what].n = 0; got[what].news = got[what].busy = false; got[what].told = GetTickCount64() - 100;
    ReleaseSRWLockExclusive(&lock);
    Ask *a = n && m ? malloc(sizeof *a + n + m) : NULL;
    if (!a) return;
    *a = (Ask){ what, turn, n, m };
    memcpy(a->text, dir, n);
    memcpy(a->text + n, text, m);
    got[what].busy = true;
    InterlockedIncrement(&walkers);
    HANDLE t = CreateThread(NULL, 0, work, a, 0, NULL);
    if (!t) { InterlockedDecrement(&walkers); got[what].busy = false; free(a); return; }
    CloseHandle(t);
}

// For files.c, before something is done with files: ends both, and waits until no folder is open any more.
void find_stop(void) {
    for (uint32_t i = 0; i < KINDS; i++) sb_find(i, NULL, 0, NULL, 0);
    for (int i = 0; walkers && i < 100; i++) Sleep(2);
}

// The lines that are known by now, as `smooth.disk.line` writes them. Returns the bytes they need; with too little room nothing is written.
uint64_t sb_find_news(uint32_t what, uint8_t *out, size_t cap) {
    if (what >= KINDS) return 0;
    AcquireSRWLockExclusive(&lock);
    size_t n = got[what].n;
    if (n && n <= cap) { memcpy(out, got[what].text, n); got[what].news = false; }
    ReleaseSRWLockExclusive(&lock);
    return n;
}
// Whether it is still under way (1), and whether there is something that was not fetched yet (2).
uint32_t sb_find_state(uint32_t what) {
    if (what >= KINDS) return 0;
    AcquireSRWLockExclusive(&lock);
    uint32_t s = got[what].busy | (uint32_t)got[what].news << 1;
    got[what].news = false;
    ReleaseSRWLockExclusive(&lock);
    return s;
}

// Seconds of a clock that only runs forward.
uint64_t sb_seconds(void) { return GetTickCount64() / 1000; }
