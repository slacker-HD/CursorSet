/* Shared layered-window pool for small localized overlays. */
#include "main.h"
#include "layer_window.h"
#include "blend.h"
#include "util.h"

#define LW_CLASS L"CursorSetLayer"
#define LW_EX_STYLE (WS_EX_LAYERED | WS_EX_TRANSPARENT | \
                     WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST)

static BOOL s_registered = FALSE;

static LRESULT CALLBACK LayerWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_NCHITTEST)
        return HTTRANSPARENT;
    if (msg == WM_ERASEBKGND)
        return 1;
    return DefWindowProcW(hwnd, msg, wp, lp);
}

BOOL Layer_RegisterClass(void)
{
    WNDCLASSW wc;
    if (s_registered)
        return TRUE;
    ZeroStruct(&wc, sizeof(wc));
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = LayerWndProc;
    wc.hInstance = g_app.hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = LW_CLASS;
    if (!RegisterClassW(&wc))
        return FALSE;
    s_registered = TRUE;
    return TRUE;
}

void Layer_Destroy(LayerWin *win)
{
    if (win->hwnd != NULL)
    {
        DestroyWindow(win->hwnd);
        win->hwnd = NULL;
    }
    if (win->dib != NULL)
    {
        SelectObject(win->hdc, win->oldBmp);
        DeleteObject(win->dib);
        win->dib = NULL;
    }
    if (win->hdc != NULL)
    {
        DeleteDC(win->hdc);
        win->hdc = NULL;
    }
    win->bits = NULL;
    win->w = 0;
    win->h = 0;
    win->used = FALSE;
}

BOOL Layer_Ensure(LayerWin *win, int w, int h)
{
    BITMAPINFO bi;
    if (win->used && win->w == w && win->h == h)
        return TRUE;
    Layer_Destroy(win);
    win->hwnd = CreateWindowExW(LW_EX_STYLE, LW_CLASS, L"", WS_POPUP,
                                0, 0, w, h, NULL, NULL, g_app.hInst, NULL);
    if (win->hwnd == NULL)
        return FALSE;
    win->hdc = CreateCompatibleDC(NULL);
    if (win->hdc == NULL)
    {
        Layer_Destroy(win);
        return FALSE;
    }
    ZeroStruct(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    win->dib = CreateDIBSection(win->hdc, &bi, DIB_RGB_COLORS,
                                (void **)&win->bits, NULL, 0);
    if (win->dib == NULL)
    {
        Layer_Destroy(win);
        return FALSE;
    }
    win->oldBmp = SelectObject(win->hdc, win->dib);
    win->w = w;
    win->h = h;
    win->used = TRUE;
    return TRUE;
}

void Layer_Begin(LayerWin *win)
{
    Render_SetTarget(win->bits, win->w, win->h);
    Render_Clear();
}

void Layer_Present(LayerWin *win, int x, int y)
{
    SetWindowPos(win->hwnd, HWND_TOPMOST, x, y, win->w, win->h,
                 SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
    PresentLayered(win->hwnd, win->hdc, win->w, win->h);
}
