// The two shortcuts that need to see keys before Windows' Explorer does, and pressing Ctrl+V in another window.
#include <windows.h>
#include <stdint.h>

HWND layer_window(void);
HWND layer_before(void);
enum { MSG_HOT = WM_APP + 8 };

static void tap(WORD key) {
    INPUT i[2] = { { .type = INPUT_KEYBOARD, .ki.wVk = key }, { .type = INPUT_KEYBOARD, .ki = { .wVk = key, .dwFlags = KEYEVENTF_KEYUP } } };
    SendInput(2, i, sizeof *i);
}

// Presses Ctrl+V in the window that had the keyboard before, once it has it again and no key is held that would change
// the meaning. When another window came to the front instead, nothing is pressed.
static DWORD WINAPI press_paste(void *arg) {
    HWND to = arg;
    for (int i = 0; i < 60; i++) {
        bool held = false;
        for (int k = 0; k < 5; k++) held |= GetAsyncKeyState((int[]){ VK_CONTROL, VK_SHIFT, VK_MENU, VK_LWIN, VK_RWIN }[k]) < 0;
        if (GetForegroundWindow() == to && !held && i > 2) {
            INPUT v[4] = { { .type = INPUT_KEYBOARD, .ki.wVk = VK_CONTROL }, { .type = INPUT_KEYBOARD, .ki.wVk = 'V' }, { .type = INPUT_KEYBOARD, .ki = { .wVk = 'V', .dwFlags = KEYEVENTF_KEYUP } }, { .type = INPUT_KEYBOARD, .ki = { .wVk = VK_CONTROL, .dwFlags = KEYEVENTF_KEYUP } } };
            SendInput(4, v, sizeof *v);
            break;
        }
        Sleep(10);
    }
    return 0;
}

void sb_paste_keys(void) {
    HWND to = layer_before();
    HANDLE t = to ? CreateThread(NULL, 0, press_paste, to, 0, NULL) : NULL;
    if (t) CloseHandle(t);
}

static volatile DWORD snapped; // when the key for a picture of the screen was pressed
uint32_t keys_snapped(void) { return snapped ? GetTickCount() - snapped : 0xFFFFFFFF; } // for copied.blood
static volatile LONG preview_drag; // 1 while a window is dragged by its preview, 2 once Escape was pressed, see peek.blood
int32_t preview_dragging(int32_t to) { if (to >= 0) preview_drag = to; return preview_drag; }

// Which shortcuts are ours: 1 Win+V, 2 Alt+Tab, 4 Ctrl+Shift+Escape, 8 Alt+Space, 16 the Windows key, 32 the volume keys.
volatile LONG keys_taken;

bool turn_key(uint32_t key, uint32_t scan, bool down, int32_t ours); // turn_keys.blood
bool win_key(const KBDLLHOOKSTRUCT *k, bool down);
extern const ULONG_PTR keys_mark;

// Windows' Explorer holds Win+V and does not share it, so it has to be taken before Explorer sees it. Only this one
// combination and those in turn_keys.blood and keys.c are looked at, and nothing about keys is stored. Windows takes the hook away when this program ends.
static LRESULT CALLBACK keys(int code, WPARAM w, LPARAM l) {
    static bool eaten;
    const KBDLLHOOKSTRUCT *k = (const KBDLLHOOKSTRUCT *)l;
    if (code != HC_ACTION || k->dwExtraInfo == keys_mark) return CallNextHookEx(NULL, code, w, l);
    if (k->vkCode == VK_SNAPSHOT) snapped = GetTickCount() | 1;
    if (preview_drag && k->vkCode == VK_ESCAPE) { if (w == WM_KEYDOWN) preview_drag = 2; return 1; }
    if (turn_key(k->vkCode, k->scanCode, w == WM_KEYDOWN || w == WM_SYSKEYDOWN, keys_taken) || win_key(k, w == WM_KEYDOWN || w == WM_SYSKEYDOWN)) return 1;
    if (code == HC_ACTION && k->vkCode == 'V') {
        bool down = w == WM_KEYDOWN || w == WM_SYSKEYDOWN;
        if (!down && eaten) { eaten = false; return 1; }
        if (down && eaten) return 1;
        if (down && (keys_taken & 1) && (GetAsyncKeyState(VK_LWIN) < 0 || GetAsyncKeyState(VK_RWIN) < 0) && GetAsyncKeyState(VK_CONTROL) >= 0 && GetAsyncKeyState(VK_SHIFT) >= 0 && GetAsyncKeyState(VK_MENU) >= 0) {
            eaten = true;
            // Without another key in between, letting go of the Windows key would open Start. This one means nothing.
            tap(0xE8);
            PostMessageW(layer_window(), MSG_HOT, 1, 0);
            return 1;
        }
    }
    return CallNextHookEx(NULL, code, w, l);
}

static DWORD WINAPI listen(void *unused) {
    (void)unused;
    MSG m;
    if (SetWindowsHookExW(WH_KEYBOARD_LL, keys, GetModuleHandleW(NULL), 0)) while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}

// Takes these shortcuts, and leaves the others to Windows. All go back when the program ends. When another program
// already has Alt+Space, it stays there and this returns 0.
uint32_t sb_keys(uint32_t which) {
    static bool listening, space;
    keys_taken = (LONG)which;
    if ((which & ~8u) && !listening) {
        HANDLE t = CreateThread(NULL, 0, listen, NULL, 0, NULL);
        listening = t != NULL;
        if (t) { SetThreadPriority(t, THREAD_PRIORITY_TIME_CRITICAL); CloseHandle(t); }
    }
    if (!(which & 8)) { if (space) UnregisterHotKey(layer_window(), 2); space = false; return 1; }
    if (!space) space = RegisterHotKey(layer_window(), 2, MOD_ALT | MOD_NOREPEAT, VK_SPACE) != 0;
    return space;
}
