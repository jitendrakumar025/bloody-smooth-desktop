// Tells when Windows has written down that a program began or ended to use the microphone or the camera. So nothing is looked at
// while nothing happens. Who it is finds `uses.blood`.
#include <windows.h>
#include <stdint.h>
#include <stdlib.h>

static HKEY root;
static HANDLE bell;

static bool listen(void) { return !RegNotifyChangeKeyValue(root, TRUE, REG_NOTIFY_CHANGE_NAME | REG_NOTIFY_CHANGE_LAST_SET, bell, TRUE); }

// Whether something may be different since the last time.
uint32_t sb_uses_changed(void) {
    if (!root) {
        const wchar_t *test = _wgetenv(L"BLOODY_SMOOTH_TEST_USES");
        if (bell) return 0;
        bell = CreateEventW(NULL, FALSE, FALSE, NULL);
        if (RegOpenKeyExW(HKEY_CURRENT_USER, test ? test : L"Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore", 0, KEY_READ, &root)) { root = NULL; return 0; }
        listen();
        return 1;
    }
    if (WaitForSingleObject(bell, 0) != WAIT_OBJECT_0) return 0;
    listen();
    return 1;
}
