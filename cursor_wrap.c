/* CursorWrap: wrap the cursor over the outer edges of the combined
 * monitor layout. Internal edges between monitors stay untouched. */
#include "main.h"
#include "cursor_wrap.h"
#include "cursor_hide.h"
#include "util.h"

#define CW_MAX_MONITORS 16
#define CW_TOLERANCE    50

typedef enum
{
    CW_LEFT = 0,
    CW_RIGHT,
    CW_TOP,
    CW_BOTTOM
} CwEdgeType;

typedef struct
{
    CwEdgeType type;
    int start;
    int end;
    int position;
    BOOL outer;
} CwEdge;

typedef struct
{
    int count;
    RECT rects[CW_MAX_MONITORS];
} CwMonitors;

static CwMonitors s_monitors;
static CwEdge s_edges[CW_MAX_MONITORS][4];
static BOOL s_hasPrev = FALSE;
static int s_prevX = 0, s_prevY = 0;

static int CwAbs(int v)
{
    return (v < 0) ? -v : v;
}

static int CwMax(int a, int b)
{
    return (a > b) ? a : b;
}

static int CwMin(int a, int b)
{
    return (a < b) ? a : b;
}

static void CwSetEdge(CwEdge *e, CwEdgeType type, const RECT *r)
{
    e->type = type;
    e->outer = TRUE;
    if (type == CW_LEFT || type == CW_RIGHT)
    {
        e->start = r->top;
        e->end = r->bottom;
        e->position = (type == CW_LEFT) ? r->left : r->right - 1;
    }
    else
    {
        e->start = r->left;
        e->end = r->right;
        e->position = (type == CW_TOP) ? r->top : r->bottom - 1;
    }
}

static BOOL CALLBACK CwCollectMonitor(HMONITOR h, HDC dc, RECT *rc, LPARAM lp)
{
    CwMonitors *list = (CwMonitors *)lp;
    MONITORINFO mi;
    (void)dc;
    (void)rc;
    if (list->count >= CW_MAX_MONITORS)
        return TRUE;
    ZeroStruct(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(h, &mi))
    {
        list->rects[list->count] = mi.rcMonitor;
        list->count++;
    }
    return TRUE;
}

static int CwOppositeTarget(CwEdgeType from)
{
    if (from == CW_LEFT) return CW_RIGHT;
    if (from == CW_RIGHT) return CW_LEFT;
    if (from == CW_TOP) return CW_BOTTOM;
    return CW_TOP;
}

void CursorWrap_UpdateMonitors(void)
{
    int i, j, t;
    s_monitors.count = 0;
    EnumDisplayMonitors(NULL, NULL, CwCollectMonitor, (LPARAM)&s_monitors);
    for (i = 0; i < s_monitors.count; i++)
    {
        CwSetEdge(&s_edges[i][CW_LEFT], CW_LEFT, &s_monitors.rects[i]);
        CwSetEdge(&s_edges[i][CW_RIGHT], CW_RIGHT, &s_monitors.rects[i]);
        CwSetEdge(&s_edges[i][CW_TOP], CW_TOP, &s_monitors.rects[i]);
        CwSetEdge(&s_edges[i][CW_BOTTOM], CW_BOTTOM, &s_monitors.rects[i]);
    }
    for (i = 0; i < s_monitors.count; i++)
    {
        for (j = 0; j < s_monitors.count; j++)
        {
            if (i == j)
                continue;
            for (t = 0; t < 4; t++)
            {
                CwEdge *a = &s_edges[i][t];
                CwEdge *b = &s_edges[j][CwOppositeTarget((CwEdgeType)t)];
                int overlapStart, overlapEnd;
                if (CwAbs(a->position - b->position) > CW_TOLERANCE)
                    continue;
                overlapStart = CwMax(a->start, b->start);
                overlapEnd = CwMin(a->end, b->end);
                if (overlapEnd > overlapStart + CW_TOLERANCE)
                    a->outer = FALSE;
            }
        }
    }
}

void CursorWrap_ResetState(void)
{
    s_hasPrev = FALSE;
}

static int CwFindMonitorIndex(int x, int y)
{
    int i;
    for (i = 0; i < s_monitors.count; i++)
    {
        RECT *r = &s_monitors.rects[i];
        if (x >= r->left && x < r->right && y >= r->top && y < r->bottom)
            return i;
    }
    return -1;
}

static int CwProjectedCoordinate(int coord, const CwEdge *source, const CwEdge *target)
{
    int sharedStart = CwMax(source->start, target->start);
    int sharedEnd = CwMin(source->end, target->end);
    if (coord >= sharedStart && coord < sharedEnd)
        return coord;
    if (coord < sharedStart)
        return target->start + 1;
    return target->end - 1;
}

static BOOL CwFindOpposite(CwEdgeType from, int coord,
                           CwEdge *out, BOOL *projected)
{
    int target = CwOppositeTarget(from), i, extreme, bestDistance = 0x7fffffff;
    BOOL findMax = (from == CW_LEFT || from == CW_TOP);
    BOOL haveDirect = FALSE, haveBest = FALSE;
    CwEdge best, direct;

    ZeroStruct(&direct, sizeof(direct));
    ZeroStruct(&best, sizeof(best));
    extreme = findMax ? -0x7fffffff : 0x7fffffff;
    for (i = 0; i < s_monitors.count; i++)
    {
        CwEdge *e = &s_edges[i][target];
        int distance, farther, better;
        if (!e->outer)
            continue;
        farther = findMax ? (e->position > extreme) :
                            (e->position < extreme);
        if (coord >= e->start && coord < e->end && farther)
        {
            extreme = e->position;
            direct = *e;
            haveDirect = TRUE;
        }
        if (coord < e->start) distance = e->start - coord;
        else if (coord > e->end) distance = coord - e->end;
        else distance = 0;
        farther = findMax ? (e->position > best.position) :
                            (e->position < best.position);
        better = !haveBest || distance < bestDistance ||
                 (distance == bestDistance && farther);
        if (better)
        {
            bestDistance = distance;
            best = *e;
            haveBest = TRUE;
        }
    }
    if (haveDirect)
    {
        *out = direct;
        *projected = FALSE;
        return TRUE;
    }
    if (!haveBest)
        return FALSE;
    *out = best;
    *projected = TRUE;
    return TRUE;
}

static BOOL CwHasEdge(CwEdgeType *candidates, int count, CwEdgeType wanted)
{
    int i;
    for (i = 0; i < count; i++)
        if (candidates[i] == wanted)
            return TRUE;
    return FALSE;
}

static CwEdgeType CwPickEdge(int dx, int dy, CwEdgeType *candidates, int count)
{
    BOOL horizontal = CwAbs(dx) >= CwAbs(dy);
    CwEdgeType first = horizontal ? CW_LEFT : CW_TOP;
    CwEdgeType second = horizontal ? CW_RIGHT : CW_BOTTOM;
    CwEdgeType wanted = (CwEdgeType)-1;

    if (count == 1)
        return candidates[0];
    if (horizontal)
    {
        if (dx < 0) wanted = CW_LEFT;
        else if (dx > 0) wanted = CW_RIGHT;
    }
    else
    {
        if (dy < 0) wanted = CW_TOP;
        else if (dy > 0) wanted = CW_BOTTOM;
    }
    if (CwHasEdge(candidates, count, wanted))
        return wanted;
    if (CwHasEdge(candidates, count, first))
        return first;
    if (CwHasEdge(candidates, count, second))
        return second;
    return candidates[0];
}

BOOL CursorWrap_HandleMove(int x, int y, int *outX, int *outY)
{
    int dx = 0, dy = 0, monitorIndex, coord, count = 0;
    CwEdgeType candidates[4], edgeType;
    CwEdge *source, target;
    BOOL projected;

    if (s_monitors.count == 0)
        CursorWrap_UpdateMonitors();
    if (s_monitors.count == 0)
        return FALSE;
    if (GetAsyncKeyState(VK_LBUTTON) & 0x8000)
    {
        s_prevX = x, s_prevY = y, s_hasPrev = TRUE;
        return FALSE;
    }
    if (s_hasPrev)
    {
        dx = x - s_prevX;
        dy = y - s_prevY;
    }
    s_prevX = x;
    s_prevY = y;
    s_hasPrev = TRUE;

    monitorIndex = CwFindMonitorIndex(x, y);
    if (monitorIndex < 0)
        return FALSE;
    {
        RECT *r = &s_monitors.rects[monitorIndex];
        if (s_edges[monitorIndex][CW_LEFT].outer && x <= r->left)
            candidates[count++] = CW_LEFT;
        if (s_edges[monitorIndex][CW_RIGHT].outer && x >= r->right - 1)
            candidates[count++] = CW_RIGHT;
        if (s_edges[monitorIndex][CW_TOP].outer && y <= r->top)
            candidates[count++] = CW_TOP;
        if (s_edges[monitorIndex][CW_BOTTOM].outer && y >= r->bottom - 1)
            candidates[count++] = CW_BOTTOM;
    }
    if (count == 0)
        return FALSE;
    edgeType = CwPickEdge(dx, dy, candidates, count);
    source = &s_edges[monitorIndex][edgeType];
    coord = (edgeType == CW_LEFT || edgeType == CW_RIGHT) ? y : x;
    if (!CwFindOpposite(edgeType, coord, &target, &projected))
        return FALSE;
    if (edgeType == CW_LEFT || edgeType == CW_RIGHT)
    {
        *outX = (edgeType == CW_LEFT) ? target.position - 1 : target.position + 1;
        *outY = projected ? CwProjectedCoordinate(coord, source, &target) : coord;
        *outY = CwMax(target.start + 1, CwMin(target.end - 2, *outY));
    }
    else
    {
        *outY = (edgeType == CW_TOP) ? target.position - 1 : target.position + 1;
        *outX = projected ? CwProjectedCoordinate(coord, source, &target) : coord;
        *outX = CwMax(target.start + 1, CwMin(target.end - 2, *outX));
    }
    return TRUE;
}

void CursorWrap_Poll(void)
{
    POINT pt;
    int nx, ny;

    if (!g_app.cfg.cursorWrap || g_app.pickerActive ||
        g_app.menuOpen || g_app.modalOpen)
    {
        CursorWrap_ResetState();
        return;
    }
    if (GetCursorPos(&pt) && CursorWrap_HandleMove(pt.x, pt.y, &nx, &ny))
    {
        if (SetCursorPos(nx, ny))
            CursorHide_Sync();
    }
}
