/* Magnified cursor after rapid shake. */
#include "main.h"
#include "cursor_zoom.h"
#include "blend.h"
#include "util.h"

static BOOL s_cursorHidden = FALSE;
static HCURSOR s_savedCursor = NULL;
static BOOL s_alphaFromMask = FALSE;  /* DrawIconEx gave no alpha; use AND mask */

#define RECOVER_FILE L"cursorset_zoom.recover"

static void RecoveryPath(WCHAR *out, int len)
{
    DWORD n;
    DWORD suffix;
    if (len <= 0)
        return;
    out[0] = 0;
    n = GetTempPathW((DWORD)len, out);
    suffix = (DWORD)WcsLen(RECOVER_FILE);
    if (n == 0 || n >= (DWORD)len || n + suffix >= (DWORD)len)
    {
        if (suffix + 1 <= (DWORD)len)
            WcsCpy(out, RECOVER_FILE);
        else
            out[0] = 0;
        return;
    }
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

void Render_SetCursorRecoveryMarker(BOOL create)
{
    SetRecoveryMarker(create);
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

/* Rasterise the real cursor into a 32bpp DIB. Let Windows handle the AND/XOR
 * mask and high-DPI alpha; reading GetBitmapBits directly is unreliable on
 * newer cursors whose colour bitmap alpha is zero. */
BYTE *Render_CursorPixels(HICON hIcon, int *outW, int *outH, int *hotX, int *hotY)
{
    ICONINFO ii;
    BITMAP bm;
    BITMAPINFO bi;
    HDC hdc;
    HBITMAP hbm, oldBmp;
    BYTE *dibBits = NULL, *maskBits = NULL, *out = NULL;
    int w = 0, h = 0, maskH = 0, stride = 0, x, y;

    if (!GetIconInfo(hIcon, &ii))
        return NULL;
    *hotX = ii.xHotspot;
    *hotY = ii.yHotspot;
    if (ii.hbmMask == NULL)
        goto done;

    if (GetObject(ii.hbmMask, sizeof(bm), &bm) != (int)sizeof(bm))
        goto done;
    w = bm.bmWidth;
    maskH = bm.bmHeight;
    if (ii.hbmColor != NULL)
    {
        BITMAP cb;
        if (GetObject(ii.hbmColor, sizeof(cb), &cb) != (int)sizeof(cb))
            goto done;
        h = cb.bmHeight;
    }
    else
    {
        h = maskH / 2;
    }
    if (w <= 0 || h <= 0)
        goto done;
    *outW = w;
    *outH = h;

    /* High-DPI 1bpp masks may not be DWORD-aligned; trust the bitmap stride. */
    stride = bm.bmWidthBytes;
    maskBits = (BYTE *)HeapAlloc(GetProcessHeap(), 0, stride * maskH);
    if (maskBits != NULL &&
        GetBitmapBits(ii.hbmMask, stride * maskH, maskBits) == 0)
    {
        /* Uninitialised mask bytes must never feed the alpha fallback. */
        HeapFree(GetProcessHeap(), 0, maskBits);
        maskBits = NULL;
    }

    ZeroStruct(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    hdc = CreateCompatibleDC(NULL);
    if (hdc == NULL)
        goto done;
    hbm = CreateDIBSection(hdc, &bi, DIB_RGB_COLORS, (void **)&dibBits, NULL, 0);
    if (hbm == NULL || dibBits == NULL)
    {
        DeleteDC(hdc);
        goto done;
    }
    {
        volatile BYTE *z = dibBits;
        int k;
        for (k = 0; k < w * h * 4; k++)
            z[k] = 0;
    }
    oldBmp = (HBITMAP)SelectObject(hdc, hbm);
    DrawIconEx(hdc, 0, 0, hIcon, w, h, 0, NULL, DI_NORMAL);
    SelectObject(hdc, oldBmp);
    /* DrawIconEx into a 32bpp BI_RGB DIB leaves alpha at 0 on XP/VMware/RDP:
     * the colour cursor comes back fully transparent and the trail vanishes.
     * Detect that case and derive opacity from the 1bpp AND mask instead. */
    {
        BOOL alphaUsable = FALSE;
        BOOL maskHasShape = FALSE;
        int k;
        for (k = 3; k < w * h * 4; k += 4)
        {
            if (dibBits[k] != 0)
            {
                alphaUsable = TRUE;
                break;
            }
        }
        /* Only fall back when the AND mask actually carries a shape. Some
         * modern cursors have an all-zero mask (shape lives in the alpha
         * channel); deriving from that would draw a solid block. */
        if (maskBits != NULL)
        {
            for (k = 0; k < stride * maskH; k++)
            {
                if (maskBits[k] != 0)
                {
                    maskHasShape = TRUE;
                    break;
                }
            }
        }
        s_alphaFromMask = (ii.hbmColor != NULL) && !alphaUsable && maskHasShape;
    }
    out = (BYTE *)HeapAlloc(GetProcessHeap(), 0, w * h * 4);
    if (out != NULL)
    {
        for (y = 0; y < h; y++)
        {
            for (x = 0; x < w; x++)
            {
                BYTE *s = dibBits + (y * w + x) * 4;
                BYTE *d = out + (y * w + x) * 4;
                int andBit = 0;
                if (maskBits != NULL && y < maskH && x / 8 < stride)
                    andBit = (maskBits[y * stride + x / 8] >> (7 - (x % 8))) & 1;
                d[0] = s[0];
                d[1] = s[1];
                d[2] = s[2];
                if (ii.hbmColor != NULL && !s_alphaFromMask)
                    d[3] = s[3];  /* real per-pixel alpha available */
                else
                    d[3] = (BYTE)(andBit ? 0 : 255);  /* mono or mask fallback */
            }
        }
    }
    DeleteObject(hbm);
    DeleteDC(hdc);

done:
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

    src = Render_CursorPixels(s_savedCursor, &cw, &ch, &hotX, &hotY);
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

