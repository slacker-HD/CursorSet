/* Localized effects use thin/small layered windows instead of a full-screen
   DIB. Crosshair = two 3px strips, highlighter = one small window. */
#include "main.h"
#include "effect_window.h"
#include "overlay.h"
#include "layer_window.h"
#include "blend.h"
#include "palette.h"
#include "clickfx.h"
#include "color_picker.h"
#include "cursor_zoom.h"
#include "cursor_hide.h"
#include "keyviz.h"
#include "spotlight.h"
#include "textlabel.h"
#include "mark.h"
#include "util.h"

#define HL_R          36
#define FX_SIZE       152
#define NEAR_W        360
#define NEAR_H        260
#define TRAIL_MAX     16
#define SPEED_SIZE    320
#define SPEED_MID     (SPEED_SIZE / 2)

typedef struct
{
    int x, y;
    DWORD tick;
} TrailPoint;

/* --- Layered windows -------------------------------------------------- */
static LayerWin s_hLine, s_vLine, s_highlight;
static LayerWin s_clickFx[MAX_CLICK_FX];
static LayerWin s_near;
static LayerWin s_trailWins[TRAIL_MAX];
static LayerWin s_speedWin;

/* --- Full-screen overlay state (spotlight + key viz) ------------------ */
static BOOL s_fullVisible = FALSE;
static BOOL s_spotWasOn = FALSE;
static int s_spotLastX = -1, s_spotLastY = -1;
static DWORD s_fullLastTick = 0;
static DWORD s_lastKeyStamp = 0;

/* --- Crosshair / highlighter caches ----------------------------------- */
static int s_crossX = -1, s_crossY = -1, s_crossW = -1, s_crossH = -1;
static int s_crossScreenX = -1, s_crossScreenY = -1;
static int s_crossGap = -1, s_crossLead = -1, s_crossThick = -1;
static COLORREF s_crossColor = (COLORREF)-1;
static int s_hlX = -1, s_hlY = -1, s_hlR = -1, s_hlPeakA = -1;
static COLORREF s_hlColor = (COLORREF)-1;

/* --- Text overlays: click timestamp + live coordinates --------------- */
static TextLabel s_timeMark;
static DWORD s_timeMarkUntil = 0;
static BOOL s_timeMarkPending = FALSE;
static int s_timeMarkX = 0, s_timeMarkY = 0;
static int s_timeMarkSeq = 0;   /* click counter, resets on program start */
static TextLabel s_coordLabel;

/* --- Cursor trail state ---------------------------------------------- */
static TrailPoint s_trail[TRAIL_MAX];
static int s_trailCount = 0;
static HCURSOR s_trailCursor = NULL;
static BYTE *s_trailBits = NULL;
static int s_trailW = 0, s_trailH = 0, s_trailHotX = 0, s_trailHotY = 0;
static int s_trailDpi = 0, s_trailSysDpi = 0;
static const int s_trailCounts[3] = {6, 10, 16};
/* Trail sampling must track the animation tick rate: on XP the tick is
 * slowed to ~50ms, so sampling at a fixed 40ms makes old points expire too
 * early and the trail looks much shorter. Derived once at startup. */
static int s_trailStepMs = 40;

/* --- Forward declarations -------------------------------------------- */
static void InitTrailStep(void);
static void PresentOverlay(void);
static void BeginFullscreenRender(void);
static void EndFullscreenRender(void);

void EffectWindows_Init(void)
{
    InitTrailStep();
    Layer_RegisterClass();
    TextLabel_Init(&s_timeMark);
    TextLabel_Init(&s_coordLabel);
}

static void InitTrailStep(void)
{
#pragma warning(suppress : 4996)
    DWORD ver = GetVersion();
    s_trailStepMs = ((ver & 0xff) < 6) ? 50 : 40;
}

static void DrawCrosshairLine(LayerWin *win, BOOL vertical,
                              int center, int total, int gap, int lead,
                              int thick, int cr, int cg, int cb)
{
    int i, d, t, mid = thick / 2;
    if (!Layer_Ensure(win, vertical ? thick : total,
                      vertical ? total : thick))
        return;
    Layer_Begin(win);
    for (i = 0; i < total; i++)
    {
        d = i - center;
        if (d < 0) d = -d;
        if (d < gap) continue;
        for (t = 0; t < thick; t++)
        {
            int a = (t == mid) ? 150 : 60;
            if (vertical)
                BlendPixel(t, i, cr, cg, cb, a);
            else
                BlendPixel(i, t, cr, cg, cb, a);
        }
    }
    for (i = -gap + lead; i <= gap - lead - 1; i++)
        for (t = 0; t < thick; t++)
        {
            if (vertical)
                BlendPixel(t, center + i, cr, cg, cb, 180);
            else
                BlendPixel(center + i, t, cr, cg, cb, 180);
        }
    Layer_Present(win,
            vertical ? g_app.cursorX - mid : g_app.screenX,
            vertical ? g_app.screenY : g_app.cursorY - mid);
}

static void UpdateCrosshair(void)
{
    int cx, cy, cr, cg, cb, gap, lead, thick;
    COLORREF color;

    if (!g_app.cfg.crosshair ||
        (g_app.cfg.crosshairOnPress && !g_app.mouseDown))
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
    thick = EffectScale(3);
    if (thick < 3)
        thick = 3;
    if (s_hLine.used && s_vLine.used &&
        s_crossX == g_app.cursorX && s_crossY == g_app.cursorY &&
        s_crossScreenX == g_app.screenX && s_crossScreenY == g_app.screenY &&
        s_crossW == g_app.screenW && s_crossH == g_app.screenH &&
        s_crossGap == gap && s_crossLead == lead &&
        s_crossThick == thick && s_crossColor == color)
        return;
    cr = (int)GetRValue(color);
    cg = (int)GetGValue(color);
    cb = (int)GetBValue(color);
    DrawCrosshairLine(&s_hLine, FALSE, cx, g_app.screenW, gap, lead,
                      thick, cr, cg, cb);
    DrawCrosshairLine(&s_vLine, TRUE, cy, g_app.screenH, gap, lead,
                      thick, cr, cg, cb);
    s_crossX = g_app.cursorX;
    s_crossY = g_app.cursorY;
    s_crossScreenX = g_app.screenX;
    s_crossScreenY = g_app.screenY;
    s_crossW = g_app.screenW;
    s_crossH = g_app.screenH;
    s_crossGap = gap;
    s_crossLead = lead;
    s_crossThick = thick;
    s_crossColor = color;
}

/* Radial-gradient disc used by the highlighter in both fixed and breathing modes.
 * The window is sized for maxR so breathing never recreates the layered window. */
static void DrawGlowDisc(LayerWin *win, int r, int maxR, COLORREF color,
                         int peakA, int cx, int cy)
{
    int dx, dy, rr, size;
    int cr = (int)GetRValue(color);
    int cg = (int)GetGValue(color);
    int cb = (int)GetBValue(color);
    if (r > maxR)
        maxR = r;
    rr = r * r;
    size = maxR * 2 + 5;
    if (!Layer_Ensure(win, size, size))
        return;
    Layer_Begin(win);
    for (dy = -r; dy <= r; dy++)
    {
        for (dx = -r; dx <= r; dx++)
        {
            int d2 = dx * dx + dy * dy;
            if (d2 <= rr)
                BlendPixel(maxR + 2 + dx, maxR + 2 + dy, cr, cg, cb,
                           peakA - (peakA * d2) / rr);
        }
    }
    Layer_Present(win, cx - maxR - 2, cy - maxR - 2);
}

static void UpdateHighlighter(void)
{
    int r, maxR, fx, fy, peakA;
    COLORREF color;
    if (!g_app.cfg.highlighter)
    {
        if (s_highlight.used) Layer_Destroy(&s_highlight);
        s_hlX = -1;
        s_hlPeakA = -1;
        return;
    }
    color = g_palette[g_app.cfg.highlighterColor];
    if (g_app.cfg.highlighterBreath)
    {
        /* Slow breath: radius and brightness ease in/out over ~2.4s. */
        int phase = (int)(GetTickCount() % 2400) / 50;
        if (phase > 24)
            phase = 48 - phase;
        r = EffectScale(40) + (EffectScale(12) * phase) / 24;
        maxR = EffectScale(40) + EffectScale(12);
        peakA = 110;
        fx = g_app.cursorX;
        fy = g_app.cursorY;
    }
    else
    {
        r = EffectScale(HL_R);
        maxR = r;
        peakA = 70;
        fx = EffectFocusX();
        fy = EffectFocusY();
    }
    if (s_highlight.used &&
        s_hlX == fx && s_hlY == fy &&
        s_hlR == r && s_hlPeakA == peakA && s_hlColor == color)
        return;
    DrawGlowDisc(&s_highlight, r, maxR, color, peakA, fx, fy);
    s_hlX = fx;
    s_hlY = fy;
    s_hlR = r;
    s_hlPeakA = peakA;
    s_hlColor = color;
}

static void UpdateClickFx(void)
{
    int i;
    for (i = 0; i < MAX_CLICK_FX; i++)
    {
        ClickEffect *e = &g_app.clickFx[i];
        LayerWin *win = &s_clickFx[i];
        int size = EffectScale(FX_SIZE + 8);
        int half = size / 2;
        if (!e->alive)
        {
            if (win->used) Layer_Destroy(win);
            continue;
        }
        if (!Layer_Ensure(win, size, size))
            continue;
        Layer_Begin(win);
        Render_ClickEffectOne(i, half, half);
        Layer_Present(win, e->x - half, e->y - half);
    }
}

static void UpdateNearEffects(void)
{
    BOOL active = g_app.pickerActive || g_app.pickerUntil != 0 || g_app.zoomUntil != 0;
    int wx, wy, off, w, h;
    if (!active)
    {
        if (s_near.used) Layer_Destroy(&s_near);
        return;
    }
    off = EffectScale(120);
    w = EffectScale(NEAR_W);
    h = EffectScale(NEAR_H);
    if (!Layer_Ensure(&s_near, w, h))
        return;
    wx = g_app.cursorX - off;
    wy = g_app.cursorY - off;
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
    if (g_app.gdiFallback)
    {
        InvalidateRect(g_app.hwndOverlay, NULL, FALSE);
        return;
    }
    if (!PresentLayered(g_app.hwndOverlay, g_app.hdcMem,
                        g_app.screenW, g_app.screenH))
        Overlay_UseGdiFallback();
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

static void Trail_ReleaseCache(void)
{
    if (s_trailBits != NULL)
    {
        HeapFree(GetProcessHeap(), 0, s_trailBits);
        s_trailBits = NULL;
    }
    s_trailCursor = NULL;
    s_trailW = 0;
    s_trailH = 0;
    s_trailHotX = 0;
    s_trailHotY = 0;
    s_trailDpi = 0;
    s_trailSysDpi = 0;
}

void EffectWindows_ResetTrail(void)
{
    int i;
    s_trailCount = 0;
    Trail_ReleaseCache();
    for (i = 0; i < TRAIL_MAX; i++)
        if (s_trailWins[i].used) Layer_Destroy(&s_trailWins[i]);
}

static void Trail_Poll(DWORD now)
{
    int maxCount, i;
    if (!g_app.cfg.cursorTrail)
    {
        EffectWindows_ResetTrail();
        return;
    }
    maxCount = s_trailCounts[g_app.cfg.cursorTrailLen];
    if (s_trailCount > maxCount)
        s_trailCount = maxCount;
    if (s_trailCount > 0)
    {
        TrailPoint *last = &s_trail[s_trailCount - 1];
        if (last->x == g_app.cursorX && last->y == g_app.cursorY)
            return;
        if (now - last->tick < (DWORD)s_trailStepMs)
            return;
    }
    if (s_trailCount == maxCount)
    {
        for (i = 1; i < maxCount; i++)
            s_trail[i - 1] = s_trail[i];
        s_trailCount = maxCount - 1;
    }
    s_trail[s_trailCount].x = g_app.cursorX;
    s_trail[s_trailCount].y = g_app.cursorY;
    s_trail[s_trailCount].tick = now;
    s_trailCount++;
}

static BOOL Trail_UpdateBits(void)
{
    HCURSOR hCursor = CursorHide_CurrentCursor();
    int dpi = EffectDpi();
    int sysDpi = EffectSystemDpi();
    if (hCursor == NULL)
        return FALSE;
    if (hCursor != s_trailCursor || s_trailBits == NULL ||
        dpi != s_trailDpi || sysDpi != s_trailSysDpi)
    {
        Trail_ReleaseCache();
        s_trailCursor = hCursor;
        s_trailDpi = dpi;
        s_trailSysDpi = sysDpi;
        s_trailBits = Render_CursorPixels(hCursor,
                                          &s_trailW, &s_trailH,
                                          &s_trailHotX, &s_trailHotY);
        if (s_trailBits == NULL)
            return FALSE;
    }
    return TRUE;
}

/* One small layered window per trail point instead of compositing the whole
 * screen. XP only has to blend a handful of cursor-sized windows. */
static void Trail_Render(DWORD now)
{
    int i, px, py, life, alpha;
    int w, h, hotX, hotY, dpi, sys, sx, sy;
    life = s_trailCounts[g_app.cfg.cursorTrailLen] * s_trailStepMs;

    for (i = 0; i < TRAIL_MAX; i++)
    {
        TrailPoint *pt = &s_trail[i];
        LayerWin *win = &s_trailWins[i];
        int age = i < s_trailCount ? (int)(now - pt->tick) : life;
        if (age < 0 || age >= life)
        {
            if (win->used) Layer_Destroy(win);
            continue;
        }
        if (!Trail_UpdateBits())
            return;
        /* The cursor bitmap is generated at the system DPI, not at the DPI of
         * the monitor the pointer is currently on. Scale by current/system
         * so it matches the real pointer on both high- and low-DPI screens. */
        dpi = EffectDpi();
        sys = EffectSystemDpi();
        w = EffectScaleSystemToMonitor(s_trailW);
        h = EffectScaleSystemToMonitor(s_trailH);
        hotX = EffectScaleSignedSystemToMonitor(s_trailHotX);
        hotY = EffectScaleSignedSystemToMonitor(s_trailHotY);
        if (w <= 0 || h <= 0)
            continue;
        if (!Layer_Ensure(win, w, h))
            continue;
        alpha = (110 * (life - age)) / life;
        Layer_Begin(win);
        for (py = 0; py < h; py++)
        {
            sy = (py * sys) / dpi;
            if (sy >= s_trailH)
                continue;
            for (px = 0; px < w; px++)
            {
                BYTE *s;
                int a;
                sx = (px * sys) / dpi;
                if (sx >= s_trailW)
                    continue;
                s = s_trailBits + (sy * s_trailW + sx) * 4;
                a = (s[3] * alpha) / 255;
                if (a > 0)
                    BlendPixel(px, py, s[2], s[1], s[0], a);
            }
        }
        Layer_Present(win, pt->x - hotX, pt->y - hotY);
    }
}

/* Speed streaks get their own small layered window centred on the pointer,
 * instead of forcing a full-screen composite on every fast mouse move. */
static void Render_SpeedLines(DWORD now)
{
    int vx = g_app.velX, vy = g_app.velY;
    int mag, len, i, k, stepX, stepY, size, mid, spread, step, th;
    DWORD age;
    if (!g_app.cfg.speedLines || g_app.velTick == 0)
    {
        if (s_speedWin.used) Layer_Destroy(&s_speedWin);
        return;
    }
    age = now - g_app.velTick;
    mag = vx * vx + vy * vy;
    if (age > 350 || mag < 25)
    {
        if (s_speedWin.used) Layer_Destroy(&s_speedWin);
        return;
    }
    size = EffectScale(SPEED_SIZE);
    mid = size / 2;
    spread = EffectScale(7);
    step = EffectScale(2);
    th = EffectScale(1);
    if (step < 1) step = 1;
    if (th < 1) th = 1;
    if (!Layer_Ensure(&s_speedWin, size, size))
        return;
    /* Normalise by the larger component; cheap and overflow-safe. */
    {
        int ax = vx < 0 ? -vx : vx;
        int ay = vy < 0 ? -vy : vy;
        int d = ax > ay ? ax : ay;
        if (d < 1) d = 1;
        stepX = (vx * 256) / d;
        stepY = (vy * 256) / d;
    }
    {
        static const int lenScale[3] = {60, 100, 150};
        COLORREF color = g_palette[g_app.cfg.speedColor];
        int cr = (int)GetRValue(color);
        int cg = (int)GetGValue(color);
        int cb = (int)GetBValue(color);
        int cap = EffectScale(lenScale[g_app.cfg.speedLen]);
        len = mag / 4;
        if (len > cap)
            len = cap;
        Layer_Begin(&s_speedWin);
        for (i = -1; i <= 1; i++)
        {
            int px = mid - i * spread, py = mid + i * spread;
            for (k = 0; k < len; k += step)
            {
                int a = (210 * (len - k) * (350 - (int)age)) / (len * 350);
                int sx = px - (stepX * k) / 256;
                int sy = py - (stepY * k) / 256;
                int q;
                /* Extend opposite to the motion direction, thickness scaled. */
                for (q = 0; q < th; q++)
                {
                    BlendPixel(sx + q, sy, cr, cg, cb, a);
                    BlendPixel(sx, sy + q, cr, cg, cb, a);
                }
            }
        }
        Layer_Present(&s_speedWin,
                      g_app.cursorX - mid, g_app.cursorY - mid);
    }
}

/* Called when the timestamp toggle is turned off: clear the visible label
 * and restart the sequence so the next session begins at #1. */
void EffectWindows_ResetTimeMark(void)
{
    s_timeMarkPending = FALSE;
    s_timeMarkUntil = 0;
    s_timeMarkSeq = 0;
    TextLabel_Hide(&s_timeMark);
}

/* Called from the particle thread. Only hand the click coordinates to the
 * UI thread: a layered window must be created and destroyed on one thread. */
void EffectWindows_TimeMark(int x, int y)
{
    if (!g_app.cfg.timeMark)
        return;
    s_timeMarkX = x;
    s_timeMarkY = y;
    s_timeMarkPending = TRUE;
}

static void ShowPendingTimeMark(DWORD now)
{
    SYSTEMTIME st;
    char buf[32];
    int n;

    s_timeMarkPending = FALSE;
    s_timeMarkSeq++;
    buf[0] = '#';
    n = IntToDec(buf + 1, s_timeMarkSeq) + 1;
    buf[n++] = ' ';
    GetLocalTime(&st);
    buf[n++] = (char)('0' + (st.wHour / 10) % 10);
    buf[n++] = (char)('0' + st.wHour % 10);
    buf[n++] = ':';
    buf[n++] = (char)('0' + (st.wMinute / 10) % 10);
    buf[n++] = (char)('0' + st.wMinute % 10);
    buf[n++] = ':';
    buf[n++] = (char)('0' + (st.wSecond / 10) % 10);
    buf[n++] = (char)('0' + st.wSecond % 10);
    buf[n++] = '.';
    buf[n++] = (char)('0' + (st.wMilliseconds / 100) % 10);
    buf[n] = 0;
    TextLabel_Show(&s_timeMark, buf,
                   s_timeMarkX + EffectScale(12),
                   s_timeMarkY + EffectScale(12));
    s_timeMarkUntil = now + 1400;
}

static void UpdateTextOverlays(void)
{
    DWORD now = GetTickCount();
    char buf[32];
    int x, y, n;

    if (s_timeMarkUntil != 0 && now >= s_timeMarkUntil)
    {
        TextLabel_Hide(&s_timeMark);
        s_timeMarkUntil = 0;
    }
    if (s_timeMarkPending)
        ShowPendingTimeMark(now);
    if (!g_app.cfg.coordDisplay)
    {
        TextLabel_Hide(&s_coordLabel);
        return;
    }
    x = g_app.cursorX;
    y = g_app.cursorY;
    buf[0] = '(';
    n = 1;
    /* Coordinates can be negative on multi-monitor setups. */
    if (x < 0) { buf[n++] = '-'; x = -x; }
    n += IntToDec(buf + n, x);
    buf[n++] = ',';
    buf[n++] = ' ';
    if (y < 0) { buf[n++] = '-'; y = -y; }
    n += IntToDec(buf + n, y);
    buf[n++] = ')';
    buf[n] = 0;
    TextLabel_Show(&s_coordLabel, buf,
                   g_app.cursorX + EffectScale(16),
                   g_app.cursorY + EffectScaleSigned(-30));
}

/* Spotlight, KeyViz and screen annotations share the one full-screen layered
 * window. They must be composed in a single pass, otherwise whichever draws
 * last wipes the others. Trail and speed lines use their own small windows. */
static void UpdateFullscreenEffects(void)
{
    /* Three spotlight triggers share one renderer: steady spotlight,
     * hold-Ctrl+Alt locate and the 3s double-Ctrl locate. */
    BOOL spotOn = g_app.cfg.spotlight ||
                  (g_app.cfg.trackMouse && g_app.trackMouseHeld) ||
                  (g_app.locateUntil != 0 && GetTickCount() < g_app.locateUntil);
    BOOL keyOn = KeyViz_IsActive();
    BOOL markOn = Marks_Visible();
    DWORD stamp = KeyViz_GetStamp();
    DWORD now = GetTickCount();
    BOOL dirty = FALSE;

    if (!spotOn && !keyOn && !markOn)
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
    if (Marks_IsDirty())
        dirty = TRUE;
    if (!dirty)
        return;
    if (s_fullVisible && now - s_fullLastTick < (DWORD)30)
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
    if (markOn)
    {
        /* Marks are stored in virtual-screen coordinates. */
        Render_SetOffset(g_app.screenX, g_app.screenY);
        Marks_Render();
        Render_SetOffset(0, 0);
    }
    EndFullscreenRender();
    s_lastKeyStamp = keyOn ? stamp : 0;
    s_fullVisible = TRUE;
}

void EffectWindows_Update(void)
{
    DWORD now;
    if (g_app.bits == NULL)
        return;
    now = GetTickCount();
    Trail_Poll(now);
    UpdateCrosshair();
    UpdateHighlighter();
    UpdateClickFx();
    UpdateNearEffects();
    UpdateFullscreenEffects();
    /* Trail and speed lines use their own small windows, not the full-screen
     * overlay, so they update independently of the composite above. */
    if (g_app.cfg.cursorTrail)
        Trail_Render(now);
    else
    {
        int i;
        for (i = 0; i < TRAIL_MAX; i++)
            if (s_trailWins[i].used) Layer_Destroy(&s_trailWins[i]);
    }
    Render_SpeedLines(now);
    UpdateTextOverlays();
}

void EffectWindows_Destroy(void)
{
    int i;
    if (s_hLine.used) Layer_Destroy(&s_hLine);
    if (s_vLine.used) Layer_Destroy(&s_vLine);
    if (s_highlight.used) Layer_Destroy(&s_highlight);
    for (i = 0; i < MAX_CLICK_FX; i++)
        if (s_clickFx[i].used) Layer_Destroy(&s_clickFx[i]);
    for (i = 0; i < TRAIL_MAX; i++)
        if (s_trailWins[i].used) Layer_Destroy(&s_trailWins[i]);
    if (s_speedWin.used) Layer_Destroy(&s_speedWin);
    TextLabel_Destroy(&s_timeMark);
    TextLabel_Destroy(&s_coordLabel);
    if (s_near.used) Layer_Destroy(&s_near);
    s_crossX = -1;
    s_hlX = -1;
    EffectWindows_ResetTrail();
    if (s_fullVisible && g_app.bits != NULL)
    {
        BeginFullscreenRender();
        EndFullscreenRender();
        s_fullVisible = FALSE;
    }
}
