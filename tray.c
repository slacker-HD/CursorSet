/* Tray icon, popup menu and command handling. */
#include <stddef.h>
#include "main.h"
#include "tray.h"
#include "particles.h"
#include "cursor_zoom.h"
#include "cursor_wrap.h"
#include "cursor_hide.h"
#include "clickfx.h"
#include "effect_window.h"
#include "ruler.h"
#include "mark.h"
#include "color_picker.h"
#include "window_reveal.h"
#include "about.h"
#include "config.h"
#include "autoclick_dialog.h"
#include "hotkey_dialog.h"
#include "status.h"
#include "util.h"
#include "lang.h"

static UINT Checked(BOOL on)
{
    return MF_STRING | (on ? MF_CHECKED : 0);
}

static void InitNid(NOTIFYICONDATAW *nid)
{
    ZeroStruct(nid, sizeof(*nid));
    /* sizeof() is the Vista+ layout on modern SDKs; XP only understands V2. */
    nid->cbSize = NOTIFYICONDATA_V2_SIZE;
    nid->hWnd = g_app.hwndMain;
    nid->uID = TRAY_ID;
}

void Tray_Add(void)
{
    NOTIFYICONDATAW nid;
    InitNid(&nid);
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = WM_APP_TRAY;
    g_app.hTrayOn = (HICON)LoadImageW(g_app.hInst, MAKEINTRESOURCEW(IDI_TRAY_ON), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
    nid.hIcon = g_app.hTrayOn;
    WcsCpy(nid.szTip, APP_TITLE);
    Shell_NotifyIconW(NIM_ADD, &nid);
}

void Tray_Remove(void)
{
    NOTIFYICONDATAW nid;
    if (g_app.hwndMain == NULL)
        return;
    InitNid(&nid);
    Shell_NotifyIconW(NIM_DELETE, &nid);
    if (g_app.hTrayOn != NULL)
        DestroyIcon(g_app.hTrayOn);
}

static const int g_colorBases[] = {
    IDM_CROSS_COLOR_BASE, IDM_HIGH_COLOR_BASE, IDM_LEFT_COLOR_BASE,
    IDM_RIGHT_COLOR_BASE, IDM_MIDDLE_COLOR_BASE, IDM_WHEELUP_COLOR_BASE,
    IDM_WHEELDN_COLOR_BASE, IDM_DRAG_COLOR_BASE, IDM_DOUBLE_COLOR_BASE,
    IDM_LONG_COLOR_BASE, IDM_SPEED_COLOR_BASE, IDM_MARK_COLOR_BASE};
static const int g_colorOffsets[] = {
    offsetof(Config, crosshairColor), offsetof(Config, highlighterColor),
    offsetof(Config, clickLeftColor), offsetof(Config, clickRightColor),
    offsetof(Config, clickMiddleColor), offsetof(Config, wheelUpColor),
    offsetof(Config, wheelDownColor), offsetof(Config, dragColor),
    offsetof(Config, doubleColor), offsetof(Config, longColor),
    offsetof(Config, speedColor), offsetof(Config, markColor)};
#define COLOR_TARGET_COUNT ((int)(sizeof(g_colorBases) / sizeof(g_colorBases[0])))

static int *ColorSetting(int target)
{
    return (int *)((BYTE *)&g_app.cfg + g_colorOffsets[target]);
}

static void AppendColorMenu(HMENU parent, int target)
{
    HMENU sub = CreateMenu();
    int current = *ColorSetting(target);
    int j;
    for (j = 0; j < PALETTE_COUNT; j++)
        AppendMenuW(sub, Checked(current == j),
                    g_colorBases[target] + j, LangText(LANG_WHITE + j));
    AppendMenuW(parent, MF_POPUP, (UINT_PTR)sub, LangText(LANG_TARGET_CROSS + target));
}

typedef struct
{
    WORD id;
    BYTE offset;
    BYTE lang;
} MenuToggle;

#define ARRAY_LEN(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* One row describes a config-backed toggle end to end: its menu command,
 * the Config field it flips, and the side effect to run after the flip.
 * Menu layout arrays below only decide ordering, label and checked state. */
typedef struct
{
    WORD id;
    BYTE offset;
    BYTE fx;
} ToggleDef;

enum
{
    FX_NONE = 0, FX_PARTICLES, FX_ZOOM, FX_TRAIL, FX_TIME, FX_GRAVITY,
    FX_CLICK, FX_RULER, FX_WRAP, FX_REVEAL, FX_CURSOR_HIDE
};

static const ToggleDef s_toggleDefs[] = {
    {IDM_FADE_DISABLE, offsetof(Config, idleFade), FX_NONE},
    {IDM_STOP, offsetof(Config, particleOn), FX_PARTICLES},
    {IDM_SHAKE_ZOOM, offsetof(Config, shakeZoom), FX_ZOOM},
    {IDM_CURSOR_TRAIL, offsetof(Config, cursorTrail), FX_TRAIL},
    {IDM_CTRL_LOCATE, offsetof(Config, locateCtrl), FX_NONE},
    {IDM_TRACK_MOUSE, offsetof(Config, trackMouse), FX_NONE},
    {IDM_KEY_VIZ, offsetof(Config, keyViz), FX_NONE},
    {IDM_WINDOW_REVEAL, offsetof(Config, windowReveal), FX_REVEAL},
    {IDM_CURSOR_WRAP, offsetof(Config, cursorWrap), FX_WRAP},
    {IDM_EDGE_BARRIER, offsetof(Config, edgeBarrier), FX_NONE},
    {IDM_EB_SHIFT_BYPASS, offsetof(Config, edgeBarrierShiftBypass), FX_NONE},
    {IDM_CURSOR_HIDE, offsetof(Config, cursorHide), FX_CURSOR_HIDE},
    {IDM_HIDE_ON_KEYBOARD, offsetof(Config, hideOnKeyboard), FX_CURSOR_HIDE},
    {IDM_HIDE_ON_IDLE, offsetof(Config, hideOnIdle), FX_CURSOR_HIDE},
    {IDM_CROSSHAIR, offsetof(Config, crosshair), FX_NONE},
    {IDM_CROSSHAIR_PRESS, offsetof(Config, crosshairOnPress), FX_NONE},
    {IDM_HIGHLIGHTER, offsetof(Config, highlighter), FX_NONE},
    {IDM_SPOTLIGHT, offsetof(Config, spotlight), FX_NONE},
    {IDM_CLICK_FX, offsetof(Config, clickFx), FX_CLICK},
    {IDM_CLICK_FIREWORK, offsetof(Config, clickFirework), FX_NONE},
    {IDM_CLICK_TEXT, offsetof(Config, clickText), FX_NONE},
    {IDM_TIME_MARK, offsetof(Config, timeMark), FX_TIME},
    {IDM_COORD_DISPLAY, offsetof(Config, coordDisplay), FX_NONE},
    {IDM_RULER, offsetof(Config, screenRuler), FX_RULER},
    {IDM_HIGHLIGHTER_BREATH, offsetof(Config, highlighterBreath), FX_NONE},
    {IDM_SPEED_LINES, offsetof(Config, speedLines), FX_NONE},
    {IDM_GRAVITY, offsetof(Config, gravityOn), FX_GRAVITY},
    {IDM_MARK_FADE, offsetof(Config, markFade), FX_NONE}};

static void ApplyToggleFx(BYTE fx, BOOL on)
{
    switch (fx)
    {
    case FX_PARTICLES:
        if (!on) Particles_Reset();
        break;
    case FX_ZOOM:
        if (!on) Render_CursorZoomReset();
        break;
    case FX_TRAIL:
        if (!on) EffectWindows_ResetTrail();
        break;
    case FX_TIME:
        if (!on) EffectWindows_ResetTimeMark();
        break;
    case FX_GRAVITY:
        Particles_Reset();
        break;
    case FX_CLICK:
        if (!on) ClickEffects_Reset();
        break;
    case FX_RULER:
        if (!on) Ruler_Stop();
        Status_HotkeyBalloon(on ? UI(RULER_ON) : UI(RULER_OFF),
                             g_app.cfg.rulerHotkeyMod, g_app.cfg.rulerHotkeyVk,
                             on ? UI(HINT_RULER_OFF) : UI(HINT_RULER_ON));
        break;
    case FX_WRAP:
        CursorWrap_ResetState();
        if (on) g_app.cfg.windowReveal = FALSE;
        break;
    case FX_REVEAL:
        if (on)
        {
            g_app.cfg.cursorWrap = FALSE;
            CursorWrap_ResetState();
        }
        break;
    case FX_CURSOR_HIDE:
        CursorHide_Reset();
        break;
    default:
        break;
    }
}

static const MenuToggle s_topTogglesA[] = {
    {IDM_SHAKE_ZOOM, offsetof(Config, shakeZoom), LANG_QUICK_SHAKE}};
static const MenuToggle s_topTogglesB[] = {
    {IDM_KEY_VIZ, offsetof(Config, keyViz), LANG_KEY_VIZ},
    {IDM_WINDOW_REVEAL, offsetof(Config, windowReveal), LANG_WINDOW_REVEAL},
    {IDM_CURSOR_WRAP, offsetof(Config, cursorWrap), LANG_CURSOR_WRAP},
    {IDM_TIME_MARK, offsetof(Config, timeMark), LANG_TIME_MARK},
    {IDM_COORD_DISPLAY, offsetof(Config, coordDisplay), LANG_COORD_DISPLAY},
    {IDM_RULER, offsetof(Config, screenRuler), LANG_RULER}};
static const MenuToggle s_particleToggles[] = {
    {IDM_STOP, offsetof(Config, particleOn), LANG_PARTICLES_ON},
    {IDM_FADE_DISABLE, offsetof(Config, idleFade), LANG_IDLE_PARTICLES},
    {IDM_GRAVITY, offsetof(Config, gravityOn), LANG_GRAVITY}};

static void AppendToggleItems(HMENU menu, const MenuToggle *items, int count)
{
    int i;
    for (i = 0; i < count; i++)
    {
        BOOL on = *(BOOL *)((BYTE *)&g_app.cfg + items[i].offset);
        AppendMenuW(menu, Checked(on), items[i].id, LangText(items[i].lang));
    }
}

static void AppendEnumMenu(HMENU parent, int title, const WORD *ids,
                           const BYTE *langs, int count, int current)
{
    HMENU sub = CreateMenu();
    int i;
    for (i = 0; i < count; i++)
        AppendMenuW(sub, Checked(current == i), ids[i], LangText(langs[i]));
    AppendMenuW(parent, MF_POPUP, (UINT_PTR)sub, LangText(title));
}

static const BYTE s_shapeBits[6] = {
    SHAPE_BUBBLE, SHAPE_STAR, SHAPE_HEART,
    SHAPE_DIAMOND, SHAPE_SNOW, SHAPE_TRIANGLE};
static const WORD s_shapeIds[6] = {
    IDM_SHAPE_BUBBLE, IDM_SHAPE_STAR, IDM_SHAPE_HEART,
    IDM_SHAPE_DIAMOND, IDM_SHAPE_SNOW, IDM_SHAPE_TRIANGLE};
static const BYTE s_shapeLangs[6] = {
    LANG_BUBBLE, LANG_STAR, LANG_HEART,
    LANG_DIAMOND, LANG_SNOW, LANG_TRIANGLE};
static const WORD s_colorIds[5] = {
    IDM_COLOR_CYAN, IDM_COLOR_RED, IDM_COLOR_YELLOW,
    IDM_COLOR_GREEN, IDM_COLOR_MULTI};
static const BYTE s_colorLangs[5] = {
    LANG_CYAN, LANG_RED_ALT, LANG_YELLOW, LANG_GREEN, LANG_MULTI_COLOR};
static const WORD s_sizeIds[3] = {
    IDM_SIZE_LARGE, IDM_SIZE_SMALL, IDM_SIZE_MIXED};
static const BYTE s_sizeLangs[3] = {
    LANG_LARGE, LANG_SMALL, LANG_MIXED_SIZE};
static const WORD s_countIds[3] = {
    IDM_COUNT_HIGH, IDM_COUNT_NORMAL, IDM_COUNT_LOW};
static const BYTE s_countLangs[3] = {
    LANG_COUNT_HIGH, LANG_COUNT_NORMAL, LANG_COUNT_LOW};
static const WORD s_idleIds[6] = {
    IDM_HIDE_IDLE_BASE, IDM_HIDE_IDLE_BASE + 1, IDM_HIDE_IDLE_BASE + 2,
    IDM_HIDE_IDLE_BASE + 3, IDM_HIDE_IDLE_BASE + 4, IDM_HIDE_IDLE_BASE + 5};
static const BYTE s_idleLangs[6] = {
    LANG_HIDE_SEC_1, LANG_HIDE_SEC_3, LANG_HIDE_SEC_5,
    LANG_HIDE_SEC_10, LANG_HIDE_SEC_30, LANG_HIDE_SEC_60};
static const int s_idleSecs[6] = {1, 3, 5, 10, 30, 60};
static const WORD s_ebWidthIds[5] = {
    IDM_EB_WIDTH_BASE, IDM_EB_WIDTH_BASE + 1, IDM_EB_WIDTH_BASE + 2,
    IDM_EB_WIDTH_BASE + 3, IDM_EB_WIDTH_BASE + 4};
static const BYTE s_ebWidthLangs[5] = {
    LANG_EB_W10, LANG_EB_W20, LANG_EB_W40, LANG_EB_W80, LANG_EB_W100};
static const int s_ebWidths[5] = {10, 20, 40, 80, 100};
static const WORD s_trailLenIds[3] = {
    IDM_TRAIL_LEN_BASE, IDM_TRAIL_LEN_BASE + 1, IDM_TRAIL_LEN_BASE + 2};
static const WORD s_speedLenIds[3] = {
    IDM_SPEED_LEN_BASE, IDM_SPEED_LEN_BASE + 1, IDM_SPEED_LEN_BASE + 2};
static const WORD s_markToolIds[3] = {
    IDM_MARK_TOOL_BASE, IDM_MARK_TOOL_BASE + 1, IDM_MARK_TOOL_BASE + 2};
static const BYTE s_markToolLangs[3] = {
    LANG_MARK_LINE, LANG_MARK_RECT, LANG_MARK_ARROW};
static const WORD s_markWidthIds[3] = {
    IDM_MARK_WIDTH_BASE, IDM_MARK_WIDTH_BASE + 1, IDM_MARK_WIDTH_BASE + 2};
static const BYTE s_markWidthLangs[3] = {
    LANG_MARK_W1, LANG_MARK_W3, LANG_MARK_W5};
static const BYTE s_trailLenLangs[3] = {
    LANG_TRAIL_SHORT, LANG_TRAIL_MEDIUM, LANG_TRAIL_LONG};

static HMENU AppendGroup(HMENU parent, LPCWSTR label, BOOL separator)
{
    HMENU group = CreateMenu();
    if (separator)
        AppendMenuW(parent, MF_SEPARATOR, 0, NULL);
    AppendMenuW(parent, MF_POPUP, (UINT_PTR)group, label);
    return group;
}

void Tray_ShowMenu(void)
{
    HMENU menu, group, sub;
    POINT pt;
    int cmd, i;

    menu = CreatePopupMenu();
    if (menu == NULL)
        return;

    /* The menu takes over mouse input; drop any half-finished stroke. */
    Marks_Cancel();

    /* 常用手势放最上面 */
    AppendToggleItems(menu, s_topTogglesA, ARRAY_LEN(s_topTogglesA));
    AppendMenuW(menu, Checked(g_app.pickerActive), IDM_COLOR_PICKER,
                g_app.pickerActive ? UI(PICKER_STOP) : UI(PICKER_START));
    AppendToggleItems(menu, s_topTogglesB, ARRAY_LEN(s_topTogglesB));

    /* 自动点击：运行态不写 INI，菜单直接反映本次会话是否正在点击 */
    group = AppendGroup(menu, UI(AUTO), TRUE);
    AppendMenuW(group, Checked(g_app.autoRunning), IDM_AUTOCLICK,
                g_app.autoRunning ? UI(AUTO_STOP) : UI(AUTO_START));
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendMenuW(group, MF_STRING, IDM_AUTOSETTINGS, UI(AUTO_SETTINGS));


    /* 粒子效果：开关在上，选项在下，与其他分组保持一致 */
    group = AppendGroup(menu, UI(PARTICLE), TRUE);
    AppendToggleItems(group, s_particleToggles, ARRAY_LEN(s_particleToggles));
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    sub = CreateMenu();
    for (i = 0; i < 6; i++)
        AppendMenuW(sub, Checked(g_app.cfg.shape & s_shapeBits[i]),
                    s_shapeIds[i], LangText(s_shapeLangs[i]));
    AppendMenuW(sub, MF_SEPARATOR, 0, NULL);
    AppendMenuW(sub, Checked(g_app.cfg.shape == SHAPE_ALL), IDM_SHAPE_ALL, UI(ALL_SHAPES));
    AppendMenuW(group, MF_POPUP, (UINT_PTR)sub, UI(SHAPE));

    /* Keep the "multi color" special entry visually separated, like the
     * "all shapes" entry in the shape submenu above. */
    sub = CreateMenu();
    for (i = 0; i < (int)COL_MULTI; i++)
        AppendMenuW(sub,
                    Checked(g_app.cfg.color == i || g_app.cfg.color == COL_MULTI),
                    s_colorIds[i], LangText(s_colorLangs[i]));
    AppendMenuW(sub, MF_SEPARATOR, 0, NULL);
    AppendMenuW(sub, Checked(g_app.cfg.color == COL_MULTI), s_colorIds[COL_MULTI],
                LangText(s_colorLangs[COL_MULTI]));
    AppendMenuW(group, MF_POPUP, (UINT_PTR)sub, LangText(LANG_COLOR));

    AppendEnumMenu(group, LANG_SIZE, s_sizeIds, s_sizeLangs, 3, g_app.cfg.size);
    AppendEnumMenu(group, LANG_COUNT, s_countIds, s_countLangs, 3, g_app.cfg.count);

    group = AppendGroup(menu, UI(CURSOR_TRAIL), TRUE);
    AppendMenuW(group, Checked(g_app.cfg.cursorTrail), IDM_CURSOR_TRAIL,
                UI(CURSOR_TRAIL_ON));
    AppendEnumMenu(group, LANG_TRAIL_LEN, s_trailLenIds, s_trailLenLangs, 3,
                   g_app.cfg.cursorTrailLen);

    group = AppendGroup(menu, UI(SPEED_LINES), TRUE);
    AppendMenuW(group, Checked(g_app.cfg.speedLines), IDM_SPEED_LINES, UI(SPEED_LINES_ON));
    AppendEnumMenu(group, LANG_SPEED_LEN, s_speedLenIds, s_trailLenLangs, 3,
                   g_app.cfg.speedLen);
    AppendColorMenu(group, 10);

    group = AppendGroup(menu, UI(CROSSHAIR), TRUE);
    AppendMenuW(group, Checked(g_app.cfg.crosshair), IDM_CROSSHAIR, UI(CROSSHAIR_ON));
    AppendMenuW(group, Checked(g_app.cfg.crosshairOnPress), IDM_CROSSHAIR_PRESS,
                UI(CROSSHAIR_PRESS));
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendColorMenu(group, 0);

    group = AppendGroup(menu, UI(HIGHLIGHTER), TRUE);
    AppendMenuW(group, Checked(g_app.cfg.highlighter), IDM_HIGHLIGHTER, UI(HIGHLIGHTER_ON));
    AppendMenuW(group, Checked(g_app.cfg.highlighterBreath), IDM_HIGHLIGHTER_BREATH,
                UI(HIGHLIGHTER_BREATH));
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendColorMenu(group, 1);

    group = AppendGroup(menu, UI(CLICK_FIREWORK), TRUE);
    AppendMenuW(group, Checked(g_app.cfg.clickFirework), IDM_CLICK_FIREWORK,
                UI(CLICK_FIREWORK_ON));
    {
        sub = CreateMenu();
        AppendMenuW(sub, Checked(g_app.cfg.fireworkColor < 0),
                    IDM_FIREWORK_MULTI, LangText(LANG_MULTI_COLOR));
        for (i = 0; i < PALETTE_COUNT; i++)
            AppendMenuW(sub, Checked(g_app.cfg.fireworkColor == i),
                        IDM_FIREWORK_COLOR_BASE + i, LangText(LANG_WHITE + i));
        AppendMenuW(group, MF_POPUP, (UINT_PTR)sub, UI(FIREWORK_COLOR));
    }

    group = AppendGroup(menu, UI(CLICK_FX), TRUE);
    AppendMenuW(group, Checked(g_app.cfg.clickFx), IDM_CLICK_FX, UI(CLICKFX_ON));
    AppendMenuW(group, Checked(g_app.cfg.clickText), IDM_CLICK_TEXT, UI(CLICK_TEXT));
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendColorMenu(group, 2);
    AppendColorMenu(group, 3);
    AppendColorMenu(group, 4);
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    {
        HMENU wheel = CreateMenu();
        AppendColorMenu(wheel, 5);
        AppendColorMenu(wheel, 6);
        AppendMenuW(group, MF_POPUP, (UINT_PTR)wheel, UI(WHEEL_EFFECT));
    }
    AppendColorMenu(group, 7);
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendColorMenu(group, 8);
    AppendColorMenu(group, 9);

    /* All three triggers share one spotlight renderer; keep them together. */
    group = AppendGroup(menu, UI(SPOTLIGHT), TRUE);
    AppendMenuW(group, Checked(g_app.cfg.spotlight), IDM_SPOTLIGHT,
                UI(SPOTLIGHT_ON));
    AppendMenuW(group, Checked(g_app.lockFollow), IDM_LOCK_FOLLOW, UI(LOCK_FOLLOW));
    AppendMenuW(group, Checked(g_app.cfg.trackMouse), IDM_TRACK_MOUSE,
                UI(TRACK_MOUSE));
    AppendMenuW(group, Checked(g_app.cfg.locateCtrl), IDM_CTRL_LOCATE,
                UI(CTRL_LOCATE));

    group = AppendGroup(menu, UI(CURSOR_HIDE), TRUE);
    AppendMenuW(group, Checked(g_app.cfg.cursorHide), IDM_CURSOR_HIDE, UI(CURSOR_HIDE));
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendMenuW(group, Checked(g_app.cfg.hideOnKeyboard), IDM_HIDE_ON_KEYBOARD,
                UI(HIDE_ON_KEYBOARD));
    AppendMenuW(group, Checked(g_app.cfg.hideOnIdle), IDM_HIDE_ON_IDLE,
                UI(HIDE_ON_IDLE));
    sub = CreateMenu();
    for (i = 0; i < 6; i++)
        AppendMenuW(sub, Checked(g_app.cfg.hideIdleSec == s_idleSecs[i]),
                    s_idleIds[i], LangText(s_idleLangs[i]));
    AppendMenuW(group, MF_POPUP, (UINT_PTR)sub, UI(HIDE_IDLE));

    /* Internal monitor-edge stickiness, strength and Shift bypass. */
    group = AppendGroup(menu, UI(EDGE_BARRIER), TRUE);
    AppendMenuW(group, Checked(g_app.cfg.edgeBarrier), IDM_EDGE_BARRIER,
                UI(EDGE_BARRIER_ON));
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    for (i = 0; i < 5; i++)
        if (g_app.cfg.edgeBarrierWidth == s_ebWidths[i])
            break;
    AppendEnumMenu(group, LANG_EB_STRENGTH, s_ebWidthIds, s_ebWidthLangs, 5,
                   (i < 5) ? i : 2);
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendMenuW(group, Checked(g_app.cfg.edgeBarrierShiftBypass),
                IDM_EB_SHIFT_BYPASS, UI(EB_SHIFT_BYPASS));

    group = AppendGroup(menu, UI(MARK_GROUP), TRUE);
    AppendMenuW(group, Checked(g_app.markMode), IDM_MARK_MODE,
                g_app.markMode ? UI(MARK_ON) : UI(MARK_MODE));
    AppendMenuW(group, MF_STRING, IDM_MARK_UNDO, UI(MARK_UNDO));
    AppendMenuW(group, MF_STRING, IDM_MARK_CLEAR, UI(MARK_CLEAR));
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendEnumMenu(group, LANG_MARK_TOOL, s_markToolIds, s_markToolLangs, 3,
                   g_app.cfg.markTool);
    AppendEnumMenu(group, LANG_MARK_WIDTH, s_markWidthIds, s_markWidthLangs, 3,
                   g_app.cfg.markWidth);
    AppendColorMenu(group, COLOR_TARGET_COUNT - 1);
    AppendMenuW(group, Checked(g_app.cfg.markFade), IDM_MARK_FADE, UI(MARK_FADE));

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);

    AppendMenuW(menu, MF_STRING, IDM_HOMEPAGE, UI(HOMEPAGE));
    AppendMenuW(menu, MF_STRING, IDM_HOTKEYS, UI(HOTKEYS));
    AppendMenuW(menu, MF_STRING, IDM_ABOUT, UI(ABOUT));
    group = AppendGroup(menu, UI(LANGUAGE), FALSE);
    AppendMenuW(group, Checked(g_app.cfg.lang == 0), IDM_LANG_ZH, UI(LANG_ZH));
    AppendMenuW(group, Checked(g_app.cfg.lang == 1), IDM_LANG_EN, UI(LANG_EN));
    AppendMenuW(menu, MF_STRING, IDM_EXIT, UI(EXIT));

    GetCursorPos(&pt);
    SetForegroundWindow(g_app.hwndMain);
    PostMessageW(g_app.hwndMain, WM_NULL, 0, 0);
    g_app.menuOpen = TRUE;
    if (g_app.hwndOverlay != NULL)
        ShowWindow(g_app.hwndOverlay, SW_HIDE);
    {
        UINT flags = TPM_RIGHTBUTTON | TPM_RETURNCMD;
        MONITORINFO mi;
        HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
        ZeroStruct(&mi, sizeof(mi));
        mi.cbSize = sizeof(mi);
        if (mon != NULL && GetMonitorInfoW(mon, &mi))
        {
            if (pt.y > (mi.rcWork.top + mi.rcWork.bottom) / 2)
                flags |= TPM_BOTTOMALIGN;
            if (pt.x > (mi.rcWork.left + mi.rcWork.right) / 2)
                flags |= TPM_RIGHTALIGN;
        }
        else
        {
            if (pt.y > GetSystemMetrics(SM_YVIRTUALSCREEN) +
                       GetSystemMetrics(SM_CYVIRTUALSCREEN) / 2)
                flags |= TPM_BOTTOMALIGN;
            if (pt.x > GetSystemMetrics(SM_XVIRTUALSCREEN) +
                       GetSystemMetrics(SM_CXVIRTUALSCREEN) / 2)
                flags |= TPM_RIGHTALIGN;
        }
        cmd = (int)TrackPopupMenu(menu, flags, pt.x, pt.y, 0, g_app.hwndMain, NULL);
    }
    if (g_app.hwndOverlay != NULL)
        ShowWindow(g_app.hwndOverlay, SW_SHOWNA);
    g_app.menuOpen = FALSE;
    PostMessageW(g_app.hwndMain, WM_NULL, 0, 0);
    DestroyMenu(menu);
    if (cmd != 0)
        Tray_Command((WORD)cmd);
}

void Tray_Command(WORD id)
{
    static const BYTE shapeBits[7] = {
        SHAPE_BUBBLE, SHAPE_STAR, 0, SHAPE_HEART,
        SHAPE_DIAMOND, SHAPE_SNOW, SHAPE_TRIANGLE};
    int i;

    for (i = 0; i < ARRAY_LEN(s_toggleDefs); i++)
    {
        if (id != s_toggleDefs[i].id)
            continue;
        {
            BOOL *flag = (BOOL *)((BYTE *)&g_app.cfg + s_toggleDefs[i].offset);
            *flag = !*flag;
            /* Constant spotlight and hold-Ctrl+Alt trigger drive the same
             * overlay; enabling one clears the other to avoid duplicate ticks. */
            if (id == IDM_SPOTLIGHT && *flag)
                g_app.cfg.trackMouse = FALSE;
            else if (id == IDM_TRACK_MOUSE && *flag)
                g_app.cfg.spotlight = FALSE;
            ApplyToggleFx(s_toggleDefs[i].fx, *flag);
        }
        Config_Save();
        return;
    }

    if (id >= IDM_SHAPE_BUBBLE && id <= IDM_SHAPE_TRIANGLE)
    {
        int bit = shapeBits[id - IDM_SHAPE_BUBBLE];
        if (bit != 0)
        {
            if (g_app.cfg.shape & bit)
            {
                if (g_app.cfg.shape != bit)
                    g_app.cfg.shape &= ~bit;
            }
            else
                g_app.cfg.shape |= bit;
            Config_Save();
            return;
        }
    }
    if (id >= IDM_COLOR_CYAN && id <= IDM_COLOR_MULTI)
    {
        g_app.cfg.color = (ColorMode)(id - IDM_COLOR_CYAN);
        Config_Save();
        return;
    }
    if (id >= IDM_SIZE_LARGE && id <= IDM_SIZE_MIXED)
    {
        g_app.cfg.size = (SizeMode)(id - IDM_SIZE_LARGE);
        Config_Save();
        return;
    }
    if (id >= IDM_COUNT_HIGH && id <= IDM_COUNT_LOW)
    {
        g_app.cfg.count = (CountMode)(id - IDM_COUNT_HIGH);
        Config_Save();
        return;
    }
    if (id >= IDM_HIDE_IDLE_BASE && id <= IDM_HIDE_IDLE_BASE + 5)
    {
        g_app.cfg.hideIdleSec = s_idleSecs[id - IDM_HIDE_IDLE_BASE];
        CursorHide_Reset();
        Config_Save();
        return;
    }
    if (id >= IDM_TRAIL_LEN_BASE && id < IDM_TRAIL_LEN_BASE + 3)
    {
        g_app.cfg.cursorTrailLen = (int)(id - IDM_TRAIL_LEN_BASE);
        Config_Save();
        return;
    }
    if (id >= IDM_SPEED_LEN_BASE && id < IDM_SPEED_LEN_BASE + 3)
    {
        g_app.cfg.speedLen = (SpeedLenMode)(id - IDM_SPEED_LEN_BASE);
        Config_Save();
        return;
    }
    if (id >= IDM_EB_WIDTH_BASE && id < IDM_EB_WIDTH_BASE + 5)
    {
        g_app.cfg.edgeBarrierWidth = s_ebWidths[id - IDM_EB_WIDTH_BASE];
        Config_Save();
        return;
    }
    if (id >= IDM_MARK_TOOL_BASE && id < IDM_MARK_TOOL_BASE + 3)
    {
        g_app.cfg.markTool = (int)(id - IDM_MARK_TOOL_BASE);
        Config_Save();
        return;
    }
    if (id >= IDM_MARK_WIDTH_BASE && id < IDM_MARK_WIDTH_BASE + 3)
    {
        g_app.cfg.markWidth = (int)(id - IDM_MARK_WIDTH_BASE);
        Config_Save();
        return;
    }
    if (id == IDM_FIREWORK_MULTI ||
        (id >= IDM_FIREWORK_COLOR_BASE && id < IDM_FIREWORK_COLOR_BASE + PALETTE_COUNT))
    {
        g_app.cfg.fireworkColor = (id == IDM_FIREWORK_MULTI)
                                      ? -1
                                      : (int)(id - IDM_FIREWORK_COLOR_BASE);
        Config_Save();
        return;
    }
    switch (id)
    {
    case IDM_SHAPE_ALL:
        g_app.cfg.shape = (g_app.cfg.shape == SHAPE_ALL) ? SHAPE_BUBBLE : SHAPE_ALL;
        break;

    case IDM_COLOR_PICKER:
        Picker_Toggle();
        break;

    case IDM_AUTOCLICK:
        AutoClick_Toggle();
        return; /* running state is session-only, do not write INI */
    case IDM_LOCK_FOLLOW:
        LockFollow_Toggle();
        return; /* session-only lock point */
    case IDM_MARK_MODE:
        Marks_Toggle();
        return; /* session-only annotation mode */
    case IDM_MARK_UNDO:
        Marks_Undo();
        return;
    case IDM_MARK_CLEAR:
        Marks_Clear();
        return;
    case IDM_AUTOSETTINGS:
        AutoClick_ShowOptions();
        return;
    case IDM_HOTKEYS:
        Hotkeys_ShowOptions();
        return;
    case IDM_LANG_ZH:
        g_app.cfg.lang = 0;
        break;
    case IDM_LANG_EN:
        g_app.cfg.lang = 1;
        break;

    case IDM_HOMEPAGE:
        ShellExecuteW(g_app.hwndMain, L"open", APP_HOMEPAGE, NULL, NULL, SW_SHOWNORMAL);
        return;
    case IDM_ABOUT:
        Dlg_About(g_app.hwndMain);
        return;
    case IDM_EXIT:
        PostMessageW(g_app.hwndMain, WM_CLOSE, 0, 0);
        return;
    default:
        if (id >= g_colorBases[0] &&
            id < g_colorBases[COLOR_TARGET_COUNT - 1] + PALETTE_COUNT)
        {
            int target = 0;
            while (target < COLOR_TARGET_COUNT - 1 && id >= g_colorBases[target + 1])
                target++;
            *ColorSetting(target) = id - g_colorBases[target];
            break;
        }
        return;
    }
    Config_Save();
}
