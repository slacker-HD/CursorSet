/* Spotlight overlay and temporary Ctrl-locate spotlight. */
#include "main.h"
#include "spotlight.h"
#include "blend.h"
#include "util.h"

/* Darken the screen except for a soft circle around the cursor.
   The far area is a uniform dim fill (one DWORD pass); only the small box
   around the cursor needs per-pixel distance math. This keeps the cost the
   same on one monitor or six. */
void Render_Spotlight(void)
{
    int cx, cy, x0, y0, x1, y1, x, y, d2, a;
    int inner = EffectScale(110), outer = EffectScale(150);
    int inner2 = inner * inner, outer2 = outer * outer;

    if (!g_app.cfg.spotlight &&
        (g_app.locateUntil == 0 || GetTickCount() >= g_app.locateUntil))
        return;
    cx = EffectFocusX() - g_app.screenX;
    cy = EffectFocusY() - g_app.screenY;

    Render_Fill(0, 0, 0, 190);

    x0 = cx - outer; if (x0 < 0) x0 = 0;
    y0 = cy - outer; if (y0 < 0) y0 = 0;
    x1 = cx + outer; if (x1 >= g_app.screenW) x1 = g_app.screenW - 1;
    y1 = cy + outer; if (y1 >= g_app.screenH) y1 = g_app.screenH - 1;

    for (y = y0; y <= y1; y++)
    {
        int dy = y - cy;
        for (x = x0; x <= x1; x++)
        {
            int dx = x - cx;
            d2 = dx * dx + dy * dy;
            if (d2 <= inner2)
            {
                Render_PutRaw(x, y, 0, 0, 0, 0); /* punch the clear center */
                continue;
            }
            if (d2 >= outer2)
                continue;            /* already dimmed by the fill pass */
            a = 190 * (d2 - inner2) / (outer2 - inner2);
            Render_PutRaw(x, y, 0, 0, 0, a);
        }
    }
}
