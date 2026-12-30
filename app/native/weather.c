// The weather from Open-Meteo: finding a town by its name, and the forecast for a place. Nothing is asked before somebody
// types a town in the settings. Also the small pictures of sun, moon, clouds and what falls out of them.
#include <windows.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

HWND layer_window(void);
DWORD web_page(const wchar_t *host, const wchar_t *path, char *page, size_t cap, size_t *size);

enum { MSG_FEED = WM_APP + 13, PAGE = 256 << 10, TEXT = 8 << 10, HOURS = 24, TOWNS = 5, NOTHING = -9999, PAUSE = 400 };

// ---- JSON, as much of it as is needed ----

static const char *space(const char *p) { while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++; return p; }

// Goes past a value.
static const char *skip(const char *p) {
    if (*p == '"') {
        for (p++; *p && *p != '"'; p++) if (*p == '\\' && p[1]) p++;
        return *p ? p + 1 : p;
    }
    if (*p != '{' && *p != '[') { while (*p && !strchr(",]} \n\r\t", *p)) p++; return p; }
    int deep = 0;
    do {
        if (*p == '"') { p = skip(p); continue; }
        if (*p == '{' || *p == '[') deep++;
        else if (*p == '}' || *p == ']') deep--;
        p++;
    } while (*p && deep);
    return p;
}

// The value with this name in an object, or NULL.
static const char *member(const char *p, const char *name) {
    size_t n = strlen(name);
    if (!p || *p != '{') return NULL;
    for (p = space(p + 1); *p == '"';) {
        const char *key = p + 1;
        p = skip(p);
        bool same = (size_t)(p - key) == n + 1 && !memcmp(key, name, n);
        p = space(p);
        if (*p != ':') return NULL;
        p = space(p + 1);
        if (same) return p;
        p = space(skip(p));
        if (*p != ',') return NULL;
        p = space(p + 1);
    }
    return NULL;
}

static const char *first(const char *p) { if (!p || *p != '[') return NULL; p = space(p + 1); return *p && *p != ']' ? p : NULL; }
static const char *next(const char *p) { if (!p) return NULL; p = space(skip(p)); return *p == ',' ? space(p + 1) : NULL; }

// A number times `by`, rounded.
static int number(const char *p, double by) {
    char *end;
    if (!p) return NOTHING;
    double v = strtod(p, &end);
    return end == p || !(fabs(v) < 1e6) ? NOTHING : (int)lround(v * by);
}

// A text without anything that would break a line of the answer.
static const char *text(const char *p, char *out, size_t cap) {
    size_t n = 0;
    if (p && *p == '"') for (p++; *p && *p != '"' && n + 4 < cap; p++) {
        uint32_t c = (uint8_t)*p;
        if (c == '\\') {
            c = (uint8_t)*++p;
            if (!c) break;
            if (c == 'u') {
                c = 0;
                for (int i = 0; i < 4; i++) {
                    char h = p[1];
                    int v = h >= '0' && h <= '9' ? h - '0' : (h | 32) >= 'a' && (h | 32) <= 'f' ? (h | 32) - 'a' + 10 : -1;
                    if (v < 0) break;
                    c = c * 16 + (uint32_t)v; p++;
                }
                if (c >= 0xD800 && c < 0xE000) c = '?';
                if (c >= 0x800) { out[n++] = (char)(0xE0 | c >> 12); out[n++] = (char)(0x80 | (c >> 6 & 63)); out[n++] = (char)(0x80 | (c & 63)); continue; }
                if (c >= 0x80) { out[n++] = (char)(0xC0 | c >> 6); out[n++] = (char)(0x80 | (c & 63)); continue; }
            } else if (c == 'n' || c == 't' || c == 'r' || c == 'b' || c == 'f') c = ' ';
        }
        out[n++] = c < 32 ? ' ' : (char)c;
    }
    out[n] = 0;
    return out;
}

// ---- Asking ----

// What came back and was not fetched yet: the forecast, and the towns.
static SRWLOCK lock = SRWLOCK_INIT;
static struct { char *text; size_t size; } box[2];
static volatile LONG asking, turn;

struct ask { LONG turn; char key[128]; wchar_t path[900]; };

static void hand(int which, char *what, size_t n) {
    AcquireSRWLockExclusive(&lock);
    free(box[which].text);
    box[which].text = what; box[which].size = n;
    ReleaseSRWLockExclusive(&lock);
    PostMessageW(layer_window(), MSG_FEED, 0, 0);
}

static void add(char *out, size_t *n, const char *how, ...) {
    va_list a;
    va_start(a, how);
    int k = vsnprintf(out + *n, TEXT - *n, how, a);
    va_end(a);
    if (k > 0 && (size_t)k < TEXT - *n) *n += (size_t)k; else out[*n] = 0;
}

// Reads the answer into memory. A test has files of its own and leaves the service alone.
static char *page_of(const wchar_t *host, const wchar_t *path, const wchar_t *sample, DWORD *code) {
    const wchar_t *dir = _wgetenv(L"BLOODY_SMOOTH_TEST_SKY");
    char *page = malloc(PAGE);
    size_t size = 0;
    *code = 0;
    if (!page) return NULL;
    if (dir) {
        wchar_t file[MAX_PATH];
        DWORD got = 0;
        swprintf(file, MAX_PATH, L"%ls\\%ls", dir, sample);
        HANDLE f = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (f != INVALID_HANDLE_VALUE) { if (ReadFile(f, page, PAGE - 1, &got, NULL)) *code = 200; CloseHandle(f); size = got; }
    } else *code = web_page(host, path, page, PAGE, &size);
    page[size] = 0;
    return page;
}

static void read_sky(const char *page, char *out, size_t *n) {
    char now[32], when[32];
    const char *all = space(page), *c = member(all, "current"), *h = member(all, "hourly"), *d = member(all, "daily");
    text(member(c, "time"), now, sizeof now);
    if (strlen(now) != 16) return;
    add(out, n, "now\t%s\t%d\t%d\t%d\t%d\t%d\t%d\n", now, number(member(c, "temperature_2m"), 10), number(member(c, "apparent_temperature"), 10),
        number(member(c, "relative_humidity_2m"), 1), number(member(c, "wind_speed_10m"), 1), number(member(c, "weather_code"), 1), number(member(c, "is_day"), 1));
    memcpy(now + 14, "00", 2);
    const char *t = first(member(h, "time")), *deg = first(member(h, "temperature_2m")), *code = first(member(h, "weather_code")), *wet = first(member(h, "precipitation_probability")), *day = first(member(h, "is_day"));
    for (int k = 0; t && k < HOURS; t = next(t), deg = next(deg), code = next(code), wet = next(wet), day = next(day)) {
        if (strcmp(text(t, when, sizeof when), now) < 0) continue;
        add(out, n, "hour\t%s\t%d\t%d\t%d\t%d\n", when, number(deg, 10), number(code, 1), number(wet, 1), number(day, 1));
        k++;
    }
    t = first(member(d, "time")); code = first(member(d, "weather_code"));
    const char *low = first(member(d, "temperature_2m_min")), *high = first(member(d, "temperature_2m_max"));
    for (int k = 0; t && k < 7; k++, t = next(t), code = next(code), low = next(low), high = next(high))
        add(out, n, "day\t%s\t%d\t%d\t%d\n", text(t, when, sizeof when), number(code, 1), number(low, 10), number(high, 10));
}

static DWORD WINAPI ask_sky(void *arg) {
    struct ask *a = arg;
    DWORD code;
    size_t n = 0;
    char *page = page_of(L"api.open-meteo.com", a->path, L"forecast.json", &code), *out = malloc(TEXT);
    if (out) {
        add(out, &n, "%lu\t%s\n", (unsigned long)code, a->key);
        if (page && code == 200) read_sky(page, out, &n);
    }
    free(page); free(a);
    InterlockedExchange(&asking, 0);
    if (out) hand(0, out, n);
    return 0;
}

static DWORD WINAPI ask_town(void *arg) {
    struct ask *a = arg;
    // Only the last of several letters typed in a row is worth asking for.
    Sleep(PAUSE);
    if (InterlockedCompareExchange(&turn, 0, 0) != a->turn) { free(a); return 0; }
    DWORD code;
    size_t n = 0;
    char *page = page_of(L"geocoding-api.open-meteo.com", a->path, L"towns.json", &code), *out = malloc(TEXT);
    if (out) {
        add(out, &n, "%lu\t%s\n", (unsigned long)code, a->key);
        const char *t = page && code == 200 ? first(member(space(page), "results")) : NULL;
        for (int k = 0; t && k < TOWNS; k++, t = next(t)) {
            char name[120], part[120], land[120];
            const char *lat = member(t, "latitude"), *lon = member(t, "longitude");
            text(member(t, "name"), name, sizeof name); text(member(t, "admin1"), part, sizeof part); text(member(t, "country"), land, sizeof land);
            if (!*name || number(lat, 1) == NOTHING || number(lon, 1) == NOTHING) continue;
            bool both = *part && *land && strcmp(part, name);
            // Two decimals are about a kilometre, which is all that a forecast needs.
            add(out, &n, "%s\t%s%s%s\t%.2f\t%.2f\n", name, both ? part : "", both ? ", " : "", *land ? land : part, strtod(lat, NULL), strtod(lon, NULL));
        }
    }
    free(page);
    bool last = InterlockedCompareExchange(&turn, 0, 0) == a->turn;
    free(a);
    if (out && last) hand(1, out, n); else free(out);
    return 0;
}

static uint32_t run(LPTHREAD_START_ROUTINE what, struct ask *a) {
    HANDLE h = CreateThread(NULL, 0, what, a, 0, NULL);
    if (!h) { free(a); return 0; }
    CloseHandle(h);
    return 1;
}

// Asks for the forecast of a place, written as "59.91,10.75". Returns 0 when that is not possible now.
uint32_t sb_sky_ask(const uint8_t *s, size_t n) {
    size_t comma = 0;
    if (!n || n > 30) return 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == ',' && !comma) { comma = i; continue; }
        if (!(s[i] >= '0' && s[i] <= '9') && s[i] != '.' && s[i] != '-') return 0;
    }
    if (!comma || comma + 1 == n || InterlockedExchange(&asking, 1)) return 0;
    struct ask *a = calloc(1, sizeof *a);
    if (!a) { InterlockedExchange(&asking, 0); return 0; }
    memcpy(a->key, s, n);
    swprintf(a->path, 900, L"/v1/forecast?latitude=%.*hs&longitude=%hs&current=temperature_2m,apparent_temperature,relative_humidity_2m,wind_speed_10m,weather_code,is_day"
        L"&hourly=temperature_2m,weather_code,precipitation_probability,is_day&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=7", (int)comma, a->key, a->key + comma + 1);
    if (run(ask_sky, a)) return 1;
    InterlockedExchange(&asking, 0);
    return 0;
}

// Looks for towns with this name, a moment after the last letter. Less than two bytes only call off what was asked before.
uint32_t sb_town_ask(const uint8_t *s, size_t n) {
    LONG mine = InterlockedIncrement(&turn);
    if (n < 2 || n > 120) return 0;
    struct ask *a = calloc(1, sizeof *a);
    if (!a) return 0;
    a->turn = mine;
    memcpy(a->key, s, n);
    int k = swprintf(a->path, 900, L"/v1/search?count=%d&language=en&format=json&name=", TOWNS);
    for (size_t i = 0; i < n; i++) k += swprintf(a->path + k, 900 - (size_t)k, L"%%%02X", s[i]);
    return run(ask_town, a);
}

// What came back: 0 the forecast, 1 the towns.
uint64_t sb_sky_news(uint32_t which, uint8_t *out, size_t cap) {
    if (which > 1) return 0;
    AcquireSRWLockExclusive(&lock);
    size_t n = box[which].text && box[which].size <= cap ? box[which].size : 0;
    if (n) memcpy(out, box[which].text, n);
    free(box[which].text); box[which].text = NULL; box[which].size = 0;
    ReleaseSRWLockExclusive(&lock);
    return n;
}

// ---- Pictures ----

enum { SIDE = 64, FINE = 4, CLEAR = 0, CLEAR_NIGHT, PARTLY, PARTLY_NIGHT, CLOUDY, FOG, RAIN, SNOW, STORM, KINDS };

static bool disc(float x, float y, float cx, float cy, float r) { return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r; }

// A line with round ends.
static bool line(float x, float y, float ax, float ay, float bx, float by, float r) {
    float dx = bx - ax, dy = by - ay, t = ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return disc(x, y, ax + t * dx, ay + t * dy, r);
}

static uint32_t mix(uint32_t a, uint32_t b, float t) {
    uint32_t out = 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    for (int i = 0; i < 24; i += 8) out |= (uint32_t)((float)(a >> i & 255) * (1 - t) + (float)(b >> i & 255) * t) << i;
    return out | 0xFF000000;
}

static uint32_t sun(float x, float y, float cx, float cy, float r) {
    if (disc(x, y, cx, cy, r)) return mix(0xFFD34E, 0xFF9F1C, (y - cy + r) / (2 * r));
    for (int i = 0; i < 8; i++) {
        float a = (float)i * 0.785398f, c = cosf(a), s = sinf(a);
        if (line(x, y, cx + c * r * 1.38f, cy + s * r * 1.38f, cx + c * r * 1.68f, cy + s * r * 1.68f, r * 0.13f)) return 0xFFFFB52E;
    }
    return 0;
}

static uint32_t moon(float x, float y, float cx, float cy, float r) {
    return disc(x, y, cx, cy, r) && !disc(x, y, cx + r * 0.55f, cy - r * 0.35f, r * 0.85f) ? mix(0xE9ECFF, 0xAEB8F0, (y - cy + r) / (2 * r)) : 0;
}

static uint32_t cloud(float x, float y, float dy) {
    y -= dy;
    bool in = disc(x, y, 20, 41, 10) || disc(x, y, 32, 32, 14) || disc(x, y, 46, 40, 11) || (x >= 20 && x <= 46 && y >= 36 && y <= 51);
    return in ? mix(0xF6F7FF, 0xB3BBEE, (y - 20) / 32) : 0;
}

static uint32_t colour(int kind, float x, float y) {
    uint32_t c = 0;
    float up = kind >= FOG ? -9 : kind == CLOUDY ? -2 : 5;
    if (kind == CLEAR) return sun(x, y, 32, 32, 16);
    if (kind == CLEAR_NIGHT) return moon(x, y, 31, 33, 20);
    if (kind == FOG && (line(x, y, 13, 49, 51, 49, 2.2f) || line(x, y, 19, 57, 45, 57, 2.2f))) return 0xFFA9B2DC;
    if (kind == RAIN) for (int i = 0; i < 3; i++) if (line(x, y, 21 + 12 * (float)i, 48, 18 + 12 * (float)i, 57, 2.2f)) return 0xFF4C9DF5;
    if (kind == SNOW) for (int i = 0; i < 3; i++) if (disc(x, y, 20 + 12 * (float)i, i == 1 ? 57 : 50, 3.2f)) return 0xFF7FBDF7;
    if (kind == STORM) {
        // A bolt of two triangles that meet in the middle.
        float a = (y - 36) / 14, b = (y - 46) / 15;
        if ((a >= 0 && a <= 1 && x >= 33 - 8 * a && x <= 39 - 2 * a) || (b >= 0 && b <= 1 && x >= 32 - 4 * b && x <= 40 - 11 * b)) return 0xFFFFB52E;
    }
    c = cloud(x, y, up);
    if (c) return c;
    if (kind == PARTLY) return sun(x, y, 24, 24, 12);
    if (kind == PARTLY_NIGHT) return moon(x, y, 23, 24, 15);
    return 0;
}

// The picture for a name like "sky:3". It is painted once and stays.
const uint32_t *sky_art(const wchar_t *name) {
    static uint32_t *made[KINDS];
    int kind = _wtoi(name + 4);
    if (kind < 0 || kind >= KINDS) return NULL;
    if (made[kind]) return made[kind];
    uint32_t *px = malloc(SIDE * SIDE * sizeof *px);
    if (!px) return NULL;
    for (int i = 0; i < SIDE * SIDE; i++) {
        uint32_t sum[4] = { 0 };
        for (int k = 0; k < FINE * FINE; k++) {
            uint32_t c = colour(kind, (float)(i % SIDE) + ((float)(k % FINE) + 0.5f) / FINE, (float)(i / SIDE) + ((float)(k / FINE) + 0.5f) / FINE);
            if (c) for (int j = 0; j < 4; j++) sum[j] += c >> (8 * j) & 255;
        }
        px[i] = 0;
        for (int j = 0; j < 4; j++) px[i] |= sum[j] / (FINE * FINE) << (8 * j);
    }
    return made[kind] = px;
}
