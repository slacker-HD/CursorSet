/* Drag-to-measure screen ruler. Uses a bounded layered window for the line
 * and a separate small text label, so XP never has to composite full screen. */
#include "main.h"
#include "ruler.h"
#include "layer_window.h"
#include "textlabel.h"
#include "blend.h"
#include "palette.h"
#include "util.h"

static LayerWin s_line;
static TextLabel s_label;
static BOOL s_dragging = FALSE;
static int s_startX = 0, s_startY = 0;
static int s_endX = 0, s_endY = 0;

void Ruler_Init(void)
{
    ZeroStruct(&s_line, sizeof(s_line));
    TextLabel_Init(&s_label);
}

void Ruler_Destroy(void)
{
    Layer_Destroy(&s_line);
    TextLabel_Destroy(&s_label);
    s_dragging = FALSE;
}

void Ruler_Stop(void)
{
    Layer_Destroy(&s_line);
    TextLabel_Hide(&s_label);
    s_dragging = FALSE;
}

BOOL Ruler_IsDragging(void)
{
    return s_dragging;
}

static void FormatDistance(int dx, int dy, char *buf)
{
    int n = 0;
    if (dx != 0 && dy != 0)
    {
        buf[n++] = '(';
        n += IntToDec(buf + n, IntAbs(dx));
        buf[n++] = ',';
        buf[n++] = ' ';
        n += IntToDec(buf + n, IntAbs(dy));
        buf[n++] = ')';
    }
    else
    {
        int d = IntAbs(dx);
        if (d == 0)
            d = IntAbs(dy);
        n += IntToDec(buf + n, d);
        buf[n++] = 'p';
        buf[n++] = 'x';
    }
    buf[n] = 0;
}

static void PlotThick(int x, int y, int radius, int cr, int cg, int cb)
{
    int dx, dy;
    for (dy = -radius; dy <= radius; dy++)
        for (dx = -radius; dx <= radius; dx++)
            BlendPixel(x + dx, y + dy, cr, cg, cb, 255);
}

static void DrawRulerLine(int x0, int y0, int x1, int y1,
                          int offX, int offY, int radius, COLORREF color)
{
    int dx = IntAbs(x1 - x0);
    int dy = -IntAbs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy, e2;
    int cr = (int)GetRValue(color);
    int cg = (int)GetGValue(color);
    int cb = (int)GetBValue(color);

    for (;;)
    {
        PlotThick(x0 - offX, y0 - offY, radius, cr, cg, cb);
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

static void Ruler_Draw(void)
{
    int x0 = (s_startX < s_endX) ? s_startX : s_endX;
    int y0 = (s_startY < s_endY) ? s_startY : s_endY;
    int radius = EffectScale(1);
    int margin = radius + EffectScale(2);
    int ox = x0 - margin, oy = y0 - margin;
    int w = IntAbs(s_endX - s_startX) + margin * 2 + 1;
    int h = IntAbs(s_endY - s_startY) + margin * 2 + 1;
    char buf[40];
    COLORREF color = g_palette[g_app.cfg.highlighterColor];

    if (w < 5) w = 5;
    if (h < 5) h = 5;
    if (!Layer_Ensure(&s_line, w, h))
        return;
    Layer_Begin(&s_line);
    DrawRulerLine(s_startX, s_startY, s_endX, s_endY,
                  ox, oy, radius, color);
    Layer_Present(&s_line, ox, oy);
    FormatDistance(s_endX - s_startX, s_endY - s_startY, buf);
    TextLabel_Show(&s_label, buf,
                   s_endX + EffectScale(14), s_endY + EffectScale(14));
}

void Ruler_Tick(void)
{
    POINT pt;
    if (!s_dragging)
        return;
    /* Do not test GetAsyncKeyState here: the low-level hook swallows the
     * left-down event, so the system button state never turns on. */
    GetCursorPos(&pt);
    if (pt.x != s_endX || pt.y != s_endY)
    {
        s_endX = pt.x;
        s_endY = pt.y;
        Ruler_Draw();
    }
}

void Ruler_Start(int x, int y)
{
    if (!g_app.cfg.screenRuler)
        return;
    s_startX = s_endX = x;
    s_startY = s_endY = y;
    s_dragging = TRUE;
    Ruler_Draw();
}

void Ruler_End(void)
{
    s_dragging = FALSE;
}
