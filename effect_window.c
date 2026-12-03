/* Localized effects use thin/small layered windows instead of a full-screen
   DIB. Crosshair = two 3px strips, highlighter = one small window. */
#include "main.h"
#include "effect_window.h"
#include "blend.h"
#include "palette.h"
#include "clickfx.h"
#include "color_picker.h"
#include "cursor_zoom.h"
#include "keyviz.h"
#include "spotlight.h"
#include "util.h"

#define EW_CLASS      L"CursorSetEffect"
#define EW_EX_STYLE   (WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST)
#define HL_R          36
#define FX_SIZE       152
#define NEAR_W        360
#define NEAR_H        260
#define KEY_W         300
#define KEY_H         80

typedef struct
{
    HWND hwnd;
    HDC hdc;
    HBITMAP dib;
    HGDIOBJ oldBmp;
    BYTE *bits;
    int w, h;
    BOOL used;
} EffectWin;

static EffectWin s_hLine, s_vLine, s_highlight;
static EffectWin s_clickFx[MAX_CLICK_FX];
static EffectWin s_near, s_key;
static BOOL s_spotVisible = FALSE;
static int s_spotLastX = 0, s_spotLastY = 0;
static DWORD s_spotLastTick = 0;
static BOOL s_classRegistered = FALSE;

static LRESULT CALLBACK EffectWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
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

void EffectWindows_Init(void)
{
    WNDCLASSW wc;
    if (s_classRegistered)
        return;
    ZeroStruct(&wc, sizeof(wc));
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = EffectWndProc;
    wc.hInstance = g_app.hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = EW_CLASS;
    if (RegisterClassW(&wc))
        s_classRegistered = TRUE;
}

static void DestroyOne(EffectWin *win)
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

static BOOL EnsureWindow(EffectWin *win, int w, int h)
{
    BITMAPINFO bi;
    if (win->used && win->w == w && win->h == h)
        return TRUE;
    DestroyOne(win);

    win->hwnd = CreateWindowExW(EW_EX_STYLE, EW_CLASS, L"", WS_POPUP,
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
    bi.bmiHeader.biHeight = -h;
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

static void Present(EffectWin *win, int x, int y)
{
    POINT ptSrc;
    SIZE size;
    BLENDFUNCTION bf;

    SetWindowPos(win->hwnd, HWND_TOPMOST, x, y, win->w, win->h,
                 SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
    ZeroStruct(&bf, sizeof(bf));
    bf.BlendOp = AC_SRC_OVER;
    bf.SourceConstantAlpha = 255;
    bf.AlphaFormat = AC_SRC_ALPHA;
    ptSrc.x = 0;
    ptSrc.y = 0;
    size.cx = win->w;
    size.cy = win->h;
    UpdateLayeredWindow(win->hwnd, NULL, NULL, &size, win->hdc, &ptSrc,
                        0, &bf, ULW_ALPHA);
}

static void UpdateCrosshair(void)
{
    int cx, cy, i, x, y, cr, cg, cb, gap, lead;
    COLORREF color;

    if (!g_app.cfg.crosshair)
    {
        if (s_hLine.used) DestroyOne(&s_hLine);
        if (s_vLine.used) DestroyOne(&s_vLine);
        return;
    }
    color = g_palette[g_app.cfg.crosshairColor];
    cr = (int)GetRValue(color);
    cg = (int)GetGValue(color);
    cb = (int)GetBValue(color);
    cx = g_app.cursorX - g_app.screenX;
    cy = g_app.cursorY - g_app.screenY;
    gap = EffectScale(16);
    lead = EffectScale(3);

    if (EnsureWindow(&s_hLine, g_app.screenW, 3))
    {
        Render_SetTarget(s_hLine.bits, s_hLine.w, s_hLine.h);
        Render_Clear();
        for (x = 0; x < g_app.screenW; x++)
        {
            int dx = x - cx;
            if (dx < 0) dx = -dx;
            if (dx < gap) continue;
            BlendPixel(x, 1, cr, cg, cb, 150);
            BlendPixel(x, 2, cr, cg, cb, 60);
        }
        for (i = -gap + lead; i <= gap - lead - 1; i++)
            BlendPixel(cx + i, 1, cr, cg, cb, 180);
        Present(&s_hLine, g_app.screenX, g_app.cursorY - 1);
    }

    if (EnsureWindow(&s_vLine, 3, g_app.screenH))
    {
        Render_SetTarget(s_vLine.bits, s_vLine.w, s_vLine.h);
        Render_Clear();
        for (y = 0; y < g_app.screenH; y++)
        {
            int dy = y - cy;
            if (dy < 0) dy = -dy;
            if (dy < gap) continue;
            BlendPixel(1, y, cr, cg, cb, 150);
            BlendPixel(2, y, cr, cg, cb, 60);
        }
        for (i = -gap + lead; i <= gap - lead - 1; i++)
            BlendPixel(1, cy + i, cr, cg, cb, 180);
        Present(&s_vLine, g_app.cursorX - 1, g_app.screenY);
    }
}

static void UpdateHighlighter(void)
{
    int dx, dy, r, size, rr, cr, cg, cb;
    COLORREF color;

    if (!g_app.cfg.highlighter)
    {
        if (s_highlight.used) DestroyOne(&s_highlight);
        return;
    }
    r = EffectScale(HL_R);
    size = r * 2 + 5;
    rr = r * r;
    if (!EnsureWindow(&s_highlight, size, size))
        return;
    color = g_palette[g_app.cfg.highlighterColor];
    cr = (int)GetRValue(color);
    cg = (int)GetGValue(color);
    cb = (int)GetBValue(color);
    Render_SetTarget(s_highlight.bits, s_highlight.w, s_highlight.h);
    Render_Clear();
    for (dy = -r; dy <= r; dy++)
    {
        for (dx = -r; dx <= r; dx++)
        {
            int d2 = dx * dx + dy * dy;
            int a;
            if (d2 > rr)
                continue;
            a = 70 - (70 * d2) / rr;
            BlendPixel(r + 2 + dx, r + 2 + dy, cr, cg, cb, a);
        }
    }
    Present(&s_highlight, g_app.cursorX - r - 2, g_app.cursorY - r - 2);
}

static void UpdateClickFx(void)
{
    int i;
    for (i = 0; i < MAX_CLICK_FX; i++)
    {
        ClickEffect *e = &g_app.clickFx[i];
        EffectWin *win = &s_clickFx[i];
        int half = FX_SIZE / 2;
        if (!e->alive)
        {
            if (win->used) DestroyOne(win);
            continue;
        }
        if (!EnsureWindow(win, FX_SIZE, FX_SIZE))
            continue;
        Render_SetTarget(win->bits, win->w, win->h);
        Render_SetOffset(0, 0);
        Render_Clear();
        Render_ClickEffectOne(i, half, half);
        Present(win, e->x - half, e->y - half);
    }
}

static void UpdateNearEffects(void)
{
    BOOL active = g_app.pickerActive || g_app.pickerUntil != 0 || g_app.zoomUntil != 0;
    int wx, wy;
    if (!active)
    {
        if (s_near.used) DestroyOne(&s_near);
        return;
    }
    if (!EnsureWindow(&s_near, NEAR_W, NEAR_H))
        return;
    wx = g_app.cursorX - 120;
    wy = g_app.cursorY - 120;
    Render_SetTarget(s_near.bits, s_near.w, s_near.h);
    /* Render helpers use virtual-screen-relative coordinates. */
    Render_SetOffset(wx - g_app.screenX, wy - g_app.screenY);
    Render_Clear();
    Picker_UpdatePreview();
    Render_ColorPicker();
    Render_CursorZoom();
    Render_SetOffset(0, 0);
    Present(&s_near, wx, wy);
}

static void UpdateKeyViz(void)
{
    int wx = 24, wy;
    if (!KeyViz_IsActive())
    {
        if (s_key.used) DestroyOne(&s_key);
        return;
    }
    if (!EnsureWindow(&s_key, KEY_W, KEY_H))
        return;
    wy = g_app.screenH - 132;
    Render_SetTarget(s_key.bits, s_key.w, s_key.h);
    Render_SetOffset(wx, wy);
    Render_Clear();
    Render_KeyViz();
    Render_SetOffset(0, 0);
    /* Render_KeyViz draws in virtual-screen coordinates, but SetWindowPos
       needs absolute screen coordinates (virtual origin may be negative). */
    Present(&s_key, wx + g_app.screenX, wy + g_app.screenY);
}

static void PresentOverlay(void)
{
    BLENDFUNCTION bf;
    POINT ptSrc;
    SIZE size;

    if (g_app.hwndOverlay == NULL || g_app.hdcMem == NULL)
        return;
    ZeroStruct(&bf, sizeof(bf));
    bf.BlendOp = AC_SRC_OVER;
    bf.SourceConstantAlpha = 255;
    bf.AlphaFormat = AC_SRC_ALPHA;
    ptSrc.x = 0;
    ptSrc.y = 0;
    size.cx = g_app.screenW;
    size.cy = g_app.screenH;
    UpdateLayeredWindow(g_app.hwndOverlay, NULL, NULL, &size, g_app.hdcMem,
                        &ptSrc, 0, &bf, ULW_ALPHA);
}

/* The spotlight uses one full-screen layered window. It is only redrawn when
   the cursor actually moves, and at most 30 times per second, so a stationary
   cursor costs nothing and there are no seams between multiple windows. */
static void UpdateSpotlight(void)
{
    BOOL on = g_app.cfg.spotlight ||
              (g_app.locateUntil != 0 && GetTickCount() < g_app.locateUntil);
    DWORD now = GetTickCount();

    if (!on)
    {
        if (s_spotVisible)
        {
            Render_SetTarget(g_app.bits, g_app.screenW, g_app.screenH);
            Render_SetOffset(0, 0);
            Render_Clear();
            PresentOverlay();
            s_spotVisible = FALSE;
        }
        return;
    }
    if (s_spotVisible && g_app.cursorX == s_spotLastX &&
        g_app.cursorY == s_spotLastY)
        return;
    if (s_spotVisible && now - s_spotLastTick < 30)
        return;

    s_spotLastTick = now;
    s_spotLastX = g_app.cursorX;
    s_spotLastY = g_app.cursorY;
    Render_SetTarget(g_app.bits, g_app.screenW, g_app.screenH);
    Render_SetOffset(0, 0);
    Render_Clear();
    Render_Spotlight();
    Render_SetOffset(0, 0);
    PresentOverlay();
    s_spotVisible = TRUE;
}

void EffectWindows_Update(void)
{
    if (!s_classRegistered || g_app.bits == NULL)
        return;
    UpdateCrosshair();
    UpdateHighlighter();
    UpdateClickFx();
    UpdateNearEffects();
    UpdateKeyViz();
    UpdateSpotlight();
}

void EffectWindows_Destroy(void)
{
    int i;
    if (s_hLine.used) DestroyOne(&s_hLine);
    if (s_vLine.used) DestroyOne(&s_vLine);
    if (s_highlight.used) DestroyOne(&s_highlight);
    for (i = 0; i < MAX_CLICK_FX; i++)
        if (s_clickFx[i].used) DestroyOne(&s_clickFx[i]);
    if (s_near.used) DestroyOne(&s_near);
    if (s_key.used) DestroyOne(&s_key);
    if (s_spotVisible && g_app.bits != NULL)
    {
        Render_SetTarget(g_app.bits, g_app.screenW, g_app.screenH);
        Render_SetOffset(0, 0);
        Render_Clear();
        PresentOverlay();
        s_spotVisible = FALSE;
    }
}
