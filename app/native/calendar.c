// Calendars from the internet: reads the .ics files at the addresses that the user added, and works out on which days of
// the next year everything in them happens. All of it is done on a thread that ends by itself.
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

HWND layer_window(void);
DWORD web_page(const wchar_t *host, const wchar_t *path, char *page, size_t cap, size_t *size);

enum { MSG_FEED = WM_APP + 13, PAGE = 8 << 20, BEFORE = 31, AHEAD = 400, MOST = 6000, LEFT_OUT = 600 };

static SRWLOCK lock = SRWLOCK_INIT;
static char *news;
static size_t news_size;
static volatile LONG asking;

typedef struct { char *s; size_t n, room; } Text;
static bool put(Text *t, const char *s, size_t n) {
    if (t->n + n + 1 > t->room) { size_t room = (t->n + n) * 2 + 4096; char *more = realloc(t->s, room); if (!more) return false; t->s = more; t->room = room; }
    memcpy(t->s + t->n, s, n);
    t->s[t->n += n] = 0;
    return true;
}

// ---- Days and times ----

static int day_of(int y, int m, int d) {
    if (m <= 2) { y--; m += 9; } else m -= 3;
    return y * 365 + y / 4 - y / 100 + y / 400 + (m * 153 + 2) / 5 + d - 1 - 719468;
}
static void date_of(int n, int *y, int *m, int *d) {
    int z = n + 719468, era = z / 146097, e = z % 146097, a = (e - e / 1460 + e / 36524 - e / 146096) / 365, in = e - (a * 365 + a / 4 - a / 100), k = (in * 5 + 2) / 153;
    *m = k < 10 ? k + 3 : k - 9; *d = in - (k * 153 + 2) / 5 + 1; *y = era * 400 + a + (*m <= 2);
}
static int weekday(int n) { return (n + 3) % 7; } // 0 is Monday
static int month_days(int y, int m) { return day_of(m == 12 ? y + 1 : y, m == 12 ? 1 : m + 1, 1) - day_of(y, m, 1); }

// A day and a minute of it, or a whole day with NONE, by the clock of a place: "" is here, "Z" is UTC.
enum { NONE = -1 };
typedef struct { int day, at; char zone[72]; } When;

static int digits(const char *s, int n) { int v = 0; for (int i = 0; i < n; i++) { if (s[i] < '0' || s[i] > '9') return -1; v = v * 10 + s[i] - '0'; } return v; }

// "20261229T143000Z", with what stands before the colon for the name of the place.
static bool read_when(const char *with, size_t with_n, const char *s, size_t n, When *w) {
    int y, m, d;
    *w = (When){ .at = NONE };
    if (n < 8 || (y = digits(s, 4)) < 1601 || (m = digits(s + 4, 2)) < 1 || m > 12 || (d = digits(s + 6, 2)) < 1 || d > 31) return false;
    w->day = day_of(y, m, d);
    if (n >= 13 && s[8] == 'T') {
        int h = digits(s + 9, 2), k = digits(s + 11, 2);
        if (h < 0 || h > 23 || k < 0 || k > 59) return false;
        w->at = h * 60 + k;
        if (s[n - 1] == 'Z') { strcpy(w->zone, "Z"); return true; }
        for (size_t i = 0; i + 5 < with_n; i++) if (!_strnicmp(with + i, "TZID=", 5)) {
            size_t k2 = 0;
            for (i += 5; i < with_n && with[i] != ';' && k2 + 1 < sizeof w->zone; i++) if (with[i] != '"') w->zone[k2++] = with[i];
            w->zone[k2] = 0;
            break;
        }
    }
    return true;
}

// The time zones of the world, from a part of Windows that is only loaded when a calendar names one.
static struct {
    HMODULE dll;
    void *(*open)(const uint16_t *, int32_t, const char *, int, int *);
    void (*close)(void *);
    void (*set)(void *, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int *);
    double (*millis)(const void *, int *);
    int32_t (*known)(const uint16_t *, int32_t, uint16_t *, int32_t, int8_t *, int *);
    int32_t (*windows)(const uint16_t *, int32_t, const char *, uint16_t *, int32_t, int *);
    void *at; char name[72]; bool ok;
} zones;

static bool zone_ready(const char *name) {
    if (zones.name[0] && !strcmp(zones.name, name)) return zones.ok;
    strcpy(zones.name, name);
    zones.ok = false;
    if (!zones.dll) {
        zones.dll = LoadLibraryExW(L"icu.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!zones.dll) return false;
        zones.open = (void *)GetProcAddress(zones.dll, "ucal_open");
        zones.close = (void *)GetProcAddress(zones.dll, "ucal_close");
        zones.set = (void *)GetProcAddress(zones.dll, "ucal_setDateTime");
        zones.millis = (void *)GetProcAddress(zones.dll, "ucal_getMillis");
        zones.known = (void *)GetProcAddress(zones.dll, "ucal_getCanonicalTimeZoneID");
        zones.windows = (void *)GetProcAddress(zones.dll, "ucal_getTimeZoneIDForWindowsID");
    }
    if (!zones.open || !zones.close || !zones.set || !zones.millis || !zones.known || !zones.windows) return false;
    wchar_t u[72], id[128];
    int8_t system = 0;
    int e = 0, n = MultiByteToWideChar(CP_UTF8, 0, name, -1, u, 72) - 1;
    if (n <= 0) return false;
    int k = zones.known((uint16_t *)u, n, (uint16_t *)id, 127, &system, &e);
    // Outlook uses the names that Windows has for them.
    if (e > 0 || k <= 0 || !system) { e = 0; k = zones.windows((uint16_t *)u, n, NULL, (uint16_t *)id, 127, &e); }
    if (e > 0 || k <= 0) return false;
    if (zones.at) zones.close(zones.at);
    e = 0;
    zones.at = zones.open((uint16_t *)id, k, "en", 1, &e);
    return zones.ok = zones.at && e <= 0;
}
static void zones_end(void) { if (zones.at) zones.close(zones.at); if (zones.dll) FreeLibrary(zones.dll); memset(&zones, 0, sizeof zones); }

// The same moment by the clock of this computer. A place that nobody knows counts as here.
static void to_here(When *w) {
    ULARGE_INTEGER t;
    FILETIME f;
    SYSTEMTIME utc, here;
    if (w->at < 0 || !w->zone[0]) return;
    if (!strcmp(w->zone, "Z")) t.QuadPart = ((uint64_t)(w->day + 134774) * 1440 + (uint64_t)w->at) * 600000000ull;
    else {
        int y, m, d, e = 0;
        if (!zone_ready(w->zone)) { w->zone[0] = 0; return; }
        date_of(w->day, &y, &m, &d);
        zones.set(zones.at, y, m - 1, d, w->at / 60, w->at % 60, 0, &e);
        double ms = zones.millis(zones.at, &e);
        if (e > 0) { w->zone[0] = 0; return; }
        t.QuadPart = (uint64_t)(ms + 0.5 + 11644473600000.0) / 1000 * 10000000;
    }
    f = (FILETIME){ t.LowPart, t.HighPart };
    w->zone[0] = 0;
    if (!FileTimeToSystemTime(&f, &utc) || !SystemTimeToTzSpecificLocalTime(NULL, &utc, &here)) return;
    w->day = day_of(here.wYear, here.wMonth, here.wDay);
    w->at = here.wHour * 60 + here.wMinute;
}

// ---- What repeats ----

typedef struct {
    int every, count, step;             // 1 a day, 2 a week, 3 a month, 4 a year; how often; each how many of them
    bool ends; When until;
    int days, day[14], which[14];       // weekdays, and which of the month, 0 for each
    int dates, date[31], months, month[12], places, place[8], first;
} Rule;

static int weekday_name(const char *s) { static const char names[] = "MOTUWETHFRSASU"; for (int i = 0; i < 7; i++) if (!_strnicmp(s, names + i * 2, 2)) return i; return -1; }

static bool read_rule(const char *s, size_t n, Rule *r) {
    char t[600];
    if (n >= sizeof t) return false;
    memcpy(t, s, n); t[n] = 0;
    *r = (Rule){ .step = 1 };
    for (char *next, *p = strtok_s(t, ";", &next); p; p = strtok_s(NULL, ";", &next)) {
        char *v = strchr(p, '='), *more;
        if (!v) continue;
        *v++ = 0;
        if (!_stricmp(p, "FREQ")) r->every = !_stricmp(v, "DAILY") ? 1 : !_stricmp(v, "WEEKLY") ? 2 : !_stricmp(v, "MONTHLY") ? 3 : !_stricmp(v, "YEARLY") ? 4 : 0;
        else if (!_stricmp(p, "INTERVAL")) r->step = max(1, atoi(v));
        else if (!_stricmp(p, "COUNT")) r->count = max(1, atoi(v));
        else if (!_stricmp(p, "UNTIL")) r->ends = read_when("", 0, v, strlen(v), &r->until);
        else if (!_stricmp(p, "WKST")) r->first = max(0, weekday_name(v));
        else for (char *w = strtok_s(v, ",", &more); w; w = strtok_s(NULL, ",", &more)) {
            int k = atoi(w);
            size_t len = strlen(w);
            if (!_stricmp(p, "BYDAY") && len >= 2 && r->days < 14) { int d = weekday_name(w + len - 2); if (d >= 0) { r->which[r->days] = k; r->day[r->days++] = d; } }
            else if (!_stricmp(p, "BYMONTHDAY") && k && r->dates < 31) r->date[r->dates++] = k;
            else if (!_stricmp(p, "BYMONTH") && k > 0 && k < 13 && r->months < 12) r->month[r->months++] = k;
            else if (!_stricmp(p, "BYSETPOS") && k && r->places < 8) r->place[r->places++] = k;
        }
    }
    return r->every != 0;
}

// Whether the rule means this day, apart from the places in a month.
static bool fits_day(const Rule *r, int start, int n) {
    int y, m, d, sy, sm, sd;
    date_of(n, &y, &m, &d);
    date_of(start, &sy, &sm, &sd);
    if (r->months) { bool in = false; for (int i = 0; i < r->months; i++) in |= r->month[i] == m; if (!in) return false; }
    if (r->every == 1 && (n - start) % r->step) return false;
    if (r->every == 2 && ((n + 3 - r->first + 7) / 7 - (start + 3 - r->first + 7) / 7) % r->step) return false;
    if (r->every == 3 && ((y - sy) * 12 + m - sm) % r->step) return false;
    if (r->every == 4 && ((y - sy) % r->step || (!r->months && !r->dates && m != sm))) return false;
    int all = month_days(y, m);
    if (r->dates) { bool in = false; for (int i = 0; i < r->dates; i++) in |= r->date[i] == d || r->date[i] == d - all - 1; if (!in) return false; }
    if (r->days) {
        for (int i = 0; i < r->days; i++) if (r->day[i] == weekday(n) && (r->every < 3 || !r->which[i] || r->which[i] == (d - 1) / 7 + 1 || r->which[i] == -((all - d) / 7 + 1))) return true;
        return false;
    }
    return r->dates || r->every == 1 || (r->every == 2 ? weekday(n) == weekday(start) : d == sd);
}

static bool rule_day(const Rule *r, int start, int n) {
    if (!fits_day(r, start, n)) return false;
    if (!r->places || r->every < 3) return true;
    int y, m, d, before = 0, after = 0;
    date_of(n, &y, &m, &d);
    int first = day_of(y, m, 1), last = first + month_days(y, m);
    for (int i = first; i <= n; i++) before += fits_day(r, start, i);
    for (int i = n; i < last; i++) after += fits_day(r, start, i);
    for (int i = 0; i < r->places; i++) if (r->place[i] == before || r->place[i] == -after) return true;
    return false;
}

// ---- The file ----

typedef struct { const char *from, *to; uint32_t id; When moved; bool instead; } Entry;

// Takes a line apart: its name, what is said with it, and its value.
typedef struct { const char *with, *value; size_t with_n, value_n; } Part;
static bool part(const char *line, const char *end, const char *name, Part *p) {
    size_t n = strlen(name);
    if ((size_t)(end - line) <= n || _strnicmp(line, name, n) || (line[n] != ':' && line[n] != ';')) return false;
    bool quoted = false;
    const char *c = line + n;
    p->with = c;
    while (c < end && (*c != ':' || quoted)) { if (*c == '"') quoted = !quoted; c++; }
    if (c == end) return false;
    p->with_n = (size_t)(c - p->with);
    p->value = c + 1;
    p->value_n = (size_t)(end - c - 1);
    return true;
}
static const char *line_end(const char *p) { const char *e = strchr(p, '\n'); return e ? e : p + strlen(p); }

static size_t plain(const Part *p, char *out, size_t cap) {
    size_t n = 0;
    for (size_t i = 0; i < p->value_n && n + 1 < cap; i++) {
        char c = p->value[i];
        if (c == '\\' && i + 1 < p->value_n) { c = p->value[++i]; if (c == 'n' || c == 'N') c = ' '; }
        out[n++] = (unsigned char)c < 32 ? ' ' : c;
    }
    while (n && ((n + 1 == cap && (out[n - 1] & 0xC0) == 0x80) || (unsigned char)out[n - 1] >= 0xC0)) n--; // no half letters
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
    return n;
}

static int put_plan(Text *t, int day, int at, const char *what) {
    char line[360];
    int n = snprintf(line, sizeof line, "p\t%d\t%d\t%s\n", day, at, what);
    return n > 0 && n < (int)sizeof line && put(t, line, (size_t)n);
}

static void spread(const Entry *e, const Entry *all, int count, int from, int to, Text *out, int *made) {
    static When skip[LEFT_OUT]; // only one thread at a time is here
    When start = { .day = 0 }, end = { .day = 0 };
    Rule r = { 0 };
    Part p;
    char what[240] = "\016Busy\017";
    int skipped = 0, depth = 0;
    bool begun = false, ended = false, again = false;
    for (const char *l = e->from, *z; l < e->to; l = z + 1) {
        z = line_end(l);
        if (part(l, z, "BEGIN", &p)) depth++;
        else if (part(l, z, "END", &p)) depth--;
        // An alarm inside has lines of its own.
        else if (depth) continue;
        else if (part(l, z, "SUMMARY", &p)) { if (!plain(&p, what, sizeof what)) strcpy(what, "\016Busy\017"); }
        else if (part(l, z, "STATUS", &p)) { if (p.value_n >= 9 && !_strnicmp(p.value, "CANCELLED", 9)) return; }
        else if (part(l, z, "DTSTART", &p)) begun = read_when(p.with, p.with_n, p.value, p.value_n, &start);
        else if (part(l, z, "DTEND", &p)) ended = read_when(p.with, p.with_n, p.value, p.value_n, &end);
        else if (part(l, z, "RRULE", &p)) again = read_rule(p.value, p.value_n, &r);
        else if (part(l, z, "EXDATE", &p)) for (size_t i = 0; i < p.value_n && skipped < LEFT_OUT;) {
            size_t n = 0;
            while (i + n < p.value_n && p.value[i + n] != ',') n++;
            if (read_when(p.with, p.with_n, p.value + i, n, &skip[skipped])) to_here(&skip[skipped++]);
            i += n + 1;
        }
        if (!*z) break;
    }
    if (!begun) return;
    if (!e->instead) for (int i = 0; i < count && skipped < LEFT_OUT; i++) if (all[i].instead && all[i].id == e->id) { skip[skipped] = all[i].moved; to_here(&skip[skipped++]); }
    int days = start.at < 0 && ended ? min(max(end.day - start.day, 1), 60) : 1, seen = 0;
    if (r.ends) to_here(&r.until);
    for (int n = start.day; n <= to + 1; n++) {
        if (!again && n > start.day) break;
        // The first day counts even when the rule does not mean it.
        if (n > start.day && !rule_day(&r, start.day, n)) continue;
        if (r.count && ++seen > r.count) break;
        // Long ago the exact time does not matter.
        if (n + days < from - 1) { if (r.ends && n > r.until.day + 1) break; continue; }
        When w = start;
        w.day = n;
        to_here(&w);
        if (r.ends && (w.day > r.until.day || (w.day == r.until.day && r.until.at >= 0 && w.at > r.until.at))) break;
        bool left_out = false;
        for (int i = 0; i < skipped; i++) left_out |= skip[i].day == w.day && (skip[i].at == w.at || skip[i].at < 0);
        if (!left_out) for (int k = 0; k < days; k++) if (w.day + k >= from && w.day + k <= to && *made < MOST) *made += put_plan(out, w.day + k, w.at, what);
    }
}

// Writes a line for each thing on each day between two days, after one with the name of the calendar.
void calendar_read(char *page, int from, int to, int which, int code, Text *out) {
    char name[120] = "", line[200];
    int count = 0, room = 0, made = 0;
    Entry *all = NULL;
    Part p;
    // Long lines are folded: the rest of one begins with a space.
    char *w = page;
    for (const char *r = page; *r; r++) {
        if (*r == '\r') continue;
        if (*r == '\n' && (r[1] == ' ' || r[1] == '\t')) { r++; continue; }
        *w++ = *r;
    }
    *w = 0;
    bool right = strstr(page, "BEGIN:VCALENDAR") != NULL;
    for (const char *l = page, *z; right && *l; l = z + 1) {
        z = line_end(l);
        if (part(l, z, "X-WR-CALNAME", &p)) plain(&p, name, sizeof name);
        else if (part(l, z, "BEGIN", &p) && p.value_n >= 6 && !_strnicmp(p.value, "VEVENT", 6) && *z) {
            Entry e = { .from = z + 1, .id = 2166136261u };
            for (l = z + 1; *l; l = z + 1) {
                z = line_end(l);
                if (part(l, z, "END", &p) && p.value_n >= 6 && !_strnicmp(p.value, "VEVENT", 6)) { e.to = l; break; }
                if (part(l, z, "UID", &p)) for (size_t i = 0; i < p.value_n; i++) e.id = (e.id ^ (unsigned char)p.value[i]) * 16777619u;
                if (part(l, z, "RECURRENCE-ID", &p)) e.instead = read_when(p.with, p.with_n, p.value, p.value_n, &e.moved);
                if (!*z) break;
            }
            if (e.to) {
                if (count == room) { room = room * 2 + 256; Entry *more = realloc(all, (size_t)room * sizeof *all); if (!more) break; all = more; }
                all[count++] = e;
            }
        }
        if (!*z) break;
    }
    int n = snprintf(line, sizeof line, "c\t%d\t%d\t%s\n", which, code == 200 && !right ? 1 : code, name);
    put(out, line, (size_t)n);
    for (int i = 0; i < count; i++) spread(&all[i], all, count, from, to, out, &made);
    free(all);
    zones_end();
}

static DWORD WINAPI ask(void *arg) {
    wchar_t *all = arg;
    const wchar_t *sample = _wgetenv(L"BLOODY_SMOOTH_TEST_CAL");
    char *page = malloc(PAGE);
    Text t = { 0 };
    SYSTEMTIME now;
    GetLocalTime(&now);
    int today = day_of(now.wYear, now.wMonth, now.wDay), which = 0;
    if (page) for (wchar_t *next, *a = wcstok(all, L"\n", &next); a; a = wcstok(NULL, L"\n", &next), which++) {
        size_t size = 0;
        DWORD code = 0;
        // A test has a file of its own and leaves the internet alone.
        if (sample) {
            HANDLE f = CreateFileW(sample, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
            DWORD got = 0;
            code = f == INVALID_HANDLE_VALUE ? 404 : 200;
            if (code == 200) { ReadFile(f, page, PAGE - 1, &got, NULL); CloseHandle(f); size = got; }
        } else {
            wchar_t *path = wcschr(a, L'/'), host[256];
            if (path && path - a < 255) { wcsncpy(host, a, (size_t)(path - a)); host[path - a] = 0; code = web_page(host, path, page, PAGE, &size); }
        }
        page[code == 200 ? size : 0] = 0;
        calendar_read(page, today - BEFORE, today + AHEAD, which, (int)code, &t);
    }
    free(page); free(all);
    AcquireSRWLockExclusive(&lock);
    free(news); news = t.s; news_size = t.n;
    ReleaseSRWLockExclusive(&lock);
    InterlockedExchange(&asking, 0);
    PostMessageW(layer_window(), MSG_FEED, 0, 0);
    return 0;
}

// Reads the calendars at these addresses, one in each line without "https://". Returns 0 while the last time still goes on.
uint32_t sb_cal_ask(const uint8_t *s, size_t n) {
    if (InterlockedExchange(&asking, 1)) return 0;
    wchar_t *all = calloc(n + 2, sizeof *all);
    if (all && n) MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, all, (int)n);
    HANDLE h = all ? CreateThread(NULL, 0, ask, all, 0, NULL) : NULL;
    if (h) CloseHandle(h); else { free(all); asking = 0; }
    return h != NULL;
}

// How long the news are. With room for them they are taken.
uint64_t sb_cal_news(uint8_t *out, size_t cap) {
    AcquireSRWLockExclusive(&lock);
    size_t n = news_size;
    if (n && n <= cap) { memcpy(out, news, n); free(news); news = NULL; news_size = 0; }
    ReleaseSRWLockExclusive(&lock);
    return n;
}
