/* Pure Win32 string helpers - no CRT. */
#include "util.h"

typedef HRESULT (WINAPI *PFN_GetDpiForMonitor)(HMONITOR, int, UINT *, UINT *);

int EffectDpiAtCursor(void)
{
    static PFN_GetDpiForMonitor pGetDpi = (PFN_GetDpiForMonitor)-1;
    POINT pt;
    HMONITOR mon;
    UINT dpiX = 96, dpiY = 96;

    if (pGetDpi == (PFN_GetDpiForMonitor)-1)
    {
        HMODULE shcore = LoadLibraryW(L"shcore.dll");
        pGetDpi = (shcore != NULL)
            ? (PFN_GetDpiForMonitor)GetProcAddress(shcore, "GetDpiForMonitor")
            : NULL;
    }
    if (pGetDpi == NULL)
        return 96;
    GetCursorPos(&pt);
    mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    if (mon == NULL || pGetDpi(mon, 0, &dpiX, &dpiY) != 0 || dpiX == 0)
        return 96;
    return (int)dpiX;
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
