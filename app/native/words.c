// Texts in the language of the user. `words.blood` marks the English ones: 14 begins a text, 16 stands before each part
// that is filled in, 15 ends it, and 17 begins names of keys. The words are in `words_table.h`, which `bench/words.js`
// makes from the files in `words`.
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "words_table.h"

void layer_words_changed(void);

enum { TEXT = 14, END = 15, PART = 16, KEYS = 17, PARTS = 8 };
enum { ENGLISH, CZECH, GERMAN, SPANISH, FRENCH, ITALIAN, HUNGARIAN, POLISH, PORTUGUESE, VIETNAMESE, TURKISH, RUSSIAN, JAPANESE, SIMPLIFIED, TRADITIONAL, KOREAN };
static const wchar_t *const tags[TONGUES] = { L"en-US", L"cs-CZ", L"de-DE", L"es-ES", L"fr-FR", L"it-IT", L"hu-HU", L"pl-PL", L"pt-BR", L"vi-VN", L"tr-TR", L"ru-RU", L"ja-JP", L"zh-CN", L"zh-TW", L"ko-KR" };

static int tongue = -1;
static const char *keys[WORDS];
static const char *const *said;         // the words of the language in the order of the keys, or NULL for English

// ---- Which language ----

static int tongue_of(const wchar_t *tag) {
    if (!_wcsnicmp(tag, L"zh", 2)) {
        static const wchar_t *const old[] = { L"-Hant", L"-TW", L"-HK", L"-MO" };
        for (const wchar_t *p = tag; *p; p++) for (int i = 0; i < 4; i++) if (!_wcsnicmp(p, old[i], wcslen(old[i]))) return TRADITIONAL;
        return SIMPLIFIED;
    }
    for (int i = 0; i < TONGUES; i++) if (!_wcsnicmp(tag, tags[i], 2) && (!tag[2] || tag[2] == L'-')) return i;
    return -1;
}

// The first language of Windows that there are words for.
static int of_windows(void) {
    wchar_t all[1024];
    ULONG n = 0, room = 1024;
    if (GetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_LANG", all, 60)) return max(tongue_of(all), 0);
    if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &n, all, &room)) for (wchar_t *p = all; *p; p += wcslen(p) + 1) { int i = tongue_of(p); if (i >= 0) return i; }
    return ENGLISH;
}

// Threads may be reading the words of the language before, so they are never given back.
static void speak(int to) {
    static const char *const *made[TONGUES];
    if (!keys[0]) { const char *k = word_keys; for (int i = 0; i < WORDS; i++, k += strlen(k) + 1) keys[i] = k; }
    if (to && !made[to]) {
        const char **v = malloc(WORDS * sizeof *v), *p = word_all[to];
        if (!v) return;
        for (int i = 0; i < WORDS; i++, p += strlen(p) + 1) v[i] = p;
        made[to] = v;
    }
    said = to ? made[to] : NULL;
    tongue = to;
}

// For the test below in `layer.c`: another language for a moment, without anything being drawn again.
int words_try(int to) { int was = tongue; if (to >= 0 && to < TONGUES) speak(to); return was; }

// Takes a language, from 1 on, or the one of Windows (0). Returns which one it is now, from 0 on.
uint32_t sb_language(uint32_t which) {
    int to = which && which <= TONGUES ? (int)which - 1 : of_windows();
    if (to != tongue) { speak(to); layer_words_changed(); }
    return (uint32_t)tongue;
}

// The locale for names of days, or NULL when the one of the user is in this language anyway.
const wchar_t *words_locale(void) {
    wchar_t own[LOCALE_NAME_MAX_LENGTH];
    if (tongue < 0) speak(of_windows());
    return GetUserDefaultLocaleName(own, LOCALE_NAME_MAX_LENGTH) && tongue_of(own) == tongue ? NULL : tags[tongue];
}

// The typeface that has the signs of the language as they are written there.
const wchar_t *words_face(void) {
    return tongue == JAPANESE ? L"Yu Gothic UI" : tongue == SIMPLIFIED ? L"Microsoft YaHei UI" : tongue == TRADITIONAL ? L"Microsoft JhengHei UI" : tongue == KOREAN ? L"Malgun Gothic" : L"Segoe UI";
}

// ---- Words ----

// The words for an English text, which are the text itself when there are none.
static const char *words_for(const char *key) {
    if (tongue < 0) speak(of_windows());
    int a = 0, b = said ? WORDS : 0;
    while (a < b) {
        int m = (a + b) / 2, d = strcmp(key, keys[m]);
        if (!d) return said[m];
        if (d < 0) b = m; else a = m + 1;
    }
    return key;
}

// Which form a language takes for this many.
static int form(uint64_t n) {
    uint64_t one = n % 10, two = n % 100;
    bool few = one >= 2 && one <= 4 && (two < 12 || two > 14);
    switch (tongue) {
    case CZECH: return n == 1 ? 0 : n >= 2 && n <= 4 ? 1 : 2;
    case POLISH: return n == 1 ? 0 : few ? 1 : 2;
    case RUSSIAN: return one == 1 && two != 11 ? 0 : few ? 1 : 2;
    case FRENCH: case PORTUGUESE: return n > 1;
    case HUNGARIAN: case VIETNAMESE: case TURKISH: case JAPANESE: case SIMPLIFIED: case TRADITIONAL: case KOREAN: return 0;
    default: return n != 1;
    }
}

typedef struct { const char *p, *end; } Marked;
typedef struct { char *s; size_t n, cap; } Out;

static void put(Out *o, const char *s, size_t n) {
    if (n > o->cap - o->n) { n = o->cap - o->n; while (n && ((uint8_t)s[n] & 0xC0) == 0x80) n--; }
    memcpy(o->s + o->n, s, n);
    o->n += n;
}

static void open_mark(Marked *m, Out *o, int deep);

// Copies up to the end of the mark that is open, or up to its next part.
static void open_text(Marked *m, Out *o, int deep) {
    while (m->p < m->end && *m->p != END && *m->p != PART) {
        if ((*m->p == TEXT || *m->p == KEYS) && deep < 6) { open_mark(m, o, deep + 1); continue; }
        const char *from = m->p++;
        while (m->p < m->end && (uint8_t)*m->p > KEYS) m->p++;
        put(o, from, (size_t)(m->p - from));
    }
}

static void open_mark(Marked *m, Out *o, int deep) {
    char key[700], parts[1500];
    const char *part[PARTS];
    size_t len[PARTS];
    int count = 0, sort = *m->p++;
    Out k = { key, 0, sizeof key - 1 }, all = { parts, 0, sizeof parts - 1 };
    open_text(m, &k, deep);
    key[k.n] = 0;
    while (m->p < m->end && *m->p == PART) {
        m->p++;
        size_t from = all.n;
        open_text(m, &all, deep);
        if (count < PARTS) { part[count] = parts + from; len[count++] = all.n - from; }
        // An end between them, so that the number in one part stops there.
        put(&all, "", 1);
    }
    parts[all.n] = 0;
    if (m->p < m->end) m->p++;
    if (sort == KEYS) {
        // "Ctrl + Enter": each name on its own.
        for (char *p = key; *p;) {
            size_t n = strcspn(p, "+ "), gap = strspn(p + n, "+ ");
            if (!strncmp(p, "right click", 11)) { n = 11; gap = strspn(p + n, "+ "); }
            char name[60];
            snprintf(name, sizeof name, "%.*s@key", (int)min(n, 50), p);
            const char *w = words_for(name);
            put(o, w, strcspn(w, "@"));
            put(o, p + n, gap);
            p += n + gap;
        }
        return;
    }
    const char *w = words_for(key), *end = w + strlen(w);
    // Another part than the first decides when its number comes first: "1~".
    int by = w[0] && w[1] == '~' ? *w - '0' : 0;
    if (w[0] && w[1] == '~') w += 2;
    if (strstr(w, "¦")) {
        int want = form(by < count ? strtoull(part[by], NULL, 10) : 0);
        for (const char *cut; (cut = strstr(w, "¦")); w = cut + 2) if (!want--) { end = cut; break; }
    }
    if (w == key || !strcmp(w, key) || strchr(w, '@')) { const char *at = memchr(w, '@', (size_t)(end - w)); if (at) end = at; }
    while (w < end) {
        if (*w == '{' && w + 2 < end && w[2] == '}' && w[1] >= '0' && w[1] < '0' + PARTS) { int i = w[1] - '0'; if (i < count) put(o, part[i], len[i]); w += 3; continue; }
        const char *from = w++;
        while (w < end && *w != '{') w++;
        put(o, from, (size_t)(w - from));
    }
}

bool words_marked(const uint8_t *s, size_t n) { return n && (memchr(s, TEXT, n) || memchr(s, KEYS, n)); }

// The text with the words of the language in it. Returns how long that is, at most `cap`.
size_t words_open(const uint8_t *s, size_t n, char *out, size_t cap) {
    Marked m = { (const char *)s, (const char *)s + n };
    Out o = { out, 0, cap };
    while (m.p < m.end) {
        open_text(&m, &o, 0);
        // An end without a beginning belongs to a text of somebody else.
        if (m.p < m.end) m.p++;
    }
    return o.n;
}

uint64_t sb_words(const uint8_t *s, size_t n, uint8_t *out, size_t cap) { return words_open(s, n, (char *)out, cap); }

// The words for an English text, for windows that Windows draws. The next eight calls on this thread leave it alone.
const wchar_t *words_wide(const char *key) {
    static _Thread_local wchar_t all[8][300];
    static _Thread_local int next;
    wchar_t *u = all[next++ & 7];
    char s[600];
    size_t n = strlen(key), k = 0;
    char marked[300];
    if (n > 290) n = 290;
    marked[0] = TEXT; memcpy(marked + 1, key, n); marked[n + 1] = END;
    k = words_open((const uint8_t *)marked, n + 2, s, sizeof s);
    u[MultiByteToWideChar(CP_UTF8, 0, s, (int)k, u, 299)] = 0;
    return u;
}

// ---- Days that somebody typed ----

// Puts the English names of days and months, and of today and tomorrow, where they are in the language of the user.
uint64_t sb_words_days(const uint8_t *s, size_t n, uint8_t *out, size_t cap) {
    static const char *const names[] = { "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday",
        "January@date", "February@date", "March@date", "April@date", "May@date", "June@date", "July@date", "August@date", "September@date", "October@date", "November@date", "December@date",
        "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December", "tomorrow@typed", "today@typed" };
    wchar_t u[600], low[600], made[1200];
    int k = n && n < 1700 ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, 599) : 0, m = 0;
    u[k] = 0;
    wcscpy(low, u);
    CharLowerW(low);
    // These languages have no spaces between words, and their months are numbers with a sign.
    bool joined = tongue == JAPANESE || tongue == SIMPLIFIED || tongue == TRADITIONAL;
    for (int i = 0; i < k && m < 1100;) {
        const wchar_t *found = NULL;
        size_t len = 0;
        if (said && (joined || !i || u[i - 1] == L' ')) for (size_t j = 0; j < sizeof names / sizeof *names; j++) {
            wchar_t w[60];
            wcsncpy(w, words_wide(names[j]), 59)[59] = 0;
            CharLowerW(w);
            size_t l = wcslen(w);
            if (l > len && !wcsncmp(low + i, w, l) && (joined || !low[i + l] || low[i + l] == L' ' || low[i + l] == L',') && !(joined && j >= 7 && j < 31)) {
                len = l;
                static _Thread_local wchar_t name[40];
                swprintf(name, 40, L"%hs", names[j]);
                name[wcscspn(name, L"@")] = 0;
                found = name;
            }
        }
        if (!found) { made[m++] = u[i++]; continue; }
        m += swprintf(made + m, 1200 - (size_t)m, joined ? L" %ls " : L"%ls", found);
        i += (int)len;
        if (!joined && u[i] == L',') i++;
    }
    return m ? (uint64_t)WideCharToMultiByte(CP_UTF8, 0, made, m, (char *)out, (int)cap, NULL, NULL) : 0;
}
