/* Shared layered-window pool for small localized overlays. */
#include "main.h"
#include "layer_window.h"
#include "blend.h"
#include "util.h"

#define LW_CLASS L"CursorSetLayer"
#define LW_EX_STYLE (WS_EX_LAYERED | WS_EX_TRANSPARENT | \
                     WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST)
#define LW_GDI_STYLE (WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | \
                      WS_EX_TOOLWINDOW | WS_EX_TOPMOST)

static BOOL s_registered = FALSE;

static LRESULT CALLBACK LayerWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_NCHITTEST)
        return HTTRANSPARENT;
    if (msg == WM_ERASEBKGND)
        return 1;
    if (msg == WM_PAINT)
    {
        LayerWin *win = (LayerWin *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        if (win != NULL && win->gdiFallback && win->hdc != NULL)
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            BitBlt(hdc, 0, 0, win->w, win->h, win->hdc, 0, 0, SRCCOPY);
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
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
    win->gdiFallback = FALSE;
}

/* If UpdateLayeredWindow is unavailable, recreate the same window as a plain
 * topmost window and paint the already-rendered DIB with GDI instead. */
static void Layer_UseGdiFallback(LayerWin *win)
{
    if (win->hwnd != NULL)
        DestroyWindow(win->hwnd);
    win->hwnd = CreateWindowExW(LW_GDI_STYLE, LW_CLASS, L"", WS_POPUP,
                                0, 0, win->w, win->h, NULL, NULL,
                                g_app.hInst, NULL);
    if (win->hwnd == NULL)
        return;
    SetWindowLongPtrW(win->hwnd, GWLP_USERDATA, (LONG_PTR)win);
    win->gdiFallback = TRUE;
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
    win->gdiFallback = FALSE;
    SetWindowLongPtrW(win->hwnd, GWLP_USERDATA, (LONG_PTR)win);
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
    if (win->oldBmp == NULL)
    {
        Layer_Destroy(win);
        return FALSE;
    }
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
    if (win->hwnd == NULL)
        return;
    if (!win->gdiFallback && !PresentLayered(win->hwnd, win->hdc, win->w, win->h))
        Layer_UseGdiFallback(win);
    if (win->hwnd == NULL)
        return;
    SetWindowPos(win->hwnd, HWND_TOPMOST, x, y, win->w, win->h,
                 SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
    if (win->gdiFallback)
        InvalidateRect(win->hwnd, NULL, FALSE);
}
