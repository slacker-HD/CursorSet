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
static EffectWin s_near;
static BOOL s_classRegistered = FALSE;
static BOOL s_fullVisible = FALSE;
static int s_spotLastX = -1, s_spotLastY = -1;
static DWORD s_fullLastTick = 0;
static DWORD s_lastKeyStamp = 0;
static BOOL s_spotWasOn = FALSE;
static void PresentOverlay(void);
static void BeginFullscreenRender(void);
static void EndFullscreenRender(void);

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
    SetWindowPos(win->hwnd, HWND_TOPMOST, x, y, win->w, win->h,
                 SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
    PresentLayered(win->hwnd, win->hdc, win->w, win->h);
}

static void DrawCrosshairLine(EffectWin *win, BOOL vertical,
                              int center, int total, int gap, int lead,
                              int cr, int cg, int cb)
{
    int i, d;
    if (!EnsureWindow(win, vertical ? 3 : total, vertical ? total : 3))
        return;
    Render_SetTarget(win->bits, win->w, win->h);
    Render_Clear();
    for (i = 0; i < total; i++)
    {
        d = i - center;
        if (d < 0) d = -d;
        if (d < gap) continue;
        if (vertical)
        {
            BlendPixel(1, i, cr, cg, cb, 150);
            BlendPixel(2, i, cr, cg, cb, 60);
        }
        else
        {
            BlendPixel(i, 1, cr, cg, cb, 150);
            BlendPixel(i, 2, cr, cg, cb, 60);
        }
    }
    for (i = -gap + lead; i <= gap - lead - 1; i++)
    {
        if (vertical)
            BlendPixel(1, center + i, cr, cg, cb, 180);
        else
            BlendPixel(center + i, 1, cr, cg, cb, 180);
    }
    Present(win,
            vertical ? g_app.cursorX - 1 : g_app.screenX,
            vertical ? g_app.screenY : g_app.cursorY - 1);
}

static void UpdateCrosshair(void)
{
    int cx, cy, cr, cg, cb, gap, lead;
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
    DrawCrosshairLine(&s_hLine, FALSE, cx, g_app.screenW, gap, lead, cr, cg, cb);
    DrawCrosshairLine(&s_vLine, TRUE, cy, g_app.screenH, gap, lead, cr, cg, cb);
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

static void PresentOverlay(void)
{
    if (g_app.hwndOverlay == NULL || g_app.hdcMem == NULL)
        return;
    PresentLayered(g_app.hwndOverlay, g_app.hdcMem,
                   g_app.screenW, g_app.screenH);
}

static void BeginFullscreenRender(void)
{
    Render_SetTarget(g_app.bits, g_app.screenW, g_app.screenH);
    Render_SetOffset(0, 0);
    Render_Clear();
}

static void EndFullscreenRender(void)
{
    Render_SetOffset(0, 0);
    PresentOverlay();
}

/* Spotlight and KeyViz share the one full-screen layered window. They must be
 * composed in a single pass, otherwise whichever draws last wipes the other. */
static void UpdateFullscreenEffects(void)
{
    BOOL spotOn = g_app.cfg.spotlight ||
                  (g_app.locateUntil != 0 && GetTickCount() < g_app.locateUntil);
    BOOL keyOn = KeyViz_IsActive();
    DWORD stamp = KeyViz_GetStamp();
    DWORD now = GetTickCount();
    BOOL dirty = FALSE;

    if (!spotOn && !keyOn)
    {
        if (s_fullVisible)
        {
            BeginFullscreenRender();
            EndFullscreenRender();
            s_fullVisible = FALSE;
            s_spotWasOn = FALSE;
            s_spotLastX = -1;
            s_spotLastY = -1;
        }
        s_lastKeyStamp = 0;
        return;
    }
    if (!s_fullVisible || spotOn != s_spotWasOn)
        dirty = TRUE;
    if (spotOn && (g_app.cursorX != s_spotLastX || g_app.cursorY != s_spotLastY))
        dirty = TRUE;
    if (keyOn && stamp != s_lastKeyStamp)
        dirty = TRUE;
    if (!keyOn && s_lastKeyStamp != 0)
        dirty = TRUE;
    if (!dirty)
        return;
    if (s_fullVisible && now - s_fullLastTick < 30)
        return;

    s_fullLastTick = now;
    s_spotWasOn = spotOn;
    if (spotOn)
    {
        s_spotLastX = g_app.cursorX;
        s_spotLastY = g_app.cursorY;
    }
    BeginFullscreenRender();
    if (spotOn)
        Render_Spotlight();
    if (keyOn)
        Render_KeyViz();
    EndFullscreenRender();
    s_lastKeyStamp = keyOn ? stamp : 0;
    s_fullVisible = TRUE;
}

void EffectWindows_Update(void)
{
    if (!s_classRegistered || g_app.bits == NULL)
        return;
    UpdateCrosshair();
    UpdateHighlighter();
    UpdateClickFx();
    UpdateNearEffects();
    UpdateFullscreenEffects();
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
    if (s_fullVisible && g_app.bits != NULL)
    {
        BeginFullscreenRender();
        EndFullscreenRender();
        s_fullVisible = FALSE;
    }
}
