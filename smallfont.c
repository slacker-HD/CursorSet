/* Overlay text rendered with a real system font, then blended into the DIB. */
#include "main.h"
#include "smallfont.h"
#include "blend.h"
#include "util.h"

static HFONT GetSmallFont(int scale)
{
    static HFONT font = NULL;
    static int lastPt = 0;
    LOGFONTW lf;
    int pt = (scale >= 5) ? 24 :
             (scale >= 4) ? 20 :
             (scale >= 3) ? 16 : 12;

    if (font != NULL && lastPt == pt)
        return font;
    ZeroStruct(&lf, sizeof(lf));
    /* Discrete pixel tiers avoid fractional font heights that blur or clip. */
    lf.lfHeight = -MulDiv(pt, 96, 72);
    lf.lfWeight = FW_NORMAL;
    lf.lfItalic = FALSE;
    lf.lfCharSet = DEFAULT_CHARSET;
    /* Tahoma ships with XP and later; YaHei UI does not exist on XP. */
    WcsCpy(lf.lfFaceName, L"Tahoma");
    if (font != NULL)
        DeleteObject(font);
    font = CreateFontIndirectW(&lf);
    if (font == NULL)
    {
        WcsCpy(lf.lfFaceName, L"Arial");
        font = CreateFontIndirectW(&lf);
    }
    if (font != NULL)
        lastPt = pt;
    return font;
}

static void ToWide(const char *src, WCHAR *dst, int max)
{
    int i = 0;
    while (src[i] != 0 && i < max - 1)
    {
        dst[i] = (WCHAR)(unsigned char)src[i];
        i++;
    }
    dst[i] = 0;
}

static int TextHeight(int scale)
{
    if (scale >= 5) return 40;
    if (scale >= 4) return 32;
    if (scale >= 3) return 26;
    return 18;
}

int SmallTextWidth(const char *text, int scale)
{
    WCHAR wide[128];
    SIZE sz;
    HDC hdc;
    HFONT old;
    ZeroStruct(&sz, sizeof(sz));
    ToWide(text, wide, 128);
    hdc = GetDC(NULL);
    old = (HFONT)SelectObject(hdc, GetSmallFont(scale));
    GetTextExtentPoint32W(hdc, wide, WcsLen(wide), &sz);
    SelectObject(hdc, old);
    ReleaseDC(NULL, hdc);
    return sz.cx + 4;
}

void DrawSmallText(int x, int y, const char *text, int scale)
{
    WCHAR wide[128];
    HDC screen, mem;
    HBITMAP bmp;
    HGDIOBJ oldBmp, oldFont;
    BITMAPINFO bi;
    BYTE *bits;
    int w, h, px, py, idx, a;

    if (text == NULL || text[0] == 0)
        return;
    ToWide(text, wide, 128);
    w = SmallTextWidth(text, scale);
    h = TextHeight(scale);
    if (w <= 0 || h <= 0)
        return;

    screen = GetDC(NULL);
    mem = CreateCompatibleDC(screen);
    bmp = CreateCompatibleBitmap(screen, w, h);
    if (mem == NULL || bmp == NULL)
    {
        if (bmp != NULL) DeleteObject(bmp);
        if (mem != NULL) DeleteDC(mem);
        ReleaseDC(NULL, screen);
        return;
    }
    oldBmp = SelectObject(mem, bmp);
    RECT rc;
    SetRect(&rc, 0, 0, w, h);
    FillRect(mem, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
    oldFont = SelectObject(mem, GetSmallFont(scale));
    SetBkMode(mem, TRANSPARENT);
    SetTextColor(mem, RGB(255, 255, 255));
    TextOutW(mem, 2, 0, wide, WcsLen(wide));
    SelectObject(mem, oldFont);
    SelectObject(mem, oldBmp);

    ZeroStruct(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    bits = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)w * h * 4);
    if (bits != NULL)
    {
        if (GetDIBits(mem, bmp, 0, h, bits, &bi, DIB_RGB_COLORS) != 0)
        {
            for (py = 0; py < h; py++)
            {
                for (px = 0; px < w; px++)
                {
                    idx = (py * w + px) * 4;
                    a = bits[idx];
                    if (bits[idx + 1] > a) a = bits[idx + 1];
                    if (bits[idx + 2] > a) a = bits[idx + 2];
                    if (a > 0)
                        BlendPixel(x + px, y + py, 255, 255, 255, a);
                }
            }
        }
        HeapFree(GetProcessHeap(), 0, bits);
    }
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(NULL, screen);
}
