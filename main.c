/* CursorSet - program entry, main window and message loop.
 * Custom EntryPoint bypasses the CRT. Windows XP compatible.
 */
#include "main.h"
#include "autoclick.h"
#include "autoclick_dialog.h"
#include "status.h"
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
#include "edge_barrier.h"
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

/* -------------------------------------------------------------------------
 * Low-level mouse hook state
 *
 * Wheel effects are the only feature driven by WH_MOUSE_LL; all other click
 * effects are polled. Keep the hook handle and its liveness bookkeeping in
 * one place so a silently dropped hook can be detected and reinstalled.
 * ------------------------------------------------------------------------- */
typedef struct
{
    HHOOK hook;
    DWORD lastCallbackTick;
    DWORD lastRetryTick;
    POINT lastCursorPos;
} MouseHookState;

static MouseHookState s_mouseHook;
static HHOOK g_keyHook = NULL;

/* -------------------------------------------------------------------------
 * Hotkey helpers
 * ------------------------------------------------------------------------- */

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

/* -------------------------------------------------------------------------
 * Low-level mouse hook: dispatch, capture modes, wheel effects, self-heal
 * ------------------------------------------------------------------------- */

static void MouseHook_NotifyCursorHide(WPARAM wParam, const MSLLHOOKSTRUCT *ms)
{
    if (wParam == WM_MOUSEMOVE)
    {
        CursorHide_OnMouseMove(ms->pt.x, ms->pt.y);
        GetCursorPos(&s_mouseHook.lastCursorPos);
    }
    else if (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN ||
             wParam == WM_MBUTTONDOWN || wParam == WM_XBUTTONDOWN ||
             wParam == WM_MOUSEWHEEL || wParam == WM_MOUSEHWHEEL)
    {
        CursorHide_OnMouseActivity();
    }
}

/* Returns TRUE when a capture mode consumed the event (do not forward it). */
static BOOL MouseHook_HandleCaptureModes(WPARAM wParam, const MSLLHOOKSTRUCT *ms)
{
    /* TrackPopupMenu needs its own mouse clicks. Never swallow input while
     * the tray menu or any modal dialog is open, even in annotation mode. */
    if (g_app.markMode && !g_app.menuOpen && !g_app.modalOpen)
    {
        if (wParam == WM_LBUTTONDOWN)
        {
            Marks_Begin(ms->pt.x, ms->pt.y);
            return TRUE;
        }
        if (wParam == WM_LBUTTONUP && Marks_IsDrawing())
        {
            Marks_End(ms->pt.x, ms->pt.y);
            return TRUE;
        }
        if (wParam == WM_MOUSEMOVE && Marks_IsDrawing())
            Marks_Move(ms->pt.x, ms->pt.y);
    }
    if (g_app.cfg.screenRuler)
    {
        if (wParam == WM_LBUTTONDOWN)
        {
            Ruler_Start(ms->pt.x, ms->pt.y);
            return TRUE;
        }
        if (wParam == WM_LBUTTONUP && Ruler_IsDragging())
        {
            Ruler_End();
            return TRUE;
        }
    }
    if (g_app.pickerActive && wParam == WM_LBUTTONDOWN &&
        Picker_HandleMouseDown())
        return TRUE;
    return FALSE;
}

static void MouseHook_HandleWheel(WPARAM wParam, const MSLLHOOKSTRUCT *ms)
{
    int delta;
    POINT pt;

    if (wParam != WM_MOUSEWHEEL || !g_app.cfg.clickFx)
        return;
    delta = (int)(short)HIWORD(ms->mouseData);
    if (delta == 0)
        return;
    /* MSLLHOOKSTRUCT.pt is in physical pixels; GetCursorPos matches the
     * virtual-screen coordinates used by the click-effect layers. */
    GetCursorPos(&pt);
    ClickEffects_Add(pt.x, pt.y, delta > 0 ? FX_WHEEL_UP : FX_WHEEL_DOWN);
}

static LRESULT CALLBACK MouseHookProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    MSLLHOOKSTRUCT *ms = (MSLLHOOKSTRUCT *)lParam;

    s_mouseHook.lastCallbackTick = GetTickCount();
    if (nCode < 0 || lParam == 0)
        return CallNextHookEx(s_mouseHook.hook, nCode, wParam, lParam);
    MouseHook_NotifyCursorHide(wParam, ms);
    if (MouseHook_HandleCaptureModes(wParam, ms))
        return 1;
    MouseHook_HandleWheel(wParam, ms);
    return CallNextHookEx(s_mouseHook.hook, nCode, wParam, lParam);
}

static void MouseHook_Install(void)
{
    s_mouseHook.hook = SetWindowsHookExW(WH_MOUSE_LL, MouseHookProc,
                                         g_app.hInst, 0);
    if (s_mouseHook.hook != NULL)
    {
        s_mouseHook.lastCallbackTick = GetTickCount();
        GetCursorPos(&s_mouseHook.lastCursorPos);
    }
}

static void MouseHook_Uninstall(void)
{
    if (s_mouseHook.hook != NULL)
    {
        UnhookWindowsHookEx(s_mouseHook.hook);
        s_mouseHook.hook = NULL;
    }
}

/* Windows silently drops a low-level hook when a callback exceeds
 * LowLevelHooksTimeout; SetWindowsHookEx can also fail at startup.
 * Only reinstall when there is evidence of real input without callbacks,
 * so an idle desktop never triggers a needless hook churn. */
static BOOL MouseHook_IsStale(DWORD now)
{
    LASTINPUTINFO lii;
    POINT pt;

    if (s_mouseHook.hook == NULL)
        return now - s_mouseHook.lastRetryTick >= 2000;
    if (s_mouseHook.lastCallbackTick == 0 ||
        (int)(now - s_mouseHook.lastCallbackTick) <= 5000)
        return FALSE;

    lii.cbSize = sizeof(lii);
    if (GetLastInputInfo(&lii) && (int)(now - lii.dwTime) < 3000)
        return TRUE;
    return GetCursorPos(&pt) &&
           (IntAbs(pt.x - s_mouseHook.lastCursorPos.x) > 4 ||
            IntAbs(pt.y - s_mouseHook.lastCursorPos.y) > 4);
}

static void MouseHook_CheckHealth(void)
{
    DWORD now = GetTickCount();
    if (!MouseHook_IsStale(now))
        return;
    s_mouseHook.lastRetryTick = now;
    MouseHook_Uninstall();
    MouseHook_Install();
}

/* -------------------------------------------------------------------------
 * Low-level keyboard hook: only feeds CursorHide idle/keyboard detection.
 * Hotkeys and key visualization are polled instead (see PollKeyboard).
 * ------------------------------------------------------------------------- */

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

/* -------------------------------------------------------------------------
 * Polled hotkeys and key visualization
 * ------------------------------------------------------------------------- */

static DWORD g_lastCtrlTick = 0;
static BYTE s_pollKey[256];

/* Keyboard state is polled once per tick. Low-level hooks work differently on
   XP and double-deliver events, which made a single Ctrl count as a double. */
static void PollKeyboard(void)
{
    int vk;
    /* Ctrl+Alt only. Ctrl+Shift+Alt is reserved for the app hotkeys
     * (including lock-follow), so pressing those never lights up locate. */
    g_app.trackMouseHeld = g_app.cfg.trackMouse && !g_app.menuOpen &&
                           !g_app.modalOpen && CurrentHotkeyMods() == 5;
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

/* -------------------------------------------------------------------------
 * Main window and per-tick updates
 * ------------------------------------------------------------------------- */

static DWORD s_particleTick = 0;

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_DISPLAYCHANGE:
        EffectDpi_Reset();
        CursorWrap_UpdateMonitors();
        CursorWrap_ResetState();
        EdgeBarrier_UpdateMonitors();
        EdgeBarrier_ResetState();
        return 0;

    case WM_DPICHANGED:
        EffectDpi_Reset();
        EdgeBarrier_UpdateMonitors();
        EdgeBarrier_ResetState();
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
        MouseHook_CheckHealth();
        /* Cursor-boundary features are polled after input settles; keep wrap
         * before barrier so a wrap jump is not mistaken for a slow crossing. */
        CursorWrap_Poll();
        EdgeBarrier_Poll();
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
        AutoClick_Shutdown();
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

/* -------------------------------------------------------------------------
 * Startup, single-instance guard and message loop
 * ------------------------------------------------------------------------- */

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
