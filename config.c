/* cursorset.ini configuration - pure Win32, no CRT. */
#include <stddef.h>
#include "main.h"
#include "config.h"
#include "util.h"

#define INI_SECTION L"CursorSet"

static WCHAR g_iniPath[MAX_PATH];

static void IntToStr(int v, WCHAR *out)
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

static void BuildPath(void)
{
    WCHAR dir[MAX_PATH];
    GetModuleFileNameW(NULL, g_iniPath, MAX_PATH);
    WcsGetDir(g_iniPath, dir, MAX_PATH);
    WcsCpy(g_iniPath, dir);
    WcsCat(g_iniPath, L"cursorset.ini");
}

void Config_Init(void)
{
    ZeroStruct(&g_app.cfg, sizeof(g_app.cfg));
    g_app.cfg.shape = SHAPE_BUBBLE | SHAPE_STAR;
    g_app.cfg.color = COL_MULTI;
    g_app.cfg.size = SIZE_MIXED;
    g_app.cfg.count = COUNT_NORMAL;
    g_app.cfg.idleFade = TRUE;
    g_app.cfg.maxStars = 32;
    g_app.cfg.posX = 0;
    g_app.cfg.posY = 0;
    g_app.cfg.shakeZoom = TRUE;
    g_app.cfg.crosshair = FALSE;
    g_app.cfg.highlighter = FALSE;
    g_app.cfg.clickFx = TRUE;
    g_app.cfg.spotlight = FALSE;
    g_app.cfg.locateCtrl = TRUE;
    g_app.cfg.keyViz = TRUE;
    g_app.cfg.windowReveal = TRUE;
    g_app.cfg.cursorWrap = FALSE;
    g_app.cfg.particleOn = TRUE;
    g_app.cfg.lang = 0;
    g_app.cfg.autoButton = 0;
    g_app.cfg.autoInterval = 200;
    g_app.cfg.autoCount = 50;
    g_app.cfg.autoPattern = 0;
    g_app.cfg.autoHoldMs = 0;
    g_app.cfg.autoCountdown = FALSE;
    g_app.cfg.autoHotkeyMod = 0;
    g_app.cfg.autoHotkeyVk = VK_F7;
    g_app.cfg.crosshairColor = PAL_WHITE;
    g_app.cfg.highlighterColor = PAL_YELLOW;
    g_app.cfg.clickLeftColor = PAL_RED;
    g_app.cfg.clickRightColor = PAL_GREEN;
    g_app.cfg.clickMiddleColor = PAL_CYAN;
    g_app.cfg.wheelUpColor = PAL_CYAN;
    g_app.cfg.wheelDownColor = PAL_MAGENTA;
    g_app.cfg.dragColor = PAL_YELLOW;
    g_app.cfg.doubleColor = PAL_ORANGE;
    g_app.cfg.longColor = PAL_BLUE;
    BuildPath();
}

static int GetInt(const WCHAR *key, int def)
{
    return (int)GetPrivateProfileIntW(INI_SECTION, key, def, g_iniPath);
}

static void PutInt(const WCHAR *key, int value)
{
    WCHAR buf[32];
    IntToStr(value, buf);
    WritePrivateProfileStringW(INI_SECTION, key, buf, g_iniPath);
}

typedef struct
{
    const WCHAR *key;
    int def;
    int offset;
} ScalarCfg;

static const ScalarCfg g_boolCfg[] = {
    {L"Always", TRUE, offsetof(Config, idleFade)},
    {L"ShakeZoom", TRUE, offsetof(Config, shakeZoom)},
    {L"Crosshair", FALSE, offsetof(Config, crosshair)},
    {L"Highlighter", FALSE, offsetof(Config, highlighter)},
    {L"ClickFx", TRUE, offsetof(Config, clickFx)},
    {L"ClickText", TRUE, offsetof(Config, clickText)},
    {L"Spotlight", FALSE, offsetof(Config, spotlight)},
    {L"CtrlLocate", TRUE, offsetof(Config, locateCtrl)},
    {L"KeyViz", TRUE, offsetof(Config, keyViz)},
    {L"WindowReveal", TRUE, offsetof(Config, windowReveal)},
    {L"CursorWrap", FALSE, offsetof(Config, cursorWrap)},
    {L"CursorHide", FALSE, offsetof(Config, cursorHide)},
    {L"HideOnKeyboard", TRUE, offsetof(Config, hideOnKeyboard)},
    {L"HideOnIdle", FALSE, offsetof(Config, hideOnIdle)},
    {L"ParticleOn", TRUE, offsetof(Config, particleOn)}};

static const ScalarCfg g_colorCfg[] = {
    {L"CrosshairColor", PAL_WHITE, offsetof(Config, crosshairColor)},
    {L"HighlighterColor", PAL_YELLOW, offsetof(Config, highlighterColor)},
    {L"ClickLeftColor", PAL_RED, offsetof(Config, clickLeftColor)},
    {L"ClickRightColor", PAL_GREEN, offsetof(Config, clickRightColor)},
    {L"ClickMiddleColor", PAL_CYAN, offsetof(Config, clickMiddleColor)},
    {L"WheelUpColor", PAL_CYAN, offsetof(Config, wheelUpColor)},
    {L"WheelDownColor", PAL_MAGENTA, offsetof(Config, wheelDownColor)},
    {L"DragColor", PAL_YELLOW, offsetof(Config, dragColor)},
    {L"DoubleColor", PAL_ORANGE, offsetof(Config, doubleColor)},
    {L"LongColor", PAL_BLUE, offsetof(Config, longColor)}};

#define CFG_INT(offset) (*(int *)((BYTE *)&g_app.cfg + (offset)))
#define ARRAY_LEN(a) ((int)(sizeof(a) / sizeof((a)[0])))

void Config_Load(void)
{
    int v;
    /* ShapeMask stores the exact bit mask; Type is kept for old INI files. */
    v = GetInt(L"ShapeMask", -1);
    if (v >= 0 && v <= SHAPE_ALL)
        g_app.cfg.shape = (ShapeMode)v;
    else
    {
        v = GetInt(L"Type", 3);
        if (v == 0) g_app.cfg.shape = SHAPE_BUBBLE;
        else if (v == 1) g_app.cfg.shape = SHAPE_STAR;
        else if (v == 2) g_app.cfg.shape = SHAPE_BUBBLE | SHAPE_STAR;
        else if ((v & SHAPE_ALL) != 0) g_app.cfg.shape = (ShapeMode)(v & SHAPE_ALL);
        else g_app.cfg.shape = SHAPE_BUBBLE | SHAPE_STAR;
    }
    v = GetInt(L"Language", 0);
    g_app.cfg.lang = (v == 1) ? 1 : 0;
    v = GetInt(L"Color", 4);
    g_app.cfg.color = (v >= 0 && v <= 4) ? (ColorMode)v : COL_MULTI;
    v = GetInt(L"Size", 2);
    g_app.cfg.size = (v >= 0 && v <= 2) ? (SizeMode)v : SIZE_MIXED;
    v = GetInt(L"MaxStar", 1);
    g_app.cfg.count = (v >= 0 && v <= 2) ? (CountMode)(2 - v) : COUNT_NORMAL;
    for (v = 0; v < ARRAY_LEN(g_boolCfg); v++)
        CFG_INT(g_boolCfg[v].offset) = GetInt(g_boolCfg[v].key, g_boolCfg[v].def) != 0;
    /* CursorWrap owns the screen edge; WindowReveal cannot use it at the same time. */
    if (g_app.cfg.cursorWrap && g_app.cfg.windowReveal)
        g_app.cfg.windowReveal = FALSE;
    for (v = 0; v < ARRAY_LEN(g_colorCfg); v++)
    {
        int color = GetInt(g_colorCfg[v].key, g_colorCfg[v].def);
        CFG_INT(g_colorCfg[v].offset) =
            (color >= 0 && color < PALETTE_COUNT) ? color : g_colorCfg[v].def;
    }
    v = GetInt(L"PosX", 0);
    g_app.cfg.posX = v;
    v = GetInt(L"PosY", 0);
    g_app.cfg.posY = v;
    v = GetInt(L"AutoButton", 0);
    g_app.cfg.autoButton = (v >= 0 && v <= 2) ? v : 0;
    v = GetInt(L"AutoInterval", 200);
    g_app.cfg.autoInterval = (v >= 50 && v <= 60000) ? v : 200;
    v = GetInt(L"AutoCount", 50);
    g_app.cfg.autoCount = (v >= 0 && v <= 100000) ? v : 50;
    v = GetInt(L"AutoPattern", 0);
    g_app.cfg.autoPattern = (v >= 0 && v <= 2) ? v : 0;
    v = GetInt(L"AutoHoldMs", 0);
    g_app.cfg.autoHoldMs = (v >= 0 && v <= 1000) ? v : 0;
    v = GetInt(L"AutoCountdown", 0);
    g_app.cfg.autoCountdown = v != 0;
    v = GetInt(L"AutoHotkeyMod", 0);
    g_app.cfg.autoHotkeyMod = (v >= 0 && v <= 7) ? v : 0;
    v = GetInt(L"AutoHotkeyVk", VK_F7);
    g_app.cfg.autoHotkeyVk = (v > 0 && v < 256 && v != VK_ESCAPE) ? v : (int)VK_F7;
    v = GetInt(L"HideIdleSec", 5);
    g_app.cfg.hideIdleSec = (v >= 1 && v <= 60) ? v : 5;
    /* 删除旧版本遗留的无用键 */
    WritePrivateProfileStringW(INI_SECTION, L"Trail", NULL, g_iniPath);
    WritePrivateProfileStringW(INI_SECTION, L"Info", NULL, g_iniPath);
    WritePrivateProfileStringW(INI_SECTION, L"Version", NULL, g_iniPath);
    WritePrivateProfileStringW(INI_SECTION, L"System", NULL, g_iniPath);
    WritePrivateProfileStringW(INI_SECTION, L"Star", NULL, g_iniPath);
    WritePrivateProfileStringW(INI_SECTION, L"ColorPicker", NULL, g_iniPath);
}

void Config_Save(void)
{
    int v;
    PutInt(L"Type", (int)g_app.cfg.shape);
    PutInt(L"ShapeMask", (int)g_app.cfg.shape);
    PutInt(L"Language", g_app.cfg.lang);
    PutInt(L"Color", (int)g_app.cfg.color);
    PutInt(L"Size", (int)g_app.cfg.size);
    PutInt(L"MaxStar", 2 - (int)g_app.cfg.count);
    for (v = 0; v < ARRAY_LEN(g_boolCfg); v++)
        PutInt(g_boolCfg[v].key, CFG_INT(g_boolCfg[v].offset) ? 1 : 0);
    for (v = 0; v < ARRAY_LEN(g_colorCfg); v++)
        PutInt(g_colorCfg[v].key, CFG_INT(g_colorCfg[v].offset));
    PutInt(L"PosX", g_app.cfg.posX);
    PutInt(L"PosY", g_app.cfg.posY);
    PutInt(L"AutoButton", g_app.cfg.autoButton);
    PutInt(L"AutoInterval", g_app.cfg.autoInterval);
    PutInt(L"AutoCount", g_app.cfg.autoCount);
    PutInt(L"AutoPattern", g_app.cfg.autoPattern);
    PutInt(L"AutoHoldMs", g_app.cfg.autoHoldMs);
    PutInt(L"AutoCountdown", g_app.cfg.autoCountdown ? 1 : 0);
    PutInt(L"AutoHotkeyMod", g_app.cfg.autoHotkeyMod);
    PutInt(L"AutoHotkeyVk", g_app.cfg.autoHotkeyVk);
    PutInt(L"HideIdleSec", g_app.cfg.hideIdleSec);
}
