/* CursorSet - program entry, main window and message loop.
 * Custom EntryPoint bypasses the CRT. Windows XP compatible.
 */
#include "main.h"
#include "autoclick_dialog.h"
#include "config.h"
#include "tray.h"
#include "overlay.h"
#include "particles.h"
#include "particle_window.h"
#include "effect_window.h"
#include "ruler.h"
#include "mark.h"
#include "blend.h"
#include "particle_render.h"
#include "cursor_zoom.h"
#include "cursor_wrap.h"
#include "cursor_hide.h"
#include "clickfx.h"
#include "spotlight.h"
#include "color_picker.h"
#include "keyviz.h"
#include "window_reveal.h"
#include "about.h"
#include "util.h"
#include "lang.h"

App g_app;

static HHOOK g_mouseHook = NULL;
static HHOOK g_keyHook = NULL;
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

static void AutoClick_Balloon(const WCHAR *text)
{
    NOTIFYICONDATAW nid;
    if (g_app.hwndMain == NULL)
        return;
    ZeroStruct(&nid, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_app.hwndMain;
    nid.uID = TRAY_ID;
    nid.uFlags = NIF_INFO;
    WcsCpy(nid.szInfoTitle, APP_TITLE);
    WcsCpy(nid.szInfo, text);
    nid.dwInfoFlags = NIIF_INFO;
    nid.uTimeout = 5000;
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

/* Append " (Press X to ...)" to a status balloon so the user knows which
 * key toggles the feature back. If the hotkey was cleared, point to the menu. */
void Status_HotkeyBalloon(const WCHAR *action, int mod, int vk,
                          const WCHAR *hint)
{
    WCHAR key[64];
    WCHAR text[192];
    if (vk == 0)
    {
        AutoClick_Balloon(action);
        return;
    }
    FormatHotkey(key, mod, vk);
    text[0] = 0;
    WcsCat(text, action);
    WcsCat(text, L" (");
    WcsCat(text, key);
    WcsCat(text, L" ");
    WcsCat(text, hint);
    WcsCat(text, L")");
    AutoClick_Balloon(text);
}

static void AutoClick_CountdownBalloon(int sec)
{
    WCHAR text[8];
    text[0] = (WCHAR)(L'0' + sec);
    text[1] = 0;
    AutoClick_Balloon(text);
}

void LockFollow_Toggle(void)
{
    POINT pt;
    if (!g_app.lockFollow)
    {
        GetCursorPos(&pt);
        g_app.lockX = pt.x;
        g_app.lockY = pt.y;
        g_app.lockFollow = TRUE;
        Status_HotkeyBalloon(UI(LOCKED), g_app.cfg.lockHotkeyMod,
                             g_app.cfg.lockHotkeyVk, UI(HINT_UNLOCK));
    }
    else
    {
        g_app.lockFollow = FALSE;
        Status_HotkeyBalloon(UI(UNLOCKED), g_app.cfg.lockHotkeyMod,
                             g_app.cfg.lockHotkeyVk, UI(HINT_LOCK));
    }
}

static int CurrentHotkeyMods(void)
{
    int m = 0;
    if ((GetAsyncKeyState(VK_LCONTROL) & 0x8000) ||
        (GetAsyncKeyState(VK_RCONTROL) & 0x8000))
        m |= 1;
    if ((GetAsyncKeyState(VK_LSHIFT) & 0x8000) ||
        (GetAsyncKeyState(VK_RSHIFT) & 0x8000))
        m |= 2;
    if ((GetAsyncKeyState(VK_LMENU) & 0x8000) ||
        (GetAsyncKeyState(VK_RMENU) & 0x8000))
        m |= 4;
    return m;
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

static void AutoClick_Tick(void)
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

static LRESULT CALLBACK MouseHookProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    MSLLHOOKSTRUCT *ms = (MSLLHOOKSTRUCT *)lParam;

    if (nCode < 0 || lParam == 0)
        return CallNextHookEx(g_mouseHook, nCode, wParam, lParam);
    if (wParam == WM_MOUSEMOVE)
        CursorHide_OnMouseMove(ms->pt.x, ms->pt.y);
    else if (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN ||
             wParam == WM_MBUTTONDOWN || wParam == WM_XBUTTONDOWN ||
             wParam == WM_MOUSEWHEEL || wParam == WM_MOUSEHWHEEL)
        CursorHide_OnMouseActivity();
    /* TrackPopupMenu needs its own mouse clicks. Never swallow input while
     * the tray menu or any modal dialog is open, even in annotation mode. */
    if (g_app.markMode && !g_app.menuOpen && !g_app.modalOpen)
    {
        if (wParam == WM_LBUTTONDOWN)
        {
            Marks_Begin(ms->pt.x, ms->pt.y);
            return 1;
        }
        if (wParam == WM_LBUTTONUP && Marks_IsDrawing())
        {
            Marks_End(ms->pt.x, ms->pt.y);
            return 1;
        }
        if (wParam == WM_MOUSEMOVE && Marks_IsDrawing())
            Marks_Move(ms->pt.x, ms->pt.y);
    }
    if (g_app.cfg.screenRuler)
    {
        if (wParam == WM_LBUTTONDOWN)
        {
            Ruler_Start(ms->pt.x, ms->pt.y);
            return 1;
        }
        if (wParam == WM_LBUTTONUP && Ruler_IsDragging())
        {
            Ruler_End();
            return 1;
        }
    }
    if (g_app.pickerActive && wParam == WM_LBUTTONDOWN)
    {
        if (Picker_HandleMouseDown())
            return 1;
    }
    if (wParam == WM_MOUSEWHEEL)
    {
        int delta = (int)(short)HIWORD(ms->mouseData);
        if (g_app.cfg.clickFx)
        {
            POINT pt;
            GetCursorPos(&pt);
            if (delta > 0)
                ClickEffects_Add(pt.x, pt.y, FX_WHEEL_UP);
            else if (delta < 0)
                ClickEffects_Add(pt.x, pt.y, FX_WHEEL_DOWN);
        }
    }
    return CallNextHookEx(g_mouseHook, nCode, wParam, lParam);
}

void MouseHook_Install(void)
{
    g_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, MouseHookProc, g_app.hInst, 0);
}

void MouseHook_Uninstall(void)
{
    if (g_mouseHook != NULL)
    {
        UnhookWindowsHookEx(g_mouseHook);
        g_mouseHook = NULL;
    }
}

static LRESULT CALLBACK KeyboardHookProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode >= 0 && lParam != 0 &&
        (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN))
    {
        KBDLLHOOKSTRUCT *ks = (KBDLLHOOKSTRUCT *)lParam;
        CursorHide_OnKey(ks->vkCode, (ks->flags & LLKHF_INJECTED) != 0);
    }
    return CallNextHookEx(g_keyHook, nCode, wParam, lParam);
}

static void KeyboardHook_Install(void)
{
    g_keyHook = SetWindowsHookExW(WH_KEYBOARD_LL, KeyboardHookProc, g_app.hInst, 0);
}

static void KeyboardHook_Uninstall(void)
{
    if (g_keyHook != NULL)
    {
        UnhookWindowsHookEx(g_keyHook);
        g_keyHook = NULL;
    }
}

static DWORD g_lastCtrlTick = 0;
static BYTE s_pollKey[256];

/* Keyboard state is polled once per tick. Low-level hooks work differently on
   XP and double-deliver events, which made a single Ctrl count as a double. */
static void PollKeyboard(void)
{
    int vk;
    for (vk = 0x08; vk < 0x100; vk++)
    {
        BOOL down, was;
        if (vk == VK_CONTROL || vk == VK_SHIFT || vk == VK_MENU)
            continue; /* generic modifiers duplicate the left/right keys */
        down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        was = s_pollKey[vk] != 0;
        if (down == was)
            continue;
        s_pollKey[vk] = (BYTE)down;
        KeyViz_OnKey(vk, down);
        if (!down)
            continue;
        if (vk == VK_ESCAPE)
        {
            if (g_app.markMode && !g_app.menuOpen && !g_app.modalOpen)
            {
                Tray_Command(IDM_MARK_MODE);
                continue;
            }
            if (g_app.autoRunning)
                AutoClick_Stop();
            if (g_app.pickerActive)
                Picker_Cancel();
            continue;
        }
        if (!g_app.modalOpen && vk == g_app.cfg.autoHotkeyVk &&
            CurrentHotkeyMods() == g_app.cfg.autoHotkeyMod)
        {
            if (g_app.cfg.autoHotkeyMod & 1)
                g_lastCtrlTick = 0;
            AutoClick_Toggle();
            continue;
        }
        if (!g_app.menuOpen && !g_app.modalOpen &&
            vk == g_app.cfg.menuHotkeyVk &&
            CurrentHotkeyMods() == g_app.cfg.menuHotkeyMod)
        {
            Tray_ShowMenu();
            continue;
        }
        if (!g_app.menuOpen && !g_app.modalOpen &&
            vk == g_app.cfg.markHotkeyVk &&
            CurrentHotkeyMods() == g_app.cfg.markHotkeyMod)
        {
            Tray_Command(IDM_MARK_MODE);
            continue;
        }
        if (g_app.markMode && !g_app.menuOpen && !g_app.modalOpen &&
            vk == 'Z' && (CurrentHotkeyMods() & 1))
        {
            Marks_Undo();
            continue;
        }
        if (!g_app.modalOpen && vk == g_app.cfg.lockHotkeyVk &&
            CurrentHotkeyMods() == g_app.cfg.lockHotkeyMod)
        {
            LockFollow_Toggle();
            continue;
        }
        if (!g_app.modalOpen && vk == g_app.cfg.rulerHotkeyVk &&
            CurrentHotkeyMods() == g_app.cfg.rulerHotkeyMod)
        {
            Tray_Command(IDM_RULER);
            continue;
        }
        if (g_app.cfg.locateCtrl &&
            (vk == VK_LCONTROL || vk == VK_RCONTROL))
        {
            DWORD now = GetTickCount();
            if (g_lastCtrlTick != 0 && now - g_lastCtrlTick <= 600)
            {
                g_app.locateUntil = now + 3000;
                g_lastCtrlTick = 0;
            }
            else
                g_lastCtrlTick = now;
        }
    }
}

static DWORD s_particleTick = 0;

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_DISPLAYCHANGE:
        EffectDpi_Reset();
        CursorWrap_UpdateMonitors();
        CursorWrap_ResetState();
        return 0;

    case WM_DPICHANGED:
        EffectDpi_Reset();
        return 0;

    case WM_APP_TRAY:
        if (lp == WM_RBUTTONUP || lp == WM_LBUTTONDBLCLK)
            Tray_ShowMenu();
        return 0;

    case WM_APP_TICK:
    {
        DWORD now = GetTickCount();
        int dt = (s_particleTick == 0) ? 16 : (int)(now - s_particleTick);
        if (dt < 1)
            dt = 1;
        if (dt > 100)
            dt = 100;
        s_particleTick = now;
        CursorWrap_Poll();
        CursorHide_Poll();
        Particles_Update(dt);
        PollKeyboard();
        AutoClick_Tick();
        ParticleWindows_Update();
        Ruler_Tick();
        Marks_Tick();
        EffectWindows_Update();
        WindowReveal_Update();
        return 0;
    }

    case WM_COMMAND:
        Tray_Command(LOWORD(wp));
        return 0;

    case WM_DESTROY:
        AutoClick_ClearRunState();
        g_app.autoRunning = FALSE;
        if (g_app.hStopEvent != NULL)
            SetEvent(g_app.hStopEvent);
        if (g_app.hThread != NULL)
        {
            WaitForSingleObject(g_app.hThread, 1000);
            CloseHandle(g_app.hThread);
            g_app.hThread = NULL;
        }
        if (g_app.hStopEvent != NULL)
        {
            CloseHandle(g_app.hStopEvent);
            g_app.hStopEvent = NULL;
        }
        Tray_Remove();
        Overlay_Destroy();
        PostQuitMessage(0);
        return 0;

    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static BOOL RegisterMainClass(HINSTANCE hInst)
{
    WNDCLASSW wc;
    ZeroStruct(&wc, sizeof(wc));
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = APP_CLASS;
    return RegisterClassW(&wc) != 0;
}

static HANDLE g_hSingleMutex = NULL;

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrev, LPSTR cmd, int show)
{
    MSG msg;
    (void)hPrev;
    (void)cmd;
    (void)show;

    ZeroStruct(&g_app, sizeof(g_app));
    g_app.hInst = hInstance;
    g_app.running = TRUE;
    g_app.cfg.particleOn = TRUE;

    g_hSingleMutex = CreateMutexW(NULL, TRUE, L"CursorSet_SingleInstance");
    if (g_hSingleMutex != NULL && GetLastError() == ERROR_ALREADY_EXISTS)
    {
        HWND existing = FindWindowW(APP_CLASS, APP_TITLE);
        if (existing == NULL)
            existing = FindWindowW(APP_CLASS, NULL);
        if (existing != NULL)
            PostMessageW(existing, WM_APP_TRAY, 0, WM_RBUTTONUP);
        CloseHandle(g_hSingleMutex);
        g_hSingleMutex = NULL;
        return 0;
    }

    Config_Init();
    Config_Load();
    CursorHide_Init();
    Render_RecoverSystemCursors();

    if (!RegisterMainClass(hInstance))
        return 1;
    g_app.hwndMain = CreateWindowExW(0, APP_CLASS, APP_TITLE, WS_POPUP, 0, 0, 1, 1, NULL, NULL, hInstance, NULL);
    if (g_app.hwndMain == NULL)
        return 1;

    if (!Overlay_Create())
        return 1;
    Tray_Add();

    g_app.hStopEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (g_app.hStopEvent != NULL)
        g_app.hThread = CreateThread(NULL, 0, ParticleThread, NULL, 0, NULL);

    MouseHook_Install();
    KeyboardHook_Install();

    while (GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    CursorHide_Shutdown();
    MouseHook_Uninstall();
    KeyboardHook_Uninstall();
    if (g_hSingleMutex != NULL)
    {
        ReleaseMutex(g_hSingleMutex);
        CloseHandle(g_hSingleMutex);
        g_hSingleMutex = NULL;
    }
    return (int)msg.wParam;
}

typedef BOOL (WINAPI *PFN_SetProcessDpiAwarenessContext)(void *);
typedef BOOL (WINAPI *PFN_SetProcessDPIAware)(void);

static void InitDpiAwareness(void)
{
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    PFN_SetProcessDpiAwarenessContext pContext;
    PFN_SetProcessDPIAware pAware;
    if (user32 == NULL)
        return;
    pContext = (PFN_SetProcessDpiAwarenessContext)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
    if (pContext != NULL && pContext((void *)(size_t)-4))
        return;
    pAware = (PFN_SetProcessDPIAware)GetProcAddress(user32, "SetProcessDPIAware");
    if (pAware != NULL)
        pAware();
}

void EntryPoint(void)
{
    STARTUPINFOW si;
    HINSTANCE hInstance;
    int nCmdShow;
    int result;

    InitDpiAwareness();
    GetStartupInfoW(&si);
    hInstance = GetModuleHandleW(NULL);
    nCmdShow = (si.dwFlags & STARTF_USESHOWWINDOW) ? si.wShowWindow : SW_SHOWDEFAULT;
    result = WinMain(hInstance, NULL, NULL, nCmdShow);
    ExitProcess((UINT)result);
}
