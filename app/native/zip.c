// ZIP archives: `zip.blood` packs and unpacks. Here is the thread that it works on, and what it does with Windows meanwhile.
#include <windows.h>
#include <shellapi.h>
#include <objbase.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

HWND layer_job(void);
void layer_job_done(HWND h);
uint32_t files_put(wchar_t *paths, bool cut);
bool files_job_begin(void);
void files_job(int kind);
void files_far(uint64_t done, uint64_t all);
bool files_stopped(void);
void files_job_end(const wchar_t *made);
uint32_t sb_zip_work(uint32_t what, const uint8_t *paths, size_t n);

enum { TO_ZIP = 3, PACK = 5, UNPACK = 6 };      // the last two as `working` in folder_draw.blood counts them
typedef struct { HWND win; uint32_t what; size_t n; uint8_t paths[]; } Job;
static volatile LONG said;

// The job of this thread: how many bytes it has done and has to do, and what it made. Other threads have none.
static _Thread_local struct { bool on; uint64_t done, all; wchar_t *made; } job;

static wchar_t *widen(const uint8_t *s, size_t n) {
    wchar_t *u = calloc(n + 2, sizeof *u);
    if (u && n) MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, u, (int)n);
    return u;
}

void sb_zip_all(uint64_t n) { job.all = n; }
uint32_t sb_zip_more(uint64_t n) {
    if (!job.on) return 0;
    job.done += n;
    if (n) files_far(job.done, job.all);
    return files_stopped();
}
void sb_zip_made(const uint8_t *path, size_t n) { free(job.made); job.made = widen(path, n); }
void sb_zip_clip(const uint8_t *paths, size_t n) { files_put(widen(paths, n), false); }
void sb_zip_open(const uint8_t *path, size_t n) {
    wchar_t *p = widen(path, n);
    if (p) ShellExecuteW(NULL, L"open", p, NULL, NULL, SW_SHOWNORMAL);
    free(p);
}

static DWORD WINAPI work(void *arg) {
    Job *j = arg;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    files_job(j->what == TO_ZIP ? PACK : UNPACK);
    job.on = true;
    said = (LONG)sb_zip_work(j->what, j->paths, j->n);
    files_job_end(job.made);
    free(job.made);
    CoUninitialize();
    layer_job_done(j->win);
    free(j);
    return 0;
}

// Does something with files on a thread of its own, as `work` in zip.blood says it. Returns 0 while another operation goes on.
uint32_t sb_zip_do(uint32_t what, const uint8_t *paths, size_t n) {
    Job *j = calloc(1, sizeof *j + n);
    if (!j || !n || !files_job_begin()) { free(j); return 0; }
    j->win = layer_job(); j->what = what; j->n = n;
    memcpy(j->paths, paths, n);
    HANDLE t = CreateThread(NULL, 0, work, j, 0, NULL);
    if (!t) { layer_job_done(j->win); files_job_end(NULL); free(j); return 0; }
    CloseHandle(t);
    return 1;
}

// What went wrong in the last job, once: 0 for nothing.
uint32_t sb_zip_said(void) { return (uint32_t)InterlockedExchange(&said, 0); }
