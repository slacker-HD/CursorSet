/* cursorset.ini configuration - pure Win32, no CRT. */
#include <stddef.h>
#include "main.h"
#include "config.h"
#include "util.h"

#define INI_SECTION L"CursorSet"

static WCHAR g_iniPath[MAX_PATH];
static WCHAR g_iniTmpPath[MAX_PATH];
static WCHAR *g_iniWritePath;  /* points to g_iniPath or g_iniTmpPath */

static void BuildPath(void)
{
    WCHAR dir[MAX_PATH];
    DWORD n = GetModuleFileNameW(NULL, g_iniPath, MAX_PATH);
    int len;
    if (n == 0 || n >= MAX_PATH)
    {
        if (GetCurrentDirectoryW(MAX_PATH, dir) == 0)
            dir[0] = 0;
        len = WcsLen(dir);
        if (len > 0 && len + 2 <= MAX_PATH &&
            dir[len - 1] != L'\\' && dir[len - 1] != L'/')
        {
            dir[len] = L'\\';
            dir[len + 1] = 0;
        }
    }
    else
    {
        WcsGetDir(g_iniPath, dir, MAX_PATH);
    }
    WcsCpy(g_iniPath, dir);
    WcsCat(g_iniPath, L"cursorset.ini");
    WcsCpy(g_iniTmpPath, dir);
    WcsCat(g_iniTmpPath, L"cursorset.ini.tmp");
    g_iniWritePath = g_iniPath;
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
    g_app.cfg.cursorTrail = TRUE;
    g_app.cfg.cursorTrailLen = 1;
    g_app.cfg.clickFirework = TRUE;
    g_app.cfg.fireworkColor = -1;
    g_app.cfg.speedLines = FALSE;
    g_app.cfg.speedColor = PAL_CYAN;
    g_app.cfg.speedLen = SPEED_NORMAL;
    g_app.cfg.crosshair = FALSE;
    g_app.cfg.crosshairOnPress = FALSE;
    g_app.cfg.timeMark = FALSE;
    g_app.cfg.coordDisplay = FALSE;
    g_app.cfg.screenRuler = FALSE;
    g_app.cfg.highlighter = FALSE;
    g_app.cfg.highlighterBreath = FALSE;
    g_app.cfg.clickFx = TRUE;
    g_app.cfg.spotlight = FALSE;
    g_app.cfg.locateCtrl = TRUE;
    g_app.cfg.trackMouse = FALSE;
    g_app.cfg.keyViz = TRUE;
    g_app.cfg.windowReveal = TRUE;
    g_app.cfg.cursorWrap = FALSE;
    g_app.cfg.edgeBarrier = FALSE;
    g_app.cfg.edgeBarrierWidth = 40;
    g_app.cfg.edgeBarrierShiftBypass = TRUE;
    g_app.cfg.particleOn = TRUE;
    g_app.cfg.gravityOn = FALSE;
    g_app.cfg.lang = 0;
    g_app.cfg.autoButton = 0;
    g_app.cfg.autoInterval = 200;
    g_app.cfg.autoCount = 50;
    g_app.cfg.autoPattern = 0;
    g_app.cfg.autoHoldMs = 0;
    g_app.cfg.autoCountdown = FALSE;
    g_app.cfg.autoHotkeyMod = 7;    /* Ctrl+Shift+Alt */
    g_app.cfg.autoHotkeyVk = VK_F7;
    g_app.cfg.lockHotkeyMod = 7;    /* Ctrl+Shift+Alt */
    g_app.cfg.lockHotkeyVk = VK_F8;
    g_app.cfg.rulerHotkeyMod = 7;   /* Ctrl+Shift+Alt */
    g_app.cfg.rulerHotkeyVk = VK_F9;
    g_app.cfg.markHotkeyMod = 7;    /* Ctrl+Shift+Alt */
    g_app.cfg.markHotkeyVk = VK_F10;
    g_app.cfg.menuHotkeyMod = 7;    /* Ctrl+Shift+Alt */
    g_app.cfg.menuHotkeyVk = VK_F11;
    g_app.cfg.markColor = PAL_YELLOW;
    g_app.cfg.markWidth = 1;    /* 0=thin, 1=medium, 2=thick */
    g_app.cfg.markTool = MARK_TOOL_LINE;
    g_app.cfg.markFade = FALSE;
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
    IntToW(value, buf);
    WritePrivateProfileStringW(INI_SECTION, key, buf, g_iniWritePath);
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
    {L"CursorTrail", TRUE, offsetof(Config, cursorTrail)},
    {L"ClickFirework", TRUE, offsetof(Config, clickFirework)},
    {L"HighlighterBreath", FALSE, offsetof(Config, highlighterBreath)},
    {L"SpeedLines", FALSE, offsetof(Config, speedLines)},
    {L"Crosshair", FALSE, offsetof(Config, crosshair)},
    {L"CrosshairOnPress", FALSE, offsetof(Config, crosshairOnPress)},
    {L"TimeMark", FALSE, offsetof(Config, timeMark)},
    {L"CoordDisplay", FALSE, offsetof(Config, coordDisplay)},
    {L"ScreenRuler", FALSE, offsetof(Config, screenRuler)},
    {L"Highlighter", FALSE, offsetof(Config, highlighter)},
    {L"ClickFx", TRUE, offsetof(Config, clickFx)},
    {L"ClickText", TRUE, offsetof(Config, clickText)},
    {L"Spotlight", FALSE, offsetof(Config, spotlight)},
    {L"CtrlLocate", TRUE, offsetof(Config, locateCtrl)},
    {L"TrackMouse", FALSE, offsetof(Config, trackMouse)},
    {L"KeyViz", TRUE, offsetof(Config, keyViz)},
    {L"WindowReveal", TRUE, offsetof(Config, windowReveal)},
    {L"CursorWrap", FALSE, offsetof(Config, cursorWrap)},
    {L"EdgeBarrier", FALSE, offsetof(Config, edgeBarrier)},
    {L"EdgeBarrierShiftBypass", TRUE, offsetof(Config, edgeBarrierShiftBypass)},
    {L"CursorHide", FALSE, offsetof(Config, cursorHide)},
    {L"HideOnKeyboard", TRUE, offsetof(Config, hideOnKeyboard)},
    {L"HideOnIdle", FALSE, offsetof(Config, hideOnIdle)},
    {L"ParticleOn", TRUE, offsetof(Config, particleOn)},
    {L"GravityOn", FALSE, offsetof(Config, gravityOn)},
    {L"MarkFade", FALSE, offsetof(Config, markFade)}};

static const ScalarCfg g_colorCfg[] = {
    {L"CrosshairColor", PAL_WHITE, offsetof(Config, crosshairColor)},
    {L"HighlighterColor", PAL_YELLOW, offsetof(Config, highlighterColor)},
    {L"SpeedColor", PAL_CYAN, offsetof(Config, speedColor)},
    {L"ClickLeftColor", PAL_RED, offsetof(Config, clickLeftColor)},
    {L"ClickRightColor", PAL_GREEN, offsetof(Config, clickRightColor)},
    {L"ClickMiddleColor", PAL_CYAN, offsetof(Config, clickMiddleColor)},
    {L"WheelUpColor", PAL_CYAN, offsetof(Config, wheelUpColor)},
    {L"WheelDownColor", PAL_MAGENTA, offsetof(Config, wheelDownColor)},
    {L"DragColor", PAL_YELLOW, offsetof(Config, dragColor)},
    {L"DoubleColor", PAL_ORANGE, offsetof(Config, doubleColor)},
    {L"LongColor", PAL_BLUE, offsetof(Config, longColor)},
    {L"MarkColor", PAL_YELLOW, offsetof(Config, markColor)}};

#define CFG_INT(offset) (*(int *)((BYTE *)&g_app.cfg + (offset)))
#define ARRAY_LEN(a) ((int)(sizeof(a) / sizeof((a)[0])))

static int ClampInt(const WCHAR *key, int def, int lo, int hi)
{
    int v = GetInt(key, def);
    return (v >= lo && v <= hi) ? v : def;
}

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
    g_app.cfg.lang = (GetInt(L"Language", 0) == 1) ? 1 : 0;
    g_app.cfg.color = (ColorMode)ClampInt(L"Color", 4, 0, 4);
    g_app.cfg.size = (SizeMode)ClampInt(L"Size", 2, 0, 2);
    g_app.cfg.count = (CountMode)(2 - ClampInt(L"MaxStar", 1, 0, 2));
    for (v = 0; v < ARRAY_LEN(g_boolCfg); v++)
        CFG_INT(g_boolCfg[v].offset) = GetInt(g_boolCfg[v].key, g_boolCfg[v].def) != 0;
    /* CursorWrap owns the screen edge; WindowReveal cannot use it at the same time. */
    if (g_app.cfg.cursorWrap && g_app.cfg.windowReveal)
        g_app.cfg.windowReveal = FALSE;
    /* Constant spotlight and hold-Ctrl+Alt trigger share one overlay. */
    if (g_app.cfg.spotlight && g_app.cfg.trackMouse)
        g_app.cfg.trackMouse = FALSE;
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
    g_app.cfg.autoButton = ClampInt(L"AutoButton", 0, 0, 2);
    g_app.cfg.autoInterval = ClampInt(L"AutoInterval", 200, 50, 60000);
    g_app.cfg.autoCount = ClampInt(L"AutoCount", 50, 0, 100000);
    g_app.cfg.autoPattern = ClampInt(L"AutoPattern", 0, 0, 2);
    g_app.cfg.autoHoldMs = ClampInt(L"AutoHoldMs", 0, 0, 1000);
    g_app.cfg.autoCountdown = GetInt(L"AutoCountdown", 0) != 0;
    g_app.cfg.autoHotkeyMod = ClampInt(L"AutoHotkeyMod", 7, 0, 7);
    g_app.cfg.autoHotkeyVk = ClampInt(L"AutoHotkeyVk", VK_F7, 0, 255);
    if (g_app.cfg.autoHotkeyVk == VK_ESCAPE)
        g_app.cfg.autoHotkeyVk = VK_F7;
    g_app.cfg.lockHotkeyMod = ClampInt(L"LockHotkeyMod", 7, 0, 7);
    g_app.cfg.lockHotkeyVk = ClampInt(L"LockHotkeyVk", VK_F8, 0, 255);
    if (g_app.cfg.lockHotkeyVk == VK_ESCAPE)
        g_app.cfg.lockHotkeyVk = VK_F8;
    g_app.cfg.rulerHotkeyMod = ClampInt(L"RulerHotkeyMod", 7, 0, 7);
    g_app.cfg.rulerHotkeyVk = ClampInt(L"RulerHotkeyVk", VK_F9, 0, 255);
    if (g_app.cfg.rulerHotkeyVk == VK_ESCAPE)
        g_app.cfg.rulerHotkeyVk = VK_F9;
    g_app.cfg.markHotkeyMod = ClampInt(L"MarkHotkeyMod", 7, 0, 7);
    g_app.cfg.markHotkeyVk = ClampInt(L"MarkHotkeyVk", VK_F10, 0, 255);
    if (g_app.cfg.markHotkeyVk == VK_ESCAPE)
        g_app.cfg.markHotkeyVk = VK_F10;
    g_app.cfg.menuHotkeyMod = ClampInt(L"MenuHotkeyMod", 7, 0, 7);
    g_app.cfg.menuHotkeyVk = ClampInt(L"MenuHotkeyVk", VK_F11, 0, 255);
    if (g_app.cfg.menuHotkeyVk == VK_ESCAPE)
        g_app.cfg.menuHotkeyVk = VK_F11;
    g_app.cfg.markWidth = ClampInt(L"MarkWidth", 1, 0, 2);
    g_app.cfg.markTool = ClampInt(L"MarkTool", MARK_TOOL_LINE, 0, 2);
    g_app.cfg.hideIdleSec = ClampInt(L"HideIdleSec", 5, 1, 60);
    g_app.cfg.cursorTrailLen = ClampInt(L"CursorTrailLen", 1, 0, 2);
    g_app.cfg.speedLen = (SpeedLenMode)ClampInt(L"SpeedLen", SPEED_NORMAL, 0, 2);
    g_app.cfg.fireworkColor = ClampInt(L"FireworkColor", -1, -1, PALETTE_COUNT - 1);
    /* Edge barrier strength in px (10..100); Shift bypass defaults to on. */
    g_app.cfg.edgeBarrierWidth = ClampInt(L"EdgeBarrierWidth", 40, 10, 100);
    /* 删除旧版本遗留的无用键 */
    WritePrivateProfileStringW(INI_SECTION, L"Trail", NULL, g_iniPath);
    WritePrivateProfileStringW(INI_SECTION, L"Info", NULL, g_iniPath);
    WritePrivateProfileStringW(INI_SECTION, L"Version", NULL, g_iniPath);
    WritePrivateProfileStringW(INI_SECTION, L"System", NULL, g_iniPath);
    WritePrivateProfileStringW(INI_SECTION, L"Star", NULL, g_iniPath);
    WritePrivateProfileStringW(INI_SECTION, L"ColorPicker", NULL, g_iniPath);
    WritePrivateProfileStringW(INI_SECTION, L"BreathGlow", NULL, g_iniPath);
    WritePrivateProfileStringW(INI_SECTION, L"GlowColor", NULL, g_iniPath);
}

static void WriteAllSettings(void)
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
    PutInt(L"LockHotkeyMod", g_app.cfg.lockHotkeyMod);
    PutInt(L"LockHotkeyVk", g_app.cfg.lockHotkeyVk);
    PutInt(L"RulerHotkeyMod", g_app.cfg.rulerHotkeyMod);
    PutInt(L"RulerHotkeyVk", g_app.cfg.rulerHotkeyVk);
    PutInt(L"MarkHotkeyMod", g_app.cfg.markHotkeyMod);
    PutInt(L"MarkHotkeyVk", g_app.cfg.markHotkeyVk);
    PutInt(L"MenuHotkeyMod", g_app.cfg.menuHotkeyMod);
    PutInt(L"MenuHotkeyVk", g_app.cfg.menuHotkeyVk);
    PutInt(L"MarkWidth", g_app.cfg.markWidth);
    PutInt(L"MarkTool", g_app.cfg.markTool);
    PutInt(L"HideIdleSec", g_app.cfg.hideIdleSec);
    PutInt(L"CursorTrailLen", g_app.cfg.cursorTrailLen);
    PutInt(L"SpeedLen", g_app.cfg.speedLen);
    PutInt(L"FireworkColor", g_app.cfg.fireworkColor);
    PutInt(L"EdgeBarrierWidth", g_app.cfg.edgeBarrierWidth);
}

void Config_Save(void)
{
    /* Write to a temporary file first, then atomically replace the real ini.
     * A crash mid-write can only damage the temp file, never the user's
     * settings. MoveFileEx with REPLACE_EXISTING stays XP-compatible. */
    DeleteFileW(g_iniTmpPath);
    g_iniWritePath = g_iniTmpPath;
    WriteAllSettings();

    if (MoveFileExW(g_iniTmpPath, g_iniPath, MOVEFILE_REPLACE_EXISTING))
    {
        g_iniWritePath = g_iniPath;
        return;
    }
    /* Fallback (e.g. ini locked): a full in-place rewrite. */
    g_iniWritePath = g_iniPath;
    WriteAllSettings();
}
