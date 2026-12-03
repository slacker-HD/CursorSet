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

static const int *s_fxColorIds[FX_COUNT] = {
    &g_app.cfg.clickLeftColor, &g_app.cfg.clickRightColor,
    &g_app.cfg.clickMiddleColor, &g_app.cfg.wheelUpColor,
    &g_app.cfg.wheelDownColor, &g_app.cfg.dragColor,
    &g_app.cfg.doubleColor, &g_app.cfg.longColor};
static const int s_fxBaseR[FX_COUNT] = {8, 8, 8, 14, 14, 4, 12, 10};
static const int s_fxGrowR[FX_COUNT] = {36, 36, 36, 40, 40, 10, 60, 40};
static const int s_fxThick[FX_COUNT] = {3, 3, 3, 3, 3, 1, 4, 3};
static const int s_fxFillA[FX_COUNT] = {100, 100, 100, 130, 130, 60, 140, 120};

/* One effect into a small window, centred at (cx,cy) in target coordinates. */
void Render_ClickEffectOne(int index, int cx, int cy)
{
    ClickEffect *e = &g_app.clickFx[index];
    int r, a, fa, cr, cg, cb;
    COLORREF color;

    if (!e->alive || e->kind < 0 || e->kind >= FX_COUNT || e->life <= 0)
        return;
    r = s_fxBaseR[e->kind] + (s_fxGrowR[e->kind] * e->age) / e->life;
    a = 255 * (e->life - e->age) / e->life;
    fa = s_fxFillA[e->kind] * (e->life - e->age) / e->life;
    color = g_palette[s_fxColorIds[e->kind][0]];
    cr = (int)GetRValue(color);
    cg = (int)GetGValue(color);
    cb = (int)GetBValue(color);
    DrawFxRing(cx, cy, r, s_fxThick[e->kind], cr, cg, cb, a, fa);
    if (e->kind == FX_DOUBLE)
        DrawFxRing(cx, cy, r / 2 + 3, 2, cr, cg, cb, a, fa * 2);
    else if (e->kind == FX_LONG)
        DrawFxRing(cx, cy, r / 3 + 4, 2, cr, cg, cb, a, fa);
    else if (e->kind == FX_DRAG)
        BlendPixel(cx, cy, cr, cg, cb, a);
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
