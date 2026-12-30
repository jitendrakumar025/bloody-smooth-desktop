// ZIP archives for the folder window: listing one like a folder, unpacking and packing. Everything is done here, without
// another program. Names and sizes in an archive come from somebody else, so nothing in it is taken for granted.
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

HWND layer_job(void);
void layer_job_done(HWND h);
size_t list_line(uint8_t *out, size_t at, size_t cap, bool dir, uint64_t size, FILETIME local, const wchar_t *name);
uint32_t files_put(wchar_t *paths, bool cut);
void files_job(int kind);
void files_far(uint64_t done, uint64_t all);
bool files_stopped(void);
void files_job_end(const wchar_t *made);

enum { PACK = 5, UNPACK = 6 };      // as `working` in folder_draw.blood counts them
enum { FINE, PASSWORD, METHOD, DAMAGED, WRITING, STOPPED, READING };
static volatile LONG said;          // what went wrong in the last job

const wchar_t *words_wide(const char *key);
static wchar_t *widen(const uint8_t *s, size_t n) {
    wchar_t *u = calloc(n + 2, sizeof *u);
    if (u && n) MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, (int)n);
    return u;
}
static wchar_t *join(const wchar_t *a, const wchar_t *b) {
    size_t n = wcslen(a) + wcslen(b) + 2;
    wchar_t *p = calloc(n, sizeof *p);
    if (p) swprintf(p, n, L"%ls%ls%ls", a, *a && a[wcslen(a) - 1] == L'\\' ? L"" : L"\\", b);
    return p;
}
// Paths may be longer than old programs can take.
static wchar_t *long_path(const wchar_t *p) {
    size_t n = wcslen(p) + 10;
    wchar_t *o = calloc(n, sizeof *o);
    if (!o) return NULL;
    if (!wcsncmp(p, L"\\\\?\\", 4)) wcscpy(o, p);
    else if (!wcsncmp(p, L"\\\\", 2)) swprintf(o, n, L"\\\\?\\UNC\\%ls", p + 2);
    else swprintf(o, n, L"\\\\?\\%ls", p);
    return o;
}

static uint32_t crc_table[256];
static uint32_t crc_of(uint32_t c, const uint8_t *p, size_t n) {
    if (!crc_table[1]) for (uint32_t i = 256; i--;) { uint32_t v = i; for (int k = 0; k < 8; k++) v = v & 1 ? v >> 1 ^ 0xEDB88320 : v >> 1; crc_table[i] = v; }
    c = ~c;
    while (n--) c = crc_table[(c ^ *p++) & 255] ^ c >> 8;
    return ~c;
}

// ---- What is in an archive ----

typedef struct { wchar_t *name; uint64_t at, packed, size; uint32_t crc; uint16_t method, flags; FILETIME time; bool dir; } Item;
typedef struct { wchar_t *path; FILETIME stamp; uint64_t bytes; Item *all; size_t n; } Zip;

static uint32_t le16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }
static uint32_t le32(const uint8_t *p) { return le16(p) | le16(p + 2) << 16; }
static uint64_t le64(const uint8_t *p) { return le32(p) | (uint64_t)le32(p + 4) << 32; }

static bool read_at(HANDLE f, uint64_t at, void *to, size_t n) {
    for (uint8_t *p = to; n;) {
        OVERLAPPED o = { .Offset = (DWORD)at, .OffsetHigh = (DWORD)(at >> 32) };
        DWORD got = 0;
        if (!ReadFile(f, p, (DWORD)min(n, 1u << 20), &got, &o) || !got) return false;
        p += got; at += got; n -= got;
    }
    return true;
}
static bool write_all(HANDLE f, const void *from, size_t n) {
    for (const uint8_t *p = from; n;) {
        DWORD got = 0;
        if (!WriteFile(f, p, (DWORD)min(n, 1u << 20), &got, NULL) || !got) return false;
        p += got; n -= got;
    }
    return true;
}

static bool device(const wchar_t *s, size_t n) {
    static const wchar_t *names[] = { L"CON", L"PRN", L"AUX", L"NUL" };
    size_t k = 0;
    while (k < n && s[k] != L'.') k++;
    for (int i = 0; i < 4; i++) if (k == 3 && !_wcsnicmp(s, names[i], 3)) return true;
    return k == 4 && s[3] >= L'1' && s[3] <= L'9' && (!_wcsnicmp(s, L"COM", 3) || !_wcsnicmp(s, L"LPT", 3));
}

// Makes a name from an archive safe: only parts below the folder it is unpacked to, and only what Windows allows in names.
// Returns NULL when nothing is left of it, or when it tries to leave that folder.
static wchar_t *safe_name(const wchar_t *raw) {
    size_t n = wcslen(raw), at = 0;
    wchar_t *o = calloc(n * 2 + 2, sizeof *o);
    if (!o) return NULL;
    for (size_t i = 0; i < n;) {
        size_t e = i;
        while (e < n && raw[e] != L'/' && raw[e] != L'\\') e++;
        size_t k = e - i;
        if (k == 2 && raw[i] == L'.' && raw[i + 1] == L'.') { free(o); return NULL; }
        if (k && !(k == 1 && raw[i] == L'.')) {
            if (at) o[at++] = L'\\';
            if (device(raw + i, k)) o[at++] = L'_';
            for (size_t j = i; j < e; j++) o[at++] = raw[j] < 32 || wcschr(L":*?\"<>|", raw[j]) ? L'_' : raw[j];
            if (o[at - 1] == L'.' || o[at - 1] == L' ') o[at - 1] = L'_';
        }
        i = e + 1;
    }
    if (!at || at > 2000) { free(o); return NULL; }
    return o;
}

static wchar_t fold(wchar_t c) { return c == L'\\' ? 1 : c < 128 ? (c >= L'a' && c <= L'z' ? (wchar_t)(c - 32) : c) : (wchar_t)(uintptr_t)CharUpperW((LPWSTR)(uintptr_t)c); }
// What is in a folder stays together in this order.
static int by_name(const void *a, const void *b) {
    const wchar_t *p = ((const Item *)a)->name, *q = ((const Item *)b)->name;
    while (*p && fold(*p) == fold(*q)) { p++; q++; }
    return (int)fold(*p) - (int)fold(*q);
}

static void zip_free(Zip *z) {
    if (!z) return;
    for (size_t i = 0; i < z->n; i++) free(z->all[i].name);
    free(z->all); free(z->path); free(z);
}

static Zip *zip_load(const wchar_t *path) {
    enum { TAIL = 65557 };
    LARGE_INTEGER size;
    uint8_t *tail = NULL, *dir = NULL, b[56];
    Zip *z = NULL;
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    if (!GetFileSizeEx(f, &size) || size.QuadPart < 22) goto end;
    uint64_t all = (uint64_t)size.QuadPart, from = all > TAIL ? all - TAIL : 0;
    size_t n = (size_t)(all - from), e = n - 21;
    if (!(tail = malloc(n)) || !read_at(f, from, tail, n)) goto end;
    while (e-- > 0) if (le32(tail + e) == 0x06054B50 && e + 22 + le16(tail + e + 20) <= n) break;
    if (e == (size_t)-1) goto end;
    uint64_t end = from + e, count = le16(tail + e + 10), bytes = le32(tail + e + 12), start = le32(tail + e + 16);
    if ((count == 0xFFFF || bytes == 0xFFFFFFFF || start == 0xFFFFFFFF) && end >= 20 && read_at(f, end - 20, b, 20) && le32(b) == 0x07064B50) {
        uint64_t at = le64(b + 8);
        if (at + 56 > all || !read_at(f, at, b, 56) || le32(b) != 0x06064B50) goto end;
        count = le64(b + 32); bytes = le64(b + 40); start = le64(b + 48); end = at;
    }
    if (bytes > end || bytes > 1u << 30 || count > bytes / 46) goto end;
    // Something can stand before the archive, such as a program that unpacks it.
    uint64_t base = start + bytes <= end ? end - bytes - start : 0;
    if (!(dir = malloc((size_t)bytes + 1)) || !read_at(f, base + start, dir, (size_t)bytes)) goto end;
    z = calloc(1, sizeof *z);
    if (!z) goto end;
    z->path = _wcsdup(path);
    z->bytes = all;
    GetFileTime(f, NULL, NULL, &z->stamp);
    z->all = calloc((size_t)count + 1, sizeof *z->all);
    if (!z->path || !z->all) { zip_free(z); z = NULL; goto end; }
    for (size_t at = 0; z->n < count && at + 46 <= bytes;) {
        const uint8_t *p = dir + at;
        size_t name = le16(p + 28), more = le16(p + 30), note = le16(p + 32);
        if (le32(p) != 0x02014B50 || at + 46 + name + more + note > bytes) break;
        at += 46 + name + more + note;
        Item it = { .flags = (uint16_t)le16(p + 8), .method = (uint16_t)le16(p + 10), .crc = le32(p + 16), .packed = le32(p + 20), .size = le32(p + 24), .at = le32(p + 42) };
        const uint8_t *text = p + 46, *x = text + name, *stop = x + more;
        size_t text_n = name;
        bool utf8 = it.flags & 0x800;
        for (; x + 4 <= stop && x + 4 + le16(x + 2) <= stop; x += 4 + le16(x + 2)) {
            const uint8_t *v = x + 4, *w = v + le16(x + 2);
            if (le16(x) == 1) {
                if (it.size == 0xFFFFFFFF && v + 8 <= w) { it.size = le64(v); v += 8; }
                if (it.packed == 0xFFFFFFFF && v + 8 <= w) { it.packed = le64(v); v += 8; }
                if (it.at == 0xFFFFFFFF && v + 8 <= w) it.at = le64(v);
            } else if (le16(x) == 0x7075 && w - v > 5 && *v == 1 && le32(v + 1) == crc_of(0, p + 46, name)) { text = v + 5; text_n = (size_t)(w - v) - 5; utf8 = true; }
        }
        if (!text_n || it.at > all || it.packed > all) continue;
        wchar_t *raw = calloc(text_n + 1, sizeof *raw);
        if (!raw) break;
        // Old archives write names in the code page of DOS. Many leave the sign for UTF-8 out, though it is.
        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)text, (int)text_n, raw, (int)text_n)) MultiByteToWideChar(utf8 ? CP_UTF8 : 437, 0, (const char *)text, (int)text_n, raw, (int)text_n);
        it.dir = text[text_n - 1] == '/' || text[text_n - 1] == '\\';
        it.name = safe_name(raw);
        free(raw);
        if (!it.name) continue;
        it.at += base;
        DosDateTimeToFileTime((WORD)le16(p + 14), (WORD)le16(p + 12), &it.time);
        z->all[z->n++] = it;
    }
    qsort(z->all, z->n, sizeof *z->all, by_name);
end:
    free(tail); free(dir);
    CloseHandle(f);
    return z;
}

// Where a path goes through an archive: writes the path of the archive, and returns what comes after it. NULL when it does not.
static const wchar_t *split(const wchar_t *path, wchar_t *file, size_t cap) {
    for (size_t i = 0;; i++) {
        if ((path[i] == L'\\' || !path[i]) && i > 4 && i < cap && !_wcsnicmp(path + i - 4, L".zip", 4)) {
            wmemcpy(file, path, i); file[i] = 0;
            DWORD a = GetFileAttributesW(file);
            if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) return path[i] ? path + i + 1 : path + i;
        }
        if (!path[i]) return NULL;
    }
}

// The archive that was listed last stays known, so that going through its folders does not read it again.
static Zip *shown;
static Zip *zip_shown(const wchar_t *file) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(file, GetFileExInfoStandard, &a)) return NULL;
    uint64_t bytes = (uint64_t)a.nFileSizeHigh << 32 | a.nFileSizeLow;
    if (shown && !_wcsicmp(shown->path, file) && shown->bytes == bytes && !CompareFileTime(&shown->stamp, &a.ftLastWriteTime)) return shown;
    zip_free(shown);
    return shown = zip_load(file);
}

// Whether something is in a folder of the archive, and what its path below that is.
static const wchar_t *below(const wchar_t *name, const wchar_t *dir) {
    if (!*dir) return name;
    while (*dir && fold(*name) == fold(*dir)) { name++; dir++; }
    return !*dir && *name == L'\\' ? name + 1 : NULL;
}

uint32_t sb_zip_in(const uint8_t *path, size_t n) {
    wchar_t *p = widen(path, n), file[1100];
    uint32_t in = p && split(p, file, 1100) != NULL;
    free(p);
    if (!in && shown) { zip_free(shown); shown = NULL; }
    return in;
}

// For sb_list: a folder in an archive. The folders in it come with the size of all that is in them.
uint64_t zip_list(const wchar_t *path, uint8_t *out, size_t cap) {
    wchar_t file[1100];
    const wchar_t *dir = split(path, file, 1100);
    Zip *z = dir ? zip_shown(file) : NULL;
    if (!z) return 0;
    bool found = !*dir;
    size_t at = 0;
    out[at++] = '\n';
    for (size_t i = 0; i < z->n;) {
        const Item *it = &z->all[i];
        const wchar_t *rest = below(it->name, dir), *slash = rest ? wcschr(rest, L'\\') : NULL;
        if (rest || (it->dir && by_name(it, &(Item){ .name = (wchar_t *)dir }) == 0)) found = true;
        if (!rest || !*rest) { i++; continue; }
        if (!slash && !it->dir) { at = list_line(out, at, cap, false, it->size, it->time, rest); i++; continue; }
        // All that is in one folder stands together.
        wchar_t name[2001];
        size_t k = slash ? (size_t)(slash - rest) : wcslen(rest);
        wmemcpy(name, rest, k); name[k] = 0;
        size_t whole = (size_t)(rest - it->name) + k;
        uint64_t bytes = 0;
        FILETIME last = it->time;
        for (; i < z->n; i++) {
            const Item *o = &z->all[i];
            if (_wcsnicmp(o->name, it->name, whole) || (o->name[whole] && o->name[whole] != L'\\')) break;
            bytes += o->size;
            if (CompareFileTime(&o->time, &last) > 0) last = o->time;
        }
        at = list_line(out, at, cap, true, bytes, last, name);
    }
    return found ? at : 0;
}

// For the search in all folders below: calls back with everything below a folder of the archive.
void zip_each(const wchar_t *path, bool (*each)(void *on, const wchar_t *name, bool dir, uint64_t size, FILETIME local), void *on) {
    wchar_t file[1100];
    const wchar_t *dir = split(path, file, 1100);
    Zip *z = dir ? zip_load(file) : NULL;
    for (size_t i = 0; z && i < z->n; i++) {
        const wchar_t *rest = below(z->all[i].name, dir);
        if (rest && *rest && !each(on, rest, z->all[i].dir, z->all[i].size, z->all[i].time)) break;
    }
    zip_free(z);
}

// ---- Unpacking ----

typedef struct { HANDLE f; uint64_t at, left; uint8_t buf[65536]; size_t pos, len; uint64_t bits; int n; bool bad; } In;
typedef struct { HANDLE f; uint8_t win[65536]; uint32_t at; uint64_t total, most; uint32_t crc; bool bad, unwritten, stopped; } Out;
typedef struct { uint16_t count[16], symbol[320], quick[1024]; } Codes;

static uint64_t work_done, work_all;    // bytes, for the percent

static bool fill(In *in) {
    if (!in->left) return false;
    in->len = (size_t)min(in->left, sizeof in->buf);
    if (!read_at(in->f, in->at, in->buf, in->len)) { in->bad = true; in->left = 0; in->len = in->pos = 0; return false; }
    in->at += in->len; in->left -= in->len; in->pos = 0;
    return true;
}
static void need(In *in, int n) {
    while (in->n < n) {
        if (in->pos == in->len && !fill(in)) { in->bad = true; in->n += 32; return; }
        in->bits |= (uint64_t)in->buf[in->pos++] << in->n;
        in->n += 8;
    }
}
static uint32_t bits(In *in, int n) {
    if (!n) return 0;
    need(in, n);
    uint32_t v = (uint32_t)(in->bits & ((1ull << n) - 1));
    in->bits >>= n; in->n -= n;
    return v;
}
static void flush(Out *o) {
    if (!o->at) return;
    o->crc = crc_of(o->crc, o->win, o->at);
    if (o->f != INVALID_HANDLE_VALUE && !write_all(o->f, o->win, o->at)) o->bad = o->unwritten = true;
    work_done += o->at;
    files_far(work_done, work_all);
    if (files_stopped()) o->bad = o->stopped = true;
    o->at = 0;
}
static void put(Out *o, uint8_t b) {
    // An archive must not give more than it says it has.
    if (o->total++ >= o->most) { o->bad = true; return; }
    o->win[o->at++] = b;
    if (o->at == sizeof o->win) { flush(o); }
}

// Codes of Huffman from the length of each. Returns false when they are too many for their lengths.
static bool codes(Codes *c, const uint8_t *len, int n) {
    uint16_t at[16] = { 0 };
    int left = 1;
    memset(c, 0, sizeof *c);
    for (int i = 0; i < n; i++) c->count[len[i]]++;
    c->count[0] = 0;
    for (int i = 1; i < 16; i++) { left = left * 2 - c->count[i]; if (left < 0) return false; }
    for (int i = 1; i < 15; i++) at[i + 1] = at[i] + c->count[i];
    for (int i = 0; i < n; i++) if (len[i]) c->symbol[at[len[i]]++] = (uint16_t)i;
    // The short ones are found at once: length in the upper bits, symbol in the lower ones.
    uint32_t code = 0;
    for (int l = 1, k = 0; l <= 10; l++, code <<= 1) for (int i = 0; i < c->count[l]; i++, code++, k++) {
        uint32_t turned = 0;
        for (int b = 0; b < l; b++) turned |= (code >> b & 1) << (l - 1 - b);
        for (uint32_t v = turned; v < 1024; v += 1u << l) c->quick[v] = (uint16_t)(l << 9 | c->symbol[k]);
    }
    return true;
}
static int symbol(In *in, const Codes *c) {
    // At the end there can be fewer bits than the longest code has. The missing ones count as 0 and are noticed when used.
    while (in->n < 15) { if (in->pos == in->len && !fill(in)) break; in->bits |= (uint64_t)in->buf[in->pos++] << in->n; in->n += 8; }
    uint16_t q = c->quick[in->bits & 1023];
    if (q) { int l = q >> 9; if (l > in->n) { in->bad = true; return -1; } in->bits >>= l; in->n -= l; return q & 511; }
    int code = 0, first = 0, index = 0;
    for (int l = 1; l < 16; l++) {
        if (l > in->n) break;
        code |= (int)(in->bits >> (l - 1) & 1);
        int k = c->count[l];
        if (code - k < first) { in->bits >>= l; in->n -= l; return c->symbol[index + code - first]; }
        index += k; first = (first + k) << 1; code <<= 1;
    }
    in->bad = true;
    return -1;
}

static const uint16_t len_base[] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static const uint8_t len_more[] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
static const uint32_t far_base[] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577, 32769, 49153 };
static const uint8_t far_more[] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14 };
static const uint8_t len_order[] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };

// `wide` is Deflate64, which Explorer uses for large files.
static void inflate(In *in, Out *o, bool wide) {
    static __thread Codes lit, dist;
    for (bool last = false; !last && !in->bad && !o->bad;) {
        last = bits(in, 1);
        uint32_t type = bits(in, 2);
        uint8_t len[320] = { 0 };
        if (type == 0) {
            bits(in, in->n & 7);
            uint32_t n = bits(in, 16), not = bits(in, 16);
            if ((n ^ not) != 0xFFFF) { in->bad = true; return; }
            while (n-- && !in->bad && !o->bad) put(o, (uint8_t)bits(in, 8));
            continue;
        }
        if (type == 1) {
            for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            codes(&lit, len, 288);
            memset(len, 5, 32);
            codes(&dist, len, 32);
        } else if (type == 2) {
            int nl = (int)bits(in, 5) + 257, nd = (int)bits(in, 5) + 1, nc = (int)bits(in, 4) + 4;
            for (int i = 0; i < nc; i++) len[len_order[i]] = (uint8_t)bits(in, 3);
            if (!codes(&lit, len, 19)) { in->bad = true; return; }
            memset(len, 0, sizeof len);
            for (int i = 0; i < nl + nd;) {
                int s = symbol(in, &lit), times = 1, what = s;
                if (s < 0) return;
                if (s == 16) { if (!i) { in->bad = true; return; } what = len[i - 1]; times = 3 + (int)bits(in, 2); }
                else if (s == 17) { what = 0; times = 3 + (int)bits(in, 3); }
                else if (s == 18) { what = 0; times = 11 + (int)bits(in, 7); }
                if (i + times > nl + nd) { in->bad = true; return; }
                while (times--) len[i++] = (uint8_t)what;
            }
            uint8_t away[32] = { 0 };
            memcpy(away, len + nl, (size_t)nd);
            if (!codes(&lit, len, nl) || !codes(&dist, away, nd)) { in->bad = true; return; }
        } else { in->bad = true; return; }
        while (!in->bad && !o->bad) {
            int s = symbol(in, &lit);
            if (s < 0 || s == 256) break;
            if (s < 256) { put(o, (uint8_t)s); continue; }
            if ((s -= 257) > 28) { in->bad = true; break; }
            uint32_t n = wide && s == 28 ? 3 + bits(in, 16) : len_base[s] + bits(in, len_more[s]);
            int d = symbol(in, &dist);
            if (d < 0 || d >= (wide ? 32 : 30)) { in->bad = true; break; }
            uint32_t away = far_base[d] + bits(in, far_more[d]);
            if (away > o->total) { in->bad = true; break; }
            while (n-- && !o->bad) put(o, o->win[(o->at - away) & 65535]);
        }
    }
}

// The mark of a file from the internet. What comes out of an archive with it gets it too, so that Windows still warns.
typedef struct { char text[4096]; DWORD n; } Mark;
static void mark_read(const wchar_t *file, Mark *m) {
    wchar_t *p = calloc(wcslen(file) + 32, sizeof *p);
    m->n = 0;
    if (!p) return;
    swprintf(p, wcslen(file) + 32, L"%ls:Zone.Identifier", file);
    HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) { ReadFile(f, m->text, sizeof m->text, &m->n, NULL); CloseHandle(f); }
    free(p);
}
static void mark_write(const wchar_t *file, const Mark *m) {
    wchar_t *p = m->n ? calloc(wcslen(file) + 32, sizeof *p) : NULL;
    if (!p) return;
    swprintf(p, wcslen(file) + 32, L"%ls:Zone.Identifier", file);
    HANDLE f = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) { write_all(f, m->text, m->n); CloseHandle(f); }
    free(p);
}

static void make_dirs(wchar_t *path, size_t from) {
    for (size_t i = from; path[i]; i++) if (path[i] == L'\\') { path[i] = 0; CreateDirectoryW(path, NULL); path[i] = L'\\'; }
}

static int unpack_one(HANDLE f, const Item *it, const wchar_t *to, const Mark *mark) {
    uint8_t h[30];
    if (it->flags & 1) return PASSWORD;
    if (it->method != 0 && it->method != 8 && it->method != 9) return METHOD;
    if (!read_at(f, it->at, h, 30) || le32(h) != 0x04034B50) return DAMAGED;
    In *in = calloc(1, sizeof *in);
    Out *o = calloc(1, sizeof *o);
    int got = WRITING;
    if (in && o) {
        in->f = f; in->at = it->at + 30 + le16(h + 26) + le16(h + 28); in->left = it->packed;
        o->most = it->size;
        o->f = CreateFileW(to, GENERIC_WRITE | DELETE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (o->f != INVALID_HANDLE_VALUE) {
            if (it->method) inflate(in, o, it->method == 9);
            else while (!o->bad && !in->bad && (in->pos < in->len || fill(in))) put(o, in->buf[in->pos++]);
            flush(o);
            got = o->stopped ? STOPPED : o->unwritten ? WRITING : in->bad || o->bad || o->total != it->size || o->crc != it->crc ? DAMAGED : FINE;
            FILETIME utc;
            if (LocalFileTimeToFileTime(&it->time, &utc)) SetFileTime(o->f, NULL, NULL, &utc);
            // Half a file is worse than none.
            if (got != FINE) { FILE_DISPOSITION_INFO gone = { TRUE }; SetFileInformationByHandle(o->f, FileDispositionInfo, &gone, sizeof gone); }
            CloseHandle(o->f);
            if (got == FINE) mark_write(to, mark);
        }
    }
    free(in); free(o);
    return got;
}

// Whether something of the archive was asked for: it is one of the names, or in one of the folders with that name.
static bool wanted(const wchar_t *name, wchar_t *const *names, size_t n) {
    if (!n) return true;
    for (size_t i = 0; i < n; i++) if (!_wcsicmp(name, names[i]) || below(name, names[i])) return true;
    return false;
}

// Unpacks what is asked for from below a folder of the archive to a folder that is there.
static int unpack(const Zip *z, const wchar_t *dir, wchar_t *const *names, size_t n, const wchar_t *to) {
    int worst = FINE;
    Mark *mark = malloc(sizeof *mark);
    wchar_t *base = long_path(to);
    HANDLE f = CreateFileW(z->path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (f == INVALID_HANDLE_VALUE || !mark || !base) { if (f != INVALID_HANDLE_VALUE) CloseHandle(f); free(mark); free(base); return READING; }
    mark_read(z->path, mark);
    size_t root = wcslen(base) + 1;
    for (size_t i = 0; i < z->n && worst != STOPPED && worst != WRITING; i++) {
        const Item *it = &z->all[i];
        const wchar_t *rest = below(it->name, dir);
        if (!rest || !*rest || !wanted(rest, names, n)) continue;
        wchar_t *p = join(base, rest);
        if (!p) { worst = WRITING; break; }
        make_dirs(p, root);
        int got = FINE;
        if (it->dir) CreateDirectoryW(p, NULL);
        else got = GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES ? DAMAGED : unpack_one(f, it, p, mark);
        if (got != FINE && (worst == FINE || got == STOPPED || got == WRITING)) worst = got;
        free(p);
    }
    CloseHandle(f);
    free(mark); free(base);
    return worst;
}
static uint64_t weight(const Zip *z, const wchar_t *dir, wchar_t *const *names, size_t n) {
    uint64_t all = 0;
    for (size_t i = 0; i < z->n; i++) { const wchar_t *rest = below(z->all[i].name, dir); if (rest && *rest && wanted(rest, names, n)) all += z->all[i].size; }
    return all;
}

// ---- Copies for a while ----

static void remove_tree(const wchar_t *dir) {
    WIN32_FIND_DATAW f;
    wchar_t *all = join(dir, L"*");
    HANDLE h = all ? FindFirstFileW(all, &f) : INVALID_HANDLE_VALUE;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..")) continue;
            wchar_t *p = join(dir, f.cFileName);
            if (!p) continue;
            // Links are taken away themselves, never what they lead to.
            if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW(p);
            else if (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) RemoveDirectoryW(p);
            else remove_tree(p);
            free(p);
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    free(all);
    RemoveDirectoryW(dir);
}

// A new folder for copies of what is in an archive. Those that are older than a day are taken away.
static wchar_t *temp_folder(void) {
    static volatile LONG number, tidied;
    wchar_t root[MAX_PATH + 40], name[60];
    DWORD k = GetTempPathW(MAX_PATH, root);
    if (!k || k > MAX_PATH) return NULL;
    wcscat(root, L"Bloody Smooth archives");
    CreateDirectoryW(root, NULL);
    if (!InterlockedExchange(&tidied, 1)) {
        WIN32_FIND_DATAW f;
        FILETIME now;
        wchar_t *all = join(root, L"open-*"), *base = long_path(root);
        HANDLE h = all ? FindFirstFileW(all, &f) : INVALID_HANDLE_VALUE;
        GetSystemTimeAsFileTime(&now);
        uint64_t t = (uint64_t)now.dwHighDateTime << 32 | now.dwLowDateTime;
        if (h != INVALID_HANDLE_VALUE) {
            do {
                uint64_t was = (uint64_t)f.ftLastWriteTime.dwHighDateTime << 32 | f.ftLastWriteTime.dwLowDateTime;
                if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && was + 864000000000ull < t) { wchar_t *p = base ? join(base, f.cFileName) : NULL; if (p) remove_tree(p); free(p); }
            } while (FindNextFileW(h, &f));
            FindClose(h);
        }
        free(all); free(base);
    }
    swprintf(name, 60, L"open-%lu-%llu-%ld", GetCurrentProcessId(), GetTickCount64(), InterlockedIncrement(&number));
    wchar_t *p = join(root, name);
    if (p && !CreateDirectoryW(p, NULL)) { free(p); p = NULL; }
    return p;
}

// The folder that everything in the archive is in, or NULL.
static wchar_t *only_folder(const Zip *z) {
    if (!z->n) return NULL;
    size_t k = wcscspn(z->all[0].name, L"\\");
    wchar_t *top = _wcsdup(z->all[0].name);
    if (!top) return NULL;
    top[k] = 0;
    for (size_t i = 0; i < z->n; i++) {
        const wchar_t *rest = below(z->all[i].name, top);
        if (!rest && (_wcsicmp(z->all[i].name, top) || !z->all[i].dir)) { free(top); return NULL; }
    }
    return top;
}

// Paths of an archive, one per line, that are all in the same folder of it: the archive, that folder, and the names.
typedef struct { wchar_t file[1100], *lines, *dir, **names; size_t n; } Asked;
static void asked_free(Asked *a) { free(a->lines); free(a->names); free(a->dir); memset(a, 0, sizeof *a); }
static bool asked_read(Asked *a, wchar_t *lines) {
    memset(a, 0, sizeof *a);
    size_t many = 1;
    a->lines = lines;
    if (!lines || !*lines) { asked_free(a); return false; }
    for (wchar_t *p = lines; *p; p++) many += *p == L'\n';
    a->names = calloc(many, sizeof *a->names);
    for (wchar_t *p = lines; a->names && p;) {
        wchar_t *e = wcschr(p, L'\n');
        if (e) *e = 0;
        const wchar_t *in = split(p, a->file, 1100);
        if (in && *in) a->names[a->n++] = (wchar_t *)in;
        p = e ? e + 1 : NULL;
    }
    // Found files can be in different folders. Then they keep their way from the top of the archive.
    a->dir = a->n ? _wcsdup(a->names[0]) : calloc(1, sizeof *a->dir);
    if (!a->names || !a->dir) { asked_free(a); return false; }
    for (wchar_t *slash = wcsrchr(a->dir, L'\\');; slash = wcsrchr(a->dir, L'\\')) {
        if (slash) *slash = 0; else *a->dir = 0;
        bool all = true;
        for (size_t i = 0; i < a->n; i++) { const wchar_t *r = below(a->names[i], a->dir); if (!r) all = false; }
        if (all || !*a->dir) break;
    }
    for (size_t i = 0; i < a->n; i++) a->names[i] = (wchar_t *)below(a->names[i], a->dir);
    return true;
}
static wchar_t *copies(const Asked *a, const wchar_t *to) {
    size_t room = 2;
    for (size_t i = 0; i < a->n; i++) room += wcslen(to) + wcslen(a->names[i]) + 3;
    wchar_t *all = calloc(room, sizeof *all);
    for (size_t i = 0; all && i < a->n; i++) { if (i) wcscat(all, L"\n"); wcscat(all, to); wcscat(all, L"\\"); wcscat(all, a->names[i]); }
    return all;
}

// Copies of files in an archive, for a look into one or to drag them, while the window waits. Writes their paths.
// Returns 0 when they are too large for that, or cannot be unpacked.
uint64_t sb_zip_out(const uint8_t *paths, size_t n, uint8_t *out, size_t cap) {
    enum { MOST = 64 << 20 };
    Asked a;
    uint64_t made = 0;
    if (!asked_read(&a, widen(paths, n))) return 0;
    Zip *z = a.n ? zip_shown(a.file) : NULL;
    if (z && weight(z, a.dir, a.names, a.n) <= MOST) {
        wchar_t *to = temp_folder();
        int got = to ? unpack(z, a.dir, a.names, a.n, to) : WRITING;
        wchar_t *all = got == FINE ? copies(&a, to) : NULL;
        if (all) made = (uint64_t)WideCharToMultiByte(CP_UTF8, 0, all, (int)wcslen(all), (char *)out, (int)cap, NULL, NULL);
        if (got != FINE) said = got;
        free(all); free(to);
    }
    asked_free(&a);
    return made;
}

// ---- Packing ----

enum { CHUNK = 131072, BACK = 32768, HASH = 32768, FEW = 3, MOST_LEN = 258 };
typedef struct { HANDLE f; uint8_t out[65536]; size_t n; uint64_t total, bits; int held; bool bad; } Pack;
typedef struct { uint8_t buf[BACK + CHUNK + 8]; int32_t head[HASH], prev[BACK + CHUNK]; uint32_t token[CHUNK + 1]; } Squeeze;

static void pack_flush(Pack *p) { if (p->n && !write_all(p->f, p->out, p->n)) p->bad = true; p->n = 0; }
static void pack_bytes(Pack *p, const void *from, size_t n) {
    const uint8_t *b = from;
    p->total += n;
    while (n) { size_t k = min(n, sizeof p->out - p->n); memcpy(p->out + p->n, b, k); p->n += k; b += k; n -= k; if (p->n == sizeof p->out) pack_flush(p); }
}
static void pack_bits(Pack *p, uint32_t v, int n) {
    p->bits |= (uint64_t)v << p->held;
    for (p->held += n; p->held >= 8; p->held -= 8, p->bits >>= 8) { uint8_t b = (uint8_t)p->bits; pack_bytes(p, &b, 1); }
}
static void pack_align(Pack *p) { if (p->held) pack_bits(p, 0, 8 - p->held); }

// Lengths of Huffman codes for how often each symbol comes, none longer than `most`.
static void lengths(const uint32_t *freq, int n, int most, uint8_t *len) {
    struct { uint32_t f; int left, right; } node[640];
    int order[320], k = 0;
    memset(len, 0, (size_t)n);
    for (int i = 0; i < n; i++) if (freq[i]) order[k++] = i;
    if (!k) return;
    if (k == 1) { len[order[0]] = 1; return; }
    for (int gap = k / 2; gap; gap /= 2) for (int i = gap; i < k; i++) { int v = order[i], j = i; for (; j >= gap && freq[order[j - gap]] > freq[v]; j -= gap) order[j] = order[j - gap]; order[j] = v; }
    for (int i = 0; i < k; i++) { node[i].f = freq[order[i]]; node[i].left = -1; }
    // Two rows, both from rare to frequent: the symbols, and what was joined.
    int a = 0, b = k, end = k;
    while (end < 2 * k - 1) {
        int pick[2];
        for (int j = 0; j < 2; j++) pick[j] = a < k && (b == end || node[a].f <= node[b].f) ? a++ : b++;
        node[end].f = node[pick[0]].f + node[pick[1]].f; node[end].left = pick[0]; node[end].right = pick[1]; end++;
    }
    int deep[640], count[64] = { 0 };
    deep[end - 1] = 0;
    for (int i = end - 1; i >= 0; i--) if (node[i].left >= 0) deep[node[i].left] = deep[node[i].right] = deep[i] + 1; else count[min(deep[i], 63)]++;
    // What is too long is made short, and others longer, until the codes fit again.
    for (int i = 63; i > most; i--) { count[most] += count[i]; count[i] = 0; }
    int64_t sum = 0;
    for (int i = 1; i <= most; i++) sum += (int64_t)count[i] << (most - i);
    while (sum > 1ll << most) {
        int i = most - 1;
        while (!count[i]) i--;
        count[most]--; count[i]--; count[i + 1] += 2;
        sum--;
    }
    for (int l = most, i = 0; l; l--) for (int c = count[l]; c; c--) len[order[i++]] = (uint8_t)l;
}
static void code_words(const uint8_t *len, int n, uint16_t *code) {
    int count[17] = { 0 }, next[17] = { 0 };
    for (int i = 0; i < n; i++) count[len[i]]++;
    count[0] = 0;
    for (int l = 1; l < 16; l++) next[l + 1] = (next[l] + count[l]) << 1;
    for (int i = 0; i < n; i++) { uint32_t c = len[i] ? (uint32_t)next[len[i]]++ : 0, t = 0; for (int b = 0; b < len[i]; b++) t |= (c >> b & 1) << (len[i] - 1 - b); code[i] = (uint16_t)t; }
}
static int slot(const void *base, bool wide, int n, uint32_t v) {
    int i = n - 1;
    while (i && (wide ? ((const uint32_t *)base)[i] : ((const uint16_t *)base)[i]) > v) i--;
    return i;
}

// One block: what was found in a chunk as single bytes and as repetitions (away << 9 | length).
static void block(Pack *p, const uint32_t *token, int n, const uint8_t *raw, size_t size, bool last) {
    static __thread uint8_t len_slot[259], far_slot[512];
    if (!far_slot[511]) { for (uint32_t i = 3; i < 259; i++) len_slot[i] = (uint8_t)slot(len_base, false, 29, i); for (uint32_t i = 0; i < 256; i++) { far_slot[i] = (uint8_t)slot(far_base, true, 30, i + 1); far_slot[256 + i] = (uint8_t)slot(far_base, true, 30, (i << 7) + 1); } }
#define FAR_SLOT(d) ((d) <= 256 ? far_slot[(d) - 1] : far_slot[256 + (((d) - 1) >> 7)])
    uint32_t fl[286] = { [256] = 1 }, fd[30] = { 0 }, fc[19] = { 0 };
    uint8_t ll[286], ld[30], lc[19], seq[320], all[320];
    uint16_t cl[286], cd[30], cc[19];
    for (int i = 0; i < n; i++) { uint32_t t = token[i], away = t >> 9; if (away) { fl[257 + len_slot[t & 511]]++; fd[FAR_SLOT(away)]++; } else fl[t]++; }
    // One distance at least, because some programs refuse a block without any.
    bool none = true;
    for (int i = 0; i < 30; i++) none &= !fd[i];
    if (none) fd[0] = 1;
    lengths(fl, 286, 15, ll); lengths(fd, 30, 15, ld);
    int nl = 286, nd = 30, k = 0, nc = 19;
    while (nl > 257 && !ll[nl - 1]) nl--;
    while (nd > 1 && !ld[nd - 1]) nd--;
    memcpy(all, ll, (size_t)nl); memcpy(all + nl, ld, (size_t)nd);
    // Rows of the same length are written short: 16 repeats the last one, 17 and 18 are rows of nothing.
    struct { uint8_t s, v; } rle[320];
    for (int i = 0; i < nl + nd;) {
        int run = 1, v = all[i];
        while (i + run < nl + nd && all[i + run] == v) run++;
        i += run;
        if (!v) while (run >= 3) { int r = min(run, 138); rle[k].s = r > 10 ? 18 : 17; rle[k++].v = (uint8_t)(r > 10 ? r - 11 : r - 3); run -= r; }
        else { rle[k].s = (uint8_t)v; rle[k++].v = 0; run--; while (run >= 3) { int r = min(run, 6); rle[k].s = 16; rle[k++].v = (uint8_t)(r - 3); run -= r; } }
        while (run-- > 0) { rle[k].s = (uint8_t)v; rle[k++].v = 0; }
    }
    for (int i = 0; i < k; i++) fc[rle[i].s]++;
    lengths(fc, 19, 7, lc);
    for (int i = 0; i < 19; i++) seq[i] = lc[len_order[i]];
    while (nc > 4 && !seq[nc - 1]) nc--;
    uint64_t cost = 17 + (uint64_t)nc * 3;
    for (int i = 0; i < 19; i++) cost += (uint64_t)fc[i] * (lc[i] + (i == 16 ? 2 : i == 17 ? 3 : i == 18 ? 7 : 0));
    for (int i = 0; i < 286; i++) cost += (uint64_t)fl[i] * (ll[i] + (i > 256 ? len_more[i - 257] : 0));
    for (int i = 0; i < 30; i++) cost += (uint64_t)fd[i] * (ld[i] + far_more[i]);
    if (cost >= (uint64_t)size * 8 + 80) {
        // It does not get smaller, so it stays as it is.
        do {
            size_t part = min(size, 65535);
            size -= part;
            pack_bits(p, last && !size, 1); pack_bits(p, 0, 2); pack_align(p);
            uint8_t h[4] = { (uint8_t)part, (uint8_t)(part >> 8), (uint8_t)~part, (uint8_t)(~part >> 8) };
            pack_bytes(p, h, 4); pack_bytes(p, raw, part);
            raw += part;
        } while (size);
        return;
    }
    code_words(ll, 286, cl); code_words(ld, 30, cd); code_words(lc, 19, cc);
    pack_bits(p, last, 1); pack_bits(p, 2, 2);
    pack_bits(p, (uint32_t)nl - 257, 5); pack_bits(p, (uint32_t)nd - 1, 5); pack_bits(p, (uint32_t)nc - 4, 4);
    for (int i = 0; i < nc; i++) pack_bits(p, seq[i], 3);
    for (int i = 0; i < k; i++) { int s = rle[i].s; pack_bits(p, cc[s], lc[s]); if (s > 15) pack_bits(p, rle[i].v, s == 16 ? 2 : s == 17 ? 3 : 7); }
    for (int i = 0; i < n; i++) {
        uint32_t t = token[i], away = t >> 9, l = t & 511;
        if (!away) { pack_bits(p, cl[t], ll[t]); continue; }
        int a = len_slot[l], b = FAR_SLOT(away);
        pack_bits(p, cl[257 + a], ll[257 + a]); pack_bits(p, l - len_base[a], len_more[a]);
        pack_bits(p, cd[b], ld[b]); pack_bits(p, away - far_base[b], far_more[b]);
    }
    pack_bits(p, cl[256], ll[256]);
}

static uint32_t hash3(const uint8_t *p) { return ((p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16) * 0x9E3779B1u) >> 17; }
static int longest(const Squeeze *q, int at, int end, int32_t from, uint32_t *away) {
    int best = FEW - 1, room = min(end - at, MOST_LEN);
    if (room < FEW) return 0;
    for (int tries = 48; from >= 0 && at - from <= BACK && tries--; from = q->prev[from]) {
        if (q->buf[from + best] != q->buf[at + best] || q->buf[from] != q->buf[at]) continue;
        int k = 0;
        while (k < room && q->buf[from + k] == q->buf[at + k]) k++;
        if (k > best) { best = k; *away = (uint32_t)(at - from); if (k == room) break; }
    }
    return best >= FEW ? best : 0;
}

// Packs all of a file. Returns false when it could not be read to its end.
static bool deflate(Pack *p, HANDLE f, Squeeze *q, uint32_t *crc, uint64_t *size, bool store) {
    int kept = 0;
    bool ok = true;
    *crc = 0; *size = 0;
    memset(q->head, 0xFF, sizeof q->head);
    p->bits = 0; p->held = 0;
    for (bool last = false; !last && !p->bad;) {
        DWORD got = 0, n = 0;
        while (n < CHUNK && ReadFile(f, q->buf + kept + n, CHUNK - n, &got, NULL) && got) n += got;
        if (n < CHUNK && GetLastError() != ERROR_SUCCESS && got) ok = false;
        last = n < CHUNK;
        *crc = crc_of(*crc, q->buf + kept, n);
        *size += n;
        work_done += n;
        files_far(work_done, work_all);
        if (files_stopped()) return false;
        if (store) { pack_bytes(p, q->buf + kept, n); continue; }
        int end = kept + (int)n, count = 0;
        for (int i = kept, ahead = 0, ahead_far = 0; i < end;) {
            uint32_t away = 0;
            int k = ahead;
            away = (uint32_t)ahead_far;
            ahead = 0;
#define SEEN(j) do { if ((j) + 2 < end) { uint32_t h_ = hash3(q->buf + (j)); q->prev[j] = q->head[h_]; q->head[h_] = (j); } else q->prev[j] = -1; } while (0)
            if (!k) { k = i + 2 < end ? longest(q, i, end, q->head[hash3(q->buf + i)], &away) : 0; SEEN(i); }
            if (k && k < 64 && i + 1 < end) {
                // Perhaps there is a longer repetition one byte later.
                uint32_t next_far = 0;
                int next = i + 3 < end ? longest(q, i + 1, end, q->head[hash3(q->buf + i + 1)], &next_far) : 0;
                SEEN(i + 1);
                if (next > k) { q->token[count++] = q->buf[i]; ahead = next; ahead_far = (int)next_far; i++; continue; }
                q->token[count++] = away << 9 | (uint32_t)k;
                for (int j = i + 2; j < i + k; j++) SEEN(j);
                i += k;
                continue;
            }
            if (k) { q->token[count++] = away << 9 | (uint32_t)k; for (int j = i + 1; j < i + k; j++) SEEN(j); i += k; }
            else q->token[count++] = q->buf[i++];
        }
        block(p, q->token, count, q->buf + kept, n, last);
        // The last 32 KB stay, because what follows may repeat them.
        int cut = max(end - BACK, 0);
        memmove(q->buf, q->buf + cut, (size_t)(end - cut));
        for (int i = 0; i < HASH; i++) q->head[i] = q->head[i] >= cut ? q->head[i] - cut : -1;
        for (int i = cut; i < end; i++) q->prev[i - cut] = q->prev[i] >= cut ? q->prev[i] - cut : -1;
        kept = end - cut;
    }
    if (!store) pack_align(p);
    return ok && !p->bad;
}

typedef struct { wchar_t *from; char *name; uint64_t at, packed, size; uint32_t crc; uint16_t method, day, clock; DWORD attributes; bool dir; } Part;
typedef struct { Part *all; size_t n, room; uint64_t bytes; } Parts;

static void w16(uint8_t **p, uint32_t v) { *(*p)++ = (uint8_t)v; *(*p)++ = (uint8_t)(v >> 8); }
static void w32(uint8_t **p, uint32_t v) { w16(p, v & 0xFFFF); w16(p, v >> 16); }
static void w64(uint8_t **p, uint64_t v) { w32(p, (uint32_t)v); w32(p, (uint32_t)(v >> 32)); }

static void gather(Parts *all, const wchar_t *path, const wchar_t *name, DWORD a, FILETIME t, uint64_t size) {
    if (all->n == all->room) { Part *more = realloc(all->all, (all->room * 2 + 64) * sizeof *more); if (!more) return; all->all = more; all->room = all->room * 2 + 64; }
    Part p = { .attributes = a, .dir = (a & FILE_ATTRIBUTE_DIRECTORY) != 0, .size = size };
    int n = WideCharToMultiByte(CP_UTF8, 0, name, -1, NULL, 0, NULL, NULL);
    p.name = calloc((size_t)n + 2, 1);
    p.from = _wcsdup(path);
    if (!p.name || !p.from) { free(p.name); free(p.from); return; }
    WideCharToMultiByte(CP_UTF8, 0, name, -1, p.name, n, NULL, NULL);
    for (char *c = p.name; *c; c++) if (*c == '\\') *c = '/';
    if (p.dir) strcat(p.name, "/");
    FILETIME local;
    if (!FileTimeToLocalFileTime(&t, &local) || !FileTimeToDosDateTime(&local, &p.day, &p.clock)) { p.day = 0x21; p.clock = 0; }
    all->all[all->n++] = p;
    if (!p.dir) { all->bytes += size; return; }
    WIN32_FIND_DATAW f;
    wchar_t *each = join(path, L"*");
    HANDLE h = each ? FindFirstFileExW(each, FindExInfoBasic, &f, FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH) : INVALID_HANDLE_VALUE;
    free(each);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..")) continue;
        // Links to other folders are left out, because they could lead round in a circle.
        if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(f.dwReserved0)) continue;
        wchar_t *below_path = join(path, f.cFileName), *below_name = join(name, f.cFileName);
        if (below_path && below_name) gather(all, below_path, below_name, f.dwFileAttributes, f.ftLastWriteTime, (uint64_t)f.nFileSizeHigh << 32 | f.nFileSizeLow);
        free(below_path); free(below_name);
    } while (!files_stopped() && FindNextFileW(h, &f));
    FindClose(h);
}

// What is packed already does not get smaller, so it only costs time.
static bool packed_already(const char *name) {
    static const char *ends[] = { ".zip", ".7z", ".rar", ".gz", ".xz", ".zst", ".jpg", ".jpeg", ".png", ".webp", ".gif", ".heic", ".avif", ".mp4", ".mov", ".mkv", ".webm", ".mp3", ".m4a", ".aac", ".ogg", ".flac", ".docx", ".xlsx", ".pptx", ".apk", ".jar", ".cab", ".msix" };
    const char *dot = strrchr(name, '.');
    for (size_t i = 0; dot && i < sizeof ends / sizeof *ends; i++) if (!_stricmp(dot, ends[i])) return true;
    return false;
}

static int pack(HANDLE f, Parts *all) {
    Pack *p = calloc(1, sizeof *p);
    Squeeze *q = malloc(sizeof *q);
    int got = p && q ? FINE : WRITING;
    if (got == FINE) p->f = f;
    for (size_t i = 0; got == FINE && i < all->n; i++) {
        Part *it = &all->all[i];
        uint8_t h[64], *w = h;
        size_t name = strlen(it->name);
        bool large = it->size > 0xF0000000;
        HANDLE from = INVALID_HANDLE_VALUE;
        if (name > 65000) { got = READING; break; }
        it->at = p->total;
        it->method = it->dir || !it->size || packed_already(it->name) ? 0 : 8;
        if (!it->dir) {
            wchar_t *lp = long_path(it->from);
            from = lp ? CreateFileW(lp, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL) : INVALID_HANDLE_VALUE;
            free(lp);
            if (from == INVALID_HANDLE_VALUE) { got = READING; break; }
        }
        w32(&w, 0x04034B50); w16(&w, large ? 45 : 20); w16(&w, 0x800); w16(&w, it->method); w16(&w, it->clock); w16(&w, it->day);
        w32(&w, 0); w32(&w, 0); w32(&w, 0); w16(&w, (uint32_t)name); w16(&w, large ? 20 : 0);
        pack_bytes(p, h, 30); pack_bytes(p, it->name, name);
        if (large) { w = h; w16(&w, 1); w16(&w, 16); w64(&w, 0); w64(&w, 0); pack_bytes(p, h, 20); }
        if (it->dir) { it->size = 0; continue; }
        uint64_t start = p->total;
        SetLastError(ERROR_SUCCESS);
        bool ok = deflate(p, from, q, &it->crc, &it->size, it->method == 0);
        CloseHandle(from);
        it->packed = p->total - start;
        if (files_stopped()) { got = STOPPED; break; }
        if (p->bad) { got = WRITING; break; }
        if (!ok || (!large && (it->size > 0xFFFFFFFE || it->packed > 0xFFFFFFFE))) { got = READING; break; }
        // Only now it is known what stands in front of the file.
        pack_flush(p);
        LARGE_INTEGER to = { .QuadPart = (LONGLONG)it->at + 14 }, end = { .QuadPart = (LONGLONG)p->total };
        w = h; w32(&w, it->crc); w32(&w, large ? 0xFFFFFFFF : (uint32_t)it->packed); w32(&w, large ? 0xFFFFFFFF : (uint32_t)it->size);
        SetFilePointerEx(f, to, NULL, FILE_BEGIN);
        if (!write_all(f, h, 12)) p->bad = true;
        if (large) { to.QuadPart = (LONGLONG)(it->at + 30 + name + 4); w = h; w64(&w, it->size); w64(&w, it->packed); SetFilePointerEx(f, to, NULL, FILE_BEGIN); if (!write_all(f, h, 16)) p->bad = true; }
        SetFilePointerEx(f, end, NULL, FILE_BEGIN);
        if (p->bad) got = WRITING;
    }
    if (got == FINE) {
        uint64_t start = p->total;
        for (size_t i = 0; i < all->n; i++) {
            const Part *it = &all->all[i];
            uint8_t h[100], *w = h, more[32], *x = more + 4;
            size_t name = strlen(it->name);
            if (it->size >= 0xFFFFFFFF) w64(&x, it->size);
            if (it->packed >= 0xFFFFFFFF) w64(&x, it->packed);
            if (it->at >= 0xFFFFFFFF) w64(&x, it->at);
            uint32_t extra = x - more > 4 ? (uint32_t)(x - more) : 0;
            x = more; w16(&x, 1); w16(&x, extra - 4);
            w32(&w, 0x02014B50); w16(&w, extra ? 45 : 20); w16(&w, extra ? 45 : 20); w16(&w, 0x800); w16(&w, it->method); w16(&w, it->clock); w16(&w, it->day);
            w32(&w, it->crc); w32(&w, (uint32_t)min(it->packed, 0xFFFFFFFF)); w32(&w, (uint32_t)min(it->size, 0xFFFFFFFF));
            w16(&w, (uint32_t)name); w16(&w, extra); w16(&w, 0); w16(&w, 0); w16(&w, 0); w32(&w, it->attributes & 0x37); w32(&w, (uint32_t)min(it->at, 0xFFFFFFFF));
            pack_bytes(p, h, 46); pack_bytes(p, it->name, name); pack_bytes(p, more, extra);
        }
        uint64_t end = p->total, bytes = end - start;
        uint8_t h[100], *w = h;
        if (all->n >= 0xFFFF || start >= 0xFFFFFFFF || bytes >= 0xFFFFFFFF) {
            w32(&w, 0x06064B50); w64(&w, 44); w16(&w, 45); w16(&w, 45); w32(&w, 0); w32(&w, 0); w64(&w, all->n); w64(&w, all->n); w64(&w, bytes); w64(&w, start);
            w32(&w, 0x07064B50); w32(&w, 0); w64(&w, end); w32(&w, 1);
        }
        w32(&w, 0x06054B50); w16(&w, 0); w16(&w, 0); w16(&w, (uint32_t)min(all->n, 0xFFFF)); w16(&w, (uint32_t)min(all->n, 0xFFFF)); w32(&w, (uint32_t)min(bytes, 0xFFFFFFFF)); w32(&w, (uint32_t)min(start, 0xFFFFFFFF)); w16(&w, 0);
        pack_bytes(p, h, (size_t)(w - h));
        pack_flush(p);
        if (p->bad) got = WRITING;
    }
    free(p); free(q);
    return got;
}

// ---- What the window asks for ----

enum { TO_FOLDER, TO_OPEN, TO_CLIPBOARD, TO_ZIP };
typedef struct { HWND win; int what; wchar_t *paths; } Job;

// "dir\name" with an ending, or with (2), (3) and so on when that is there already.
static wchar_t *free_name(const wchar_t *dir, const wchar_t *name, const wchar_t *end) {
    size_t n = wcslen(dir) + wcslen(name) + wcslen(end) + 20;
    wchar_t *p = calloc(n, sizeof *p);
    for (int i = 1; p && i < 10000; i++) {
        const wchar_t *slash = *dir && dir[wcslen(dir) - 1] == L'\\' ? L"" : L"\\";
        if (i == 1) swprintf(p, n, L"%ls%ls%ls%ls", dir, slash, name, end); else swprintf(p, n, L"%ls%ls%ls (%d)%ls", dir, slash, name, i, end);
        if (GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES) return p;
    }
    free(p);
    return NULL;
}
static wchar_t *last_part(wchar_t *path) { wchar_t *s = wcsrchr(path, L'\\'); return s ? s + 1 : path; }

static int run_pack(wchar_t *lines, wchar_t **made) {
    Parts all = { 0 };
    int got = WRITING;
    wchar_t *dir = NULL, *name = NULL;
    size_t many = 1;
    for (wchar_t *p = lines; *p; p++) many += *p == L'\n';
    for (wchar_t *p = lines; p && *p;) {
        wchar_t *e = wcschr(p, L'\n');
        WIN32_FILE_ATTRIBUTE_DATA a;
        if (e) *e = 0;
        if (!dir) {
            dir = _wcsdup(p);
            wchar_t *cut = dir ? wcsrchr(dir, L'\\') : NULL;
            if (cut) {
                name = _wcsdup(many == 1 ? cut + 1 : L"");
                cut[cut - dir <= 2] = 0;
                if (many > 1) { free(name); name = _wcsdup(wcslen(dir) > 3 ? last_part(dir) : words_wide("Archive")); }
            }
        }
        if (GetFileAttributesExW(p, GetFileExInfoStandard, &a)) {
            if (many == 1 && name && !(a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { wchar_t *dot = wcsrchr(name, L'.'); if (dot && dot > name) *dot = 0; }
            gather(&all, p, last_part(p), a.dwFileAttributes, a.ftLastWriteTime, (uint64_t)a.nFileSizeHigh << 32 | a.nFileSizeLow);
        }
        p = e ? e + 1 : NULL;
    }
    work_all = all.bytes;
    wchar_t *to = dir && name && all.n ? free_name(dir, name, L".zip") : NULL;
    HANDLE f = to ? CreateFileW(to, GENERIC_WRITE | DELETE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL) : INVALID_HANDLE_VALUE;
    if (f != INVALID_HANDLE_VALUE) {
        got = files_stopped() ? STOPPED : pack(f, &all);
        // Half an archive is of no use.
        if (got != FINE) { FILE_DISPOSITION_INFO gone = { TRUE }; SetFileInformationByHandle(f, FileDispositionInfo, &gone, sizeof gone); }
        CloseHandle(f);
        if (got == FINE) { *made = to; to = NULL; }
    }
    for (size_t i = 0; i < all.n; i++) { free(all.all[i].name); free(all.all[i].from); }
    free(all.all); free(dir); free(name); free(to);
    return got;
}

static DWORD WINAPI work(void *arg) {
    Job *j = arg;
    wchar_t *made = NULL;
    int got = DAMAGED;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    files_job(j->what == TO_ZIP ? PACK : UNPACK);
    work_done = work_all = 0;
    if (j->what == TO_ZIP) got = run_pack(j->paths, &made);
    else {
        Asked a;
        wchar_t *lines = j->paths;
        j->paths = NULL;
        if (asked_read(&a, lines)) {
            Zip *z = *a.file ? zip_load(a.file) : NULL;
            wchar_t *to = NULL;
            if (z) {
                work_all = weight(z, a.dir, a.names, a.n);
                if (j->what == TO_FOLDER) {
                    // Beside the archive, in a folder of its own. When all is in one folder already, that one is enough.
                    wchar_t *dir = _wcsdup(a.file), *name = dir ? wcsrchr(dir, L'\\') : NULL, *top = a.n ? NULL : only_folder(z);
                    if (top) { free(a.dir); a.dir = _wcsdup(top); }
                    if (name && a.dir) { wchar_t *stem = top ? top : _wcsdup(name + 1); if (stem) { if (!top) stem[wcslen(stem) - 4] = 0; name[name - dir <= 2] = 0; to = free_name(dir, stem, L""); if (to && !CreateDirectoryW(to, NULL)) { free(to); to = NULL; } } free(stem); }
                    free(dir);
                    if (to) made = _wcsdup(to);
                } else to = temp_folder();
                got = to ? unpack(z, a.dir, a.names, a.n, to) : WRITING;
                if (got == FINE && j->what != TO_FOLDER) {
                    wchar_t *all = copies(&a, to);
                    if (all && j->what == TO_CLIPBOARD) { files_put(all, false); all = NULL; }
                    else if (all) ShellExecuteW(NULL, L"open", all, NULL, NULL, SW_SHOWNORMAL);
                    free(all);
                }
                free(to);
            }
            zip_free(z);
            asked_free(&a);
        }
    }
    said = got;
    files_job_end(made);
    free(made);
    CoUninitialize();
    layer_job_done(j->win);
    free(j->paths); free(j);
    return 0;
}

// Does something with files, given as one path per line, on a thread of its own: unpacks them beside the archive (0), opens a copy of
// one (1), puts copies on the clipboard (2), or packs files that are not in an archive (3).
uint32_t sb_zip_do(uint32_t what, const uint8_t *paths, size_t n) {
    extern bool files_job_begin(void);
    Job *j = calloc(1, sizeof *j);
    wchar_t *p = widen(paths, n);
    if (!j || !p || !*p || !files_job_begin()) { free(j); free(p); return 0; }
    *j = (Job){ layer_job(), (int)what, p };
    HANDLE t = CreateThread(NULL, 0, work, j, 0, NULL);
    if (!t) { layer_job_done(j->win); files_job_end(NULL); free(p); free(j); return 0; }
    CloseHandle(t);
    return 1;
}

// What went wrong in the last job, once: 0 for nothing.
uint32_t sb_zip_said(void) { return (uint32_t)InterlockedExchange(&said, 0); }
