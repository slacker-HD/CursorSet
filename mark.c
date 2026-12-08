/* Screen annotation strokes. Reuses the full-screen 32bpp DIB owned by
 * overlay.c and the shared BlendPixel rasterizer. Pure Win32, no CRT. */
#include "main.h"
#include "mark.h"
#include "autoclick_dialog.h"
#include "status.h"
#include "blend.h"
#include "palette.h"
#include "util.h"
#include "lang.h"

#define MARK_FADE_DELAY 6000
#define MARK_FADE_TIME  2500

static Mark s_marks[MAX_MARKS];
static BOOL s_drawing = FALSE;
static int s_drawSlot = -1;
static BOOL s_dirty = FALSE;
static DWORD s_fadeTick = 0;

static int MarkAlpha(const Mark *m, DWORD now)
{
    int alpha = 230;
    if (m->fade)
    {
        DWORD age = now - m->born;
        if (age >= MARK_FADE_DELAY + MARK_FADE_TIME)
            return 0;
        if (age > MARK_FADE_DELAY)
            alpha = alpha * (int)(MARK_FADE_DELAY + MARK_FADE_TIME - age) / MARK_FADE_TIME;
    }
    return alpha;
}

static int FindMarkSlot(void)
{
    int i, oldest = 0;
    for (i = 0; i < MAX_MARKS; i++)
        if (!s_marks[i].alive)
            return i;
    for (i = 1; i < MAX_MARKS; i++)
        if (s_marks[i].born < s_marks[oldest].born)
            oldest = i;
    return oldest;
}

void Marks_Init(void)
{
    ZeroStruct(s_marks, sizeof(s_marks));
    s_drawing = FALSE;
    s_drawSlot = -1;
    s_dirty = FALSE;
    s_fadeTick = 0;
}

void Marks_Destroy(void)
{
    Marks_Init();
}

void Marks_Toggle(void)
{
    g_app.markMode = !g_app.markMode;
    if (g_app.markMode)
    {
        if (s_drawing)
        {
            s_drawing = FALSE;
            s_drawSlot = -1;
        }
        AutoClick_Stop();
        Status_HotkeyBalloon(UI(MARK_ON), g_app.cfg.markHotkeyMod,
                             g_app.cfg.markHotkeyVk, UI(HINT_MARK_OFF));
    }
    else
    {
        /* Leaving annotation mode clears the screen so fixed marks never
         * linger after the user thinks drawing has ended. */
        Marks_Clear();
        Status_HotkeyBalloon(UI(MARK_OFF), g_app.cfg.markHotkeyMod,
                             g_app.cfg.markHotkeyVk, UI(HINT_MARK_ON));
    }
    s_dirty = TRUE;
}

void Marks_Tick(void)
{
    DWORD now = GetTickCount();
    BOOL fading = FALSE;
    int i;
    for (i = 0; i < MAX_MARKS; i++)
    {
        if (!s_marks[i].alive)
            continue;
        if (s_marks[i].fade)
        {
            if (MarkAlpha(&s_marks[i], now) <= 0)
            {
                ZeroStruct(&s_marks[i], sizeof(Mark));
                s_dirty = TRUE;
                continue;
            }
            fading = TRUE;
        }
    }
    if (fading && now - s_fadeTick >= 80)
    {
        s_fadeTick = now;
        s_dirty = TRUE;
    }
}

BOOL Marks_Visible(void)
{
    DWORD now = GetTickCount();
    int i;
    for (i = 0; i < MAX_MARKS; i++)
        if (s_marks[i].alive && MarkAlpha(&s_marks[i], now) > 0)
            return TRUE;
    return FALSE;
}

BOOL Marks_IsDirty(void)
{
    /* Begin/Move/End already set s_dirty; no need to recomposite every tick
     * while the pointer is stationary inside a drag. */
    return s_dirty;
}

void Marks_Begin(int x, int y)
{
    Mark *m;
    int slot;

    if (!g_app.markMode || s_drawing)
        return;
    slot = FindMarkSlot();
    m = &s_marks[slot];
    ZeroStruct(m, sizeof(*m));
    m->alive = TRUE;
    m->kind = g_app.cfg.markTool;
    m->color = g_app.cfg.markColor;
    m->width = g_app.cfg.markWidth;
    m->fade = g_app.cfg.markFade;
    m->born = GetTickCount();
    m->x0 = m->x1 = x;
    m->y0 = m->y1 = y;
    if (m->kind == MARK_TOOL_LINE)
    {
        m->pts[0].x = x;
        m->pts[0].y = y;
        m->pointCount = 1;
    }
    s_drawSlot = slot;
    s_drawing = TRUE;
    s_dirty = TRUE;
}

void Marks_Move(int x, int y)
{
    Mark *m;
    int dx, dy, last;

    if (!s_drawing || s_drawSlot < 0)
        return;
    m = &s_marks[s_drawSlot];
    if (m->kind != MARK_TOOL_LINE)
    {
        m->x1 = x;
        m->y1 = y;
        s_dirty = TRUE;
        return;
    }
    if (m->pointCount <= 0)
        return;
    last = m->pointCount - 1;
    if (m->pts[last].x == x && m->pts[last].y == y)
        return;
    dx = IntAbs(x - m->pts[last].x);
    dy = IntAbs(y - m->pts[last].y);
    if (dx + dy < 2)
        return;
    if (m->pointCount < MAX_MARK_POINTS)
    {
        m->pts[m->pointCount].x = x;
        m->pts[m->pointCount].y = y;
        m->pointCount++;
    }
    else
    {
        m->pts[last].x = x;
        m->pts[last].y = y;
    }
    s_dirty = TRUE;
}

void Marks_End(int x, int y)
{
    Mark *m;

    if (!s_drawing || s_drawSlot < 0)
        return;
    m = &s_marks[s_drawSlot];
    m->x1 = x;
    m->y1 = y;
    if (m->kind == MARK_TOOL_LINE && m->pointCount > 0)
    {
        int last = m->pointCount - 1;
        if (m->pts[last].x != x || m->pts[last].y != y)
        {
            if (m->pointCount < MAX_MARK_POINTS)
            {
                m->pts[m->pointCount].x = x;
                m->pts[m->pointCount].y = y;
                m->pointCount++;
            }
            else
            {
                m->pts[last].x = x;
                m->pts[last].y = y;
            }
        }
    }
    s_drawing = FALSE;
    s_drawSlot = -1;
    s_dirty = TRUE;
}

BOOL Marks_IsDrawing(void)
{
    return s_drawing;
}

void Marks_Cancel(void)
{
    if (!s_drawing)
        return;
    if (s_drawSlot >= 0)
        ZeroStruct(&s_marks[s_drawSlot], sizeof(Mark));
    s_drawing = FALSE;
    s_drawSlot = -1;
    s_dirty = TRUE;
}

void Marks_Undo(void)
{
    int i;
    if (s_drawing)
    {
        Marks_Cancel();
        return;
    }
    for (i = MAX_MARKS - 1; i >= 0; i--)
    {
        if (!s_marks[i].alive)
            continue;
        ZeroStruct(&s_marks[i], sizeof(Mark));
        s_dirty = TRUE;
        return;
    }
}

void Marks_Clear(void)
{
    if (s_drawing)
    {
        s_drawing = FALSE;
        s_drawSlot = -1;
    }
    ZeroStruct(s_marks, sizeof(s_marks));
    s_dirty = TRUE;
}

static void DrawDisc(int cx, int cy, int radius, int r, int g, int b, int alpha)
{
    int dx, dy, dy2;
    int rr = radius * radius + radius;
    for (dy = -radius; dy <= radius; dy++)
    {
        dy2 = dy * dy;
        for (dx = -radius; dx <= radius; dx++)
            if (dx * dx + dy2 <= rr)
                BlendPixel(cx + dx, cy + dy, r, g, b, alpha);
    }
}

static void DrawLine(int x0, int y0, int x1, int y1,
                     int radius, int r, int g, int b, int alpha)
{
    int dx = IntAbs(x1 - x0);
    int dy = -IntAbs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy, e2;
    for (;;)
    {
        DrawDisc(x0, y0, radius, r, g, b, alpha);
        if (x0 == x1 && y0 == y1)
            break;
        e2 = 2 * err;
        if (e2 >= dy)
        {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx)
        {
            err += dx;
            y0 += sy;
        }
    }
}

static void DrawRect(const Mark *m, int radius,
                     int r, int g, int b, int alpha)
{
    DrawLine(m->x0, m->y0, m->x1, m->y0, radius, r, g, b, alpha);
    DrawLine(m->x1, m->y0, m->x1, m->y1, radius, r, g, b, alpha);
    DrawLine(m->x1, m->y1, m->x0, m->y1, radius, r, g, b, alpha);
    DrawLine(m->x0, m->y1, m->x0, m->y0, radius, r, g, b, alpha);
}

static void DrawArrow(const Mark *m, int radius,
                      int r, int g, int b, int alpha)
{
    int dx = m->x1 - m->x0;
    int dy = m->y1 - m->y0;
    int len = IntAbs(dx);
    int ady = IntAbs(dy);
    int ux, uy, px, py, bx, by, wx, wy, head, half;

    DrawLine(m->x0, m->y0, m->x1, m->y1, radius, r, g, b, alpha);
    if (ady > len)
        len = ady;
    if (len == 0)
        return;

    /* Integer unit vector along the shaft (x100) and its perpendicular.
     * The head is generated from both, so it stays aligned at any angle. */
    ux = dx * 100 / len;
    uy = dy * 100 / len;
    px = -uy;
    py = ux;
    head = EffectScale(14 + (m->width <= 0 ? 0 : (m->width == 1 ? 4 : 8)));
    half = EffectScale(7 + (m->width <= 0 ? 0 : (m->width == 1 ? 2 : 4)));
    bx = m->x1 - ux * head / 100;
    by = m->y1 - uy * head / 100;
    wx = px * half / 100;
    wy = py * half / 100;
    DrawLine(m->x1, m->y1, bx + wx, by + wy, radius, r, g, b, alpha);
    DrawLine(m->x1, m->y1, bx - wx, by - wy, radius, r, g, b, alpha);
}

void Marks_Render(void)
{
    DWORD now = GetTickCount();
    int i;
    for (i = 0; i < MAX_MARKS; i++)
    {
        const Mark *m = &s_marks[i];
        COLORREF color;
        int alpha, radius, r, g, b;
        if (!m->alive)
            continue;
        alpha = MarkAlpha(m, now);
        if (alpha <= 0)
            continue;
        color = g_palette[m->color];
        r = (int)GetRValue(color);
        g = (int)GetGValue(color);
        b = (int)GetBValue(color);
        radius = (m->width <= 0) ? 0 : EffectScale(m->width >= 2 ? 2 : 1);
        if (m->kind == MARK_TOOL_RECT)
            DrawRect(m, radius, r, g, b, alpha);
        else if (m->kind == MARK_TOOL_ARROW)
            DrawArrow(m, radius, r, g, b, alpha);
        else
        {
            int j;
            for (j = 1; j < m->pointCount; j++)
                DrawLine(m->pts[j - 1].x, m->pts[j - 1].y,
                         m->pts[j].x, m->pts[j].y,
                         radius, r, g, b, alpha);
        }
    }
    s_dirty = FALSE;
    s_fadeTick = now;
}

