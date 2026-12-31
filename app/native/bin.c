// The Recycle Bin for the C code: `bin.blood` knows where it is and reads its notes.
#include <windows.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

uint32_t sb_bin_holds(const uint8_t *path, size_t n);
uint64_t sb_bin_origin(const uint8_t *path, size_t n, uint8_t *out, size_t cap);
void sb_bin_forget(const uint8_t *path, size_t n);
uint64_t sb_bin_watched(uint8_t *out, size_t cap);

static size_t narrow(const wchar_t *u, uint8_t *out, size_t cap) { int k = WideCharToMultiByte(CP_UTF8, 0, u, (int)wcslen(u), (char *)out, (int)cap, NULL, NULL); return (size_t)max(k, 0); }

bool bin_named(const wchar_t *path) { return !wcscmp(path, L"::bin"); }

// The folder in which a change of the bin can be seen.
bool bin_watched(wchar_t *out, size_t room) {
    uint8_t s[1000];
    uint64_t n = sb_bin_watched(s, sizeof s);
    int k = n && n <= sizeof s ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, out, (int)room - 1) : 0;
    if (k) out[k] = 0;
    return k > 0;
}
// Whether a path is something that lies in the bin itself. Nothing else is ever put back or deleted for good.
bool bin_holds(const wchar_t *path) { uint8_t s[2000]; return sb_bin_holds(s, narrow(path, s, sizeof s)); }
// Takes away the note of something that is not in the bin any more.
void bin_forget(const wchar_t *path) { uint8_t s[2000]; sb_bin_forget(s, narrow(path, s, sizeof s)); }
// Where something in the bin was before. The caller frees it.
wchar_t *bin_origin(const wchar_t *path) {
    enum { PLACE = 32768 };
    uint8_t s[2000], *was = malloc(PLACE * 3);
    wchar_t *out = NULL;
    uint64_t n = was ? sb_bin_origin(s, narrow(path, s, sizeof s), was, PLACE * 3) : 0;
    if (n && n <= PLACE * 3 && (out = calloc(n + 1, sizeof *out))) MultiByteToWideChar(CP_UTF8, 0, (const char *)was, (int)n, out, (int)n);
    free(was);
    return out;
}
