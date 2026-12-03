/* Particle shape rasterizer. */
#include "main.h"
#include "particle_render.h"
#include "blend.h"
#include "palette.h"
#include "util.h"

static void DrawBubble(int cx, int cy, int r, COLORREF rgb, int alpha)
{
    int x, y, rr = r * r;
    for (y = cy - r; y <= cy + r; y++)
    {
        for (x = cx - r; x <= cx + r; x++)
        {
            int dx = x - cx, dy = y - cy;
            int d2 = dx * dx + dy * dy;
            int a;
            if (d2 > rr)
                continue;
            a = alpha * (255 - (d2 * 128) / rr) / 255;
            PutPixel(x, y, (int)(rgb & 0xff), (int)((rgb >> 8) & 0xff), (int)((rgb >> 16) & 0xff), a);
        }
    }
}

static int AbsInt(int v)
{
    return v < 0 ? -v : v;
}

static BOOL InPolygon(int px, int py, const int *vx, const int *vy, int n)
{
    int i, j, crossings = 0;
    for (i = 0, j = n - 1; i < n; j = i++)
    {
        if ((vy[i] > py) != (vy[j] > py))
        {
            int xint = vx[i] + ((py - vy[i]) * (vx[j] - vx[i])) / (vy[j] - vy[i]);
            if (px < xint)
                crossings++;
        }
    }
    return (crossings & 1) != 0;
}

static void DrawPolyShape(int cx, int cy, int r, const int pts[][2], int n,
                          COLORREF rgb, int alpha)
{
    int vx[12], vy[12];
    int scale = r < 4 ? 4 : r;
    int cr = (int)(rgb & 0xff), cg = (int)((rgb >> 8) & 0xff), cb = (int)((rgb >> 16) & 0xff);
    int x, y, i;

    /* Scale the vertices once per particle instead of once per pixel. */
    for (i = 0; i < n; i++)
    {
        vx[i] = cx + (pts[i][0] * scale) / 16;
        vy[i] = cy + (pts[i][1] * scale) / 16;
    }
    for (y = cy - r - 1; y <= cy + r + 1; y++)
    {
        for (x = cx - r - 1; x <= cx + r + 1; x++)
        {
            if (InPolygon(x, y, vx, vy, n))
                PutPixel(x, y, cr, cg, cb, alpha);
        }
    }
}

static void DrawLineShape(int x0, int y0, int x1, int y1,
                          COLORREF rgb, int alpha)
{
    int dx = AbsInt(x1 - x0), dy = AbsInt(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy, e2;
    int cr = (int)(rgb & 0xff), cg = (int)((rgb >> 8) & 0xff), cb = (int)((rgb >> 16) & 0xff);
    for (;;)
    {
        PutPixel(x0, y0, cr, cg, cb, alpha);
        if (x0 == x1 && y0 == y1)
            break;
        e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx) { err += dx; y0 += sy; }
    }
}

static void DrawSnow(int cx, int cy, int r, COLORREF rgb, int alpha)
{
    int h = (r * 866) / 1000;
    DrawLineShape(cx - r, cy, cx + r, cy, rgb, alpha);
    DrawLineShape(cx - r / 2, cy - h, cx + r / 2, cy + h, rgb, alpha);
    DrawLineShape(cx - r / 2, cy + h, cx + r / 2, cy - h, rgb, alpha);
    DrawLineShape(cx - r / 2, cy, cx - (r * 3) / 4, cy - h / 2, rgb, alpha);
    DrawLineShape(cx - r / 2, cy, cx - (r * 3) / 4, cy + h / 2, rgb, alpha);
    DrawLineShape(cx + r / 2, cy, cx + (r * 3) / 4, cy - h / 2, rgb, alpha);
    DrawLineShape(cx + r / 2, cy, cx + (r * 3) / 4, cy + h / 2, rgb, alpha);
}

void Render_Particle(const Particle *p)
{
    static const int starPts[10][2] = {{0,-16},{3,-5},{15,-5},{5,2},{9,14},{0,7},{-9,14},{-5,2},{-15,-5},{-3,-5}};
    static const int heartPts[8][2] = {{0,6},{-12,-3},{-10,-12},{-5,-14},{0,-9},{5,-14},{10,-12},{12,-3}};
    static const int diamondPts[4][2] = {{0,-14},{10,0},{0,14},{-10,0}};
    static const int trianglePts[3][2] = {{0,-14},{13,10},{-13,10}};
    int cx = p->x - g_app.screenX;
    int cy = p->y - g_app.screenY;
    int lifeLeft = p->life - p->age;
    int alpha = p->alpha;

    if (!p->alive || lifeLeft <= 0)
        return;
    alpha = alpha * lifeLeft / p->life;

    switch (p->shape)
    {
    case SHAPE_STAR:
        DrawPolyShape(cx, cy, p->size, starPts, 10, p->rgb, alpha);
        break;
    case SHAPE_HEART:
        DrawPolyShape(cx, cy, p->size, heartPts, 8, p->rgb, alpha);
        break;
    case SHAPE_DIAMOND:
        DrawPolyShape(cx, cy, p->size, diamondPts, 4, p->rgb, alpha);
        break;
    case SHAPE_TRIANGLE:
        DrawPolyShape(cx, cy, p->size, trianglePts, 3, p->rgb, alpha);
        break;
    case SHAPE_SNOW:
        DrawSnow(cx, cy, p->size, p->rgb, alpha);
        break;
    default:
        DrawBubble(cx, cy, p->size, p->rgb, alpha);
        break;
    }
}

