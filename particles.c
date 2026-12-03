/* Particle pool and cursor-following worker thread. */
#include "main.h"
#include "particles.h"
#include "clickfx.h"
#include "util.h"

static unsigned int NextRand(void)
{
    g_app.seed ^= g_app.seed << 13;
    g_app.seed ^= g_app.seed >> 17;
    g_app.seed ^= g_app.seed << 5;
    return g_app.seed;
}

void Particles_Reset(void)
{
    int i;
    for (i = 0; i < MAX_PARTICLES; i++)
        ZeroStruct(&g_app.particles[i], sizeof(Particle));
}

static int ParticleLimit(void)
{
    int limit;
    switch (g_app.cfg.count)
    {
    case COUNT_HIGH:
        limit = 64;
        break;
    case COUNT_LOW:
        limit = 12;
        break;
    default:
        limit = 32;
        break;
    }
    if (g_app.cfg.maxStars > 0 && g_app.cfg.maxStars < limit)
        limit = g_app.cfg.maxStars;
    if (limit > MAX_PARTICLES)
        limit = MAX_PARTICLES;
    return limit;
}

static COLORREF PickColor(void)
{
    static const COLORREF palette[5] = {
        RGB(0, 255, 255), RGB(255, 32, 32), RGB(255, 224, 0), RGB(0, 224, 0), RGB(64, 96, 255)};
    unsigned int r;
    if (g_app.cfg.color != COL_MULTI)
        return palette[(int)g_app.cfg.color];
    r = NextRand() % 5;
    return palette[r];
}

static int PickShape(void)
{
    static const int shapes[6] = {
        SHAPE_BUBBLE, SHAPE_STAR, SHAPE_HEART,
        SHAPE_DIAMOND, SHAPE_SNOW, SHAPE_TRIANGLE};
    int picked[6], n = 0, i;
    int mask = g_app.cfg.shape & SHAPE_ALL;
    if (mask == 0)
        return SHAPE_BUBBLE;
    for (i = 0; i < 6; i++)
        if (mask & shapes[i])
            picked[n++] = shapes[i];
    return picked[NextRand() % (unsigned int)n];
}

static int PickSize(void)
{
    unsigned int r = NextRand();
    switch (g_app.cfg.size)
    {
    case SIZE_LARGE:
        return 6 + (int)(r % 4);
    case SIZE_SMALL:
        return 3 + (int)(r % 2);
    default:
        return 3 + (int)(r % 6);
    }
}

static void SpawnOne(int x, int y)
{
    int i, oldest = 0;
    Particle *p = NULL;

    for (i = 0; i < ParticleLimit(); i++)
    {
        if (!g_app.particles[i].alive)
        {
            p = &g_app.particles[i];
            break;
        }
        if (g_app.particles[i].age > g_app.particles[oldest].age)
            oldest = i;
    }
    if (p == NULL)
        p = &g_app.particles[oldest];

    ZeroStruct(p, sizeof(*p));
    p->x = x + (int)(NextRand() % 9) - 4 + g_app.cfg.posX;
    p->y = y + (int)(NextRand() % 9) - 4 + g_app.cfg.posY;
    p->vx = (int)(NextRand() % 5) - 2;
    p->vy = -1 - (int)(NextRand() % 2);
    p->age = 0;
    p->life = 500 + (int)(NextRand() % 500);
    p->size = PickSize();
    p->shape = PickShape();
    p->rgb = PickColor();
    p->alpha = 240;
    p->alive = TRUE;
}

DWORD WINAPI ParticleThread(LPVOID unused)
{
    POINT pt;
    int first = 1;
    int moveAccum = 0;
    DWORD lastIdleSpawnTick = 0;
    DWORD shakeStart = 0;
    int shakeReversals = 0, shakeDist = 0;
    int lastDirX = 0;
    BOOL idleAnchored = FALSE;
    int idleAnchorX = 0, idleAnchorY = 0;
    int prevBtn[3] = {0, 0, 0};
    DWORD downTick[3] = {0, 0, 0};
    BOOL longFired[3] = {FALSE, FALSE, FALSE};
    DWORD lastLeftPress = 0, lastDragTick = 0;

    (void)unused;
    g_app.seed = GetTickCount() | 1;
    g_app.lastMoveTick = GetTickCount();
    Particles_Reset();

    for (;;)
    {
        if (WaitForSingleObject(g_app.hStopEvent, 0) == WAIT_OBJECT_0)
            break;
        if (g_app.modalOpen)
        {
            /* Modal dialogs need the whole CPU; resume cleanly afterwards. */
            first = 1;
            Sleep(50);
            continue;
        }
        g_app.cursorIdle = (GetTickCount() - g_app.lastMoveTick) > 250;
        if (1) /* GetCursorPos works even while ShowCursor(FALSE) is active */
        {
            int x, y;
            GetCursorPos(&pt);
            x = pt.x;
            y = pt.y;
            int dx, dy, sdx, sdy, count, i;
            if (first)
            {
                g_app.lastX = x;
                g_app.lastY = y;
                first = 0;
            }
            sdx = x - g_app.lastX;
            sdy = y - g_app.lastY;
            dx = sdx;
            dy = sdy;
            if (dx < 0)
                dx = -dx;
            if (dy < 0)
                dy = -dy;
            /* VM mice often report 1-2px jitter; do not cancel locate on that. */
            if ((dx + dy) > 8 && g_app.locateUntil != 0)
                g_app.locateUntil = 0;
            g_app.cursorX = x;
            g_app.cursorY = y;
            g_app.lastX = x;
            g_app.lastY = y;

            {
                int down[3];
                DWORD now = GetTickCount();
                down[0] = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0;
                down[1] = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) ? 1 : 0;
                down[2] = (GetAsyncKeyState(VK_MBUTTON) & 0x8000) ? 1 : 0;
                if (g_app.cfg.clickFx && !g_app.autoRunning)
                {
                    int btn;
                    for (btn = 0; btn < 3; btn++)
                    {
                        if (down[btn] && !prevBtn[btn])
                        {
                            ClickEffects_Add(x, y, btn);
                            if (btn == 0)
                            {
                                if (now - lastLeftPress <= GetDoubleClickTime())
                                    ClickEffects_Add(x, y, FX_DOUBLE);
                                lastLeftPress = now;
                            }
                            downTick[btn] = now;
                            longFired[btn] = FALSE;
                        }
                        if (down[btn] && !longFired[btn] &&
                            now - downTick[btn] >= 600)
                        {
                            ClickEffects_Add(x, y, FX_LONG);
                            longFired[btn] = TRUE;
                        }
                        if (!down[btn] && prevBtn[btn])
                            downTick[btn] = 0;
                        prevBtn[btn] = down[btn];
                    }
                    if (down[0] && (dx + dy) > 0 &&
                        now - lastDragTick >= 45)
                    {
                        ClickEffects_Add(x, y, FX_DRAG);
                        lastDragTick = now;
                    }
                }
                else
                {
                    /* Auto-click injects synthetic button state; do not let it
                       feed the normal click-effect detector. */
                    prevBtn[0] = prevBtn[1] = prevBtn[2] = 0;
                }
            }
            if (g_app.cursorIdle && !idleAnchored)
            {
                idleAnchored = TRUE;
                idleAnchorX = x;
                idleAnchorY = y;
            }
            if (!g_app.cursorIdle)
                idleAnchored = FALSE;

            /* With idle fade disabled, small jitter around the resting point
             * must not wake the movement engine and emit stray particles. */
            {
                int awayX = x - idleAnchorX;
                int awayY = y - idleAnchorY;
                if (awayX < 0)
                    awayX = -awayX;
                if (awayY < 0)
                    awayY = -awayY;
                if (!g_app.cfg.idleFade && idleAnchored && awayX + awayY < 30)
                {
                    g_app.lastX = x;
                    g_app.lastY = y;
                    PostMessageW(g_app.hwndMain, WM_APP_TICK, 0, 0);
                    Sleep(16);
                    continue;
                }
            }

            if (dx + dy > (g_app.cfg.idleFade ? 4 : 12))
            {
                DWORD now = GetTickCount();
                int dirX = (sdx > 0) - (sdx < 0);

                g_app.lastMoveTick = now;
                g_app.cursorIdle = FALSE;
                idleAnchored = FALSE;

                /* macOS-like "shake pointer to locate": several quick
                 * direction reversals within 600ms trigger a zoom burst. */
                if (shakeStart == 0 || now - shakeStart > 500)
                {
                    shakeStart = now;
                    shakeReversals = 0;
                    shakeDist = 0;
                    lastDirX = 0;
                }
                /* Only sharp horizontal back-and-forth counts as a shake;
                 * ordinary fast movement in one direction must not trigger. */
                if (dirX != 0 && dx > 12)
                {
                    if (lastDirX != 0 && dirX != lastDirX)
                        shakeReversals++;
                    lastDirX = dirX;
                }
                shakeDist += dx + dy;
                if (g_app.cfg.shakeZoom && shakeReversals >= 3 && shakeDist >= 200)
                {
                    g_app.zoomStart = now;
                    g_app.zoomUntil = now + 1500;
                    shakeReversals = 0;
                    shakeDist = 0;
                    lastDirX = 0;
                }
            }
            if (g_app.cursorIdle)
            {
                /* Mouse idle: keep emitting bubbles at the cursor position,
                 * each one drifts and fades out. The tray item disables this. */
                DWORD now = GetTickCount();
                if (g_app.cfg.particleOn && g_app.cfg.idleFade &&
                    now - lastIdleSpawnTick >= 120)
                {
                    SpawnOne(x, y);
                    lastIdleSpawnTick = now;
                }
                moveAccum = 0;
                PostMessageW(g_app.hwndMain, WM_APP_TICK, 0, 0);
                Sleep(16);
                continue;
            }
            if (!g_app.cfg.particleOn)
            {
                moveAccum = 0;
                PostMessageW(g_app.hwndMain, WM_APP_TICK, 0, 0);
                Sleep(16);
                continue;
            }
            moveAccum += dx + dy;
            if (moveAccum < (g_app.cfg.idleFade ? 8 : 16))
            {
                PostMessageW(g_app.hwndMain, WM_APP_TICK, 0, 0);
                Sleep(16);
                continue;
            }
            moveAccum = 0;
            count = (g_app.cfg.count == COUNT_HIGH) ? 4 : (g_app.cfg.count == COUNT_LOW) ? 2
                                                                                         : 3;
            for (i = 0; i < count; i++)
                SpawnOne(x, y);
            g_app.lastMoveTick = GetTickCount();
            g_app.cursorIdle = FALSE;
        }
        PostMessageW(g_app.hwndMain, WM_APP_TICK, 0, 0);
        Sleep(16);
    }
    return 0;
}

void Particles_Update(int dt)
{
    int i;
    for (i = 0; i < MAX_PARTICLES; i++)
    {
        Particle *p = &g_app.particles[i];
        if (!p->alive)
            continue;
        p->age += dt;
        p->x += p->vx;
        p->y += p->vy;
        if (p->age >= p->life)
            ZeroStruct(p, sizeof(*p));
    }
    ClickEffects_Update(dt);
}
