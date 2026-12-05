#ifndef BLEND_H
#define BLEND_H
#include "main.h"
void Render_SetTarget(BYTE *bits, int w, int h);
void Render_SetOffset(int dx, int dy);
void Render_Clear(void);
void Render_Fill(int r, int g, int b, int a);
void Render_PutRaw(int x, int y, int r, int g, int b, int a);
void PutPixel(int x, int y, int r, int g, int b, int a);
void BlendPixel(int x, int y, int r, int g, int b, int a);
void PresentLayered(HWND hwnd, HDC hdc, int w, int h);
#endif
