/* Spotlight overlay, double-Ctrl locate and hold-Ctrl+Alt track mouse. */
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
    BOOL locating = (g_app.cfg.trackMouse && g_app.trackMouseHeld) ||
                    (g_app.locateUntil != 0 && GetTickCount() < g_app.locateUntil);

    if (!g_app.cfg.spotlight && !locating)
        return;
    /* Locate modes always point at the real pointer, even when lock-follow
     * pins the effect point; only the steady spotlight uses that lock point. */
    if (locating)
    {
        cx = g_app.cursorX - g_app.screenX;
        cy = g_app.cursorY - g_app.screenY;
    }
    else
    {
        cx = EffectFocusX() - g_app.screenX;
        cy = EffectFocusY() - g_app.screenY;
    }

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
