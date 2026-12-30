// One process as NtQuerySystemInformation tells of it. All of them come with one call, without opening any.
#pragma once
#include <windows.h>

typedef struct {
    ULONG next, threads;
    LARGE_INTEGER private_set;
    ULONG faults, most_threads;
    ULONGLONG cycles;
    LARGE_INTEGER created, user, kernel;
    struct { USHORT bytes, room; wchar_t *text; } name;
    LONG priority;
    HANDLE pid, parent;
    ULONG handles, session;
    ULONG_PTR key;
    SIZE_T peak_virtual, virtual_size;
    ULONG page_faults;
    SIZE_T peak_set, set, q1, q2, q3, q4, pagefile, peak_pagefile, private_pages;
    LARGE_INTEGER reads, writes, others, read_bytes, written_bytes, other_bytes;
} Process;
typedef struct { HANDLE pid, tid; } Id;
typedef struct { LARGE_INTEGER kernel, user, created; ULONG waited; void *start; Id id; LONG priority, base; ULONG switches, state, reason; } Thread;

typedef LONG(WINAPI *Ask)(ULONG, void *, ULONG, ULONG *);
static inline Ask ask_all(void) { return (Ask)(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation"); }
