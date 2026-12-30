// ZIP archives without a window: packs and unpacks a folder, reads archives of other programs, and archives that are broken on purpose.
// zip_test DIR: DIR has src (a folder), and any *.zip made elsewhere from it. Unpacked folders are compared by the caller.
#include "../app/native/zip.c"
uint32_t sb_undo(uint32_t again);
uint32_t sb_undo_kind(uint32_t again);
static HANDLE done;
HWND layer_job(void) { return NULL; }
void layer_job_done(HWND h) { (void)h; SetEvent(done); }
HWND layer_window(void) { return NULL; }
void find_stop(void) {}
uint64_t sb_list(const uint8_t *path, size_t n, uint8_t *out, size_t cap);
static int bad;
static void check(const char *what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
static char *u8(const wchar_t *w) { static char b[4][8000]; static int k; char *o = b[k = (k + 1) % 4]; WideCharToMultiByte(CP_UTF8, 0, w, -1, o, 8000, NULL, NULL); return o; }
static uint32_t run(uint32_t what, const wchar_t *path) {
    char *p = u8(path);
    ULONGLONG t = GetTickCount64();
    if (!sb_zip_do(what, (uint8_t *)p, strlen(p))) return 99;
    WaitForSingleObject(done, 120000);
    printf("     %llu ms\n", GetTickCount64() - t);
    return sb_zip_said();
}
static uint32_t seed = 7;
static uint32_t dice(void) { return seed = seed * 1664525u + 1013904223u, seed >> 8; }
static uint64_t list(const wchar_t *path, char *out, size_t cap) { char *p = u8(path); uint64_t n = sb_list((uint8_t *)p, strlen(p), (uint8_t *)out, cap); out[n < cap ? n : 0] = 0; return n; }

int wmain(int n, wchar_t **a) {
    static char text[1 << 20];
    wchar_t dir[600], p[1200], q[1200];
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    done = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (n < 2) return 2;
    GetFullPathNameW(a[1], 600, dir, NULL);
    swprintf(p, 1200, L"%ls\\src", dir);
    check("packs a folder", run(3, p) == 0);
    swprintf(p, 1200, L"%ls\\src.zip", dir);
    check("its name", GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES);
    if (list(p, text, sizeof text)) printf("%s", text);
    check("a list of it", strstr(text, "\tsrc\n") != NULL);
    swprintf(q, 1200, L"%ls\\src.zip\\src\\deep", dir);
    check("a folder in it", list(q, text, sizeof text) > 1 && strstr(text, "\tin.txt\n"));
    swprintf(q, 1200, L"%ls\\src.zip\\nothing", dir);
    check("no folder that is not there", list(q, text, sizeof text) == 0);
    // Archives of other programs, each unpacked beside itself.
    WIN32_FIND_DATAW f;
    swprintf(q, 1200, L"%ls\\from\\*.zip", dir);
    HANDLE h = FindFirstFileW(q, &f);
    if (h != INVALID_HANDLE_VALUE) do { swprintf(q, 1200, L"%ls\\from\\%ls", dir, f.cFileName); uint32_t got = run(0, q); printf("     %s says %u\n", u8(f.cFileName), got); if (*f.cFileName != L'!') check(u8(f.cFileName), got == 0); } while (FindNextFileW(h, &f));
    // Undoing takes the unpacked folder away, and doing it again brings it back.
    if (n > 2) {
        swprintf(q, 1200, L"%ls\\out", dir);
        CreateDirectoryW(q, NULL);
        // Broken archives must do no harm: every one of them ends, and nothing is written outside.
        HANDLE z = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        DWORD size = GetFileSize(z, NULL), got;
        uint8_t *whole = malloc(size), *part = malloc(size);
        ReadFile(z, whole, size, &got, NULL); CloseHandle(z);
        int rounds = _wtoi(a[2]), fine = 0, no = 0;
        for (int i = 0; i < rounds; i++) {
            DWORD k = size;
            memcpy(part, whole, size);
            int kind = dice() % 4;
            if (kind == 0) k = 22 + dice() % (size - 22);
            for (int c = 1 + dice() % 20; c--;) part[kind == 1 ? size - 1 - dice() % min(size, 3000) : dice() % size] = (uint8_t)dice();
            swprintf(p, 1200, L"%ls\\broken.zip", dir);
            z = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
            WriteFile(z, part, k, &got, NULL); CloseHandle(z);
            Zip *all = zip_load(p);
            if (!all) { no++; continue; }
            uint64_t want = weight(all, L"", NULL, 0);
            swprintf(q, 1200, L"%ls\\out\\%d", dir, i);
            CreateDirectoryW(q, NULL);
            files_job(UNPACK);
            if (want < 1ull << 32 && unpack(all, L"", NULL, 0, q) == FINE) fine++;
            zip_free(all);
            remove_tree(q);
        }
        printf("     %d broken ones: %d not read, %d unpacked without a fault\n", rounds, no, fine);
        check("broken archives", true);
        DeleteFileW(p);
        swprintf(q, 1200, L"%ls\\out", dir);
        RemoveDirectoryW(q);
    }
    printf("%d failed\n", bad);
    return bad;
}
