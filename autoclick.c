/* Auto-click runtime state machine. The settings dialog is separate. */
#include "main.h"
#include "autoclick.h"
#include "status.h"
#include "clickfx.h"
#include "lang.h"

static DWORD s_autoNextTick = 0;
static int s_autoRemaining = 0;
static DWORD s_autoCountdownEnd = 0;
static int s_autoCountdownShown = 0;
static int s_autoSubLeft = 0;
static DWORD s_autoSubNextTick = 0;
static BOOL s_autoStopWhenDone = FALSE;
static BOOL s_autoHasPendingUp = FALSE;
static DWORD s_autoUpTick = 0;
static DWORD s_autoUpFlag = 0;

static void AutoClick_CountdownBalloon(int sec)
{
    WCHAR text[8];
    text[0] = (WCHAR)(L'0' + sec);
    text[1] = 0;
    Status_Balloon(text);
}

static void AutoClick_GetFlags(DWORD *down, DWORD *up, int *kind)
{
    switch (g_app.cfg.autoButton)
    {
    case 1:
        *down = MOUSEEVENTF_RIGHTDOWN;
        *up = MOUSEEVENTF_RIGHTUP;
        *kind = FX_RIGHT;
        break;
    case 2:
        *down = MOUSEEVENTF_MIDDLEDOWN;
        *up = MOUSEEVENTF_MIDDLEUP;
        *kind = FX_MIDDLE;
        break;
    default:
        *down = MOUSEEVENTF_LEFTDOWN;
        *up = MOUSEEVENTF_LEFTUP;
        *kind = FX_LEFT;
        break;
    }
}

static void AutoClick_SendUp(void)
{
    if (s_autoUpFlag == 0)
        return;
    mouse_event(s_autoUpFlag, 0, 0, 0, 0);
    s_autoUpFlag = 0;
}

static void AutoClick_StartOne(DWORD now)
{
    DWORD down, up;
    int kind;
    AutoClick_GetFlags(&down, &up, &kind);
    mouse_event(down, 0, 0, 0, 0);
    s_autoUpFlag = up;
    ClickEffects_Add(g_app.cursorX, g_app.cursorY, kind);
    if (g_app.cfg.autoHoldMs > 0)
    {
        s_autoHasPendingUp = TRUE;
        s_autoUpTick = now + (DWORD)g_app.cfg.autoHoldMs;
    }
    else
    {
        AutoClick_SendUp();
        s_autoHasPendingUp = FALSE;
    }
}

static void AutoClick_ClearRunState(void)
{
    if (s_autoHasPendingUp)
        AutoClick_SendUp();
    s_autoHasPendingUp = FALSE;
    s_autoCountdownEnd = 0;
    s_autoCountdownShown = 0;
    s_autoSubLeft = 0;
    s_autoSubNextTick = 0;
    s_autoStopWhenDone = FALSE;
    s_autoNextTick = 0;
}

void AutoClick_Stop(void)
{
    if (!g_app.autoRunning)
        return;
    g_app.autoRunning = FALSE;
    AutoClick_ClearRunState();
    Status_HotkeyBalloon(UI(AUTO_STOPPED), g_app.cfg.autoHotkeyMod,
                         g_app.cfg.autoHotkeyVk, UI(HINT_START));
}

void AutoClick_Toggle(void)
{
    if (g_app.autoRunning)
    {
        AutoClick_Stop();
        return;
    }
    AutoClick_ClearRunState();
    s_autoRemaining = g_app.cfg.autoCount;
    g_app.autoRunning = TRUE;
    if (g_app.cfg.autoCountdown)
    {
        s_autoCountdownEnd = GetTickCount() + 3000;
        s_autoCountdownShown = 3;
        AutoClick_CountdownBalloon(3);
    }
    else
    {
        s_autoNextTick = GetTickCount() + (DWORD)g_app.cfg.autoInterval;
        Status_HotkeyBalloon(UI(AUTO_STARTED), g_app.cfg.autoHotkeyMod,
                             g_app.cfg.autoHotkeyVk, UI(HINT_STOP));
    }
}

void AutoClick_ConfigChanged(void)
{
    if (!g_app.autoRunning)
        return;
    AutoClick_ClearRunState();
    s_autoRemaining = g_app.cfg.autoCount;
    s_autoNextTick = GetTickCount() + (DWORD)g_app.cfg.autoInterval;
}

void AutoClick_Shutdown(void)
{
    AutoClick_ClearRunState();
}

void AutoClick_Tick(void)
{
    DWORD now;
    int sec;
    if (!g_app.autoRunning)
        return;
    if (g_app.menuOpen || g_app.modalOpen)
    {
        AutoClick_Stop();
        return;
    }
    now = GetTickCount();

    if (s_autoHasPendingUp && (int)(now - s_autoUpTick) >= 0)
    {
        AutoClick_SendUp();
        s_autoHasPendingUp = FALSE;
    }
    if (s_autoStopWhenDone && s_autoSubLeft == 0 && !s_autoHasPendingUp)
    {
        AutoClick_Stop();
        return;
    }

    if (s_autoCountdownEnd != 0)
    {
        if ((int)(now - s_autoCountdownEnd) >= 0)
        {
            s_autoCountdownEnd = 0;
            s_autoNextTick = now;
            Status_HotkeyBalloon(UI(START), g_app.cfg.autoHotkeyMod,
                                 g_app.cfg.autoHotkeyVk, UI(HINT_STOP));
            return;
        }
        sec = (int)(s_autoCountdownEnd - now + 999) / 1000;
        if (sec > 3)
            sec = 3;
        if (sec < 1)
            sec = 1;
        if (sec != s_autoCountdownShown)
        {
            s_autoCountdownShown = sec;
            AutoClick_CountdownBalloon(sec);
        }
        return;
    }

    if (s_autoSubLeft > 0 && !s_autoHasPendingUp &&
        (int)(now - s_autoSubNextTick) >= 0)
    {
        AutoClick_StartOne(now);
        s_autoSubLeft--;
        s_autoSubNextTick = now + 70;
        return;
    }

    if (s_autoNextTick == 0 || (int)(now - s_autoNextTick) < 0)
        return;
    if (s_autoHasPendingUp || s_autoSubLeft > 0)
    {
        s_autoNextTick = now;
        return;
    }

    s_autoNextTick = now + (DWORD)g_app.cfg.autoInterval;
    AutoClick_StartOne(now);
    s_autoSubLeft = g_app.cfg.autoPattern;
    s_autoSubNextTick = now + 70;
    if (s_autoRemaining > 0)
    {
        s_autoRemaining--;
        if (s_autoRemaining <= 0)
            s_autoStopWhenDone = TRUE;
    }
}
