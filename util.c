/* Pure Win32 string helpers - no CRT. */
#include "util.h"

typedef HRESULT (WINAPI *PFN_GetDpiForMonitor)(HMONITOR, int, UINT *, UINT *);

static PFN_GetDpiForMonitor s_getDpi = (PFN_GetDpiForMonitor)-1;
static HMONITOR s_dpiMon = (HMONITOR)-1;
static int s_dpi = 96;
static DWORD s_dpiTick = 0;
static int s_systemDpi = 0;

static int EffectDpiAtCursor(void)
{
    POINT pt;
    HMONITOR mon;
    UINT dpiX = 96, dpiY = 96;
    DWORD now;

    if (s_getDpi == (PFN_GetDpiForMonitor)-1)
    {
        HMODULE shcore = LoadLibraryW(L"shcore.dll");
        s_getDpi = (shcore != NULL)
            ? (PFN_GetDpiForMonitor)GetProcAddress(shcore, "GetDpiForMonitor")
            : NULL;
    }
    GetCursorPos(&pt);
    mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    if (mon == NULL)
        return 96;
    now = GetTickCount();
    if (mon == s_dpiMon && (DWORD)(now - s_dpiTick) < 2000)
        return s_dpi;
    if (s_getDpi != NULL &&
        s_getDpi(mon, 0, &dpiX, &dpiY) == 0 && dpiX != 0)
        s_dpi = (int)dpiX;
    else
        s_dpi = 96;
    s_dpiMon = mon;
    s_dpiTick = now;
    return s_dpi;
}

int EffectDpi(void)
{
    int dpi = EffectDpiAtCursor();
    return dpi > 0 ? dpi : 96;
}

int EffectSystemDpi(void)
{
    HDC hdc;
    if (s_systemDpi > 0)
        return s_systemDpi;
    hdc = GetDC(NULL);
    if (hdc != NULL)
    {
        s_systemDpi = GetDeviceCaps(hdc, LOGPIXELSX);
        ReleaseDC(NULL, hdc);
    }
    if (s_systemDpi <= 0)
        s_systemDpi = 96;
    return s_systemDpi;
}

int EffectScaleSystemToMonitor(int value)
{
    int sys = EffectSystemDpi();
    int dpi = EffectDpi();
    return (value * dpi + sys / 2) / sys;
}

int EffectScaleSignedSystemToMonitor(int value)
{
    int sys = EffectSystemDpi();
    int dpi = EffectDpi();
    if (value >= 0)
        return (value * dpi + sys / 2) / sys;
    return -(((-value) * dpi + sys / 2) / sys);
}

int EffectScaleSigned(int value)
{
    int dpi = EffectDpi();
    if (value >= 0)
        return (value * dpi + 48) / 96;
    return -(((-value) * dpi + 48) / 96);
}

int EffectFontScale(void)
{
    int dpi = EffectDpi();
    if (dpi < 120) return 2;   /* 100% */
    if (dpi < 156) return 3;   /* 125% / 150% */
    if (dpi < 180) return 4;   /* 175% */
    return 5;                  /* 200% and above */
}

void EffectDpi_Reset(void)
{
    s_dpiMon = (HMONITOR)-1;
    s_dpi = 96;
    s_dpiTick = 0;
    s_systemDpi = 0;
}

int EffectScale(int value)
{
    return (value * EffectDpiAtCursor() + 48) / 96;
}

HCURSOR CreateBlankCursor(void)
{
    ICONINFO ii;
    BYTE bits[8];
    HCURSOR h;
    bits[0] = 0xFF;
    bits[1] = bits[2] = bits[3] = 0;
    bits[4] = bits[5] = bits[6] = bits[7] = 0;
    ZeroStruct(&ii, sizeof(ii));
    ii.fIcon = FALSE;
    ii.hbmMask = CreateBitmap(1, 2, 1, 1, bits);
    if (ii.hbmMask == NULL)
        return NULL;
    h = CreateIconIndirect(&ii);
    DeleteObject(ii.hbmMask);
    return h;
}

int WcsLen(const WCHAR *s)
{
    int n = 0;
    while (s[n] != 0) n++;
    return n;
}

void WcsCpy(WCHAR *d, const WCHAR *s)
{
    while (*s != 0) *d++ = *s++;
    *d = 0;
}

void WcsCat(WCHAR *d, const WCHAR *s)
{
    while (*d != 0) d++;
    WcsCpy(d, s);
}

void WcsGetDir(const WCHAR *path, WCHAR *out, int outLen)
{
    int n = 0;
    const WCHAR *p;
    if (outLen <= 0) return;
    for (p = path; *p != 0; p++)
    {
        if (*p == L'\\' || *p == L'/') n = (int)(p - path) + 1;
    }
    if (n > outLen - 1) n = outLen - 1;
    for (p = path; p < path + n; p++) *out++ = *p;
    *out = 0;
}

void ZeroStruct(void *p, int n)
{
    volatile unsigned char *b = (volatile unsigned char *)p;
    int i;
    for (i = 0; i < n; i++) b[i] = 0;
}

void IntToW(int v, WCHAR *out)
{
    WCHAR tmp[16];
    int n = 0, neg = 0;
    if (v < 0)
    {
        neg = 1;
        v = -v;
    }
    if (v == 0)
        tmp[n++] = L'0';
    while (v > 0)
    {
        tmp[n++] = (WCHAR)(L'0' + (v % 10));
        v /= 10;
    }
    if (neg)
        *out++ = L'-';
    while (n > 0)
        *out++ = tmp[--n];
    *out = 0;
}

/* char version for ASCII overlays; returns digits written. */
int IntToDec(char *out, int v)
{
    char tmp[16];
    int n = 0, k = 0;
    if (v == 0)
        tmp[n++] = '0';
    while (v > 0)
    {
        tmp[n++] = (char)('0' + (v % 10));
        v /= 10;
    }
    while (n > 0)
        out[k++] = tmp[--n];
    return k;
}

/* Format a hotkey combination as text, e.g. "Ctrl+Shift+F8".
 * Shared by the hotkey dialog and the status balloons so the hint always
 * matches the configured key. vk==0 renders as "--" (cleared). */
void FormatHotkey(WCHAR out[64], int mod, int vk)
{
    WCHAR key[32];
    UINT scan;
    out[0] = 0;
    if (vk == 0)
    {
        WcsCpy(out, L"--");
        return;
    }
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

int IntAbs(int v)
{
    return v < 0 ? -v : v;
}

/* Dialogs all build their child controls with the same font/setup. */
void CenterWindowOnCursor(int w, int h, int *x, int *y)
{
    POINT pt;
    MONITORINFO mi;
    HMONITOR mon;
    GetCursorPos(&pt);
    mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    ZeroStruct(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (mon != NULL && GetMonitorInfoW(mon, &mi))
    {
        *x = mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - w) / 2;
        *y = mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - h) / 2;
        if (*x < mi.rcWork.left) *x = mi.rcWork.left;
        if (*y < mi.rcWork.top) *y = mi.rcWork.top;
    }
    else
    {
        int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
        int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
        int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        *x = vx + (vw - w) / 2;
        *y = vy + (vh - h) / 2;
        if (*x < vx) *x = vx;
        if (*y < vy) *y = vy;
    }
}

HWND MakeControl(HWND parent, DWORD exStyle, const WCHAR *cls,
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

/* Effects that can be pinned use these instead of the live cursor. */
int EffectFocusX(void)
{
    return g_app.lockFollow ? g_app.lockX : g_app.cursorX;
}

int EffectFocusY(void)
{
    return g_app.lockFollow ? g_app.lockY : g_app.cursorY;
}
