/* Shared raster helpers. */
#include "main.h"
#include "blend.h"
#include "util.h"

static BYTE *s_bits = NULL;
static int s_w = 0, s_h = 0;
static int s_offX = 0, s_offY = 0;

void Render_SetTarget(BYTE *bits, int w, int h)
{
    s_bits = bits;
    s_w = w;
    s_h = h;
    /* Every target owns a fresh coordinate space; never inherit an offset
       left behind by the color picker, key visualization or spotlight. */
    s_offX = 0;
    s_offY = 0;
}

void Render_SetOffset(int dx, int dy)
{
    s_offX = dx;
    s_offY = dy;
}

void Render_PutRaw(int x, int y, int r, int g, int b, int a)
{
    BYTE *dst;
    x -= s_offX;
    y -= s_offY;
    if (a < 0 || x < 0 || y < 0 || x >= s_w || y >= s_h)
        return;
    dst = s_bits + (y * s_w + x) * 4;
    dst[0] = (BYTE)b;
    dst[1] = (BYTE)g;
    dst[2] = (BYTE)r;
    dst[3] = (BYTE)a;
}

void Render_Clear(void)
{
    /* 32bpp top-down DIB: every pixel is one aligned DWORD. */
    volatile DWORD *p = (volatile DWORD *)s_bits;
    int n;
    if (p == NULL || s_w <= 0 || s_h <= 0)
        return;
    n = s_w * s_h;
    while (n-- > 0)
        *p++ = 0;
}

void Render_Fill(int r, int g, int b, int a)
{
    DWORD value;
    volatile DWORD *p = (volatile DWORD *)s_bits;
    int n;
    if (p == NULL || s_w <= 0 || s_h <= 0 || a <= 0)
        return;
    value = ((DWORD)a << 24) | ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
    n = s_w * s_h;
    while (n-- > 0)
        *p++ = value;
}

void PutPixel(int x, int y, int r, int g, int b, int a)
{
    BYTE *dst;
    x -= s_offX;
    y -= s_offY;
    if (a <= 0 || x < 0 || y < 0 || x >= s_w || y >= s_h)
        return;
    dst = s_bits + (y * s_w + x) * 4;
    if (a < dst[3])
        return; /* keep stronger existing pixel */
    dst[0] = (BYTE)((b * a) / 255);
    dst[1] = (BYTE)((g * a) / 255);
    dst[2] = (BYTE)((r * a) / 255);
    dst[3] = (BYTE)a;
}


void PresentLayered(HWND hwnd, HDC hdc, int w, int h)
{
    BLENDFUNCTION bf;
    POINT ptSrc;
    SIZE size;
    ZeroStruct(&bf, sizeof(bf));
    bf.BlendOp = AC_SRC_OVER;
    bf.SourceConstantAlpha = 255;
    bf.AlphaFormat = AC_SRC_ALPHA;
    ptSrc.x = 0;
    ptSrc.y = 0;
    size.cx = w;
    size.cy = h;
    UpdateLayeredWindow(hwnd, NULL, NULL, &size, hdc, &ptSrc, 0, &bf, ULW_ALPHA);
}

void BlendPixel(int x, int y, int r, int g, int b, int a)
{
    BYTE *dst;
    int inv;
    x -= s_offX;
    y -= s_offY;
    if (a <= 0 || x < 0 || y < 0 || x >= s_w || y >= s_h)
        return;
    dst = s_bits + (y * s_w + x) * 4;
    if (a >= 255)
    {
        dst[0] = (BYTE)b;
        dst[1] = (BYTE)g;
        dst[2] = (BYTE)r;
        dst[3] = 255;
        return;
    }
    inv = 255 - a;
    dst[0] = (BYTE)(((b * a) / 255) + (dst[0] * inv) / 255);
    dst[1] = (BYTE)(((g * a) / 255) + (dst[1] * inv) / 255);
    dst[2] = (BYTE)(((r * a) / 255) + (dst[2] * inv) / 255);
    dst[3] = (BYTE)(a + (dst[3] * inv) / 255);
}

