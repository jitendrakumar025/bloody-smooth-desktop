// The pictures of a bar and the ways between them, see glide.c.
#pragma once
#include <windows.h>
#include <stdint.h>

enum { GLIDE_MOST = 16, GLIDE_GLASS = 24 };
// A shape with its number, how round it is, and how much of it there is, up to 1000. The same number in the next
// arrangement is the same thing. 100 more means that the pointer holds it, so it is at its place at once.
typedef struct { RECT r; int round, id, strong; } Shape;

void glide_use(int side);
void glide_open(HWND win);
void glide_close(void);
bool glide_place(POINT where, int w, int h, const Shape *s, int n, int ms, bool top);
HDC glide_dc(void);
int glide_width(void);
void glide_soil(const RECT *r);
RECT glide_take(void);
POINT glide_drift(void);
void glide_glass(bool on, RECT pane);
void glide_glass_again(void);
bool glide_painted(const RECT *part);
bool glide_step(void);
void glide_slide(int by);
