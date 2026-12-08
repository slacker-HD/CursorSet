/* Full-screen layered overlay window and 32bpp DIB surface. */
#include "main.h"
#include "overlay.h"
#include "particles.h"
#include "particle_window.h"
#include "effect_window.h"
#include "ruler.h"
#include "mark.h"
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

#define OVERLAY_EX_STYLE (WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | \
                          WS_EX_TOOLWINDOW | WS_EX_TOPMOST)
#define OVERLAY_GDI_STYLE (WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | \
                           WS_EX_TOOLWINDOW | WS_EX_TOPMOST)

static LRESULT CALLBACK OverlayProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_ERASEBKGND)
        return 1;
    if (msg == WM_PAINT && g_app.gdiFallback && g_app.hdcMem != NULL)
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        BitBlt(hdc, 0, 0, g_app.screenW, g_app.screenH,
               g_app.hdcMem, 0, 0, SRCCOPY);
        EndPaint(hwnd, &ps);
        return 0;
    }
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

static void Overlay_FailCleanup(void)
{
    if (g_app.hwndOverlay != NULL)
    {
        DestroyWindow(g_app.hwndOverlay);
        g_app.hwndOverlay = NULL;
    }
    if (g_app.hdcMem != NULL && g_app.hOldBmp != NULL)
        SelectObject(g_app.hdcMem, g_app.hOldBmp);
    if (g_app.hDib != NULL)
        DeleteObject(g_app.hDib);
    if (g_app.hdcMem != NULL)
        DeleteDC(g_app.hdcMem);
    g_app.hOldBmp = NULL;
    g_app.hDib = NULL;
    g_app.bits = NULL;
    g_app.hdcMem = NULL;
    g_app.gdiFallback = FALSE;
}

BOOL Overlay_Create(void)
{
    BITMAPINFO bi;
    int x, y, w, h;
    RECT rc;

    if (!RegisterOverlayClass())
        return FALSE;
    ParticleWindows_Init();
    EffectWindows_Init();
    Ruler_Init();
    Marks_Init();

    /* Cover the entire virtual desktop. Virtual-screen metrics adapt to any
     * monitor count, size and layout; SPI_GETWORKAREA is only a fallback. */
    x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (w <= 0 || h <= 0)
    {
        ZeroStruct(&rc, sizeof(rc));
        if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &rc, 0) &&
            rc.right > rc.left && rc.bottom > rc.top)
        {
            x = rc.left;
            y = rc.top;
            w = rc.right - rc.left;
            h = rc.bottom - rc.top;
        }
        else
        {
            x = 0;
            y = 0;
            w = GetSystemMetrics(SM_CXSCREEN);
            h = GetSystemMetrics(SM_CYSCREEN);
        }
    }
    if (w <= 0 || h <= 0)
        return FALSE;

    g_app.screenX = x;
    g_app.screenY = y;
    g_app.screenW = w;
    g_app.screenH = h;

    g_app.hwndOverlay = CreateWindowExW(OVERLAY_EX_STYLE, OVERLAY_CLASS, L"", WS_POPUP,
                                        x, y, w, h, NULL, NULL, g_app.hInst, NULL);
    if (g_app.hwndOverlay == NULL)
        return FALSE;
    g_app.gdiFallback = FALSE;

    g_app.hdcMem = CreateCompatibleDC(NULL);
    if (g_app.hdcMem == NULL)
    {
        Overlay_FailCleanup();
        return FALSE;
    }

    ZeroStruct(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h; /* top-down DIB */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    g_app.hDib = CreateDIBSection(g_app.hdcMem, &bi, DIB_RGB_COLORS, (void **)&g_app.bits, NULL, 0);
    if (g_app.hDib == NULL)
    {
        Overlay_FailCleanup();
        return FALSE;
    }
    g_app.hOldBmp = (HBITMAP)SelectObject(g_app.hdcMem, g_app.hDib);
    if (g_app.hOldBmp == NULL)
    {
        Overlay_FailCleanup();
        return FALSE;
    }
    ShowWindow(g_app.hwndOverlay, SW_SHOWNOACTIVATE);
    return TRUE;
}

void Overlay_UseGdiFallback(void)
{
    HWND old = g_app.hwndOverlay;
    g_app.hwndOverlay = CreateWindowExW(OVERLAY_GDI_STYLE, OVERLAY_CLASS, L"", WS_POPUP,
                                        g_app.screenX, g_app.screenY,
                                        g_app.screenW, g_app.screenH,
                                        NULL, NULL, g_app.hInst, NULL);
    if (g_app.hwndOverlay == NULL)
    {
        g_app.hwndOverlay = old;
        return;
    }
    if (old != NULL)
        DestroyWindow(old);
    g_app.gdiFallback = TRUE;
    ShowWindow(g_app.hwndOverlay, SW_SHOWNOACTIVATE);
}

void Overlay_Destroy(void)
{
    ParticleWindows_Destroy();
    EffectWindows_Destroy();
    Ruler_Destroy();
    Marks_Destroy();
    Render_CursorZoomReset();
    if (g_app.hwndOverlay != NULL)
    {
        DestroyWindow(g_app.hwndOverlay);
        g_app.hwndOverlay = NULL;
        g_app.gdiFallback = FALSE;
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

