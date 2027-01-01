// Memory that stays where it is for as long as the program runs, which Blood has none of. For each thing that calls or threads
// share there is a lock, and the number by which `os.blood` finds what is kept.
#include <windows.h>
#include <stdint.h>

static struct { SRWLOCK lock; uint64_t kept; } cells[64];

uint64_t sb_cell_open(uint32_t i) { AcquireSRWLockExclusive(&cells[i & 63].lock); return cells[i & 63].kept; }
void sb_cell_close(uint32_t i, uint64_t kept) { cells[i & 63].kept = kept; ReleaseSRWLockExclusive(&cells[i & 63].lock); }
