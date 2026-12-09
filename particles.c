/* Particle pool and cursor-following worker thread. */
#include "main.h"
#include "particles.h"
#include "clickfx.h"
#include "palette.h"
#include "effect_window.h"
#include "util.h"

/* Unit direction vectors x100, 16 steps around the circle (no CRT math). */
static const int s_unitDirs16[16][2] = {
    {100, 0}, {92, 38}, {71, 71}, {38, 92},
    {0, 100}, {-38, 92}, {-71, 71}, {-92, 38},
    {-100, 0}, {-92, -38}, {-71, -71}, {-38, -92},
    {0, -100}, {38, -92}, {71, -71}, {92, -38}};

/* XP has no DWM compositor: every layered-window update is software-blended
 * on the CPU. Throttle the whole animation loop to ~20fps there instead of
 * 60fps, which otherwise pins a core in VMware. Vista+ keeps 60fps. */
static int s_tickMs = 16;

static void InitTickRate(void)
{
    /* GetVersionEx is deprecated on modern SDKs but works on every Windows
     * version and is the only CRT-free way to tell XP from Vista+. */
#pragma warning(suppress : 4996)
    DWORD ver = GetVersion();
    if ((ver & 0xff) < 6)  /* major version in low byte */
        s_tickMs = 50;
}

unsigned int Particles_Rand(void)
{
    g_app.seed ^= g_app.seed << 13;
    g_app.seed ^= g_app.seed >> 17;
    g_app.seed ^= g_app.seed << 5;
    return g_app.seed;
}
#define NextRand Particles_Rand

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

/* Reuse a free pool slot, or recycle the oldest particle when full. */
static Particle *FindParticleSlot(int limit)
{
    int i, oldest = 0;
    for (i = 0; i < limit; i++)
    {
        if (!g_app.particles[i].alive)
            return &g_app.particles[i];
        if (g_app.particles[i].age > g_app.particles[oldest].age)
            oldest = i;
    }
    return &g_app.particles[oldest];
}

static void SpawnOne(int x, int y)
{
    Particle *p = FindParticleSlot(ParticleLimit());

    ZeroStruct(p, sizeof(*p));
    p->x = x + (int)(NextRand() % 9) - 4 + g_app.cfg.posX;
    p->y = y + (int)(NextRand() % 9) - 4 + g_app.cfg.posY;
    p->vx = EffectScaleSigned((int)(NextRand() % 5) - 2);
    p->vy = EffectScaleSigned(-1 - (int)(NextRand() % 2));
    p->age = 0;
    p->life = 500 + (int)(NextRand() % 500);
    p->size = PickSize();
    p->shape = PickShape();
    p->rgb = PickColor();
    p->alpha = 240;
    p->alive = TRUE;
}

/* Gravity mode: spawn on a ring around the pointer instead of at the pointer.
 * The update rule then pulls these particles inward (see Particles_Update).
 * Reuses the same pool, shapes, colors and per-particle windows. */
static void SpawnGravity(int x, int y)
{
    Particle *p = FindParticleSlot(ParticleLimit());
    int angle = (int)(NextRand() % 16);
    int radius = EffectScale(110 + (int)(NextRand() % 140));
    int px = x + s_unitDirs16[angle][0] * radius / 100;
    int py = y + s_unitDirs16[angle][1] * radius / 100;
    int scr = g_app.screenX, scrY = g_app.screenY;
    int sw = g_app.screenW, sh = g_app.screenH;

    if (px < scr + 4) px = scr + 4;
    if (py < scrY + 4) py = scrY + 4;
    if (px > scr + sw - 4) px = scr + sw - 4;
    if (py > scrY + sh - 4) py = scrY + sh - 4;

    ZeroStruct(p, sizeof(*p));
    p->x = px;
    p->y = py;
    p->vx = 0;
    p->vy = 0;
    p->age = 0;
    p->life = 2200 + (int)(NextRand() % 800);
    p->size = PickSize();
    p->shape = PickShape();
    p->rgb = PickColor();
    p->alpha = 220;
    p->mode = PMODE_GRAVITY;
    p->alive = TRUE;
}

/* Burst of radiating particles at a click point. Reuses the main particle pool
 * and its per-particle layered windows; the oldest particle is replaced when
 * the pool is full. */
void Fireworks_Burst(int x, int y)
{
    static const COLORREF colors[6] = {
        RGB(255, 64, 64), RGB(64, 200, 255), RGB(255, 224, 64),
        RGB(96, 255, 128), RGB(255, 128, 224), RGB(255, 255, 255)};
    int i, n = 18, base;
    unsigned int r;
    base = (int)(Particles_Rand() % 6);
    for (i = 0; i < n; i++)
    {
        int angle, speed;
        Particle *p = FindParticleSlot(MAX_PARTICLES);
        ZeroStruct(p, sizeof(*p));
        /* Even 16-direction spokes so the burst looks round, with jitter. */
        angle = (i * 16) / n;
        speed = EffectScale(5 + (int)(Particles_Rand() % 5));
        p->vx = (s_unitDirs16[angle][0] * speed) / 100;
        p->vy = (s_unitDirs16[angle][1] * speed) / 100;
        if (p->vx == 0 && p->vy == 0)
            p->vy = speed;
        p->x = x;
        p->y = y;
        p->age = 0;
        p->life = 520 + (int)(Particles_Rand() % 320);
        p->size = 4 + (int)(Particles_Rand() % 4);
        p->shape = (i & 1) ? SHAPE_STAR : SHAPE_BUBBLE;
        r = Particles_Rand() % 6;
        p->rgb = (g_app.cfg.fireworkColor < 0)
                     ? colors[(base + (int)r) % 6]
                     : g_palette[g_app.cfg.fireworkColor];
        p->alpha = 255;
        p->alive = TRUE;
    }
}

DWORD WINAPI ParticleThread(LPVOID unused)
{
    POINT pt;
    int first = 1;
    int moveAccum = 0;
    DWORD lastIdleSpawnTick = 0;
    DWORD lastGravitySpawnTick = 0;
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
    InitTickRate();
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
        {
            DWORD now = GetTickCount();
            int x, y;
            g_app.cursorIdle = (now - g_app.lastMoveTick) > 250;
            /* GetCursorPos works even while ShowCursor(FALSE) is active */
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
                down[0] = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0;
                down[1] = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) ? 1 : 0;
                down[2] = (GetAsyncKeyState(VK_MBUTTON) & 0x8000) ? 1 : 0;
                g_app.mouseDown = (down[0] || down[1] || down[2]) ? TRUE : FALSE;
                if ((g_app.cfg.clickFx || g_app.cfg.clickFirework ||
                     g_app.cfg.timeMark) && !g_app.autoRunning &&
                    !g_app.markMode)
                {
                    int btn;
                    for (btn = 0; btn < 3; btn++)
                    {
                        if (down[btn] && !prevBtn[btn])
                        {
                            EffectWindows_TimeMark(x, y);
                            if (g_app.cfg.clickFx)
                                ClickEffects_Add(x, y, btn);
                            if (g_app.cfg.clickFirework && btn == 0)
                                Fireworks_Burst(x, y);
                            if (btn == 0)
                            {
                                if (now - lastLeftPress <= GetDoubleClickTime() &&
                                    g_app.cfg.clickFx)
                                    ClickEffects_Add(x, y, FX_DOUBLE);
                                lastLeftPress = now;
                            }
                            downTick[btn] = now;
                            longFired[btn] = FALSE;
                        }
                        if (down[btn] && !longFired[btn] &&
                            now - downTick[btn] >= 600)
                        {
                            if (g_app.cfg.clickFx)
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
                        if (g_app.cfg.clickFx)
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

            /* Gravity mode streams particles in from a ring around the pointer
             * on its own timer - independent of movement or idle state. */
            if (g_app.cfg.particleOn && g_app.cfg.gravityOn &&
                now - lastGravitySpawnTick >= 70)
            {
                SpawnGravity(x, y);
                lastGravitySpawnTick = now;
            }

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
                    Sleep((DWORD)s_tickMs);
                    continue;
                }
            }

            if (dx + dy > (g_app.cfg.idleFade ? 4 : 12))
            {
                int dirX = (sdx > 0) - (sdx < 0);

                g_app.lastMoveTick = now;
                g_app.cursorIdle = FALSE;
                idleAnchored = FALSE;
                /* Store recent velocity for the speed-line overlay. */
                g_app.velX = sdx;
                g_app.velY = sdy;
                g_app.velTick = now;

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
                if (g_app.cfg.particleOn && g_app.cfg.idleFade &&
                    !g_app.cfg.gravityOn && now - lastIdleSpawnTick >= 120)
                {
                    SpawnOne(x, y);
                    lastIdleSpawnTick = now;
                }
                moveAccum = 0;
                PostMessageW(g_app.hwndMain, WM_APP_TICK, 0, 0);
                Sleep((DWORD)s_tickMs);
                continue;
            }
            if (!g_app.cfg.particleOn)
            {
                moveAccum = 0;
                PostMessageW(g_app.hwndMain, WM_APP_TICK, 0, 0);
                Sleep((DWORD)s_tickMs);
                continue;
            }
            moveAccum += dx + dy;
            if (moveAccum < (g_app.cfg.idleFade ? 8 : 16))
            {
                PostMessageW(g_app.hwndMain, WM_APP_TICK, 0, 0);
                Sleep((DWORD)s_tickMs);
                continue;
            }
            moveAccum = 0;
            if (!g_app.cfg.gravityOn)
            {
                count = (g_app.cfg.count == COUNT_HIGH) ? 4 : (g_app.cfg.count == COUNT_LOW) ? 2
                                                                                             : 3;
                for (i = 0; i < count; i++)
                    SpawnOne(x, y);
            }
            g_app.lastMoveTick = now;
            g_app.cursorIdle = FALSE;
        }
        PostMessageW(g_app.hwndMain, WM_APP_TICK, 0, 0);
        Sleep((DWORD)s_tickMs);
    }
    return 0;
}

void Particles_Update(int dt)
{
    int i, maxV;
    for (i = 0; i < MAX_PARTICLES; i++)
    {
        Particle *p = &g_app.particles[i];
        if (!p->alive)
            continue;
        p->age += dt;
        if (p->mode == PMODE_GRAVITY)
        {
            /* Pull toward the pointer with distance-scaled acceleration and
             * damping; fade once absorbed. Pure integer math, no CRT. */
            int dx = g_app.cursorX - p->x;
            int dy = g_app.cursorY - p->y;
            int dist = dx < 0 ? -dx : dx;
            int ady = dy < 0 ? -dy : dy;
            if (ady > dist)
                dist = ady;
            if (dist < 6)
            {
                p->alpha -= dt / 6;
                if (p->alpha <= 0)
                {
                    ZeroStruct(p, sizeof(*p));
                    continue;
                }
            }
            else
            {
                p->vx += dx / 24;
                p->vy += dy / 24;
                p->vx = (p->vx * 96) / 100;
                p->vy = (p->vy * 96) / 100;
                maxV = EffectScale(12);
                if (p->vx > maxV) p->vx = maxV;
                if (p->vx < -maxV) p->vx = -maxV;
                if (p->vy > maxV) p->vy = maxV;
                if (p->vy < -maxV) p->vy = -maxV;
            }
            p->x += p->vx;
            p->y += p->vy;
        }
        else
        {
            p->x += p->vx;
            p->y += p->vy;
            /* Firework particles (alpha 255) decelerate and gain slight
             * gravity, so they arc out like a burst, not straight lines. */
            if (p->alpha == 255)
            {
                p->vx = (p->vx * 94) / 100;
                p->vy = (p->vy * 94) / 100 + 1;
            }
        }
        if (p->age >= p->life)
            ZeroStruct(p, sizeof(*p));
    }
    ClickEffects_Update(dt);
}
