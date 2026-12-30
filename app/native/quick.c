// What the quick settings need from Windows: Wi-Fi, Bluetooth, sound outputs, the volume of each app, brightness and
// power mode. Everything that can be slow is done on one thread that sleeps until the panel asks for something.
// The libraries are only loaded when the panel is first opened, so that a bar at rest stays small.
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <roapi.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <wlanapi.h>
#include <bluetoothapis.h>
#include <winioctl.h>
#include <ntddvdeo.h>
#include <physicalmonitorenumerationapi.h>
#include <highlevelmonitorconfigurationapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.devices.radios.h>

HWND layer_window(void);
int layer_px(int p);
bool rt_done(void *operation);
bool rt_factory(const wchar_t *name, const GUID *id, void *out);
enum { MSG_QUICK = WM_APP + 7 };
#define RADIO(name) __x_ABI_CWindows_CDevices_CRadios_C##name
#define DROP(p) do { if (p) { ((IUnknown *)(p))->lpVtbl->Release((IUnknown *)(p)); (p) = NULL; } } while (0)

static void *from(const wchar_t *dll, const char *name) {
    HMODULE m = LoadLibraryExW(dll, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    return m ? (void *)GetProcAddress(m, name) : NULL;
}
#define USE(dll, f) ((typeof(&f))from(L##dll, #f))

static const GUID id_radios = { 0x5fb6a12e, 0x67cb, 0x46ae, { 0xaa, 0xe9, 0x65, 0x91, 0x9f, 0x86, 0xef, 0xf4 } };

static HANDLE wake;
static SRWLOCK lock = SRWLOCK_INIT;
static struct { uint32_t what; wchar_t arg[300]; } asked[8];
static int asked_count;
static volatile LONG want_bright = -1;
static volatile LONG64 want_app = -1; // the process, and its volume in percent in the low 16 bits
static char *news;
static size_t news_size;

typedef struct { char *s; size_t n, room; } Text;

// Adds a field and what comes after it.
static void add(Text *t, const wchar_t *u, char after) {
    int n = (int)wcslen(u);
    if (t->n + (size_t)n * 3 + 2 > t->room) { size_t room = t->room * 2 + (size_t)n * 3 + 1024; char *s = realloc(t->s, room); if (!s) return; t->s = s; t->room = room; }
    int k = n ? WideCharToMultiByte(CP_UTF8, 0, u, n, t->s + t->n, (int)(t->room - t->n), NULL, NULL) : 0;
    for (int i = 0; i < k; i++) if ((unsigned char)t->s[t->n + (size_t)i] < 32) t->s[t->n + (size_t)i] = ' ';
    t->n += (size_t)k;
    t->s[t->n++] = after;
}
static void add_number(Text *t, long v, char after) { wchar_t u[16]; swprintf(u, 16, L"%ld", v); add(t, u, after); }

// ---- Wi-Fi and Bluetooth ----

// Turns the radio of a kind over with `flip`. Returns 0 when there is none, 1 when it is off, 2 when it is on.
static int radio(int kind, bool flip) {
    RADIO(IRadioStatics) *all = NULL;
    __FIAsyncOperation_1_Windows__CDevices__CRadios__CRadioAccessStatus *may = NULL, *set = NULL;
    __FIAsyncOperation_1___FIVectorView_1_Windows__CDevices__CRadios__CRadio *op = NULL;
    __FIVectorView_1_Windows__CDevices__CRadios__CRadio *list = NULL;
    UINT32 n = 0;
    int found = 0;
    if (rt_factory(L"Windows.Devices.Radios.Radio", &id_radios, &all)) {
        if (flip && SUCCEEDED(all->lpVtbl->RequestAccessAsync(all, &may))) rt_done(may);
        if (SUCCEEDED(all->lpVtbl->GetRadiosAsync(all, &op)) && rt_done(op) && SUCCEEDED(op->lpVtbl->GetResults(op, &list)) && list) list->lpVtbl->get_Size(list, &n);
        for (UINT32 i = 0; i < n && !found; i++) {
            RADIO(IRadio) *r = NULL;
            RADIO(RadioKind) k = 0;
            RADIO(RadioState) s = 0;
            if (FAILED(list->lpVtbl->GetAt(list, i, &r)) || !r) continue;
            r->lpVtbl->get_Kind(r, &k);
            r->lpVtbl->get_State(r, &s);
            if ((int)k == kind) {
                if (flip) { if (SUCCEEDED(r->lpVtbl->SetStateAsync(r, s == RadioState_On ? RadioState_Off : RadioState_On, &set))) rt_done(set); r->lpVtbl->get_State(r, &s); }
                found = s == RadioState_On ? 2 : 1;
            }
            DROP(r);
        }
    }
    DROP(set); DROP(list); DROP(op); DROP(may); DROP(all);
    return found;
}

static void name_of(const DOT11_SSID *s, wchar_t *out) { out[MultiByteToWideChar(CP_UTF8, 0, (const char *)s->ucSSID, (int)min(s->uSSIDLength, 32u), out, 40)] = 0; }

// The state of Wi-Fi and the networks around, the strongest first as Windows gives them. With `join`, connects to a
// network that Windows knows; with `scan`, asks the card to look around, which takes it some seconds.
static void wifi(Text *t, const wchar_t *join, bool scan) {
    HANDLE h = NULL;
    DWORD version;
    WLAN_INTERFACE_INFO_LIST *cards = NULL;
    WLAN_AVAILABLE_NETWORK_LIST *nets = NULL;
    int state = radio(RadioKind_WiFi, false);
    wchar_t now[40] = L"", name[40];
    if (state && USE("wlanapi.dll", WlanOpenHandle) && !USE("wlanapi.dll", WlanOpenHandle)(2, NULL, &version, &h) && !USE("wlanapi.dll", WlanEnumInterfaces)(h, NULL, &cards) && cards->dwNumberOfItems) {
        const GUID *card = &cards->InterfaceInfo[0].InterfaceGuid;
        if (join) {
            WLAN_CONNECTION_PARAMETERS p = { .wlanConnectionMode = wlan_connection_mode_profile, .strProfile = join, .dot11BssType = dot11_BSS_type_any };
            if (!USE("wlanapi.dll", WlanConnect)(h, card, &p, NULL)) for (int i = 0; i < 40; i++) {
                WLAN_CONNECTION_ATTRIBUTES *a = NULL;
                DWORD n;
                Sleep(150);
                bool on = !USE("wlanapi.dll", WlanQueryInterface)(h, card, wlan_intf_opcode_current_connection, NULL, &n, (void **)&a, NULL) && a->isState == wlan_interface_state_connected && !wcscmp(a->strProfileName, join);
                if (a) USE("wlanapi.dll", WlanFreeMemory)(a);
                if (on) break;
            }
        }
        if (scan) USE("wlanapi.dll", WlanScan)(h, card, NULL, NULL, NULL);
        if (state == 2 && !USE("wlanapi.dll", WlanGetAvailableNetworkList)(h, card, 0, NULL, &nets)) for (DWORD i = 0; i < nets->dwNumberOfItems; i++)
            if (nets->Network[i].dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED) name_of(&nets->Network[i].dot11Ssid, now);
    }
    add(t, L"w", '\t'); add_number(t, state, '\t'); add(t, now, '\n');
    for (DWORD i = 0; nets && i < nets->dwNumberOfItems; i++) {
        const WLAN_AVAILABLE_NETWORK *n = &nets->Network[i];
        bool again = false, known = false, on = false;
        const wchar_t *profile = L"";
        name_of(&n->dot11Ssid, name);
        // A network is listed once for each profile and once more without; the lines become one.
        for (DWORD k = 0; k < nets->dwNumberOfItems; k++) {
            const WLAN_AVAILABLE_NETWORK *o = &nets->Network[k];
            if (o->dot11Ssid.uSSIDLength != n->dot11Ssid.uSSIDLength || memcmp(o->dot11Ssid.ucSSID, n->dot11Ssid.ucSSID, min(n->dot11Ssid.uSSIDLength, 32u))) continue;
            if (k < i) again = true;
            if (o->dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE) { known = true; profile = o->strProfileName; }
            if (o->dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED) on = true;
        }
        if (again || !*name) continue;
        add(t, L"n", '\t'); add_number(t, (long)n->wlanSignalQuality, '\t'); add_number(t, n->bSecurityEnabled, '\t'); add_number(t, on, '\t'); add(t, name, '\t'); add(t, known ? profile : L"", '\n');
    }
    if (nets) USE("wlanapi.dll", WlanFreeMemory)(nets);
    if (cards) USE("wlanapi.dll", WlanFreeMemory)(cards);
    if (h) USE("wlanapi.dll", WlanCloseHandle)(h, NULL);
}

static void bluetooth(Text *t) {
    int state = radio(RadioKind_Bluetooth, false);
    add(t, L"b", '\t'); add_number(t, state, '\n');
    if (state != 2 || !USE("bluetoothapis.dll", BluetoothFindFirstDevice)) return;
    BLUETOOTH_DEVICE_SEARCH_PARAMS p = { .dwSize = sizeof p, .fReturnAuthenticated = TRUE, .fReturnRemembered = TRUE, .fReturnConnected = TRUE };
    BLUETOOTH_DEVICE_INFO d = { .dwSize = sizeof d };
    HBLUETOOTH_DEVICE_FIND f = USE("bluetoothapis.dll", BluetoothFindFirstDevice)(&p, &d);
    if (!f) return;
    do { add(t, L"d", '\t'); add_number(t, d.fConnected != 0, '\t'); add(t, d.szName, '\n'); } while (USE("bluetoothapis.dll", BluetoothFindNextDevice)(f, &d));
    USE("bluetoothapis.dll", BluetoothFindDeviceClose)(f);
}

// ---- Sound ----

// The libraries of the Windows SDK do not hold these numbers.
DEFINE_GUID(IID_IMMDeviceEnumerator, 0xA95664D2, 0x9614, 0x4F35, 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6);
DEFINE_GUID(IID_IAudioSessionManager2, 0x77AA99A0, 0x1BD6, 0x484F, 0x8B, 0xC7, 0x2C, 0x65, 0x4C, 0x9A, 0x9B, 0x6F);
DEFINE_GUID(IID_ISimpleAudioVolume, 0x87CE5498, 0x68D6, 0x44E5, 0x92, 0x15, 0x6D, 0xA4, 0x7E, 0xF8, 0x83, 0xD8);
DEFINE_GUID(IID_IAudioSessionControl2, 0xbfb7ff88, 0x7239, 0x4fc9, 0x8f, 0xa2, 0x07, 0xc9, 0x50, 0xbe, 0x9c, 0x6d);
DEFINE_GUID(CLSID_MMDeviceEnumerator, 0xBCDE0395, 0xE52F, 0x467C, 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E);
DEFINE_GUID(cls_policy, 0x870af99c, 0x171d, 0x4f9e, 0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9);
DEFINE_GUID(id_policy, 0xf8679f50, 0x850a, 0x41cf, 0x9c, 0x72, 0x43, 0x0f, 0x29, 0x02, 0x90, 0xc8);

// Windows has no documented call to choose the sound output. This is the one its own panel uses.
static void choose_output(const wchar_t *id) {
    struct Policy { void *(*table)[14]; } *p = NULL;
    if (FAILED(CoCreateInstance(&cls_policy, NULL, CLSCTX_ALL, &id_policy, (void **)&p))) return;
    HRESULT(STDMETHODCALLTYPE *set)(void *, const wchar_t *, ERole) = (*p->table)[13];
    for (int role = 0; role < 3; role++) set(p, id, (ERole)role);
    DROP(p);
}

// The name a program gives itself in its file, or else the name of the file.
void program_name(const wchar_t *path, wchar_t *out, int cap) {
    const wchar_t *file = wcsrchr(path, L'\\');
    swprintf(out, (size_t)cap, L"%ls", file ? file + 1 : path);
    wchar_t *dot = wcsrchr(out, L'.');
    if (dot) *dot = 0;
    DWORD zero, n = USE("version.dll", GetFileVersionInfoSizeW)(path, &zero);
    void *data = n ? malloc(n) : NULL;
    struct { WORD language, page; } *speak = NULL;
    wchar_t key[80], *name = NULL;
    UINT len = 0;
    if (data && USE("version.dll", GetFileVersionInfoW)(path, 0, n, data) && USE("version.dll", VerQueryValueW)(data, L"\\VarFileInfo\\Translation", (void **)&speak, &len) && len >= 4) {
        swprintf(key, 80, L"\\StringFileInfo\\%04x%04x\\FileDescription", speak->language, speak->page);
        if (USE("version.dll", VerQueryValueW)(data, key, (void **)&name, &len) && len > 1 && *name) swprintf(out, (size_t)cap, L"%ls", name);
    }
    free(data);
}

// With `t`, lists the outputs and the programs that have sound. Otherwise sets the volume of the program `pid`.
static void sound(Text *t, DWORD pid, int percent) {
    IMMDeviceEnumerator *e = NULL;
    IMMDevice *best = NULL;
    IMMDeviceCollection *all = NULL;
    IAudioSessionManager2 *m = NULL;
    IAudioSessionEnumerator *s = NULL;
    LPWSTR chosen = NULL;
    UINT n = 0;
    int count = 0;
    if (FAILED(CoCreateInstance(&CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, &IID_IMMDeviceEnumerator, (void **)&e))) return;
    if (SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(e, eRender, eMultimedia, &best))) IMMDevice_GetId(best, &chosen);
    if (t && SUCCEEDED(IMMDeviceEnumerator_EnumAudioEndpoints(e, eRender, DEVICE_STATE_ACTIVE, &all))) IMMDeviceCollection_GetCount(all, &n);
    for (UINT i = 0; i < n; i++) {
        IMMDevice *d = NULL;
        IPropertyStore *p = NULL;
        PROPVARIANT v;
        LPWSTR id = NULL;
        PropVariantInit(&v);
        if (SUCCEEDED(IMMDeviceCollection_Item(all, i, &d)) && SUCCEEDED(IMMDevice_GetId(d, &id)) && SUCCEEDED(IMMDevice_OpenPropertyStore(d, STGM_READ, &p)) && SUCCEEDED(IPropertyStore_GetValue(p, &PKEY_Device_FriendlyName, &v)) && v.vt == VT_LPWSTR) {
            add(t, L"o", '\t'); add_number(t, chosen && !wcscmp(id, chosen), '\t'); add(t, id, '\t'); add(t, v.pwszVal, '\n');
        }
        PropVariantClear(&v); CoTaskMemFree(id); DROP(p); DROP(d);
    }
    if (best && SUCCEEDED(IMMDevice_Activate(best, &IID_IAudioSessionManager2, CLSCTX_ALL, NULL, (void **)&m)) && SUCCEEDED(IAudioSessionManager2_GetSessionEnumerator(m, &s))) IAudioSessionEnumerator_GetCount(s, &count);
    DWORD seen[32];
    int seen_count = 0;
    for (int i = 0; i < count; i++) {
        IAudioSessionControl *c = NULL;
        IAudioSessionControl2 *c2 = NULL;
        ISimpleAudioVolume *v = NULL;
        AudioSessionState state = AudioSessionStateExpired;
        DWORD id = 0;
        if (SUCCEEDED(IAudioSessionEnumerator_GetSession(s, i, &c)) && SUCCEEDED(IAudioSessionControl_QueryInterface(c, &IID_IAudioSessionControl2, (void **)&c2)) && SUCCEEDED(IAudioSessionControl_QueryInterface(c, &IID_ISimpleAudioVolume, (void **)&v))
            && SUCCEEDED(IAudioSessionControl2_GetProcessId(c2, &id)) && id) {
            IAudioSessionControl2_GetState(c2, &state);
            if (!t) { if (id == pid) ISimpleAudioVolume_SetMasterVolume(v, (float)percent / 100, NULL); }
            else if (state != AudioSessionStateExpired) {
                bool again = false;
                for (int k = 0; k < seen_count; k++) again |= seen[k] == id;
                wchar_t path[600] = L"", name[200];
                DWORD len = 600;
                float level = 1;
                HANDLE h = again || seen_count == 32 ? NULL : OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
                if (h && QueryFullProcessImageNameW(h, 0, path, &len)) {
                    seen[seen_count++] = id;
                    ISimpleAudioVolume_GetMasterVolume(v, &level);
                    program_name(path, name, 200);
                    add(t, L"a", '\t'); add_number(t, (long)id, '\t'); add_number(t, (long)(level * 100 + 0.5f), '\t'); add(t, path, '\t'); add(t, name, '\n');
                }
                if (h) CloseHandle(h);
            }
        }
        DROP(v); DROP(c2); DROP(c);
    }
    CoTaskMemFree(chosen);
    DROP(s); DROP(m); DROP(all); DROP(best); DROP(e);
}

// ---- Brightness ----

typedef struct { int set, seen; } Bright;

static BOOL CALLBACK each_monitor(HMONITOR h, HDC dc, LPRECT r, LPARAM p) {
    (void)dc; (void)r;
    Bright *b = (Bright *)p;
    PHYSICAL_MONITOR m[4];
    DWORD n = 0, low, now, high;
    if (!USE("dxva2.dll", GetNumberOfPhysicalMonitorsFromHMONITOR)(h, &n) || !n || n > 4 || !USE("dxva2.dll", GetPhysicalMonitorsFromHMONITOR)(h, n, m)) return TRUE;
    for (DWORD i = 0; i < n; i++) if (USE("dxva2.dll", GetMonitorBrightness)(m[i].hPhysicalMonitor, &low, &now, &high) && high > low) {
        if (b->set >= 0) USE("dxva2.dll", SetMonitorBrightness)(m[i].hPhysicalMonitor, low + (high - low) * (DWORD)b->set / 100);
        else if (b->seen < 0) b->seen = (int)((now - low) * 100 / (high - low));
    }
    USE("dxva2.dll", DestroyPhysicalMonitors)(n, m);
    return TRUE;
}

// Sets the brightness of the laptop's own screen and of monitors that listen, or reads it with -1. Returns -1 when
// no screen can do it.
static int brightness(int set) {
    Bright b = { set, -1 };
    HANDLE h = CreateFileW(L"\\\\.\\LCD", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    DISPLAY_BRIGHTNESS d = { 0 };
    DWORD n;
    if (h != INVALID_HANDLE_VALUE) {
        if (DeviceIoControl(h, IOCTL_VIDEO_QUERY_DISPLAY_BRIGHTNESS, NULL, 0, &d, sizeof d, &n, NULL)) {
            SYSTEM_POWER_STATUS s = { 0 };
            GetSystemPowerStatus(&s);
            b.seen = s.ACLineStatus == 1 ? d.ucACBrightness : d.ucDCBrightness;
            if (set >= 0) {
                d.ucDisplayPolicy = DISPLAYPOLICY_BOTH; d.ucACBrightness = d.ucDCBrightness = (UCHAR)set;
                DeviceIoControl(h, IOCTL_VIDEO_SET_DISPLAY_BRIGHTNESS, &d, sizeof d, NULL, 0, &n, NULL);
            }
        }
        CloseHandle(h);
    }
    // The laptop's own screen never answers on this way, so only look for others when there are some.
    if (b.seen < 0 || GetSystemMetrics(SM_CMONITORS) > 1) EnumDisplayMonitors(NULL, NULL, each_monitor, (LPARAM)&b);
    return b.seen;
}

// ---- The thread ----

enum { LOOK, FLIP_WIFI, FLIP_BLUETOOTH, JOIN, SCAN, OUTPUT, LATER };

static DWORD WINAPI serve(void *unused) {
    (void)unused;
    RoInitialize(RO_INIT_MULTITHREADED);
    for (;;) {
        WaitForSingleObject(wake, INFINITE);
        LONG light = InterlockedExchange(&want_bright, -1);
        if (light >= 0) brightness((int)light);
        LONG64 app = InterlockedExchange64(&want_app, -1);
        if (app >= 0) sound(NULL, (DWORD)(app >> 16), (int)(app & 0xFFFF));
        for (;;) {
            uint32_t what;
            wchar_t arg[300];
            AcquireSRWLockExclusive(&lock);
            bool any = asked_count > 0;
            if (any) { what = asked[0].what; wcscpy(arg, asked[0].arg); asked_count--; memmove(asked, asked + 1, (size_t)asked_count * sizeof *asked); }
            ReleaseSRWLockExclusive(&lock);
            if (!any) break;
            if (what == LATER) {
                Sleep(120);
                AcquireSRWLockExclusive(&lock);
                free(news); news = NULL; news_size = 0;
                ReleaseSRWLockExclusive(&lock);
                PostMessageW(layer_window(), MSG_QUICK, 0, 0);
                continue;
            }
            if (what == FLIP_WIFI) radio(RadioKind_WiFi, true);
            if (what == FLIP_BLUETOOTH) radio(RadioKind_Bluetooth, true);
            if (what == OUTPUT) choose_output(arg);
            Text t = { 0 };
            // What is known soon comes first, because the radios can take a while.
            for (int part = 0; part < 2; part++) {
                if (!part) { sound(&t, 0, 0); add(&t, L"l", '\t'); add_number(&t, brightness(-1), '\n'); }
                else { wifi(&t, what == JOIN ? arg : NULL, what == SCAN); bluetooth(&t); }
                char *copy = malloc(t.n + 1);
                if (copy) {
                    memcpy(copy, t.s, t.n);
                    AcquireSRWLockExclusive(&lock);
                    free(news); news = copy; news_size = t.n;
                    ReleaseSRWLockExclusive(&lock);
                    PostMessageW(layer_window(), MSG_QUICK, 0, 0);
                }
            }
            free(t.s);
        }
    }
}

static void begin(void) {
    if (wake) return;
    wake = CreateEventW(NULL, FALSE, FALSE, NULL);
    HANDLE h = CreateThread(NULL, 0, serve, NULL, 0, NULL);
    if (h) CloseHandle(h);
}

// 0 looks at everything, 1 and 2 turn Wi-Fi and Bluetooth over, 3 joins the network with this profile, 4 looks for
// networks, 5 chooses the sound output with this id, 6 only sends empty
// news a moment later. News comes as an event.
void sb_quick_ask(uint32_t what, const uint8_t *arg, size_t n) {
    begin();
    AcquireSRWLockExclusive(&lock);
    if (asked_count < 8 && n < 290 && !(what == LOOK && asked_count)) {
        asked[asked_count].what = what;
        asked[asked_count].arg[n ? MultiByteToWideChar(CP_UTF8, 0, (const char *)arg, (int)n, asked[asked_count].arg, 299) : 0] = 0;
        asked_count++;
    }
    ReleaseSRWLockExclusive(&lock);
    SetEvent(wake);
}

// Lines: w state name | n signal secured connected name profile | b state | d connected name | o chosen id name |
// a process percent path name | l brightness. The state is 0 for none, 1 for off, 2 for on.
uint64_t sb_quick_news(uint8_t *out, size_t cap) {
    AcquireSRWLockExclusive(&lock);
    size_t n = news_size < cap ? news_size : cap;
    if (news && n) memcpy(out, news, n);
    free(news); news = NULL; news_size = 0;
    ReleaseSRWLockExclusive(&lock);
    return n;
}

void sb_bright_set(int32_t percent) { begin(); InterlockedExchange(&want_bright, max(0, min(100, percent))); SetEvent(wake); }
void sb_app_volume(uint32_t pid, int32_t percent) { begin(); InterlockedExchange64(&want_app, (LONG64)pid << 16 | max(0, min(100, percent))); SetEvent(wake); }

// ---- Power mode and theme ----

static const GUID modes[] = { { 0x961cc777, 0x2547, 0x4f9d, { 0x81, 0x74, 0x7d, 0x86, 0x18, 0x1b, 0x8a, 0x7a } }, { 0 }, { 0xded574b5, 0x45a0, 0x4f42, { 0x87, 0x37, 0x46, 0x34, 0x5c, 0x09, 0xc2, 0x38 } } };

// 0 saves power, 1 is balanced, 2 is for speed, 3 is something else.
uint32_t sb_power_mode(void) {
    DWORD(WINAPI *get)(GUID *) = (DWORD(WINAPI *)(GUID *))from(L"powrprof.dll", "PowerGetEffectiveOverlayScheme");
    GUID g;
    if (get && !get(&g)) for (uint32_t i = 0; i < 3; i++) if (IsEqualGUID(&g, &modes[i])) return i;
    return 3;
}
void sb_power_mode_set(uint32_t mode) {
    DWORD(WINAPI *set)(const GUID *) = (DWORD(WINAPI *)(const GUID *))from(L"powrprof.dll", "PowerSetActiveOverlayScheme");
    if (set && mode < 3) set(&modes[mode]);
}

static const wchar_t *themes = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
uint32_t sb_dark(void) {
    DWORD light = 1, n = sizeof light;
    RegGetValueW(HKEY_CURRENT_USER, themes, L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light, &n);
    return !light;
}
void sb_dark_set(uint32_t dark) {
    DWORD light = !dark;
    RegSetKeyValueW(HKEY_CURRENT_USER, themes, L"AppsUseLightTheme", REG_DWORD, &light, sizeof light);
    RegSetKeyValueW(HKEY_CURRENT_USER, themes, L"SystemUsesLightTheme", REG_DWORD, &light, sizeof light);
    SendNotifyMessageW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"ImmersiveColorSet");
}

// ---- The colour picker ----

enum { ZOOM = 11, CELL = 12 };
static struct { HDC shot, back; int x, y, w, h; POINT at; COLORREF c; int done, down; } pick;

static RECT loupe(void) {
    int s = layer_px(CELL) * ZOOM, l = pick.at.x + layer_px(18), t = pick.at.y + layer_px(18), h = s + layer_px(28);
    if (l + s > pick.w) l = pick.at.x - layer_px(18) - s;
    if (t + h > pick.h) t = pick.at.y - layer_px(18) - h;
    return (RECT){ l, t, l + s, t + h };
}

static LRESULT CALLBACK pick_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    // The click that opened the picker may still end here, so only a press made in the picker counts.
    if (m == WM_LBUTTONDOWN) pick.down = 1;
    if (m == WM_MOUSEMOVE || m == WM_LBUTTONDOWN) {
        RECT r = loupe();
        InvalidateRect(h, &r, FALSE);
        pick.at = (POINT){ (short)LOWORD(l), (short)HIWORD(l) };
        pick.c = GetPixel(pick.shot, pick.at.x, pick.at.y);
        r = loupe();
        InvalidateRect(h, &r, FALSE);
        return 0;
    }
    if (m == WM_LBUTTONUP) { if (pick.down) pick.done = 1; return 0; }
    if (m == WM_RBUTTONUP || (m == WM_KEYDOWN && w == VK_ESCAPE) || (m == WM_ACTIVATE && LOWORD(w) == WA_INACTIVE)) { if (!pick.done) pick.done = 2; return 0; }
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) {
        PAINTSTRUCT p;
        HDC dc = BeginPaint(h, &p);
        RECT r = loupe(), a = p.rcPaint;
        int s = r.right - r.left, one = s / ZOOM;
        BitBlt(pick.back, a.left, a.top, a.right - a.left, a.bottom - a.top, pick.shot, a.left, a.top, SRCCOPY);
        SetStretchBltMode(pick.back, COLORONCOLOR);
        StretchBlt(pick.back, r.left, r.top, s, s, pick.shot, pick.at.x - ZOOM / 2, pick.at.y - ZOOM / 2, ZOOM, ZOOM, SRCCOPY);
        RECT mid = { r.left + ZOOM / 2 * one, r.top + ZOOM / 2 * one, r.left + (ZOOM / 2 + 1) * one, r.top + (ZOOM / 2 + 1) * one }, foot = { r.left, r.top + s, r.right, r.bottom };
        FrameRect(pick.back, &mid, GetStockObject(WHITE_BRUSH));
        FillRect(pick.back, &foot, GetStockObject(BLACK_BRUSH));
        wchar_t u[16];
        swprintf(u, 16, L"#%02X%02X%02X", GetRValue(pick.c), GetGValue(pick.c), GetBValue(pick.c));
        HFONT f = CreateFontW(-layer_px(14), 0, 0, 0, 600, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        HGDIOBJ old = SelectObject(pick.back, f);
        SetTextColor(pick.back, 0xFFFFFF); SetBkMode(pick.back, TRANSPARENT);
        DrawTextW(pick.back, u, -1, &foot, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(pick.back, old); DeleteObject(f);
        FrameRect(pick.back, &r, GetStockObject(GRAY_BRUSH));
        BitBlt(dc, a.left, a.top, a.right - a.left, a.bottom - a.top, pick.back, a.left, a.top, SRCCOPY);
        EndPaint(h, &p);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// Shows a still picture of all screens and waits for a click on a colour. Returns it as 0xRRGGBB, or -1.
int32_t sb_pick_colour(void) {
    static ATOM made;
    if (!made) { WNDCLASSW c = { .lpfnWndProc = pick_proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"BloodySmoothPick", .hCursor = LoadCursorW(NULL, IDC_CROSS) }; made = RegisterClassW(&c); }
    memset(&pick, 0, sizeof pick);
    pick.x = GetSystemMetrics(SM_XVIRTUALSCREEN); pick.y = GetSystemMetrics(SM_YVIRTUALSCREEN); pick.w = GetSystemMetrics(SM_CXVIRTUALSCREEN); pick.h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    HDC screen = GetDC(NULL);
    HBITMAP a = CreateCompatibleBitmap(screen, pick.w, pick.h), b = CreateCompatibleBitmap(screen, pick.w, pick.h);
    pick.shot = CreateCompatibleDC(screen); pick.back = CreateCompatibleDC(screen);
    HGDIOBJ a0 = SelectObject(pick.shot, a), b0 = SelectObject(pick.back, b);
    BitBlt(pick.shot, 0, 0, pick.w, pick.h, screen, pick.x, pick.y, SRCCOPY);
    ReleaseDC(NULL, screen);
    GetCursorPos(&pick.at);
    pick.at.x -= pick.x; pick.at.y -= pick.y;
    pick.c = GetPixel(pick.shot, pick.at.x, pick.at.y);
    HWND h = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"BloodySmoothPick", L"", WS_POPUP, pick.x, pick.y, pick.w, pick.h, NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (h) {
        MSG m;
        ShowWindow(h, SW_SHOW);
        SetForegroundWindow(h);
        while (!pick.done) {
            int got = GetMessageW(&m, NULL, 0, 0);
            if (got <= 0) { if (!got) PostQuitMessage((int)m.wParam); break; }
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        DestroyWindow(h);
    }
    SelectObject(pick.shot, a0); SelectObject(pick.back, b0);
    DeleteDC(pick.shot); DeleteDC(pick.back); DeleteObject(a); DeleteObject(b);
    return pick.done == 1 ? (int32_t)(GetRValue(pick.c) << 16 | GetGValue(pick.c) << 8 | GetBValue(pick.c)) : -1;
}
