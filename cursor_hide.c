/* CursorHide: hide the system cursor after keyboard input or idle time. */
#include "main.h"
#include "cursor_hide.h"
#include "cursor_zoom.h"
#include "util.h"

#define CH_MOVE_THRESHOLD 3

/* System cursor resource IDs from winuser.h. */
#define CH_OCR_NORMAL      32512
#define CH_OCR_IBEAM       32513
#define CH_OCR_WAIT        32514
#define CH_OCR_CROSS       32515
#define CH_OCR_UP          32516
#define CH_OCR_SIZENWSE    32642
#define CH_OCR_SIZENESW    32643
#define CH_OCR_SIZEWE      32644
#define CH_OCR_SIZENS      32645
#define CH_OCR_SIZEALL     32646
#define CH_OCR_NO          32648
#define CH_OCR_HAND        32649
#define CH_OCR_APPSTARTING 32650
#define CH_OCR_HELP        32651

static const DWORD s_cursorIds[] = {
    CH_OCR_NORMAL, CH_OCR_IBEAM, CH_OCR_WAIT, CH_OCR_CROSS, CH_OCR_UP,
    CH_OCR_SIZENWSE, CH_OCR_SIZENESW, CH_OCR_SIZEWE, CH_OCR_SIZENS,
    CH_OCR_SIZEALL, CH_OCR_NO, CH_OCR_HAND, CH_OCR_APPSTARTING, CH_OCR_HELP};
#define CH_CURSOR_COUNT ((int)(sizeof(s_cursorIds) / sizeof(s_cursorIds[0])))

static BOOL s_hidden = FALSE;
static BOOL s_saved = FALSE;
static HCURSOR s_originals[CH_CURSOR_COUNT];
static HCURSOR s_transparent = NULL;
static HCURSOR s_realCursor = NULL;   /* real pointer shape captured before hiding */
static BOOL s_hasPos = FALSE;
static int s_anchorX = 0, s_anchorY = 0;
static DWORD s_lastActivity = 0;

static void CursorHide_SaveCursors(void)
{
    int i;
    if (s_saved)
        return;
    for (i = 0; i < CH_CURSOR_COUNT; i++)
    {
        HCURSOR original = LoadCursorW(NULL, MAKEINTRESOURCEW(s_cursorIds[i]));
        if (original != NULL)
            s_originals[i] = (HCURSOR)CopyCursor(original);
    }
    s_saved = TRUE;
}

static void ApplySystemCursor(HCURSOR src, DWORD id)
{
    HCURSOR copy = (HCURSOR)CopyCursor(src);
    if (copy != NULL)
        SetSystemCursor(copy, id);
}

static void CursorHide_Hide(void)
{
    int i;

    if (s_hidden)
        return;
    if (s_transparent == NULL)
        s_transparent = CreateBlankCursor();
    if (s_transparent == NULL)
        return;
    /* Capture the real pointer before every system cursor is replaced, so
     * overlays (cursor trail) can draw the actual shape after hide. */
    {
        CURSORINFO ci;
        ZeroStruct(&ci, sizeof(ci));
        ci.cbSize = sizeof(ci);
        if (GetCursorInfo(&ci) && ci.hCursor != NULL)
        {
            HCURSOR copy = (HCURSOR)CopyCursor(ci.hCursor);
            if (copy != NULL)
            {
                if (s_realCursor != NULL)
                    DestroyCursor(s_realCursor);
                s_realCursor = copy;
            }
        }
    }
    CursorHide_SaveCursors();
    for (i = 0; i < CH_CURSOR_COUNT; i++)
        ApplySystemCursor(s_transparent, s_cursorIds[i]);
    s_hidden = TRUE;
    Render_SetCursorRecoveryMarker(TRUE);
}

static void CursorHide_Show(void)
{
    int i;
    if (!s_hidden)
        return;
    for (i = 0; i < CH_CURSOR_COUNT; i++)
    {
        if (s_originals[i] != NULL)
            ApplySystemCursor(s_originals[i], s_cursorIds[i]);
    }
    s_hidden = FALSE;
    Render_SetCursorRecoveryMarker(FALSE);
}

static void CursorHide_Activity(void)
{
    s_lastActivity = GetTickCount();
    CursorHide_Show();
}

static BOOL CursorHide_Enabled(void)
{
    return g_app.cfg.cursorHide &&
           (g_app.cfg.hideOnKeyboard || g_app.cfg.hideOnIdle);
}

void CursorHide_Init(void)
{
    POINT pt;
    s_hidden = FALSE;
    s_hasPos = GetCursorPos(&pt);
    s_anchorX = pt.x;
    s_anchorY = pt.y;
    s_lastActivity = GetTickCount();
}

void CursorHide_Poll(void)
{
    DWORD now;
    int delay;

    if (!CursorHide_Enabled() || g_app.pickerActive ||
        g_app.menuOpen || g_app.modalOpen)
    {
        CursorHide_Show();
        s_lastActivity = GetTickCount();
        CursorHide_Sync();
        return;
    }
    if (!g_app.cfg.hideOnIdle || s_hidden)
        return;
    now = GetTickCount();
    delay = g_app.cfg.hideIdleSec;
    if (delay < 1) delay = 1;
    else if (delay > 60) delay = 60;
    if (now - s_lastActivity >= (DWORD)delay * 1000)
        CursorHide_Hide();
}

void CursorHide_OnKey(DWORD vk, BOOL injected)
{
    if (injected || !CursorHide_Enabled())
        return;
    if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU ||
        vk == VK_LSHIFT || vk == VK_RSHIFT ||
        vk == VK_LCONTROL || vk == VK_RCONTROL ||
        vk == VK_LMENU || vk == VK_RMENU ||
        vk == VK_LWIN || vk == VK_RWIN)
        return;
    if (!g_app.cfg.hideOnKeyboard || g_app.pickerActive ||
        g_app.menuOpen || g_app.modalOpen)
        return;
    CursorHide_Hide();
}

void CursorHide_OnMouseMove(int x, int y)
{
    int dx, dy;
    if (!s_hasPos)
    {
        s_anchorX = x;
        s_anchorY = y;
        s_hasPos = TRUE;
        return;
    }
    dx = x - s_anchorX;
    dy = y - s_anchorY;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (dx >= CH_MOVE_THRESHOLD || dy >= CH_MOVE_THRESHOLD)
    {
        CursorHide_Activity();
        s_anchorX = x;
        s_anchorY = y;
    }
}

void CursorHide_OnMouseActivity(void)
{
    CursorHide_Activity();
}

void CursorHide_Sync(void)
{
    POINT pt;
    if (GetCursorPos(&pt))
    {
        s_anchorX = pt.x;
        s_anchorY = pt.y;
        s_hasPos = TRUE;
    }
}

void CursorHide_Reset(void)
{
    CursorHide_Show();
    CursorHide_Init();
}

HCURSOR CursorHide_CurrentCursor(void)
{
    CURSORINFO ci;
    if (s_hidden)
    {
        /* The live cursor is now a transparent one; use the real shape we
         * copied just before hiding, exactly like the magnify effect does. */
        if (s_realCursor != NULL)
            return s_realCursor;
        if (s_saved && s_originals[0] != NULL)
            return s_originals[0];
        return NULL;
    }
    ZeroStruct(&ci, sizeof(ci));
    ci.cbSize = sizeof(ci);
    if (GetCursorInfo(&ci) && ci.hCursor != NULL)
        return ci.hCursor;
    return NULL;
}

void CursorHide_Shutdown(void)
{
    int i;
    CursorHide_Show();
    if (s_transparent != NULL)
    {
        DestroyCursor(s_transparent);
        s_transparent = NULL;
    }
    for (i = 0; i < CH_CURSOR_COUNT; i++)
    {
        if (s_originals[i] != NULL)
        {
            DestroyCursor(s_originals[i]);
            s_originals[i] = NULL;
        }
    }
    if (s_realCursor != NULL)
    {
        DestroyCursor(s_realCursor);
        s_realCursor = NULL;
    }
    s_saved = FALSE;
}
