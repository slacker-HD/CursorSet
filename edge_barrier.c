/* Edge Barrier - KDE-style sticky zone along internal monitor edges.
 *
 * Slow movement toward a neighbouring monitor is clamped at the shared
 * boundary so edge-aligned UI stays clickable. A deliberate quick flick
 * crosses (with a short pass window so the rest of the flick is not cut off);
 * dragging a window always bypasses, and Shift bypass is user-configurable.
 * Outer edges of the virtual desktop are never touched.
 *
 * Implemented on WM_APP_TICK rather than WH_MOUSE_LL: SetCursorPos does not
 * generate low-level mouse events, and calling it inside a low-level hook
 * callback interferes with the hook's event stream.
 */
#include "main.h"
#include "edge_barrier.h"
#include "cursor_hide.h"
#include "util.h"

#define EB_MAX_MONITORS    16
#define EB_TOLERANCE       40      /* DPI rounding slack between joined edges */
#define EB_MIN_OVERLAP     60      /* minimum shared span to count as a join */
#define EB_WIDTH_MIN       5
#define EB_WIDTH_MAX       150
#define EB_COOLDOWN_MS     80      /* free-cross window after a fast flick */
#define EB_STUCK_MS        150     /* extra resistance right after a clamp */
#define EB_STUCK_FACTOR    2
#define EB_SPEED_BASE      1800    /* px/s at zero width */
#define EB_SPEED_PER_PX    35      /* extra px/s per barrier pixel */

typedef struct
{
    int left, top, right, bottom;
} EbRect;

typedef struct
{
    BOOL vertical;      /* TRUE: boundary is x = pos, crossed horizontally */
    int pos;            /* shared boundary coordinate */
    int start, end;     /* overlap span along the perpendicular axis */
} EbBarrier;

/* Monitor topology, rebuilt at startup and on display/DPI changes. */
static EbRect s_mons[EB_MAX_MONITORS];
static int s_monCount;
static EbBarrier s_barriers[EB_MAX_MONITORS * EB_MAX_MONITORS];
static int s_barrierCount;

/* Motion state between consecutive ticks. */
static BOOL s_hasPrev = FALSE;
static int s_prevX = 0, s_prevY = 0;
static DWORD s_prevTick = 0;
static DWORD s_passUntil = 0;   /* fast flick in progress: do not clamp */
static DWORD s_stuckUntil = 0;  /* recently clamped: require a harder flick */

/* -------------------------------------------------------------------------
 * Monitor topology: derive barriers from adjacent monitor rectangles
 * ------------------------------------------------------------------------- */

static int EbMax(int a, int b)
{
    return (a > b) ? a : b;
}

static int EbMin(int a, int b)
{
    return (a < b) ? a : b;
}

static BOOL CALLBACK EbCollectMonitor(HMONITOR h, HDC dc, RECT *rc, LPARAM lp)
{
    EbRect *list = (EbRect *)lp;
    MONITORINFO mi;
    (void)dc;
    (void)rc;
    if (s_monCount >= EB_MAX_MONITORS)
        return TRUE;
    ZeroStruct(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(h, &mi))
    {
        EbRect *r = &list[s_monCount];
        r->left = mi.rcMonitor.left;
        r->top = mi.rcMonitor.top;
        r->right = mi.rcMonitor.right;
        r->bottom = mi.rcMonitor.bottom;
        s_monCount++;
    }
    return TRUE;
}

static void EbAddBarrier(BOOL vertical, int pos, int start, int end)
{
    EbBarrier *b;
    if (s_barrierCount >= EB_MAX_MONITORS * EB_MAX_MONITORS)
        return;
    b = &s_barriers[s_barrierCount++];
    b->vertical = vertical;
    b->pos = pos;
    b->start = start;
    b->end = end;
}

/* Register a join if two facing edges are close enough and overlap enough. */
static void EbCheckJoin(int edgeA, int edgeB,
                        int a0, int a1, int b0, int b1, BOOL vertical)
{
    int start = EbMax(a0, b0);
    int end = EbMin(a1, b1);
    if (IntAbs(edgeA - edgeB) > EB_TOLERANCE)
        return;
    if (end - start < EB_MIN_OVERLAP)
        return;
    EbAddBarrier(vertical, (edgeA + edgeB) / 2, start, end);
}

static void EbCheckPair(const EbRect *a, const EbRect *b)
{
    /* Vertical join: right edge of one meets left edge of the other. */
    EbCheckJoin(a->right, b->left, a->top, a->bottom, b->top, b->bottom, TRUE);
    EbCheckJoin(b->right, a->left, a->top, a->bottom, b->top, b->bottom, TRUE);
    /* Horizontal join: bottom edge of one meets top edge of the other. */
    EbCheckJoin(a->bottom, b->top, a->left, a->right, b->left, b->right, FALSE);
    EbCheckJoin(b->bottom, a->top, a->left, a->right, b->left, b->right, FALSE);
}

void EdgeBarrier_UpdateMonitors(void)
{
    int i, j;
    s_monCount = 0;
    s_barrierCount = 0;
    EnumDisplayMonitors(NULL, NULL, EbCollectMonitor, (LPARAM)s_mons);
    for (i = 0; i < s_monCount; i++)
        for (j = i + 1; j < s_monCount; j++)
            EbCheckPair(&s_mons[i], &s_mons[j]);
}

void EdgeBarrier_ResetState(void)
{
    s_hasPrev = FALSE;
    s_passUntil = 0;
    s_stuckUntil = 0;
}

/* -------------------------------------------------------------------------
 * Crossing rules: speed and boundary clamping
 * ------------------------------------------------------------------------- */

static void EbRemember(int x, int y, DWORD now)
{
    s_prevX = x;
    s_prevY = y;
    s_prevTick = now;
    s_hasPrev = TRUE;
}

static int EbBreakthroughSpeed(DWORD now)
{
    int width = g_app.cfg.edgeBarrierWidth;
    int threshold;
    if (width < EB_WIDTH_MIN) width = EB_WIDTH_MIN;
    if (width > EB_WIDTH_MAX) width = EB_WIDTH_MAX;
    /* 10px ~2150 px/s, 40px ~3200 px/s, 100px ~5300 px/s. */
    threshold = EB_SPEED_BASE + width * EB_SPEED_PER_PX;
    if (now < s_stuckUntil)
        threshold *= EB_STUCK_FACTOR;
    return threshold;
}

/* Return TRUE and the clamped position when old->new crosses a barrier.
 * The boundary pixel itself belongs to the right/lower monitor, so equality
 * on the origin side must count as a crossing (otherwise repeated slow pushes
 * could creep through after being clamped onto pos or pos - 1). */
static BOOL EbClampCrossing(const EbBarrier *b, int oldX, int oldY,
                            int x, int y, int *outX, int *outY)
{
    int pos = b->pos;
    if (b->vertical)
    {
        if (y < b->start || y > b->end)
            return FALSE;
        *outY = y;
        if (oldX < pos && x >= pos) { *outX = pos - 1; return TRUE; }
        if (oldX >= pos && x < pos) { *outX = pos; return TRUE; }
        return FALSE;
    }
    if (x < b->start || x > b->end)
        return FALSE;
    *outX = x;
    if (oldY < pos && y >= pos) { *outY = pos - 1; return TRUE; }
    if (oldY >= pos && y < pos) { *outY = pos; return TRUE; }
    return FALSE;
}

/* -------------------------------------------------------------------------
 * Tick entry point
 * ------------------------------------------------------------------------- */

void EdgeBarrier_Poll(void)
{
    POINT pt;
    DWORD now;
    int oldX, oldY, dist, dt, speed, i, nx, ny;

    /* Capture modes and dialogs own the pointer; drop motion history. */
    if (!g_app.cfg.edgeBarrier || g_app.menuOpen || g_app.modalOpen ||
        g_app.pickerActive || g_app.cfg.screenRuler || g_app.markMode)
    {
        EdgeBarrier_ResetState();
        return;
    }
    if (!GetCursorPos(&pt))
        return;
    now = GetTickCount();

    /* Dragging a window always bypasses; Shift bypass is optional. */
    if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 ||
        (g_app.cfg.edgeBarrierShiftBypass &&
         (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0))
    {
        s_passUntil = 0;
        s_stuckUntil = 0;
        EbRemember(pt.x, pt.y, now);
        return;
    }
    if (s_barrierCount == 0)
        EdgeBarrier_UpdateMonitors();
    if (s_barrierCount == 0)
        return;

    if (!s_hasPrev || now < s_prevTick)
    {
        EbRemember(pt.x, pt.y, now);
        return;
    }
    oldX = s_prevX;
    oldY = s_prevY;
    dist = IntAbs(pt.x - oldX) + IntAbs(pt.y - oldY);
    dt = (int)(now - s_prevTick);
    if (dt < 1)
        dt = 1;
    EbRemember(pt.x, pt.y, now);
    if (dist == 0 || (s_passUntil != 0 && now < s_passUntil))
        return;

    speed = (dist * 1000) / dt;
    if (speed >= EbBreakthroughSpeed(now))
    {
        /* Let the whole flick finish crossing before re-arming. */
        s_passUntil = now + EB_COOLDOWN_MS;
        s_stuckUntil = 0;
        return;
    }

    for (i = 0; i < s_barrierCount; i++)
    {
        if (!EbClampCrossing(&s_barriers[i], oldX, oldY,
                             pt.x, pt.y, &nx, &ny))
            continue;
        if (SetCursorPos(nx, ny))
        {
            s_stuckUntil = GetTickCount() + EB_STUCK_MS;
            EbRemember(nx, ny, GetTickCount());
            CursorHide_Sync();
        }
        return;
    }
}
