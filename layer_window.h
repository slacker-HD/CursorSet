#ifndef LAYER_WINDOW_H
#define LAYER_WINDOW_H
#include "main.h"

typedef struct
{
    HWND hwnd;
    HDC hdc;
    HBITMAP dib;
    HGDIOBJ oldBmp;
    BYTE *bits;
    int w, h;
    BOOL used;
    BOOL gdiFallback;
} LayerWin;

BOOL Layer_RegisterClass(void);
void Layer_Destroy(LayerWin *win);
BOOL Layer_Ensure(LayerWin *win, int w, int h);
void Layer_Begin(LayerWin *win);
void Layer_Present(LayerWin *win, int x, int y);

#endif
