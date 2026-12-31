// Which language the texts are in, and the texts for windows that Windows draws. `tongue.blood` has the words.
#include <windows.h>
#include <stdint.h>
#include <string.h>

void layer_words_changed(void);
uint64_t sb_words_said(int32_t to, const uint8_t *s, size_t n, uint8_t *out, size_t cap);
uint64_t sb_days_typed(int32_t to, const uint8_t *s, size_t n, uint8_t *out, size_t cap);
int32_t sb_tongue_of(const uint8_t *tag, size_t n);

enum { TEXT = 14, END = 15, KEYS = 17 };
enum { ENGLISH, CZECH, GERMAN, SPANISH, FRENCH, ITALIAN, HUNGARIAN, POLISH, PORTUGUESE, VIETNAMESE, TURKISH, RUSSIAN, JAPANESE, SIMPLIFIED, TRADITIONAL, KOREAN, TONGUES };
static const wchar_t *const tags[TONGUES] = { L"en-US", L"cs-CZ", L"de-DE", L"es-ES", L"fr-FR", L"it-IT", L"hu-HU", L"pl-PL", L"pt-BR", L"vi-VN", L"tr-TR", L"ru-RU", L"ja-JP", L"zh-CN", L"zh-TW", L"ko-KR" };

static int tongue = -1;

// ---- Which language ----

static int tongue_of(const wchar_t *tag) {
    uint8_t s[LOCALE_NAME_MAX_LENGTH * 3];
    int n = WideCharToMultiByte(CP_UTF8, 0, tag, -1, (char *)s, sizeof s, NULL, NULL);
    return n > 0 ? sb_tongue_of(s, (size_t)n - 1) : -1;
}

// The first language of Windows that there are words for.
static int of_windows(void) {
    wchar_t all[1024];
    ULONG n = 0, room = 1024;
    if (GetEnvironmentVariableW(L"BLOODY_SMOOTH_TEST_LANG", all, 60)) return max(tongue_of(all), 0);
    if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &n, all, &room)) for (wchar_t *p = all; *p; p += wcslen(p) + 1) { int i = tongue_of(p); if (i >= 0) return i; }
    return ENGLISH;
}

// For the test below in `layer.c`: another language for a moment, without anything being drawn again.
int words_try(int to) { int was = tongue; if (to >= 0 && to < TONGUES) tongue = to; return was; }

// Takes a language, from 1 on, or the one of Windows (0). Returns which one it is now, from 0 on.
uint32_t sb_language(uint32_t which) {
    int to = which && which <= TONGUES ? (int)which - 1 : of_windows();
    if (to != tongue) { tongue = to; layer_words_changed(); }
    return (uint32_t)tongue;
}

// The locale for names of days, or NULL when the one of the user is in this language anyway.
const wchar_t *words_locale(void) {
    wchar_t own[LOCALE_NAME_MAX_LENGTH];
    if (tongue < 0) tongue = of_windows();
    return GetUserDefaultLocaleName(own, LOCALE_NAME_MAX_LENGTH) && tongue_of(own) == tongue ? NULL : tags[tongue];
}

// The typeface that has the signs of the language as they are written there.
const wchar_t *words_face(void) {
    return tongue == JAPANESE ? L"Yu Gothic UI" : tongue == SIMPLIFIED ? L"Microsoft YaHei UI" : tongue == TRADITIONAL ? L"Microsoft JhengHei UI" : tongue == KOREAN ? L"Malgun Gothic" : L"Segoe UI";
}

// ---- Words ----

bool words_marked(const uint8_t *s, size_t n) { return n && (memchr(s, TEXT, n) || memchr(s, KEYS, n)); }

// The text with the words of the language in it. Returns how long that is, at most `cap`.
size_t words_open(const uint8_t *s, size_t n, char *out, size_t cap) {
    if (tongue < 0) tongue = of_windows();
    return sb_words_said(tongue, s, n, (uint8_t *)out, cap);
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

// What somebody typed, with the names of days and months in English.
uint64_t sb_words_days(const uint8_t *s, size_t n, uint8_t *out, size_t cap) { return n < 1700 ? sb_days_typed(tongue, s, n, out, cap) : 0; }
