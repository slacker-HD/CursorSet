/* Screen colour picker: menu toggle, click copies #RRGGBB, shows RGB/hex. */
#include "main.h"
#include "color_picker.h"
#include "blend.h"
#include "smallfont.h"
#include "util.h"

typedef BOOL (WINAPI *PFN_LogicalToPhysicalPoint)(HWND, LPPOINT);

static COLORREF SampleCursorColor(BOOL force)
{
    static PFN_LogicalToPhysicalPoint toPhysical = (PFN_LogicalToPhysicalPoint)-1;
    static HDC hdcScreen = NULL;
    static POINT lastPt = { -1, -1 };
    static COLORREF lastColor = RGB(0, 0, 0);
    POINT pt;

    GetCursorPos(&pt);
    if (toPhysical == (PFN_LogicalToPhysicalPoint)-1)
        toPhysical = (PFN_LogicalToPhysicalPoint)GetProcAddress(
            GetModuleHandleW(L"user32.dll"), "LogicalToPhysicalPoint");
    if (toPhysical != NULL)
        toPhysical(NULL, &pt);

    /* The preview runs every tick. GetDC(NULL) is relatively expensive and
       the cursor rarely changes between ticks, so cache both the DC and the
       last sample. Clicking forces a fresh read for accuracy. */
    if (!force && pt.x == lastPt.x && pt.y == lastPt.y)
        return lastColor;
    if (hdcScreen == NULL)
        hdcScreen = GetDC(NULL);
    if (hdcScreen != NULL)
        lastColor = GetPixel(hdcScreen, pt.x, pt.y);
    lastPt = pt;
    return lastColor;
}

static char s_hex[8];
static char s_rgb[20];
static char s_hsv[20];

static void FormatHex(char out[8], COLORREF color)
{
    static const char digits[] = "0123456789ABCDEF";
    int v;
    out[0] = '#';
    v = (int)GetRValue(color);
    out[1] = digits[(v >> 4) & 0xf];
    out[2] = digits[v & 0xf];
    v = (int)GetGValue(color);
    out[3] = digits[(v >> 4) & 0xf];
    out[4] = digits[v & 0xf];
    v = (int)GetBValue(color);
    out[5] = digits[(v >> 4) & 0xf];
    out[6] = digits[v & 0xf];
    out[7] = 0;
}

static void AppendDec(char **p, int v)
{
    char tmp[8];
    int n = 0;
    if (v == 0)
        tmp[n++] = '0';
    while (v > 0)
    {
        tmp[n++] = (char)('0' + (v % 10));
        v /= 10;
    }
    while (n > 0)
        *(*p)++ = tmp[--n];
}

/* Shared "LBL(a,b,c)" formatter for the RGB and HSV readout lines. */
static void FormatTriple(char *out, char a, char b, char c,
                         int v1, int v2, int v3)
{
    char *p = out;
    *p++ = a; *p++ = b; *p++ = c; *p++ = '(';
    AppendDec(&p, v1);
    *p++ = ',';
    AppendDec(&p, v2);
    *p++ = ',';
    AppendDec(&p, v3);
    *p++ = ')';
    *p = 0;
}

static void FormatRgb(char out[20], COLORREF color)
{
    FormatTriple(out, 'R', 'G', 'B',
                 (int)GetRValue(color), (int)GetGValue(color),
                 (int)GetBValue(color));
}

static void FormatHsv(char out[20], COLORREF color)
{
    int r = (int)GetRValue(color), g = (int)GetGValue(color), b = (int)GetBValue(color);
    int max = r > g ? (r > b ? r : b) : (g > b ? g : b);
    int min = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int d = max - min;
    int h = 0, s = 0, v = max * 100 / 255;

    if (d != 0)
    {
        s = d * 100 / max;
        if (max == r) h = (g - b) * 60 / d;
        else if (max == g) h = (b - r) * 60 / d + 120;
        else h = (r - g) * 60 / d + 240;
        if (h < 0) h += 360;
    }
    FormatTriple(out, 'H', 'S', 'V', h, s, v);
}

static void RefreshText(void)
{
    FormatHex(s_hex, g_app.pickerColor);
    FormatRgb(s_rgb, g_app.pickerColor);
    FormatHsv(s_hsv, g_app.pickerColor);
}

static void CopyHex(COLORREF color)
{
    char text[8];
    HGLOBAL h;
    char *p;
    FormatHex(text, color);
    h = GlobalAlloc(GMEM_MOVEABLE, sizeof(text));
    if (h == NULL)
        return;
    p = (char *)GlobalLock(h);
    if (p != NULL)
    {
        int i;
        for (i = 0; i < 8; i++) p[i] = text[i];
        GlobalUnlock(h);
        if (OpenClipboard(NULL))
        {
            EmptyClipboard();
            /* On success the clipboard owns h; on failure we still do. */
            if (!SetClipboardData(CF_TEXT, h))
                GlobalFree(h);
            CloseClipboard();
            return;
        }
    }
    GlobalFree(h);
}

void Picker_Toggle(void)
{
    if (g_app.pickerActive)
    {
        Picker_Cancel();
        return;
    }
    g_app.pickerActive = TRUE;
    g_app.pickerUntil = 0;
    Picker_UpdatePreview();
    MessageBeep(MB_OK);
}

void Picker_Cancel(void)
{
    g_app.pickerActive = FALSE;
    g_app.pickerUntil = 0;
}

BOOL Picker_HandleMouseDown(void)
{
    if (!g_app.pickerActive)
        return FALSE;
    g_app.pickerColor = SampleCursorColor(TRUE);
    RefreshText();
    CopyHex(g_app.pickerColor);
    g_app.pickerActive = FALSE;
    g_app.pickerUntil = GetTickCount() + 1600;
    MessageBeep(MB_ICONASTERISK);
    return TRUE;
}

void Picker_UpdatePreview(void)
{
    if (!g_app.pickerActive)
        return;
    g_app.pickerColor = SampleCursorColor(FALSE);
    RefreshText();
}

void Render_ColorPicker(void)
{
    DWORD now = GetTickCount();
    int cx, cy, px, py, w, h, i, r, g, b;
    if (!g_app.pickerActive && (g_app.pickerUntil == 0 || now >= g_app.pickerUntil))
        return;
    cx = g_app.cursorX - g_app.screenX;
    cy = g_app.cursorY - g_app.screenY;
    w = SmallTextWidth(s_rgb, 2) + 60;
    {
        int wh = SmallTextWidth(s_hsv, 2) + 60;
        if (wh > w) w = wh;
    }
    h = 90;
    px = cx + 28;
    py = cy + 20;
    if (px + w >= g_app.screenW) px = cx - w - 28;
    if (py + h >= g_app.screenH) py = cy - h - 20;
    if (px < 0) px = 0;
    if (py < 0) py = 0;

    for (i = -22; i <= 22; i++)
    {
        BlendPixel(cx + i, cy, 255, 255, 255, 220);
        BlendPixel(cx, cy + i, 255, 255, 255, 220);
    }
    for (i = 0; i < h; i++)
    {
        int x;
        for (x = 0; x < w; x++)
            BlendPixel(px + x, py + i, 0, 0, 0, 210);
    }
    for (i = 0; i < w; i++)
    {
        BlendPixel(px + i, py, 255, 255, 255, 120);
        BlendPixel(px + i, py + h - 1, 255, 255, 255, 120);
    }
    for (i = 0; i < h; i++)
    {
        BlendPixel(px, py + i, 255, 255, 255, 120);
        BlendPixel(px + w - 1, py + i, 255, 255, 255, 120);
    }

    r = (int)GetRValue(g_app.pickerColor);
    g = (int)GetGValue(g_app.pickerColor);
    b = (int)GetBValue(g_app.pickerColor);
    for (i = 0; i < 32; i++)
    {
        int x;
        for (x = 0; x < 32; x++)
            BlendPixel(px + 10 + x, py + 8 + i, r, g, b, 255);
    }
    DrawSmallText(px + 50, py + 12, s_hex, 2);
    DrawSmallText(px + 50, py + 34, s_rgb, 2);
    DrawSmallText(px + 50, py + 56, s_hsv, 2);
}
