// Puts an icon with all its sizes and the name of the program into it: put_icon program.exe picture.ico 0.30.0. Blood itself has
// no place for an icon, and it names a program after the file it was built as, which Windows then shows in the taskbar.
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t note[4096];
static size_t at;

// Begins a block of the version note: its length comes later, then the length of the value, whether it is text, and the name.
static size_t begin(const wchar_t *name, WORD size, WORD text) {
    at = (at + 3) & ~(size_t)3;
    size_t from = at;
    memcpy(note + at + 2, &size, 2); memcpy(note + at + 4, &text, 2);
    at += 6;
    memcpy(note + at, name, (wcslen(name) + 1) * 2);
    at = (at + (wcslen(name) + 1) * 2 + 3) & ~(size_t)3;
    return from;
}

static void end(size_t from) { WORD n = (WORD)(at - from); memcpy(note + from, &n, 2); }

static void line(const wchar_t *name, const wchar_t *value) {
    size_t n = wcslen(value) + 1, from = begin(name, (WORD)n, 1);
    memcpy(note + at, value, n * 2);
    at += n * 2;
    end(from);
}

static void make_note(const wchar_t *version) {
    unsigned a = 0, b = 0, c = 0;
    swscanf(version, L"%u.%u.%u", &a, &b, &c);
    VS_FIXEDFILEINFO v = { .dwSignature = 0xFEEF04BD, .dwStrucVersion = 0x10000, .dwFileVersionMS = a << 16 | b, .dwFileVersionLS = c << 16,
        .dwProductVersionMS = a << 16 | b, .dwProductVersionLS = c << 16, .dwFileFlagsMask = 0x3F, .dwFileOS = VOS_NT_WINDOWS32, .dwFileType = VFT_APP };
    WORD speak[2] = { 0x409, 1200 };
    size_t all = begin(L"VS_VERSION_INFO", sizeof v, 0);
    memcpy(note + at, &v, sizeof v); at += sizeof v;
    size_t texts = begin(L"StringFileInfo", 0, 1), table = begin(L"040904B0", 0, 1);
    line(L"FileDescription", L"Bloody Smooth");
    line(L"FileVersion", version);
    line(L"InternalName", L"bloody-smooth");
    line(L"OriginalFilename", L"bloody-smooth.exe");
    line(L"ProductName", L"Bloody Smooth");
    line(L"ProductVersion", version);
    end(table); end(texts);
    size_t vars = begin(L"VarFileInfo", 0, 1), var = begin(L"Translation", sizeof speak, 0);
    memcpy(note + at, speak, sizeof speak); at += sizeof speak;
    end(var); end(vars); end(all);
}

static WORD spoken[8];
static int languages;
static BOOL CALLBACK each(HMODULE m, LPCWSTR type, LPCWSTR name, WORD language, LONG_PTR p) { (void)m; (void)type; (void)name; (void)p; if (languages < 8) spoken[languages++] = language; return TRUE; }

int wmain(int n, wchar_t **a) {
    static uint8_t ico[1 << 20], group[6 + 14 * 32];
    FILE *f = n == 4 ? _wfopen(a[2], L"rb") : NULL;
    size_t got = f ? fread(ico, 1, sizeof ico, f) : 0;
    if (f) fclose(f);
    int count = got > 6 && ico[2] == 1 ? ico[4] | ico[5] << 8 : 0;
    if (!count || count > 32 || got < 6 + 16 * (size_t)count) { puts("no icon"); return 1; }
    // The note that Blood wrote goes, in whatever language it is.
    HMODULE m = LoadLibraryExW(a[1], NULL, LOAD_LIBRARY_AS_DATAFILE);
    if (m) { EnumResourceLanguagesW(m, MAKEINTRESOURCEW(16), MAKEINTRESOURCEW(1), each, 0); FreeLibrary(m); }
    make_note(a[3]);
    HANDLE h = BeginUpdateResourceW(a[1], FALSE);
    if (!h) { printf("cannot change the program, %lu\n", GetLastError()); return 1; }
    memcpy(group, ico, 6);
    bool ok = true;
    for (int i = 0; i < count && ok; i++) {
        const uint8_t *e = ico + 6 + 16 * i;
        uint32_t size, at;
        memcpy(&size, e + 8, 4); memcpy(&at, e + 12, 4);
        // In a program the picture is a resource of its own, and the list has its number instead of its place.
        memcpy(group + 6 + 14 * i, e, 12);
        group[6 + 14 * i + 12] = (uint8_t)(i + 1); group[6 + 14 * i + 13] = 0;
        ok = at <= got && size <= got - at && UpdateResourceW(h, MAKEINTRESOURCEW(3), MAKEINTRESOURCEW(i + 1), 0, ico + at, size);
    }
    for (int i = 0; i < languages; i++) UpdateResourceW(h, MAKEINTRESOURCEW(16), MAKEINTRESOURCEW(1), spoken[i], NULL, 0);
    ok = ok && UpdateResourceW(h, MAKEINTRESOURCEW(16), MAKEINTRESOURCEW(1), 0x409, note, (DWORD)at);
    ok = ok && UpdateResourceW(h, MAKEINTRESOURCEW(14), MAKEINTRESOURCEW(1), 0, group, (DWORD)(6 + 14 * count));
    if (!EndUpdateResourceW(h, !ok) || !ok) { printf("failed, %lu\n", GetLastError()); return 1; }
    printf("%d sizes put in\n", count);
    return 0;
}
