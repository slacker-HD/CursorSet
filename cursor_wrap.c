/* CursorWrap: wrap the cursor over the outer edges of the combined
 * monitor layout. Internal edges between monitors stay untouched. */
#include "main.h"
#include "cursor_wrap.h"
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

static BOOL CwOpposite(CwEdgeType from, int *target, BOOL *findMax)
{
    if (from == CW_LEFT) *target = CW_RIGHT, *findMax = TRUE;
    else if (from == CW_RIGHT) *target = CW_LEFT, *findMax = FALSE;
    else if (from == CW_TOP) *target = CW_BOTTOM, *findMax = TRUE;
    else if (from == CW_BOTTOM) *target = CW_TOP, *findMax = FALSE;
    else return FALSE;
    return TRUE;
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
            int target;
            BOOL findMax;
            if (i == j)
                continue;
            for (t = 0; t < 4; t++)
            {
                CwEdge *a = &s_edges[i][t];
                CwEdge *b;
                int overlapStart, overlapEnd;
                if (!CwOpposite((CwEdgeType)t, &target, &findMax))
                    continue;
                b = &s_edges[j][target];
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

static BOOL CwFindOpposite(CwEdgeType from, int coord, const CwEdge *source,
                           CwEdge *out, BOOL *projected)
{
    int target, i, extreme, bestDistance = 0x7fffffff;
    BOOL findMax, haveDirect = FALSE, haveBest = FALSE;
    CwEdge best, direct;

    if (!CwOpposite(from, &target, &findMax))
        return FALSE;
    ZeroStruct(&direct, sizeof(direct));
    ZeroStruct(&best, sizeof(best));
    extreme = findMax ? -0x7fffffff : 0x7fffffff;
    for (i = 0; i < s_monitors.count; i++)
    {
        CwEdge *e = &s_edges[i][target];
        if (!e->outer || coord < e->start || coord >= e->end)
            continue;
        if ((findMax && e->position > extreme) ||
            (!findMax && e->position < extreme))
        {
            extreme = e->position;
            direct = *e;
            haveDirect = TRUE;
        }
    }
    if (haveDirect)
    {
        *out = direct;
        *projected = FALSE;
        return TRUE;
    }
    for (i = 0; i < s_monitors.count; i++)
    {
        CwEdge *e = &s_edges[i][target];
        int distance, better = FALSE;
        if (!e->outer)
            continue;
        if (coord < e->start) distance = e->start - coord;
        else if (coord > e->end) distance = coord - e->end;
        else distance = 0;
        if (distance < bestDistance) better = TRUE;
        else if (distance == bestDistance && haveBest)
        {
            if ((findMax && e->position > best.position) ||
                (!findMax && e->position < best.position))
                better = TRUE;
        }
        if (better)
        {
            bestDistance = distance;
            best = *e;
            haveBest = TRUE;
        }
    }
    if (!haveBest)
        return FALSE;
    *out = best;
    *projected = TRUE;
    return TRUE;
}

static CwEdgeType CwPickEdge(int dx, int dy, CwEdgeType *candidates, int count)
{
    int i;
    BOOL horizontal = CwAbs(dx) >= CwAbs(dy);
    if (count == 1)
        return candidates[0];
    if (horizontal)
    {
        if (dx < 0)
            for (i = 0; i < count; i++)
                if (candidates[i] == CW_LEFT) return candidates[i];
        else if (dx > 0)
            for (i = 0; i < count; i++)
                if (candidates[i] == CW_RIGHT) return candidates[i];
        for (i = 0; i < count; i++)
            if (candidates[i] == CW_LEFT || candidates[i] == CW_RIGHT)
                return candidates[i];
    }
    else
    {
        if (dy < 0)
            for (i = 0; i < count; i++)
                if (candidates[i] == CW_TOP) return candidates[i];
        else if (dy > 0)
            for (i = 0; i < count; i++)
                if (candidates[i] == CW_BOTTOM) return candidates[i];
        for (i = 0; i < count; i++)
            if (candidates[i] == CW_TOP || candidates[i] == CW_BOTTOM)
                return candidates[i];
    }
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
    if (!CwFindOpposite(edgeType, coord, source, &target, &projected))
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
        SetCursorPos(nx, ny);
}
