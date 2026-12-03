/* Tray icon, popup menu and command handling. */
#include <stddef.h>
#include "main.h"
#include "tray.h"
#include "particles.h"
#include "cursor_zoom.h"
#include "clickfx.h"
#include "color_picker.h"
#include "window_reveal.h"
#include "about.h"
#include "config.h"
#include "autoclick_dialog.h"
#include "util.h"
#include "lang.h"

static UINT Checked(BOOL on)
{
    return MF_STRING | (on ? MF_CHECKED : 0);
}

void Tray_Add(void)
{
    NOTIFYICONDATAW nid;
    ZeroStruct(&nid, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_app.hwndMain;
    nid.uID = TRAY_ID;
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
    ZeroStruct(&nid, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_app.hwndMain;
    nid.uID = TRAY_ID;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    if (g_app.hTrayOn != NULL)
        DestroyIcon(g_app.hTrayOn);
}

static const int g_colorBases[10] = {
    IDM_CROSS_COLOR_BASE, IDM_HIGH_COLOR_BASE, IDM_LEFT_COLOR_BASE,
    IDM_RIGHT_COLOR_BASE, IDM_MIDDLE_COLOR_BASE, IDM_WHEELUP_COLOR_BASE,
    IDM_WHEELDN_COLOR_BASE, IDM_DRAG_COLOR_BASE, IDM_DOUBLE_COLOR_BASE,
    IDM_LONG_COLOR_BASE};
static const int g_colorOffsets[10] = {
    offsetof(Config, crosshairColor), offsetof(Config, highlighterColor),
    offsetof(Config, clickLeftColor), offsetof(Config, clickRightColor),
    offsetof(Config, clickMiddleColor), offsetof(Config, wheelUpColor),
    offsetof(Config, wheelDownColor), offsetof(Config, dragColor),
    offsetof(Config, doubleColor), offsetof(Config, longColor)};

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

void Tray_ShowMenu(void)
{
    HMENU menu, group, sub;
    POINT pt;
    int cmd;

    menu = CreatePopupMenu();
    if (menu == NULL)
        return;

    /* 常用手势放最上面 */
    AppendMenuW(menu, Checked(g_app.cfg.shakeZoom), IDM_SHAKE_ZOOM,
                UI(QUICK_SHAKE));
    AppendMenuW(menu, Checked(g_app.cfg.locateCtrl), IDM_CTRL_LOCATE,
                UI(CTRL_LOCATE));
    AppendMenuW(menu, Checked(g_app.pickerActive), IDM_COLOR_PICKER,
                g_app.pickerActive ? UI(PICKER_STOP) : UI(PICKER_START));
    AppendMenuW(menu, Checked(g_app.cfg.keyViz), IDM_KEY_VIZ, UI(KEY_VIZ));
    AppendMenuW(menu, Checked(g_app.cfg.windowReveal), IDM_WINDOW_REVEAL,
                UI(WINDOW_REVEAL));

    group = CreateMenu();
    AppendMenuW(group, Checked(g_app.cfg.lang == 0), IDM_LANG_ZH, UI(LANG_ZH));
    AppendMenuW(group, Checked(g_app.cfg.lang == 1), IDM_LANG_EN, UI(LANG_EN));
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)group, UI(LANGUAGE));

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);

    /* 自动点击：运行态不写 INI，菜单直接反映本次会话是否正在点击 */
    group = CreateMenu();
    AppendMenuW(group, Checked(g_app.autoRunning), IDM_AUTOCLICK,
                g_app.autoRunning ? UI(AUTO_STOP) : UI(AUTO_START));
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendMenuW(group, MF_STRING, IDM_AUTOSETTINGS, UI(AUTO_SETTINGS));
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)group, UI(AUTO));

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);

    /* 粒子效果：开关在上，选项在下，与其他分组保持一致 */
    group = CreateMenu();
    AppendMenuW(group, Checked(g_app.cfg.particleOn), IDM_STOP, UI(PARTICLES_ON));
    AppendMenuW(group, Checked(g_app.cfg.idleFade), IDM_FADE_DISABLE,
                UI(IDLE_PARTICLES));
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    sub = CreateMenu();
    AppendMenuW(sub, Checked(g_app.cfg.shape & SHAPE_BUBBLE), IDM_SHAPE_BUBBLE, UI(BUBBLE));
    AppendMenuW(sub, Checked(g_app.cfg.shape & SHAPE_STAR), IDM_SHAPE_STAR, UI(STAR));
    AppendMenuW(sub, Checked(g_app.cfg.shape & SHAPE_HEART), IDM_SHAPE_HEART, UI(HEART));
    AppendMenuW(sub, Checked(g_app.cfg.shape & SHAPE_DIAMOND), IDM_SHAPE_DIAMOND, UI(DIAMOND));
    AppendMenuW(sub, Checked(g_app.cfg.shape & SHAPE_SNOW), IDM_SHAPE_SNOW, UI(SNOW));
    AppendMenuW(sub, Checked(g_app.cfg.shape & SHAPE_TRIANGLE), IDM_SHAPE_TRIANGLE, UI(TRIANGLE));
    AppendMenuW(sub, MF_SEPARATOR, 0, NULL);
    AppendMenuW(sub, Checked(g_app.cfg.shape == SHAPE_ALL), IDM_SHAPE_ALL, UI(ALL_SHAPES));
    AppendMenuW(group, MF_POPUP, (UINT_PTR)sub, UI(SHAPE));

    sub = CreateMenu();
    AppendMenuW(sub, Checked(g_app.cfg.color == COL_CYAN), IDM_COLOR_CYAN, UI(CYAN));
    AppendMenuW(sub, Checked(g_app.cfg.color == COL_RED), IDM_COLOR_RED, UI(RED_ALT));
    AppendMenuW(sub, Checked(g_app.cfg.color == COL_YELLOW), IDM_COLOR_YELLOW, UI(YELLOW));
    AppendMenuW(sub, Checked(g_app.cfg.color == COL_GREEN), IDM_COLOR_GREEN, UI(GREEN));
    AppendMenuW(sub, Checked(g_app.cfg.color == COL_MULTI), IDM_COLOR_MULTI, UI(MULTI_COLOR));
    AppendMenuW(group, MF_POPUP, (UINT_PTR)sub, UI(COLOR));

    sub = CreateMenu();
    AppendMenuW(sub, Checked(g_app.cfg.size == SIZE_LARGE), IDM_SIZE_LARGE, UI(LARGE));
    AppendMenuW(sub, Checked(g_app.cfg.size == SIZE_SMALL), IDM_SIZE_SMALL, UI(SMALL));
    AppendMenuW(sub, Checked(g_app.cfg.size == SIZE_MIXED), IDM_SIZE_MIXED, UI(MIXED_SIZE));
    AppendMenuW(group, MF_POPUP, (UINT_PTR)sub, UI(SIZE));

    sub = CreateMenu();
    AppendMenuW(sub, Checked(g_app.cfg.count == COUNT_HIGH), IDM_COUNT_HIGH, UI(COUNT_HIGH));
    AppendMenuW(sub, Checked(g_app.cfg.count == COUNT_NORMAL), IDM_COUNT_NORMAL, UI(COUNT_NORMAL));
    AppendMenuW(sub, Checked(g_app.cfg.count == COUNT_LOW), IDM_COUNT_LOW, UI(COUNT_LOW));
    AppendMenuW(group, MF_POPUP, (UINT_PTR)sub, UI(COUNT));

    AppendMenuW(menu, MF_POPUP, (UINT_PTR)group, UI(PARTICLE));

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    group = CreateMenu();
    AppendMenuW(group, Checked(g_app.cfg.crosshair), IDM_CROSSHAIR, UI(CROSSHAIR_ON));
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendColorMenu(group, 0);
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)group, UI(CROSSHAIR));

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    group = CreateMenu();
    AppendMenuW(group, Checked(g_app.cfg.highlighter), IDM_HIGHLIGHTER, UI(HIGHLIGHTER_ON));
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendColorMenu(group, 1);
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)group, UI(HIGHLIGHTER));

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    group = CreateMenu();
    AppendMenuW(group, Checked(g_app.cfg.clickFx), IDM_CLICK_FX, UI(CLICKFX_ON));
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
    {
        HMENU drag = CreateMenu();
        AppendColorMenu(drag, 7);
        AppendMenuW(group, MF_POPUP, (UINT_PTR)drag, UI(DRAG_TRAIL));
    }
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendColorMenu(group, 8);
    AppendColorMenu(group, 9);
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)group, UI(CLICK_FX));

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    group = CreateMenu();
    AppendMenuW(group, Checked(g_app.cfg.spotlight), IDM_SPOTLIGHT,
                UI(SPOTLIGHT_ON));
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)group, UI(SPOTLIGHT));

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);

    AppendMenuW(menu, MF_STRING, IDM_HOMEPAGE, UI(HOMEPAGE));
    AppendMenuW(menu, MF_STRING, IDM_ABOUT, UI(ABOUT));
    AppendMenuW(menu, MF_STRING, IDM_EXIT, UI(EXIT));

    GetCursorPos(&pt);
    SetForegroundWindow(g_app.hwndMain);
    PostMessageW(g_app.hwndMain, WM_NULL, 0, 0);
    g_app.menuOpen = TRUE;
    if (g_app.hwndOverlay != NULL)
        ShowWindow(g_app.hwndOverlay, SW_HIDE);
    {
        UINT flags = TPM_RIGHTBUTTON | TPM_RETURNCMD;
        if (pt.y > GetSystemMetrics(SM_CYSCREEN) / 2) flags |= TPM_BOTTOMALIGN;
        if (pt.x > GetSystemMetrics(SM_CXSCREEN) / 2) flags |= TPM_RIGHTALIGN;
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
    static const WORD toggleIds[] = {
        IDM_FADE_DISABLE, IDM_STOP, IDM_SHAKE_ZOOM, IDM_CTRL_LOCATE,
        IDM_KEY_VIZ, IDM_WINDOW_REVEAL, IDM_CROSSHAIR,
        IDM_HIGHLIGHTER, IDM_SPOTLIGHT, IDM_CLICK_FX};
    static const BYTE toggleOffsets[] = {
        offsetof(Config, idleFade), offsetof(Config, particleOn),
        offsetof(Config, shakeZoom), offsetof(Config, locateCtrl),
        offsetof(Config, keyViz), offsetof(Config, windowReveal),
        offsetof(Config, crosshair), offsetof(Config, highlighter),
        offsetof(Config, spotlight), offsetof(Config, clickFx)};
    int i;

    for (i = 0; i < (int)(sizeof(toggleIds) / sizeof(toggleIds[0])); i++)
    {
        if (id != toggleIds[i])
            continue;
        {
            BOOL *flag = (BOOL *)((BYTE *)&g_app.cfg + toggleOffsets[i]);
            *flag = !*flag;
            if (id == IDM_STOP && !*flag)
                Particles_Reset();
            else if (id == IDM_SHAKE_ZOOM && !*flag)
                Render_CursorZoomReset();
            else if (id == IDM_CLICK_FX && !*flag)
                ClickEffects_Reset();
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
    case IDM_AUTOSETTINGS:
        AutoClick_ShowOptions();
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
        if (id >= g_colorBases[0] && id < g_colorBases[9] + PALETTE_COUNT)
        {
            int target = 0;
            while (target < 9 && id >= g_colorBases[target + 1])
                target++;
            *ColorSetting(target) = id - g_colorBases[target];
            break;
        }
        return;
    }
    Config_Save();
}
