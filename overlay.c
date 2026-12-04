/* Full-screen layered overlay window and 32bpp DIB surface. */
#include "main.h"
#include "overlay.h"
#include "particles.h"
#include "particle_window.h"
#include "effect_window.h"
#include "blend.h"
#include "particle_render.h"
#include "cursor_zoom.h"
#include "clickfx.h"
#include "spotlight.h"
#include "color_picker.h"
#include "keyviz.h"
#include "window_reveal.h"
#include "util.h"

static BOOL g_classRegistered = FALSE;

typedef struct
{
    RECT rc;
    BOOL first;
} WorkAreaCtx;

static BOOL CALLBACK WorkAreaProc(HMONITOR monitor, HDC hdc,
                                  LPRECT clip, LPARAM param)
{
    WorkAreaCtx *ctx = (WorkAreaCtx *)param;
    MONITORINFO mi;
    (void)hdc;
    (void)clip;
    ZeroStruct(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(monitor, &mi))
        return TRUE;
    if (ctx->first)
    {
        ctx->rc = mi.rcWork;
        ctx->first = FALSE;
        return TRUE;
    }
    if (mi.rcWork.left < ctx->rc.left) ctx->rc.left = mi.rcWork.left;
    if (mi.rcWork.top < ctx->rc.top) ctx->rc.top = mi.rcWork.top;
    if (mi.rcWork.right > ctx->rc.right) ctx->rc.right = mi.rcWork.right;
    if (mi.rcWork.bottom > ctx->rc.bottom) ctx->rc.bottom = mi.rcWork.bottom;
    return TRUE;
}

static void GetOverlayBounds(int *x, int *y, int *w, int *h)
{
    WorkAreaCtx ctx;
    ctx.first = TRUE;
    EnumDisplayMonitors(NULL, NULL, WorkAreaProc, (LPARAM)&ctx);
    if (!ctx.first)
    {
        *x = ctx.rc.left;
        *y = ctx.rc.top;
        *w = ctx.rc.right - ctx.rc.left;
        *h = ctx.rc.bottom - ctx.rc.top;
        return;
    }
    *x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    *y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    *w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    *h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
}

static LRESULT CALLBACK OverlayProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static BOOL RegisterOverlayClass(void)
{
    WNDCLASSW wc;
    if (g_classRegistered)
        return TRUE;
    ZeroStruct(&wc, sizeof(wc));
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = OverlayProc;
    wc.hInstance = g_app.hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = OVERLAY_CLASS;
    if (!RegisterClassW(&wc))
        return FALSE;
    g_classRegistered = TRUE;
    return TRUE;
}

BOOL Overlay_Create(void)
{
    BITMAPINFO bi;
    int x, y, w, h;

    if (!RegisterOverlayClass())
        return FALSE;
    ParticleWindows_Init();
    EffectWindows_Init();

    GetOverlayBounds(&x, &y, &w, &h);
    if (w <= 0 || h <= 0)
        return FALSE;

    g_app.screenX = x;
    g_app.screenY = y;
    g_app.screenW = w;
    g_app.screenH = h;

    g_app.hwndOverlay = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST, OVERLAY_CLASS, L"", WS_POPUP, x, y, w, h, NULL, NULL, g_app.hInst, NULL);
    if (g_app.hwndOverlay == NULL)
        return FALSE;

    g_app.hdcMem = CreateCompatibleDC(NULL);
    if (g_app.hdcMem == NULL)
        return FALSE;

    ZeroStruct(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h; /* top-down DIB */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    g_app.hDib = CreateDIBSection(g_app.hdcMem, &bi, DIB_RGB_COLORS, (void **)&g_app.bits, NULL, 0);
    if (g_app.hDib == NULL)
        return FALSE;
    g_app.hOldBmp = (HBITMAP)SelectObject(g_app.hdcMem, g_app.hDib);
    ShowWindow(g_app.hwndOverlay, SW_SHOWNOACTIVATE);
    /* A layered window with no bitmap can render opaque on some Windows
     * builds. Present a fully transparent frame before any effect runs. */
    EffectWindows_Reset();
    return TRUE;
}

void Overlay_Destroy(void)
{
    ParticleWindows_Destroy();
    EffectWindows_Destroy();
    Render_CursorZoomReset();
    if (g_app.hwndOverlay != NULL)
    {
        DestroyWindow(g_app.hwndOverlay);
        g_app.hwndOverlay = NULL;
    }
    if (g_app.hdcMem != NULL)
    {
        if (g_app.hOldBmp != NULL)
            SelectObject(g_app.hdcMem, g_app.hOldBmp);
        if (g_app.hDib != NULL)
            DeleteObject(g_app.hDib);
        DeleteDC(g_app.hdcMem);
        g_app.hdcMem = NULL;
        g_app.hDib = NULL;
        g_app.bits = NULL;
    }
}

