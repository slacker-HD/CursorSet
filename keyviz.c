/* On-screen key visualizer for demos and recording. */
#include "main.h"
#include "keyviz.h"
#include "blend.h"
#include "smallfont.h"
#include "util.h"

static char s_text[32];
static DWORD s_until = 0;
static DWORD s_stamp = 0;
static BOOL s_ctrl = FALSE, s_alt = FALSE, s_shift = FALSE;

/* ASCII names keep the existing tiny text renderer happy on XP.
 * Split tables avoid 3 bytes padding per entry on high key counts. */
static const BYTE g_keyVks[] = {
    VK_BACK, VK_TAB, VK_RETURN, VK_SPACE, VK_ESCAPE,
    VK_F1, VK_F2, VK_F3, VK_F4, VK_F5, VK_F6, VK_F7, VK_F8,
    VK_F9, VK_F10, VK_F11, VK_F12, VK_F13, VK_F14, VK_F15, VK_F16,
    VK_F17, VK_F18, VK_F19, VK_F20, VK_F21, VK_F22, VK_F23, VK_F24,
    VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN, VK_INSERT, VK_DELETE,
    VK_HOME, VK_END, VK_PRIOR, VK_NEXT,
    VK_CAPITAL, VK_SCROLL, VK_PAUSE, VK_SNAPSHOT, VK_APPS,
    VK_LWIN, VK_RWIN,
    VK_NUMPAD0, VK_NUMPAD1, VK_NUMPAD2, VK_NUMPAD3, VK_NUMPAD4,
    VK_NUMPAD5, VK_NUMPAD6, VK_NUMPAD7, VK_NUMPAD8, VK_NUMPAD9,
    VK_ADD, VK_SUBTRACT, VK_MULTIPLY, VK_DIVIDE, VK_DECIMAL, VK_SEPARATOR,
    VK_OEM_MINUS, VK_OEM_PLUS, VK_OEM_1, VK_OEM_COMMA, VK_OEM_PERIOD,
    VK_OEM_2, VK_OEM_3, VK_OEM_4, VK_OEM_5, VK_OEM_6, VK_OEM_7, VK_OEM_102,
    VK_VOLUME_MUTE, VK_VOLUME_DOWN, VK_VOLUME_UP,
    VK_MEDIA_NEXT_TRACK, VK_MEDIA_PREV_TRACK, VK_MEDIA_STOP, VK_MEDIA_PLAY_PAUSE,
    VK_BROWSER_BACK, VK_BROWSER_FORWARD, VK_BROWSER_REFRESH, VK_BROWSER_HOME,
    VK_BROWSER_SEARCH, VK_BROWSER_FAVORITES,
    VK_LAUNCH_MAIL, VK_LAUNCH_MEDIA_SELECT, VK_LAUNCH_APP1, VK_LAUNCH_APP2};

static const char *const g_keyNames[] = {
    "Back", "Tab", "Enter", "Space", "Esc",
    "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8",
    "F9", "F10", "F11", "F12", "F13", "F14", "F15", "F16",
    "F17", "F18", "F19", "F20", "F21", "F22", "F23", "F24",
    "Left", "Right", "Up", "Down", "Ins", "Del",
    "Home", "End", "PgUp", "PgDn",
    "Caps", "ScrLk", "Pause", "PrtSc", "Menu",
    "Win", "Win",
    "Num0", "Num1", "Num2", "Num3", "Num4",
    "Num5", "Num6", "Num7", "Num8", "Num9",
    "Num+", "Num-", "Num*", "Num/", "Num.", "Num,",
    "-", "=", ";", ",", ".",
    "/", "`", "[", "\\", "]", "'", "\\",
    "Mute", "Vol-", "Vol+",
    "Next", "Prev", "Stop", "Play",
    "Back", "Fwd", "Refresh", "Home",
    "Search", "Fav",
    "Mail", "Media", "App1", "App2"};

static const char *KeyNameFor(DWORD vk)
{
    int i;
    for (i = 0; i < (int)(sizeof(g_keyVks) / sizeof(g_keyVks[0])); i++)
        if (g_keyVks[i] == (BYTE)vk)
            return g_keyNames[i];
    return NULL;
}

static void CopyAscii(char *dst, const char *src)
{
    while (*src != 0)
    {
        *dst++ = *src++;
    }
    *dst = 0;
}

static void SetText(const char *prefix, const char *key)
{
    int i = 0;
    while (*prefix && i < 28) s_text[i++] = *prefix++;
    while (*key && i < 28) s_text[i++] = *key++;
    s_text[i] = 0;
    s_until = GetTickCount() + 1200;
    s_stamp++;
}

void KeyViz_OnKey(DWORD vk, BOOL down)
{
    if (!g_app.cfg.keyViz)
        return;
    if (vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL)
    {
        s_ctrl = down;
        if (down) SetText("", "Ctrl");
        return;
    }
    if (vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU)
    {
        s_alt = down;
        if (down) SetText("", "Alt");
        return;
    }
    if (vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT)
    {
        s_shift = down;
        if (down) SetText("", "Shift");
        return;
    }
    if (!down)
        return;
    {
        char key[24] = "?";
        char prefix[8] = "";
        int p = 0;
        const char *name;
        if (s_ctrl) prefix[p++] = 'C';
        if (s_alt) prefix[p++] = 'A';
        if (s_shift) prefix[p++] = 'S';
        if (p > 0) prefix[p++] = '+';
        prefix[p] = 0;
        name = KeyNameFor(vk);
        if (vk >= '0' && vk <= '9') key[0] = (char)vk;
        else if (vk >= 'A' && vk <= 'Z') key[0] = (char)vk;
        else if (name != NULL) CopyAscii(key, name);
        SetText(prefix, key);
    }
}

BOOL KeyViz_IsActive(void)
{
    return s_text[0] != 0 && GetTickCount() < s_until;
}

DWORD KeyViz_GetStamp(void)
{
    return s_stamp;
}

void KeyViz_PanelOrigin(int *x, int *y)
{
    POINT pt;
    MONITORINFO mi;
    HMONITOR mon;

    pt.x = g_app.cursorX;
    pt.y = g_app.cursorY;
    mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    ZeroStruct(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (mon != NULL && GetMonitorInfoW(mon, &mi))
    {
        *x = mi.rcWork.left - g_app.screenX + EffectScale(24);
        *y = mi.rcWork.bottom - g_app.screenY + EffectScaleSigned(-132);
    }
    else
    {
        *x = 24;
        *y = g_app.screenH + EffectScaleSigned(-132);
    }
}

void Render_KeyViz(void)
{
    int i, x, y, len = 0, h, cell, pad, w;
    if (GetTickCount() >= s_until || s_text[0] == 0)
        return;
    while (s_text[len] != 0) len++;
    KeyViz_PanelOrigin(&x, &y);
    h = EffectScale(56);
    cell = EffectScale(18);
    pad = EffectScale(20);
    w = len * cell + pad;
    /* Opaque dark backing: a translucent white panel is invisible on XP's
       light/grey desktop backgrounds. */
    for (i = 0; i < h; i++)
    {
        int j;
        for (j = 0; j < w; j++)
            BlendPixel(x + j, y + i, 0, 0, 0, 200);
    }
    for (i = 0; i < w; i++)
    {
        BlendPixel(x + i, y, 200, 200, 200, 220);
        BlendPixel(x + i, y + h - 1, 200, 200, 200, 220);
    }
    for (i = 0; i < h; i++)
    {
        BlendPixel(x, y + i, 200, 200, 200, 220);
        BlendPixel(x + w - 1, y + i, 200, 200, 200, 220);
    }
    DrawSmallText(x + EffectScale(10), y + EffectScale(15),
                  s_text, EffectFontScale());
}
