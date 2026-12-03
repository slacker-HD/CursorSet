/* Slide an off-screen active window back when the cursor rests on that edge. */
#include "main.h"
#include "window_reveal.h"
#include "util.h"

#define EDGE_ZONE   10
#define HOVER_DELAY 250
#define STEP        4

static DWORD s_hoverStart = 0;

void WindowReveal_Update(void)
{
    HWND hwnd;
    RECT rc;
    int sx, sy, sw, sh;
    int dx = 0, dy = 0;
    DWORD pid = 0;
    DWORD now;

    if (!g_app.cfg.windowReveal || g_app.menuOpen || g_app.pickerActive)
    {
        s_hoverStart = 0;
        return;
    }
    hwnd = GetForegroundWindow();
    if (hwnd == NULL || !IsWindow(hwnd) || IsIconic(hwnd))
    {
        s_hoverStart = 0;
        return;
    }
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == GetCurrentProcessId())
    {
        s_hoverStart = 0;
        return;
    }
    if (GetWindowLongW(hwnd, GWL_STYLE) & WS_MAXIMIZE)
    {
        s_hoverStart = 0;
        return;
    }
    if (!GetWindowRect(hwnd, &rc))
    {
        s_hoverStart = 0;
        return;
    }

    sx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    sy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    sw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    sh = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    if (rc.right > sx + sw && g_app.cursorX >= sx + sw - EDGE_ZONE)
    {
        dx = -STEP;
        if (rc.left + dx < sx) dx = sx - rc.left;
    }
    else if (rc.left < sx && g_app.cursorX <= sx + EDGE_ZONE)
    {
        dx = STEP;
        if (rc.right + dx > sx + sw) dx = sx + sw - rc.right;
    }
    else if (rc.bottom > sy + sh && g_app.cursorY >= sy + sh - EDGE_ZONE)
    {
        dy = -STEP;
        if (rc.top + dy < sy) dy = sy - rc.top;
    }
    else if (rc.top < sy && g_app.cursorY <= sy + EDGE_ZONE)
    {
        dy = STEP;
        if (rc.bottom + dy > sy + sh) dy = sy + sh - rc.bottom;
    }

    if (dx == 0 && dy == 0)
    {
        s_hoverStart = 0;
        return;
    }
    now = GetTickCount();
    if (s_hoverStart == 0)
    {
        s_hoverStart = now;
        return;
    }
    if ((int)(now - s_hoverStart) < HOVER_DELAY)
        return;
    SetWindowPos(hwnd, NULL, rc.left + dx, rc.top + dy, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
