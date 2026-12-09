/* One tiny layered window per particle - the original starcur.exe approach.
   XP only has to composite a few dozen 20x20 windows instead of a full screen. */
#include "main.h"
#include "particle_window.h"
#include "particle_render.h"
#include "layer_window.h"
#include "blend.h"
#include "util.h"

#define PW_MARGIN 4

static LayerWin s_wins[MAX_PARTICLES];

void ParticleWindows_Init(void)
{
    Layer_RegisterClass();
}

void ParticleWindows_Update(void)
{
    int i;

    for (i = 0; i < MAX_PARTICLES; i++)
    {
        Particle *p = &g_app.particles[i];
        LayerWin *win = &s_wins[i];
        int r, w, h, x, y;
        Particle local;

        if (!p->alive)
        {
            if (win->used)
                Layer_Destroy(win);
            continue;
        }
        r = EffectScale(p->size) + EffectScale(PW_MARGIN);
        w = r * 2 + 1;
        h = r * 2 + 1;
        if (!Layer_Ensure(win, w, h))
            continue;

        x = p->x - r;
        y = p->y - r;
        Layer_Begin(win);
        local = *p;
        local.x = g_app.screenX + r;
        local.y = g_app.screenY + r;
        Render_Particle(&local);
        Layer_Present(win, x, y);
    }
}

void ParticleWindows_Destroy(void)
{
    int i;
    for (i = 0; i < MAX_PARTICLES; i++)
    {
        if (s_wins[i].used)
            Layer_Destroy(&s_wins[i]);
    }
}
