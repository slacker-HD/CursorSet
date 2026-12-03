/* Unified auto-click settings dialog. Pure Win32, no CRT. */
#include "main.h"
#include "config.h"
#include "autoclick_dialog.h"
#include "util.h"
#include "lang.h"

#define ED_INTERVAL   1001
#define ED_COUNT      1002
#define ED_HOLD       1003
#define CB_BUTTON     1004
#define CB_PATTERN    1005
#define CHK_COUNTDOWN 1006
#define BTN_HOTKEY    1007
#define LBL_HOTKEY    1008

#define CLIENT_W 380
#define CLIENT_H 280
#define DLG_STYLE (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU)
#define DLG_EXSTYLE (WS_EX_DLGMODALFRAME | WS_EX_TOPMOST)

static BOOL s_classRegistered = FALSE;
static BOOL s_capturing = FALSE;
static DWORD s_captureEnd = 0;

static BOOL IsModifierVk(int vk)
{
    return vk == VK_CONTROL || vk == VK_SHIFT || vk == VK_MENU ||
           vk == VK_LCONTROL || vk == VK_RCONTROL ||
           vk == VK_LSHIFT || vk == VK_RSHIFT ||
           vk == VK_LMENU || vk == VK_RMENU;
}

static void IntToW(WCHAR *out, int v)
{
    WCHAR tmp[16];
    int n = 0;
    if (v == 0)
        tmp[n++] = L'0';
    while (v > 0)
    {
        tmp[n++] = (WCHAR)(L'0' + (v % 10));
        v /= 10;
    }
    while (n > 0)
        *out++ = tmp[--n];
    *out = 0;
}

static int ParseNum(HWND dlg, int id, int def, int minv, int maxv, BOOL *bad)
{
    WCHAR buf[32];
    int v = 0;
    int i = 0;
    if (GetDlgItemTextW(dlg, id, buf, 32) <= 0)
    {
        *bad = TRUE;
        return def;
    }
    while (buf[i] != 0)
    {
        if (buf[i] < L'0' || buf[i] > L'9')
        {
            *bad = TRUE;
            return def;
        }
        v = v * 10 + (buf[i] - L'0');
        if (v > maxv)
        {
            *bad = TRUE;
            return def;
        }
        i++;
    }
    if (v < minv)
    {
        *bad = TRUE;
        return def;
    }
    return v;
}

static void FormatHotkey(WCHAR out[64], int mod, int vk)
{
    WCHAR key[32];
    UINT scan;
    out[0] = 0;
    if (mod & 1)
        WcsCat(out, L"Ctrl+");
    if (mod & 2)
        WcsCat(out, L"Shift+");
    if (mod & 4)
        WcsCat(out, L"Alt+");
    scan = (MapVirtualKeyW((UINT)vk, 0) & 0xffu) << 16;
    if (scan == 0 || !GetKeyNameTextW((LONG)scan, key, 32))
        WcsCpy(key, L"?");
    WcsCat(out, key);
}

static void RefreshHotkeyLabel(HWND hwnd)
{
    WCHAR label[64];
    FormatHotkey(label, g_app.cfg.autoHotkeyMod, g_app.cfg.autoHotkeyVk);
    SetWindowTextW(GetDlgItem(hwnd, LBL_HOTKEY), label);
}

static HWND MakeControl(HWND parent, DWORD exStyle, const WCHAR *cls,
                        const WCHAR *text, DWORD style,
                        int x, int y, int w, int h, int id)
{
    HWND ctrl = CreateWindowExW(exStyle, cls, text, WS_CHILD | WS_VISIBLE | style,
                                x, y, w, h, parent, (HMENU)(UINT_PTR)id,
                                g_app.hInst, NULL);
    if (ctrl != NULL)
        SendMessageW(ctrl, WM_SETFONT,
                     (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    return ctrl;
}

static void StopCapture(void)
{
    s_capturing = FALSE;
    s_captureEnd = 0;
}

static LRESULT CALLBACK DlgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    WCHAR num[32];
    BOOL bad = FALSE;
    int interval, count, hold, v, vk, mod;
    HWND ctrl;

    switch (msg)
    {
    case WM_CREATE:
        MakeControl(hwnd, 0, L"STATIC", UI(DLG_KEY), 0,
                    16, 20, 150, 18, 101);
        ctrl = MakeControl(hwnd, 0, L"COMBOBOX", L"",
                           WS_TABSTOP | CBS_DROPDOWNLIST | CBS_HASSTRINGS,
                           180, 16, 170, 100, CB_BUTTON);
        SendMessageW(ctrl, CB_ADDSTRING, 0, (LPARAM)UI(BTN_LEFT));
        SendMessageW(ctrl, CB_ADDSTRING, 0, (LPARAM)UI(BTN_RIGHT));
        SendMessageW(ctrl, CB_ADDSTRING, 0, (LPARAM)UI(BTN_MIDDLE));
        SendMessageW(ctrl, CB_SETCURSEL, g_app.cfg.autoButton, 0);

        MakeControl(hwnd, 0, L"STATIC", UI(DLG_INTERVAL), 0,
                    16, 52, 150, 18, 102);
        MakeControl(hwnd, WS_EX_CLIENTEDGE, L"EDIT", L"",
                    WS_TABSTOP | ES_AUTOHSCROLL | ES_NUMBER,
                    180, 48, 170, 22, ED_INTERVAL);

        MakeControl(hwnd, 0, L"STATIC", UI(DLG_COUNT), 0,
                    16, 84, 150, 18, 103);
        MakeControl(hwnd, WS_EX_CLIENTEDGE, L"EDIT", L"",
                    WS_TABSTOP | ES_AUTOHSCROLL | ES_NUMBER,
                    180, 80, 170, 22, ED_COUNT);

        MakeControl(hwnd, 0, L"STATIC", UI(DLG_HOLD), 0,
                    16, 116, 150, 18, 104);
        MakeControl(hwnd, WS_EX_CLIENTEDGE, L"EDIT", L"",
                    WS_TABSTOP | ES_AUTOHSCROLL | ES_NUMBER,
                    180, 112, 170, 22, ED_HOLD);

        MakeControl(hwnd, 0, L"STATIC", UI(DLG_PATTERN), 0,
                    16, 148, 150, 18, 105);
        ctrl = MakeControl(hwnd, 0, L"COMBOBOX", L"",
                           WS_TABSTOP | CBS_DROPDOWNLIST | CBS_HASSTRINGS,
                           180, 144, 170, 100, CB_PATTERN);
        SendMessageW(ctrl, CB_ADDSTRING, 0, (LPARAM)UI(PATTERN_SINGLE));
        SendMessageW(ctrl, CB_ADDSTRING, 0, (LPARAM)UI(PATTERN_DOUBLE));
        SendMessageW(ctrl, CB_ADDSTRING, 0, (LPARAM)UI(PATTERN_TRIPLE));
        SendMessageW(ctrl, CB_SETCURSEL, g_app.cfg.autoPattern, 0);

        ctrl = MakeControl(hwnd, 0, L"BUTTON", UI(DLG_COUNTDOWN),
                           WS_TABSTOP | BS_AUTOCHECKBOX,
                           16, 176, 250, 20, CHK_COUNTDOWN);
        SendMessageW(ctrl, BM_SETCHECK,
                     g_app.cfg.autoCountdown ? BST_CHECKED : BST_UNCHECKED, 0);

        MakeControl(hwnd, 0, L"STATIC", UI(DLG_HOTKEY), 0,
                    16, 208, 150, 18, 106);
        MakeControl(hwnd, 0, L"STATIC", L"", SS_LEFT,
                    180, 208, 102, 18, LBL_HOTKEY);
        MakeControl(hwnd, 0, L"BUTTON", UI(BTN_SET),
                    WS_TABSTOP | BS_PUSHBUTTON,
                    282, 204, 68, 24, BTN_HOTKEY);

        MakeControl(hwnd, 0, L"BUTTON", UI(OK),
                    WS_TABSTOP | BS_DEFPUSHBUTTON,
                    180, 240, 80, 28, IDOK);
        MakeControl(hwnd, 0, L"BUTTON", UI(CANCEL),
                    WS_TABSTOP | BS_PUSHBUTTON,
                    270, 240, 80, 28, IDCANCEL);

        IntToW(num, g_app.cfg.autoInterval);
        SetWindowTextW(GetDlgItem(hwnd, ED_INTERVAL), num);
        IntToW(num, g_app.cfg.autoCount);
        SetWindowTextW(GetDlgItem(hwnd, ED_COUNT), num);
        IntToW(num, g_app.cfg.autoHoldMs);
        SetWindowTextW(GetDlgItem(hwnd, ED_HOLD), num);
        RefreshHotkeyLabel(hwnd);
        return 0;

    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (!s_capturing)
            break;
        vk = (int)(wp & 0xffu);
        if (vk == VK_ESCAPE)
        {
            StopCapture();
            RefreshHotkeyLabel(hwnd);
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
        g_app.cfg.autoHotkeyMod = mod;
        g_app.cfg.autoHotkeyVk = vk;
        Config_Save();
        StopCapture();
        RefreshHotkeyLabel(hwnd);
        return 0;

    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)wp, GetSysColor(COLOR_BTNTEXT));
        SetBkMode((HDC)wp, TRANSPARENT);
        return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);

    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp, GetSysColor(COLOR_WINDOWTEXT));
        SetBkColor((HDC)wp, GetSysColor(COLOR_WINDOW));
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW);

    case WM_COMMAND:
        if (LOWORD(wp) == BTN_HOTKEY)
        {
            if (!s_capturing)
            {
                s_captureEnd = GetTickCount() + 5000;
                s_capturing = TRUE;
                SetWindowTextW(GetDlgItem(hwnd, LBL_HOTKEY),
                               UI(PRESS_KEY));
                SetFocus(hwnd);
            }
            return 0;
        }
        if (LOWORD(wp) == IDOK)
        {
            StopCapture();
            interval = ParseNum(hwnd, ED_INTERVAL,
                                g_app.cfg.autoInterval, 50, 60000, &bad);
            count = ParseNum(hwnd, ED_COUNT,
                             g_app.cfg.autoCount, 0, 100000, &bad);
            hold = ParseNum(hwnd, ED_HOLD,
                            g_app.cfg.autoHoldMs, 0, 1000, &bad);
            if (bad)
            {
                MessageBoxW(hwnd,
                            UI(INVALID_VALUE),
                            APP_TITLE, MB_OK | MB_ICONWARNING);
                return 0;
            }
            v = (int)SendMessageW(GetDlgItem(hwnd, CB_BUTTON), CB_GETCURSEL, 0, 0);
            g_app.cfg.autoButton = (v >= 0 && v <= 2) ? v : 0;
            v = (int)SendMessageW(GetDlgItem(hwnd, CB_PATTERN), CB_GETCURSEL, 0, 0);
            g_app.cfg.autoPattern = (v >= 0 && v <= 2) ? v : 0;
            g_app.cfg.autoCountdown =
                SendMessageW(GetDlgItem(hwnd, CHK_COUNTDOWN), BM_GETCHECK, 0, 0) == BST_CHECKED;
            g_app.cfg.autoInterval = interval;
            g_app.cfg.autoCount = count;
            g_app.cfg.autoHoldMs = hold;
            Config_Save();
            AutoClick_ConfigChanged();
            DestroyWindow(hwnd);
            return 0;
        }
        if (LOWORD(wp) == IDCANCEL)
        {
            StopCapture();
            DestroyWindow(hwnd);
            return 0;
        }
        break;

    case WM_CLOSE:
        StopCapture();
        DestroyWindow(hwnd);
        return 0;

    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void AutoClick_ShowOptions(void)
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
        wc.lpszClassName = L"CursorSetAutoDlg";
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
    hwnd = CreateWindowExW(DLG_EXSTYLE, L"CursorSetAutoDlg", UI(DLG_TITLE),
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
        if (s_capturing && GetTickCount() >= s_captureEnd)
        {
            StopCapture();
            RefreshHotkeyLabel(hwnd);
        }
        if (s_capturing &&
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
