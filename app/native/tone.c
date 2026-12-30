// The tone at the end of the timer: one of Windows, or a file of the user's own.
#define COBJMACROS
#include <windows.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

HWND layer_window(void);

enum { MSG_PICKED = WM_APP + 12 };
enum { CHIME, ALARM, RING, OWN };
typedef DWORD(WINAPI *Mci)(LPCWSTR, LPWSTR, UINT, HWND);

static HANDLE player;                // the program that plays: another one of this, so that the bar stays small
static volatile LONG picking;
static wchar_t picked[1024];

// What that program does: --tone SECONDS AGAIN FILE.
void sb_tone_run(void) {
    int n = 0;
    wchar_t **arg = CommandLineToArgvW(GetCommandLineW(), &n), say[1200], mode[40];
    if (!arg || n < 5 || wcslen(arg[4]) > 1000) return;
    HMODULE lib = LoadLibraryExW(L"winmm.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    Mci mci = lib ? (Mci)(void *)GetProcAddress(lib, "mciSendStringW") : NULL;
    ULONGLONG end = GetTickCount64() + (ULONGLONG)_wtoi(arg[2]) * 1000;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    swprintf(say, 1200, L"open \"%ls\" type mpegvideo alias tone", arg[4]);
    if (!mci || mci(say, NULL, 0, NULL)) { MessageBeep(MB_ICONASTERISK); Sleep(1500); return; }
    // Tests are silent.
    if (_wgetenv(L"BLOODY_SMOOTH_SILENT")) mci(L"setaudio tone volume to 0", NULL, 0, NULL);
    mci(_wtoi(arg[3]) ? L"play tone repeat" : L"play tone", NULL, 0, NULL);
    while (GetTickCount64() < end) {
        MSG m;
        MsgWaitForMultipleObjects(0, NULL, FALSE, 100, QS_ALLINPUT);
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        if (mci(L"status tone mode", mode, 40, NULL) || wcscmp(mode, L"playing")) break;
    }
    mci(L"close tone", NULL, 0, NULL);
}

void sb_tone_stop(void) {
    if (!player) return;
    TerminateProcess(player, 0);
    CloseHandle(player);
    player = NULL;
}

// Plays a tone for that many seconds at most, again and again if wanted.
void sb_tone(uint32_t which, const uint8_t *file, size_t n, uint32_t seconds, uint32_t again) {
    wchar_t me[MAX_PATH], path[1024] = { 0 }, line[MAX_PATH + 1100];
    sb_tone_stop();
    if (which == OWN && n <= 1000) MultiByteToWideChar(CP_UTF8, 0, (const char *)file, (int)n, path, 1000);
    else if (which == ALARM || which == RING) { GetWindowsDirectoryW(path, 900); wcscat(path, which == ALARM ? L"\\Media\\Alarm01.wav" : L"\\Media\\Ring01.wav"); }
    // A quote cannot be in the name of a file.
    if (!path[0] || wcschr(path, L'"')) { MessageBeep(MB_ICONASTERISK); return; }
    GetModuleFileNameW(NULL, me, MAX_PATH);
    swprintf(line, MAX_PATH + 1100, L"\"%ls\" --tone %u %u \"%ls\"", me, seconds, again, path);
    STARTUPINFOW si = { .cb = sizeof si };
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(me, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { MessageBeep(MB_ICONASTERISK); return; }
    CloseHandle(pi.hThread);
    player = pi.hProcess;
}

const wchar_t *words_wide(const char *key);
static DWORD WINAPI pick(void *unused) {
    (void)unused;
    IFileOpenDialog *d;
    IShellItem *it;
    wchar_t *path;
    COMDLG_FILTERSPEC kinds[] = { { words_wide("Sounds"), L"*.wav;*.mp3;*.wma" } };
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (SUCCEEDED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void **)&d))) {
        IFileOpenDialog_SetFileTypes(d, 1, kinds);
        IFileOpenDialog_SetTitle(d, words_wide("Tone for the timer"));
        if (SUCCEEDED(IFileOpenDialog_Show(d, NULL)) && SUCCEEDED(IFileOpenDialog_GetResult(d, &it))) {
            if (SUCCEEDED(IShellItem_GetDisplayName(it, SIGDN_FILESYSPATH, &path))) {
                if (wcslen(path) < 330) { wcscpy(picked, path); PostMessageW(layer_window(), MSG_PICKED, 0, 0); }
                CoTaskMemFree(path);
            }
            IShellItem_Release(it);
        }
        IFileOpenDialog_Release(d);
    }
    CoUninitialize();
    InterlockedExchange(&picking, 0);
    return 0;
}

// Lets the user choose a sound. The answer comes later, with event 28.
void sb_pick_sound(void) {
    if (InterlockedExchange(&picking, 1)) return;
    HANDLE h = CreateThread(NULL, 0, pick, NULL, 0, NULL);
    if (h) CloseHandle(h); else picking = 0;
}

uint64_t sb_picked(uint8_t *out, size_t cap) {
    int n = WideCharToMultiByte(CP_UTF8, 0, picked, (int)wcslen(picked), (char *)out, (int)cap, NULL, NULL);
    return n > 0 ? (uint64_t)n : 0;
}
