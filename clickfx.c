/* Click / wheel / drag / double / long effects. */
#include "main.h"
#include "clickfx.h"
#include "blend.h"
#include "palette.h"
#include "util.h"

static void DrawFxRing(int x, int y, int r, int th, int cr, int cg, int cb, int a, int fillA)
{
    int inner = (r - th) * (r - th);
    int outer = (r + th) * (r + th);
    int fr = r - th - 1;
    int frr = fr * fr;
    int dx, dy;
    if (inner < 0)
        inner = 0;

    for (dy = -r - th; dy <= r + th; dy++)
    {
        for (dx = -r - th; dx <= r + th; dx++)
        {
            int d2 = dx * dx + dy * dy;
            if (fr > 0 && d2 <= frr)
            {
                BlendPixel(x + dx, y + dy, cr, cg, cb, fillA);
                continue;
            }
            if (d2 >= inner && d2 <= outer)
                BlendPixel(x + dx, y + dy, cr, cg, cb, a);
        }
    }
}

static void DrawCueLetter(int x, int y, int index, int unit,
                          int cr, int cg, int cb, int a)
{
    static const BYTE bits[6][7] = {
        {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f},
        {0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11},
        {0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11},
        {0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f},
        {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},
        {0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e}};
    int row, col, dy, dx, border;
    if (unit < 3)
        unit = 3;
    for (row = 0; row < 7; row++)
        for (col = 0; col < 5; col++)
        {
            if ((bits[index][row] & (0x10 >> col)) == 0)
                continue;
            for (dy = 0; dy < unit; dy++)
                for (dx = 0; dx < unit; dx++)
                {
                    border = (dx == 0 || dx == unit - 1 ||
                              dy == 0 || dy == unit - 1);
                    if (border)
                        BlendPixel(x + col * unit + dx, y + row * unit + dy,
                                   255, 255, 255, a);
                    else
                        BlendPixel(x + col * unit + dx, y + row * unit + dy,
                                   cr, cg, cb, a);
                }
        }
}

static const int *s_fxColorIds[FX_COUNT] = {
    &g_app.cfg.clickLeftColor, &g_app.cfg.clickRightColor,
    &g_app.cfg.clickMiddleColor, &g_app.cfg.wheelUpColor,
    &g_app.cfg.wheelDownColor, &g_app.cfg.dragColor,
    &g_app.cfg.doubleColor, &g_app.cfg.longColor};
static const BYTE s_fxGlyphIds[FX_COUNT] = {0, 1, 2, 4, 5, 255, 3, 255};
static const int s_fxBaseR[FX_COUNT] = {8, 8, 8, 14, 14, 4, 12, 10};
static const int s_fxGrowR[FX_COUNT] = {36, 36, 36, 40, 40, 10, 60, 40};
static const int s_fxThick[FX_COUNT] = {3, 3, 3, 3, 3, 1, 4, 3};
static const int s_fxFillA[FX_COUNT] = {100, 100, 100, 130, 130, 60, 140, 120};

/* One effect into a small window, centred at (cx,cy) in target coordinates. */
void Render_ClickEffectOne(int index, int cx, int cy)
{
    ClickEffect *e = &g_app.clickFx[index];
    int r, th, a, fa, cr, cg, cb;
    COLORREF color;

    if (!e->alive || e->kind < 0 || e->kind >= FX_COUNT || e->life <= 0)
        return;
    a = 255 * (e->life - e->age) / e->life;
    color = g_palette[s_fxColorIds[e->kind][0]];
    cr = (int)GetRValue(color);
    cg = (int)GetGValue(color);
    cb = (int)GetBValue(color);
    r = EffectScale(s_fxBaseR[e->kind] +
                    (s_fxGrowR[e->kind] * e->age) / e->life);
    th = EffectScale(s_fxThick[e->kind]);
    if (th < 1)
        th = 1;
    fa = s_fxFillA[e->kind] * (e->life - e->age) / e->life;
    DrawFxRing(cx, cy, r, th, cr, cg, cb, a, fa);
    if (e->kind == FX_DOUBLE)
        DrawFxRing(cx, cy, r / 2 + EffectScale(3), th, cr, cg, cb, a, fa * 2);
    else if (e->kind == FX_LONG)
        DrawFxRing(cx, cy, r / 3 + EffectScale(4), th, cr, cg, cb, a, fa);
    else if (e->kind == FX_DRAG)
        BlendPixel(cx, cy, cr, cg, cb, a);
    if (g_app.cfg.clickText && s_fxGlyphIds[e->kind] != 255)
        DrawCueLetter(cx + EffectScale(50), cy + EffectScaleSigned(-58),
                      s_fxGlyphIds[e->kind], EffectScale(3), cr, cg, cb, a);
}

void ClickEffects_Reset(void)
{
    int i;
    for (i = 0; i < MAX_CLICK_FX; i++)
        ZeroStruct(&g_app.clickFx[i], sizeof(ClickEffect));
}

void ClickEffects_Add(int x, int y, int kind)
{
    static const int lives[FX_COUNT] = {450, 450, 450, 420, 420, 300, 750, 900};
    int i;
    for (i = 0; i < MAX_CLICK_FX; i++)
    {
        ClickEffect *e = &g_app.clickFx[i];
        if (e->alive)
            continue;
        ZeroStruct(e, sizeof(*e));
        e->x = x;
        e->y = y;
        e->kind = kind;
        e->life = (kind >= 0 && kind < FX_COUNT) ? lives[kind] : 450;
        e->alive = TRUE;
        return;
    }
}

void ClickEffects_Update(int dt)
{
    int i;
    for (i = 0; i < MAX_CLICK_FX; i++)
    {
        ClickEffect *e = &g_app.clickFx[i];
        if (!e->alive)
            continue;
        e->age += dt;
        if (e->age >= e->life)
            ZeroStruct(e, sizeof(*e));
    }
}
