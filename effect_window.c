/* Localized effects use thin/small layered windows instead of a full-screen
   DIB. Crosshair = two 3px strips, highlighter = one small window. */
#include "main.h"
#include "effect_window.h"
#include "layer_window.h"
#include "blend.h"
#include "palette.h"
#include "clickfx.h"
#include "color_picker.h"
#include "cursor_zoom.h"
#include "keyviz.h"
#include "spotlight.h"
#include "util.h"

#define HL_R          36
#define FX_SIZE       152
#define NEAR_W        360
#define NEAR_H        260

static LayerWin s_hLine, s_vLine, s_highlight;
static LayerWin s_clickFx[MAX_CLICK_FX];
static LayerWin s_near;
static BOOL s_fullVisible = FALSE;
static int s_spotLastX = -1, s_spotLastY = -1;
static DWORD s_fullLastTick = 0;
static DWORD s_lastKeyStamp = 0;
static BOOL s_spotWasOn = FALSE;
static int s_crossX = -1, s_crossY = -1, s_crossW = -1, s_crossH = -1;
static int s_crossScreenX = -1, s_crossScreenY = -1;
static int s_crossGap = -1, s_crossLead = -1;
static COLORREF s_crossColor = (COLORREF)-1;
static int s_hlX = -1, s_hlY = -1, s_hlR = -1;
static COLORREF s_hlColor = (COLORREF)-1;
static void PresentOverlay(void);
static void BeginFullscreenRender(void);
static void EndFullscreenRender(void);

void EffectWindows_Init(void)
{
    Layer_RegisterClass();
}

static void DrawCrosshairLine(LayerWin *win, BOOL vertical,
                              int center, int total, int gap, int lead,
                              int cr, int cg, int cb)
{
    int i, d;
    if (!Layer_Ensure(win, vertical ? 3 : total, vertical ? total : 3))
        return;
    Layer_Begin(win);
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
    Layer_Present(win,
            vertical ? g_app.cursorX - 1 : g_app.screenX,
            vertical ? g_app.screenY : g_app.cursorY - 1);
}

static void UpdateCrosshair(void)
{
    int cx, cy, cr, cg, cb, gap, lead;
    COLORREF color;

    if (!g_app.cfg.crosshair)
    {
        if (s_hLine.used) Layer_Destroy(&s_hLine);
        if (s_vLine.used) Layer_Destroy(&s_vLine);
        s_crossX = -1;
        return;
    }
    color = g_palette[g_app.cfg.crosshairColor];
    cx = g_app.cursorX - g_app.screenX;
    cy = g_app.cursorY - g_app.screenY;
    gap = EffectScale(16);
    lead = EffectScale(3);
    if (s_hLine.used && s_vLine.used &&
        s_crossX == g_app.cursorX && s_crossY == g_app.cursorY &&
        s_crossScreenX == g_app.screenX && s_crossScreenY == g_app.screenY &&
        s_crossW == g_app.screenW && s_crossH == g_app.screenH &&
        s_crossGap == gap && s_crossLead == lead && s_crossColor == color)
        return;
    cr = (int)GetRValue(color);
    cg = (int)GetGValue(color);
    cb = (int)GetBValue(color);
    DrawCrosshairLine(&s_hLine, FALSE, cx, g_app.screenW, gap, lead, cr, cg, cb);
    DrawCrosshairLine(&s_vLine, TRUE, cy, g_app.screenH, gap, lead, cr, cg, cb);
    s_crossX = g_app.cursorX;
    s_crossY = g_app.cursorY;
    s_crossScreenX = g_app.screenX;
    s_crossScreenY = g_app.screenY;
    s_crossW = g_app.screenW;
    s_crossH = g_app.screenH;
    s_crossGap = gap;
    s_crossLead = lead;
    s_crossColor = color;
}

static void UpdateHighlighter(void)
{
    int dx, dy, r, size, rr, cr, cg, cb;
    COLORREF color;

    if (!g_app.cfg.highlighter)
    {
        if (s_highlight.used) Layer_Destroy(&s_highlight);
        s_hlX = -1;
        return;
    }
    r = EffectScale(HL_R);
    color = g_palette[g_app.cfg.highlighterColor];
    if (s_highlight.used &&
        s_hlX == g_app.cursorX && s_hlY == g_app.cursorY &&
        s_hlR == r && s_hlColor == color)
        return;
    size = r * 2 + 5;
    rr = r * r;
    if (!Layer_Ensure(&s_highlight, size, size))
        return;
    cr = (int)GetRValue(color);
    cg = (int)GetGValue(color);
    cb = (int)GetBValue(color);
    Layer_Begin(&s_highlight);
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
    Layer_Present(&s_highlight, g_app.cursorX - r - 2, g_app.cursorY - r - 2);
    s_hlX = g_app.cursorX;
    s_hlY = g_app.cursorY;
    s_hlR = r;
    s_hlColor = color;
}

static void UpdateClickFx(void)
{
    int i;
    for (i = 0; i < MAX_CLICK_FX; i++)
    {
        ClickEffect *e = &g_app.clickFx[i];
        LayerWin *win = &s_clickFx[i];
        int half = FX_SIZE / 2;
        if (!e->alive)
        {
            if (win->used) Layer_Destroy(win);
            continue;
        }
        if (!Layer_Ensure(win, FX_SIZE, FX_SIZE))
            continue;
        Layer_Begin(win);
        Render_ClickEffectOne(i, half, half);
        Layer_Present(win, e->x - half, e->y - half);
    }
}

static void UpdateNearEffects(void)
{
    BOOL active = g_app.pickerActive || g_app.pickerUntil != 0 || g_app.zoomUntil != 0;
    int wx, wy;
    if (!active)
    {
        if (s_near.used) Layer_Destroy(&s_near);
        return;
    }
    if (!Layer_Ensure(&s_near, NEAR_W, NEAR_H))
        return;
    wx = g_app.cursorX - 120;
    wy = g_app.cursorY - 120;
    Layer_Begin(&s_near);
    /* Render helpers use virtual-screen-relative coordinates. */
    Render_SetOffset(wx - g_app.screenX, wy - g_app.screenY);
    Picker_UpdatePreview();
    Render_ColorPicker();
    Render_CursorZoom();
    Render_SetOffset(0, 0);
    Layer_Present(&s_near, wx, wy);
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
    if (g_app.bits == NULL)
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
    if (s_hLine.used) Layer_Destroy(&s_hLine);
    if (s_vLine.used) Layer_Destroy(&s_vLine);
    if (s_highlight.used) Layer_Destroy(&s_highlight);
    for (i = 0; i < MAX_CLICK_FX; i++)
        if (s_clickFx[i].used) Layer_Destroy(&s_clickFx[i]);
    if (s_near.used) Layer_Destroy(&s_near);
    s_crossX = -1;
    s_hlX = -1;
    if (s_fullVisible && g_app.bits != NULL)
    {
        BeginFullscreenRender();
        EndFullscreenRender();
        s_fullVisible = FALSE;
    }
}
