// The Windows key and the volume keys, as long as they are ours, and the tools of Windows that the search finds.
#include <windows.h>
#include <shellapi.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>

HWND layer_window(void);
bool bar_has_volume(void);
bool desk_takes_paste(void);
enum { MSG_HOT = WM_APP + 8 };
enum { HOT_START = 9, HOT_QUICK, HOT_HOME, HOT_TRAY, HOT_SEARCH, HOT_SOUND, HOT_MUTE, HOT_SOFTER, HOT_LOUDER, HOT_FILES, HOT_APP = 100, HOT_NEW = 120, HOT_PASTE = 131 };
enum { KEY_NONE = 0xE8 };           // a key that means nothing
const ULONG_PTR keys_mark = 0xB100D; // on the keys this program presses itself, so that it does not take them for the user's

extern volatile LONG keys_taken; // 16 is the Windows key, 32 the volume keys, 64 the Windows key with E, 128 Ctrl+V on the desktop

static bool held(int key) { return GetAsyncKeyState(key) < 0; }

// Looks at one key for the hook in clip.c. Returns whether nobody else shall see it. The Windows key itself always goes
// on to Windows, so all combinations that are not ours work as ever. Nothing about keys is stored but which ones were
// taken and are still down.
bool win_key(const KBDLLHOOKSTRUCT *k, bool down) {
    static bool alone;               // nothing else was pressed since the Windows key went down
    static DWORD taken[256];         // when a key was taken that is still down
    DWORD c = k->vkCode;
    if (c == KEY_NONE || c > 255) return false;
    bool again = false;
    if (taken[c]) {
        if (!down) { taken[c] = 0; return true; }
        // The end of a key can get lost, when the screen is locked for example. A key that repeats comes sooner than this.
        again = k->time - taken[c] < 1500;
    }
    LONG which = keys_taken;
    // While this program does not answer, the keys do what they always did.
    if (!(which & 240) || IsHungAppWindow(layer_window())) { alone = false; return false; }
    bool win = held(VK_LWIN) || held(VK_RWIN), ctrl = held(VK_CONTROL), shift = held(VK_SHIFT), alt = held(VK_MENU);
    if (c == VK_LWIN || c == VK_RWIN) {
        if (down) { if (!held((int)c)) alone = !win && !ctrl && !shift && !alt; return false; }
        if (!alone || !(which & 16)) { alone = false; return false; }
        alone = false;
        // Windows opens its Start when nothing comes between the two halves of this key, so something does.
        INPUT i[3] = { { .type = INPUT_KEYBOARD, .ki = { .wVk = KEY_NONE, .dwExtraInfo = keys_mark } },
                       { .type = INPUT_KEYBOARD, .ki = { .wVk = KEY_NONE, .dwFlags = KEYEVENTF_KEYUP, .dwExtraInfo = keys_mark } },
                       { .type = INPUT_KEYBOARD, .ki = { .wVk = (WORD)c, .dwFlags = KEYEVENTF_KEYUP | KEYEVENTF_EXTENDEDKEY, .dwExtraInfo = keys_mark } } };
        if (SendInput(3, i, sizeof *i) != 3) return false;
        PostMessageW(layer_window(), MSG_HOT, HOT_START, 0);
        return true;
    }
    if (!down) return false;
    alone = false;
    int what = 0;
    bool repeats = false;
    if (which & 32 && c >= VK_VOLUME_MUTE && c <= VK_VOLUME_UP && bar_has_volume()) { what = HOT_MUTE + (int)(c - VK_VOLUME_MUTE); repeats = c != VK_VOLUME_MUTE; }
    else if (c == 'E' && win && !ctrl && !shift && !alt) { if (!(which & 64)) return false; what = HOT_FILES; }
    else if (which & 128 && c == 'V' && ctrl && !win && !shift && !alt && desk_takes_paste()) what = HOT_PASTE;
    else if (!(which & 16) || alt) return false;
    else if (!win) { if (c == VK_ESCAPE && ctrl && !shift) what = HOT_START; }
    else if (!ctrl && c >= '1' && c <= '9') what = (shift ? HOT_NEW : HOT_APP) + (int)(c - '0');
    else if (ctrl && !shift && c == 'V') what = HOT_SOUND;
    else if (!ctrl && !shift) what = c == 'A' ? HOT_QUICK : c == 'N' ? HOT_HOME : c == 'B' ? HOT_TRAY : c == 'S' ? HOT_SEARCH : 0;
    if (!what) return false;
    taken[c] = k->time ? k->time : 1;
    if (again && !repeats) return true;
    if (win) {
        INPUT i[2] = { { .type = INPUT_KEYBOARD, .ki = { .wVk = KEY_NONE, .dwExtraInfo = keys_mark } }, { .type = INPUT_KEYBOARD, .ki = { .wVk = KEY_NONE, .dwFlags = KEYEVENTF_KEYUP, .dwExtraInfo = keys_mark } } };
        SendInput(2, i, sizeof *i);
    }
    PostMessageW(layer_window(), MSG_HOT, (WPARAM)what, 0);
    return true;
}

// ---- Tools of Windows ----

// Finds a tool in the folders of Windows only, never in the folder this program happens to be in. What follows the
// first space goes to the tool.
static bool tool_path(const uint8_t *s, size_t n, wchar_t *path, wchar_t *rest) {
    wchar_t name[200], dir[MAX_PATH];
    int k = n && n < 199 ? MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, name, 199) : 0;
    if (!k) return false;
    name[k] = 0;
    rest[0] = 0;
    if (!wcsncmp(name, L"shell:", 6)) { wcscpy(path, name); return true; }
    wchar_t *cut = wcschr(name, L' ');
    if (cut) { *cut = 0; wcscpy(rest, cut + 1); }
    for (int i = 0; i < 2; i++) {
        UINT d = i ? GetWindowsDirectoryW(dir, MAX_PATH) : GetSystemDirectoryW(dir, MAX_PATH);
        if (!d || d >= MAX_PATH || d + wcslen(name) + 2 > MAX_PATH) continue;
        swprintf(path, MAX_PATH, L"%ls\\%ls", dir, name);
        if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) return true;
    }
    return false;
}

// Whether this Windows has the tool. The Home edition lacks some.
uint32_t sb_tool_there(const uint8_t *s, size_t n) {
    wchar_t path[MAX_PATH], rest[200];
    return tool_path(s, n, path, rest);
}

void sb_tool(const uint8_t *s, size_t n) {
    wchar_t path[MAX_PATH], rest[200], home[MAX_PATH];
    if (!tool_path(s, n, path, rest)) return;
    DWORD h = GetEnvironmentVariableW(L"USERPROFILE", home, MAX_PATH);
    ShellExecuteW(NULL, NULL, path, rest[0] ? rest : NULL, h && h < MAX_PATH ? home : NULL, SW_SHOWNORMAL);
}
void admin_start(const wchar_t *file, const wchar_t *how, const wchar_t *dir);
// The same as administrator. Pages of Windows have no such thing and open as always.
void sb_tool_admin(const uint8_t *s, size_t n) {
    wchar_t path[MAX_PATH], rest[200];
    if (!tool_path(s, n, path, rest)) return;
    if (!wcsncmp(path, L"shell:", 6)) sb_tool(s, n); else admin_start(path, rest, NULL);
}
