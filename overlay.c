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

    x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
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

static BOOL Overlay_HasVisibleContent(void)
{
    /* Every effect now uses a dedicated small/thin window. The full-screen
       overlay is kept only for window management compatibility. */
    (void)g_app.running;
    return FALSE;
}

void Overlay_Update(void)
{
    static DWORD s_lastTick = 0;
    static BOOL s_wasActive = FALSE;
    BOOL active;
    DWORD now;
    BLENDFUNCTION bf;
    POINT ptSrc;
    SIZE size;

    if (g_app.bits == NULL || g_app.hdcMem == NULL || g_app.hwndOverlay == NULL)
        return;
    if (g_app.menuOpen)
        return;
    active = Overlay_HasVisibleContent();
    if (!active && !s_wasActive)
        return;

    now = GetTickCount();
    /* XP in a VM has no GPU acceleration: a full-screen DIB clear plus
       UpdateLayeredWindow at the particle-thread tick rate pegs the CPU.
       Cap visible updates at ~30 FPS; key polling stays at the tick rate. */
    if (s_lastTick != 0 && now - s_lastTick < 30)
        return;
    s_lastTick = now;

    ZeroStruct(&bf, sizeof(bf));
    bf.BlendOp = AC_SRC_OVER;
    bf.BlendFlags = 0;
    bf.SourceConstantAlpha = 255;
    bf.AlphaFormat = AC_SRC_ALPHA;
    ptSrc.x = 0;
    ptSrc.y = 0;
    size.cx = g_app.screenW;
    size.cy = g_app.screenH;
    s_wasActive = active;
    UpdateLayeredWindow(g_app.hwndOverlay, NULL, NULL, &size, g_app.hdcMem, &ptSrc, 0, &bf, ULW_ALPHA);
}
