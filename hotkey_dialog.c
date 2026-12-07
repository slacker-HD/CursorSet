/* Hotkey settings dialog: configure all global hotkeys in one place.
 * Pure Win32, no CRT. */
#include <stddef.h>
#include "main.h"
#include "config.h"
#include "hotkey_dialog.h"
#include "util.h"
#include "lang.h"

/* Control IDs are kept contiguous so every hotkey row can use one loop. */
#define LBL_AUTO       1001
#define BTN_AUTO       1011
#define LBL_NAME_BASE  1021
#define LBL_HINT       1030

#define SLOT_AUTO  0
#define SLOT_LOCK  1
#define SLOT_RULER 2
#define SLOT_MARK  3
#define SLOT_MENU  4
#define SLOT_COUNT 5

static const int s_modOffsets[SLOT_COUNT] = {
    offsetof(Config, autoHotkeyMod), offsetof(Config, lockHotkeyMod),
    offsetof(Config, rulerHotkeyMod), offsetof(Config, markHotkeyMod),
    offsetof(Config, menuHotkeyMod)};
static const int s_vkOffsets[SLOT_COUNT] = {
    offsetof(Config, autoHotkeyVk), offsetof(Config, lockHotkeyVk),
    offsetof(Config, rulerHotkeyVk), offsetof(Config, markHotkeyVk),
    offsetof(Config, menuHotkeyVk)};

#define CLIENT_W 520
#define CLIENT_H 302
#define DLG_STYLE (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU)
#define DLG_EXSTYLE (WS_EX_DLGMODALFRAME | WS_EX_TOPMOST)

static BOOL s_classRegistered = FALSE;
static int s_captureSlot = -1;
static DWORD s_captureEnd = 0;
static int s_oldMods[SLOT_COUNT];
static int s_oldVks[SLOT_COUNT];

static int *SlotMod(int slot)
{
    return (int *)((BYTE *)&g_app.cfg + s_modOffsets[slot]);
}

static int *SlotVk(int slot)
{
    return (int *)((BYTE *)&g_app.cfg + s_vkOffsets[slot]);
}

static void SnapshotHotkeys(void)
{
    int i;
    for (i = 0; i < SLOT_COUNT; i++)
    {
        s_oldMods[i] = *SlotMod(i);
        s_oldVks[i] = *SlotVk(i);
    }
}

static void RestoreHotkeys(void)
{
    int i;
    for (i = 0; i < SLOT_COUNT; i++)
    {
        *SlotMod(i) = s_oldMods[i];
        *SlotVk(i) = s_oldVks[i];
    }
}

static BOOL IsModifierVk(int vk)
{
    return vk == VK_CONTROL || vk == VK_SHIFT || vk == VK_MENU ||
           vk == VK_LCONTROL || vk == VK_RCONTROL ||
           vk == VK_LSHIFT || vk == VK_RSHIFT ||
           vk == VK_LMENU || vk == VK_RMENU;
}

static void RefreshLabels(HWND hwnd)
{
    WCHAR text[64];
    int i;
    for (i = 0; i < SLOT_COUNT; i++)
    {
        FormatHotkey(text, *SlotMod(i), *SlotVk(i));
        SetWindowTextW(GetDlgItem(hwnd, LBL_AUTO + i), text);
    }
}

static void StopCapture(void)
{
    s_captureSlot = -1;
    s_captureEnd = 0;
}

/* Return the slot already using this combination, or -1 if free. */
static int FindConflict(int slot, int mod, int vk)
{
    int i;
    if (vk == 0)
        return -1;
    for (i = 0; i < SLOT_COUNT; i++)
    {
        if (i == slot)
            continue;
        if (*SlotVk(i) == vk && *SlotMod(i) == mod)
            return i;
    }
    return -1;
}

static LRESULT CALLBACK DlgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    int vk, mod, used, btn, i;

    switch (msg)
    {
    case WM_CREATE:
        SnapshotHotkeys();
        for (i = 0; i < SLOT_COUNT; i++)
        {
            int y = 20 + i * 36;
            MakeControl(hwnd, 0, L"STATIC", LangText(LANG_HOTKEY_AUTO + i), 0,
                        16, y, 150, 18, LBL_NAME_BASE + i);
            MakeControl(hwnd, 0, L"STATIC", L"", SS_LEFT, 176, y, 190, 18,
                        LBL_AUTO + i);
            MakeControl(hwnd, 0, L"BUTTON", UI(BTN_SET),
                        WS_TABSTOP | BS_PUSHBUTTON, 376, y - 4, 80, 24,
                        BTN_AUTO + i);
        }

        MakeControl(hwnd, 0, L"STATIC", UI(HOTKEY_HINT), 0, 16, 204, 474, 32,
                    LBL_HINT);

        MakeControl(hwnd, 0, L"BUTTON", UI(OK), WS_TABSTOP | BS_DEFPUSHBUTTON,
                    280, 252, 80, 28, IDOK);
        MakeControl(hwnd, 0, L"BUTTON", UI(CANCEL), WS_TABSTOP | BS_PUSHBUTTON,
                    370, 252, 80, 28, IDCANCEL);

        RefreshLabels(hwnd);
        return 0;

    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (s_captureSlot < 0)
            break;
        vk = (int)(wp & 0xffu);
        if (vk == VK_ESCAPE)
        {
            StopCapture();
            RefreshLabels(hwnd);
            return 0;
        }
        if (vk == VK_DELETE)
        {
            *SlotMod(s_captureSlot) = 0;
            *SlotVk(s_captureSlot) = 0;
            StopCapture();
            RefreshLabels(hwnd);
            return 0;
        }
        if (IsModifierVk(vk))
            return 0;
        mod = 0;
        if ((GetKeyState(VK_LCONTROL) & 0x8000) ||
            (GetKeyState(VK_RCONTROL) & 0x8000))
            mod |= 1;
        if ((GetKeyState(VK_LSHIFT) & 0x8000) ||
            (GetKeyState(VK_RSHIFT) & 0x8000))
            mod |= 2;
        if ((GetKeyState(VK_LMENU) & 0x8000) ||
            (GetKeyState(VK_RMENU) & 0x8000))
            mod |= 4;
        used = FindConflict(s_captureSlot, mod, vk);
        if (used >= 0)
        {
            MessageBoxW(hwnd, UI(HOTKEY_CONFLICT), APP_TITLE,
                        MB_OK | MB_ICONWARNING);
            StopCapture();
            RefreshLabels(hwnd);
            return 0;
        }
        *SlotMod(s_captureSlot) = mod;
        *SlotVk(s_captureSlot) = vk;
        StopCapture();
        RefreshLabels(hwnd);
        return 0;

    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)wp, GetSysColor(COLOR_BTNTEXT));
        SetBkMode((HDC)wp, TRANSPARENT);
        return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);

    case WM_COMMAND:
        btn = LOWORD(wp);
        for (i = 0; i < SLOT_COUNT; i++)
        {
            if (btn != BTN_AUTO + i)
                continue;
            s_captureSlot = i;
            s_captureEnd = GetTickCount() + 5000;
            SetWindowTextW(GetDlgItem(hwnd, LBL_AUTO + i), UI(PRESS_KEY));
            SetFocus(hwnd);
            return 0;
        }
        if (btn == IDOK)
        {
            StopCapture();
            Config_Save();
            DestroyWindow(hwnd);
            return 0;
        }
        if (btn == IDCANCEL)
        {
            RestoreHotkeys();
            StopCapture();
            DestroyWindow(hwnd);
            return 0;
        }
        break;

    case WM_CLOSE:
        RestoreHotkeys();
        StopCapture();
        DestroyWindow(hwnd);
        return 0;

    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void Hotkeys_ShowOptions(void)
{
    WNDCLASSW wc;
    HWND hwnd;
    MSG msg;
    RECT rc;
    int w, h, x, y;

    if (!s_classRegistered)
    {
        ZeroStruct(&wc, sizeof(wc));
        wc.lpfnWndProc = DlgProc;
        wc.hInstance = g_app.hInst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
        wc.lpszClassName = L"CursorSetHotkeyDlg";
        if (RegisterClassW(&wc) == 0)
            return;
        s_classRegistered = TRUE;
    }

    rc.left = 0;
    rc.top = 0;
    rc.right = CLIENT_W;
    rc.bottom = CLIENT_H;
    AdjustWindowRectEx(&rc, DLG_STYLE, FALSE, DLG_EXSTYLE);
    w = rc.right - rc.left;
    h = rc.bottom - rc.top;
    x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;

    g_app.modalOpen = TRUE;
    hwnd = CreateWindowExW(DLG_EXSTYLE, L"CursorSetHotkeyDlg", UI(HOTKEYS),
                           DLG_STYLE, x, y, w, h,
                           g_app.hwndMain, NULL, g_app.hInst, NULL);
    if (hwnd == NULL)
    {
        g_app.modalOpen = FALSE;
        return;
    }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetForegroundWindow(hwnd);

    while (IsWindow(hwnd) && GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        if (s_captureSlot >= 0 && GetTickCount() >= s_captureEnd)
        {
            StopCapture();
            RefreshLabels(hwnd);
        }
        if (s_captureSlot >= 0 &&
            (msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN ||
             msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP))
        {
            DispatchMessageW(&msg);
            continue;
        }
        if (!IsDialogMessageW(hwnd, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    StopCapture();
    g_app.modalOpen = FALSE;
}
