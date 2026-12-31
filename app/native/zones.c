// The time zones of the world, from a part of Windows that is only loaded when a calendar names one. Only one thread at a
// time reads calendars, and it ends with `sb_zone_done`.
#include <windows.h>
#include <stdint.h>
#include <string.h>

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

void sb_zone_done(void) { if (zones.at) zones.close(zones.at); if (zones.dll) FreeLibrary(zones.dll); memset(&zones, 0, sizeof zones); }

// Takes a day since 1970, a minute of it, and the place whose clock says so: "Z" is UTC. Writes the day and the minute by
// the clock of this computer. Returns 0 for a place that nobody knows.
uint32_t sb_zone_here(int32_t day, int32_t at, const uint8_t *zone, size_t n, int32_t *out, size_t cap) {
    SYSTEMTIME there, utc, here;
    FILETIME f;
    ULARGE_INTEGER t = { .QuadPart = (uint64_t)(day + 134774) * 864000000000ull };
    char name[72];
    if (cap < 2 || !n || n >= sizeof name || day < -134774) return 0;
    memcpy(name, zone, n); name[n] = 0;
    if (!strcmp(name, "Z")) t.QuadPart += (uint64_t)at * 600000000ull;
    else {
        int e = 0;
        if (!zone_ready(name)) return 0;
        f = (FILETIME){ t.LowPart, t.HighPart };
        if (!FileTimeToSystemTime(&f, &there)) return 0;
        zones.set(zones.at, there.wYear, there.wMonth - 1, there.wDay, at / 60, at % 60, 0, &e);
        double ms = zones.millis(zones.at, &e);
        if (e > 0) return 0;
        t.QuadPart = (uint64_t)(ms + 0.5 + 11644473600000.0) / 1000 * 10000000;
    }
    f = (FILETIME){ t.LowPart, t.HighPart };
    if (!FileTimeToSystemTime(&f, &utc) || !SystemTimeToTzSpecificLocalTime(NULL, &utc, &here)) return 0;
    out[1] = here.wHour * 60 + here.wMinute;
    here.wHour = here.wMinute = here.wSecond = here.wMilliseconds = 0;
    if (!SystemTimeToFileTime(&here, &f)) return 0;
    t = (ULARGE_INTEGER){ .LowPart = f.dwLowDateTime, .HighPart = f.dwHighDateTime };
    out[0] = (int32_t)(t.QuadPart / 864000000000ull) - 134774;
    return 1;
}
