/* One tiny layered window per particle - the original starcur.exe approach.
   XP only has to composite a few dozen 20x20 windows instead of a full screen. */
#include "main.h"
#include "particle_window.h"
#include "particle_render.h"
#include "blend.h"
#include "util.h"

#define PW_CLASS      L"CursorSetParticle"
#define PW_MARGIN     4
#define PW_EX_STYLE   (WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST)

typedef struct
{
    HWND hwnd;
    HDC hdc;
    HBITMAP dib;
    HGDIOBJ oldBmp;
    BYTE *bits;
    int w, h;
    BOOL used;
} ParticleWin;

static ParticleWin s_wins[MAX_PARTICLES];
static BOOL s_classRegistered = FALSE;

static LRESULT CALLBACK ParticleWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_NCHITTEST:
        return HTTRANSPARENT; /* let clicks pass through on XP too */
    case WM_ERASEBKGND:
        return 1; /* layered surface is redrawn wholly; avoid flash */
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void ParticleWindows_Init(void)
{
    WNDCLASSW wc;
    if (s_classRegistered)
        return;
    ZeroStruct(&wc, sizeof(wc));
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = ParticleWndProc;
    wc.hInstance = g_app.hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = PW_CLASS;
    if (RegisterClassW(&wc))
        s_classRegistered = TRUE;
}

static void DestroyOne(ParticleWin *win)
{
    if (win->hwnd != NULL)
    {
        DestroyWindow(win->hwnd);
        win->hwnd = NULL;
    }
    if (win->dib != NULL)
    {
        SelectObject(win->hdc, win->oldBmp);
        DeleteObject(win->dib);
        win->dib = NULL;
    }
    if (win->hdc != NULL)
    {
        DeleteDC(win->hdc);
        win->hdc = NULL;
    }
    win->bits = NULL;
    win->w = 0;
    win->h = 0;
    win->used = FALSE;
}

static BOOL EnsureWindow(ParticleWin *win, int w, int h)
{
    BITMAPINFO bi;

    if (win->used && win->w == w && win->h == h)
        return TRUE;
    DestroyOne(win);

    win->hwnd = CreateWindowExW(PW_EX_STYLE, PW_CLASS, L"", WS_POPUP,
                                0, 0, w, h, NULL, NULL, g_app.hInst, NULL);
    if (win->hwnd == NULL)
        return FALSE;
    win->hdc = CreateCompatibleDC(NULL);
    if (win->hdc == NULL)
    {
        DestroyOne(win);
        return FALSE;
    }

    ZeroStruct(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h; /* top-down DIB */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    win->dib = CreateDIBSection(win->hdc, &bi, DIB_RGB_COLORS,
                                (void **)&win->bits, NULL, 0);
    if (win->dib == NULL)
    {
        DestroyOne(win);
        return FALSE;
    }
    win->oldBmp = SelectObject(win->hdc, win->dib);
    win->w = w;
    win->h = h;
    win->used = TRUE;
    return TRUE;
}

void ParticleWindows_Update(void)
{
    int i;
    if (!s_classRegistered)
        return;

    for (i = 0; i < MAX_PARTICLES; i++)
    {
        Particle *p = &g_app.particles[i];
        ParticleWin *win = &s_wins[i];
        int r, w, h, x, y;
        POINT ptSrc;
        SIZE size;
        BLENDFUNCTION bf;
        Particle local;

        if (!p->alive)
        {
            if (win->used)
                DestroyOne(win);
            continue;
        }
        r = p->size + PW_MARGIN;
        w = r * 2 + 1;
        h = r * 2 + 1;
        if (!EnsureWindow(win, w, h))
            continue;

        x = p->x - r;
        y = p->y - r;
        SetWindowPos(win->hwnd, HWND_TOPMOST, x, y, w, h,
                     SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);

        Render_SetTarget(win->bits, w, h);
        Render_Clear();
        local = *p;
        local.x = g_app.screenX + r;
        local.y = g_app.screenY + r;
        Render_Particle(&local);

        ZeroStruct(&bf, sizeof(bf));
        bf.BlendOp = AC_SRC_OVER;
        bf.SourceConstantAlpha = 255;
        bf.AlphaFormat = AC_SRC_ALPHA;
        ptSrc.x = 0;
        ptSrc.y = 0;
        size.cx = w;
        size.cy = h;
        UpdateLayeredWindow(win->hwnd, NULL, NULL, &size, win->hdc, &ptSrc,
                            0, &bf, ULW_ALPHA);
    }
}

void ParticleWindows_Destroy(void)
{
    int i;
    for (i = 0; i < MAX_PARTICLES; i++)
    {
        if (s_wins[i].used)
            DestroyOne(&s_wins[i]);
    }
}
