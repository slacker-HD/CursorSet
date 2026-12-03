/* Magnified cursor after rapid shake. */
#include "main.h"
#include "cursor_zoom.h"
#include "blend.h"
#include "util.h"

static BOOL s_cursorHidden = FALSE;
static HCURSOR s_savedCursor = NULL;

#define RECOVER_FILE L"cursorset_zoom.recover"

static void RecoveryPath(WCHAR *out, int len)
{
    GetTempPathW((DWORD)len, out);
    WcsCat(out, RECOVER_FILE);
}

static void SetRecoveryMarker(BOOL create)
{
    WCHAR path[MAX_PATH];
    RecoveryPath(path, MAX_PATH);
    if (create)
    {
        HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN, NULL);
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
    }
    else
    {
        DeleteFileW(path);
    }
}

/* Clean up any stale global cursor replacement left by an older/crashed run. */
void Render_RecoverSystemCursors(void)
{
    WCHAR path[MAX_PATH];
    RecoveryPath(path, MAX_PATH);
    if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES)
    {
        SystemParametersInfoW(SPI_SETCURSORS, 0, NULL, 0);
        DeleteFileW(path);
    }
}

void Render_CursorZoomReset(void)
{
    g_app.zoomUntil = 0;
    if (s_cursorHidden)
    {
        SystemParametersInfoW(SPI_SETCURSORS, 0, NULL, 0);
        if (s_savedCursor != NULL)
            DestroyCursor(s_savedCursor);
        SetRecoveryMarker(FALSE);
        s_savedCursor = NULL;
        s_cursorHidden = FALSE;
    }
}

/* A 1x1 fully transparent monochrome cursor (AND=1, XOR=0). */
static HCURSOR CreateBlankCursor(void)
{
    ICONINFO ii;
    BYTE bits[8];
    HCURSOR h;
    bits[0] = 0xFF;
    bits[1] = 0;
    bits[2] = 0;
    bits[3] = 0;
    bits[4] = 0;
    bits[5] = 0;
    bits[6] = 0;
    bits[7] = 0;
    ZeroStruct(&ii, sizeof(ii));
    ii.fIcon = FALSE;
    ii.xHotspot = 0;
    ii.yHotspot = 0;
    ii.hbmMask = CreateBitmap(1, 2, 1, 1, bits);
    if (ii.hbmMask == NULL)
        return NULL;
    h = CreateIconIndirect(&ii);
    DeleteObject(ii.hbmMask);
    return h;
}

/* Replace the active system cursor type with a transparent one. */
static void HideSystemCursors(void)
{
    static const WORD ids[] = {
        32512, 32513, 32514, 32515, 32516,
        32648, 32649, 32650, 32651, 32640};
    int i;
    for (i = 0; i < 10; i++)
    {
        HCURSOR blank = CreateBlankCursor();
        if (blank == NULL)
            continue;
        if (SetSystemCursor(blank, ids[i]))
            SetRecoveryMarker(TRUE);
        else
            DestroyCursor(blank);
    }
}

/* Extract real cursor icon pixels as 32bpp BGRA.
 * AND mask defines shape; colour bitmap defines RGB (alpha is often zero).
 */
static BYTE *CursorPixels(HICON hIcon, int *outW, int *outH, int *hotX, int *hotY)
{
    ICONINFO ii;
    BITMAP bm;
    BYTE *out = NULL, *colorBits = NULL, *maskBits = NULL;
    int w = 0, h = 0, maskH = 0, stride = 0, x, y;

    if (!GetIconInfo(hIcon, &ii))
        return NULL;
    *hotX = ii.xHotspot;
    *hotY = ii.yHotspot;
    if (ii.hbmMask == NULL)
    {
        if (ii.hbmColor != NULL)
            DeleteObject(ii.hbmColor);
        return NULL;
    }

    GetObject(ii.hbmMask, sizeof(bm), &bm);
    w = bm.bmWidth;
    maskH = bm.bmHeight;
    if (ii.hbmColor != NULL)
    {
        BITMAP cb;
        GetObject(ii.hbmColor, sizeof(cb), &cb);
        h = cb.bmHeight;
    }
    else
    {
        h = maskH / 2;
    }
    *outW = w;
    *outH = h;
    stride = ((w + 31) / 32) * 4;

    maskBits = (BYTE *)HeapAlloc(GetProcessHeap(), 0, stride * maskH);
    out = (BYTE *)HeapAlloc(GetProcessHeap(), 0, w * h * 4);
    if (maskBits != NULL && out != NULL)
    {
        volatile BYTE *z = out;
        int k;
        for (k = 0; k < w * h * 4; k++)
            z[k] = 0;

        GetBitmapBits(ii.hbmMask, stride * maskH, maskBits);
        if (ii.hbmColor != NULL)
        {
            colorBits = (BYTE *)HeapAlloc(GetProcessHeap(), 0, w * h * 4);
            if (colorBits != NULL)
                GetBitmapBits(ii.hbmColor, w * h * 4, colorBits);
        }

        for (y = 0; y < h; y++)
        {
            for (x = 0; x < w; x++)
            {
                int andBit = (maskBits[y * stride + x / 8] >> (7 - (x % 8))) & 1;
                BYTE *d = out + (y * w + x) * 4;
                if (andBit)
                    continue;
                if (colorBits != NULL)
                {
                    BYTE *c = colorBits + (y * w + x) * 4;
                    d[0] = c[0];
                    d[1] = c[1];
                    d[2] = c[2];
                    d[3] = (c[3] != 0) ? c[3] : 255;
                }
                else
                {
                    int xorBit = (maskBits[(y + h) * stride + x / 8] >> (7 - (x % 8))) & 1;
                    d[0] = d[1] = d[2] = (BYTE)(xorBit ? 255 : 0);
                    d[3] = 255;
                }
            }
        }
        if (colorBits != NULL)
            HeapFree(GetProcessHeap(), 0, colorBits);
    }
    if (maskBits != NULL)
        HeapFree(GetProcessHeap(), 0, maskBits);
    if (ii.hbmColor != NULL)
        DeleteObject(ii.hbmColor);
    if (ii.hbmMask != NULL)
        DeleteObject(ii.hbmMask);
    return out;
}

/* Draw the real system cursor, magnified, after a rapid shake. */
void Render_CursorZoom(void)
{
    DWORD now;
    int elapsed, zoom, cw, ch, px, py, sx, sy;
    int dstX, dstY, hotX, hotY;
    BYTE *src;

    if (!g_app.cfg.shakeZoom || g_app.zoomUntil == 0)
    {
        Render_CursorZoomReset();
        return;
    }
    now = GetTickCount();
    if (now >= g_app.zoomUntil)
    {
        g_app.zoomUntil = 0;
        Render_CursorZoomReset();
        return;
    }
    if (!s_cursorHidden)
    {
        CURSORINFO ci0;
        ZeroStruct(&ci0, sizeof(ci0));
        ci0.cbSize = sizeof(ci0);
        if (GetCursorInfo(&ci0) && ci0.hCursor != NULL)
            s_savedCursor = CopyCursor(ci0.hCursor);
        HideSystemCursors();
        s_cursorHidden = TRUE;
    }

    elapsed = (int)(now - g_app.zoomStart);
    if (elapsed < 200)
        zoom = 1 + (2 * elapsed) / 200;
    else if (elapsed > 1200)
        zoom = 3 - (2 * (elapsed - 1200)) / 300;
    else
        zoom = 3;
    if (zoom < 1)
        zoom = 1;
    if (zoom > 3)
        zoom = 3;

    if (s_savedCursor == NULL)
        return;

    src = CursorPixels(s_savedCursor, &cw, &ch, &hotX, &hotY);
    if (src == NULL)
        return;

    dstX = g_app.cursorX - g_app.screenX - hotX * zoom;
    dstY = g_app.cursorY - g_app.screenY - hotY * zoom;
    for (py = 0; py < ch * zoom; py++)
    {
        sy = py / zoom;
        for (px = 0; px < cw * zoom; px++)
        {
            int tx, ty, a;
            BYTE *s;
            sx = px / zoom;
            s = src + (sy * cw + sx) * 4;
            a = s[3];
            if (a <= 0)
                continue;
            tx = dstX + px;
            ty = dstY + py;
            /* Preserve the real system cursor colour (BGRA from icon bits);
             * icon alpha is often zero, so use the AND mask as the shape. */
            Render_PutRaw(tx, ty, s[2], s[1], s[0], a);
        }
    }
    HeapFree(GetProcessHeap(), 0, src);
}

