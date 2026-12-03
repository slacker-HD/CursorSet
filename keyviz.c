/* On-screen key visualizer for demos and recording. */
#include "main.h"
#include "keyviz.h"
#include "blend.h"
#include "smallfont.h"
#include "util.h"

static char s_text[32];
static DWORD s_until = 0;
static BOOL s_ctrl = FALSE, s_alt = FALSE, s_shift = FALSE;

typedef struct
{
    BYTE vk;
    const char *name;
} KeyName;

/* ASCII names keep the existing tiny text renderer happy on XP. */
static const KeyName g_keyNames[] = {
    {VK_BACK, "Back"}, {VK_TAB, "Tab"}, {VK_RETURN, "Enter"},
    {VK_SPACE, "Space"}, {VK_ESCAPE, "Esc"},
    {VK_F1, "F1"}, {VK_F2, "F2"}, {VK_F3, "F3"}, {VK_F4, "F4"},
    {VK_F5, "F5"}, {VK_F6, "F6"}, {VK_F7, "F7"}, {VK_F8, "F8"},
    {VK_F9, "F9"}, {VK_F10, "F10"}, {VK_F11, "F11"}, {VK_F12, "F12"},
    {VK_F13, "F13"}, {VK_F14, "F14"}, {VK_F15, "F15"}, {VK_F16, "F16"},
    {VK_F17, "F17"}, {VK_F18, "F18"}, {VK_F19, "F19"}, {VK_F20, "F20"},
    {VK_F21, "F21"}, {VK_F22, "F22"}, {VK_F23, "F23"}, {VK_F24, "F24"},
    {VK_LEFT, "Left"}, {VK_RIGHT, "Right"}, {VK_UP, "Up"}, {VK_DOWN, "Down"},
    {VK_INSERT, "Ins"}, {VK_DELETE, "Del"}, {VK_HOME, "Home"}, {VK_END, "End"},
    {VK_PRIOR, "PgUp"}, {VK_NEXT, "PgDn"},
    {VK_CAPITAL, "Caps"}, {VK_SCROLL, "ScrLk"}, {VK_PAUSE, "Pause"},
    {VK_SNAPSHOT, "PrtSc"}, {VK_APPS, "Menu"},
    {VK_LWIN, "Win"}, {VK_RWIN, "Win"},
    {VK_NUMPAD0, "Num0"}, {VK_NUMPAD1, "Num1"}, {VK_NUMPAD2, "Num2"},
    {VK_NUMPAD3, "Num3"}, {VK_NUMPAD4, "Num4"}, {VK_NUMPAD5, "Num5"},
    {VK_NUMPAD6, "Num6"}, {VK_NUMPAD7, "Num7"}, {VK_NUMPAD8, "Num8"},
    {VK_NUMPAD9, "Num9"}, {VK_ADD, "Num+"}, {VK_SUBTRACT, "Num-"},
    {VK_MULTIPLY, "Num*"}, {VK_DIVIDE, "Num/"}, {VK_DECIMAL, "Num."},
    {VK_SEPARATOR, "Num,"},
    {VK_OEM_MINUS, "-"}, {VK_OEM_PLUS, "="}, {VK_OEM_1, ";"},
    {VK_OEM_COMMA, ","}, {VK_OEM_PERIOD, "."},
    {VK_OEM_2, "/"}, {VK_OEM_3, "`"}, {VK_OEM_4, "["},
    {VK_OEM_5, "\\"}, {VK_OEM_6, "]"}, {VK_OEM_7, "'"},
    {VK_OEM_102, "\\"},
    {VK_VOLUME_MUTE, "Mute"}, {VK_VOLUME_DOWN, "Vol-"},
    {VK_VOLUME_UP, "Vol+"}, {VK_MEDIA_NEXT_TRACK, "Next"},
    {VK_MEDIA_PREV_TRACK, "Prev"}, {VK_MEDIA_STOP, "Stop"},
    {VK_MEDIA_PLAY_PAUSE, "Play"},
    {VK_BROWSER_BACK, "Back"}, {VK_BROWSER_FORWARD, "Fwd"},
    {VK_BROWSER_REFRESH, "Refresh"}, {VK_BROWSER_HOME, "Home"},
    {VK_BROWSER_SEARCH, "Search"}, {VK_BROWSER_FAVORITES, "Fav"},
    {VK_LAUNCH_MAIL, "Mail"}, {VK_LAUNCH_MEDIA_SELECT, "Media"},
    {VK_LAUNCH_APP1, "App1"}, {VK_LAUNCH_APP2, "App2"}};

static const char *KeyNameFor(DWORD vk)
{
    int i;
    for (i = 0; i < (int)(sizeof(g_keyNames) / sizeof(g_keyNames[0])); i++)
        if (g_keyNames[i].vk == (BYTE)vk)
            return g_keyNames[i].name;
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

void Render_KeyViz(void)
{
    int i, x, y, len = 0;
    if (GetTickCount() >= s_until || s_text[0] == 0)
        return;
    while (s_text[len] != 0) len++;
    x = 24;
    y = g_app.screenH - 132;
    /* Opaque dark backing: a translucent white panel is invisible on XP's
       light/grey desktop backgrounds. */
    for (i = 0; i < 56; i++)
    {
        int j;
        for (j = 0; j < len * 18 + 20; j++)
            BlendPixel(x + j, y + i, 0, 0, 0, 200);
    }
    for (i = 0; i < len * 18 + 20; i++)
    {
        BlendPixel(x + i, y, 200, 200, 200, 220);
        BlendPixel(x + i, y + 55, 200, 200, 200, 220);
    }
    for (i = 0; i < 56; i++)
    {
        BlendPixel(x, y + i, 200, 200, 200, 220);
        BlendPixel(x + len * 18 + 19, y + i, 200, 200, 200, 220);
    }
    DrawSmallText(x + 10, y + 15, s_text, 3);
}
