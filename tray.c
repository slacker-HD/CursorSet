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

static const WCHAR *g_colorNames[PALETTE_COUNT] = {
    L"白色", L"红色", L"绿色", L"蓝色",
    L"黄色", L"青色", L"品红", L"橙色"};
static const WCHAR *g_colorTargets[10] = {
    L"十字线颜色", L"荧光笔颜色", L"左键颜色", L"右键颜色", L"中键颜色",
    L"上滚颜色", L"下滚颜色", L"拖拽颜色", L"双击颜色", L"长按颜色"};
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
                    g_colorBases[target] + j, g_colorNames[j]);
    AppendMenuW(parent, MF_POPUP, (UINT_PTR)sub, g_colorTargets[target]);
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
                L"快速晃动放大指针");
    AppendMenuW(menu, Checked(g_app.cfg.locateCtrl), IDM_CTRL_LOCATE,
                L"双击 Ctrl 定位鼠标");
    AppendMenuW(menu, Checked(g_app.pickerActive), IDM_COLOR_PICKER,
                g_app.pickerActive ? L"停止屏幕取色" : L"启动屏幕取色");
    AppendMenuW(menu, Checked(g_app.cfg.keyViz), IDM_KEY_VIZ, L"按键可视化");
    AppendMenuW(menu, Checked(g_app.cfg.windowReveal), IDM_WINDOW_REVEAL,
                L"边缘移出窗口回拉");

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);

    /* 自动点击：运行态不写 INI，菜单直接反映本次会话是否正在点击 */
    group = CreateMenu();
    AppendMenuW(group, Checked(g_app.autoRunning), IDM_AUTOCLICK,
                g_app.autoRunning ? L"停止自动点击" : L"启动自动点击");
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendMenuW(group, MF_STRING, IDM_AUTOSETTINGS, L"自动点击设置...");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)group, L"自动点击");

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);

    /* 粒子效果：开关在上，选项在下，与其他分组保持一致 */
    group = CreateMenu();
    AppendMenuW(group, Checked(g_app.cfg.particleOn), IDM_STOP, L"启用粒子效果");
    AppendMenuW(group, Checked(g_app.cfg.idleFade), IDM_FADE_DISABLE,
                L"启用静止时粒子");
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    sub = CreateMenu();
    AppendMenuW(sub, Checked(g_app.cfg.shape & SHAPE_BUBBLE), IDM_SHAPE_BUBBLE, L"汽泡");
    AppendMenuW(sub, Checked(g_app.cfg.shape & SHAPE_STAR), IDM_SHAPE_STAR, L"星星");
    AppendMenuW(sub, Checked(g_app.cfg.shape & SHAPE_HEART), IDM_SHAPE_HEART, L"心形");
    AppendMenuW(sub, Checked(g_app.cfg.shape & SHAPE_DIAMOND), IDM_SHAPE_DIAMOND, L"菱形");
    AppendMenuW(sub, Checked(g_app.cfg.shape & SHAPE_SNOW), IDM_SHAPE_SNOW, L"雪花");
    AppendMenuW(sub, Checked(g_app.cfg.shape & SHAPE_TRIANGLE), IDM_SHAPE_TRIANGLE, L"三角");
    AppendMenuW(sub, MF_SEPARATOR, 0, NULL);
    AppendMenuW(sub, Checked(g_app.cfg.shape == SHAPE_ALL), IDM_SHAPE_ALL, L"全部形状");
    AppendMenuW(group, MF_POPUP, (UINT_PTR)sub, L"形状");

    sub = CreateMenu();
    AppendMenuW(sub, Checked(g_app.cfg.color == COL_CYAN), IDM_COLOR_CYAN, L"青色");
    AppendMenuW(sub, Checked(g_app.cfg.color == COL_RED), IDM_COLOR_RED, L"赤色");
    AppendMenuW(sub, Checked(g_app.cfg.color == COL_YELLOW), IDM_COLOR_YELLOW, L"黄色");
    AppendMenuW(sub, Checked(g_app.cfg.color == COL_GREEN), IDM_COLOR_GREEN, L"绿色");
    AppendMenuW(sub, Checked(g_app.cfg.color == COL_MULTI), IDM_COLOR_MULTI, L"多种颜色");
    AppendMenuW(group, MF_POPUP, (UINT_PTR)sub, L"颜色");

    sub = CreateMenu();
    AppendMenuW(sub, Checked(g_app.cfg.size == SIZE_LARGE), IDM_SIZE_LARGE, L"大");
    AppendMenuW(sub, Checked(g_app.cfg.size == SIZE_SMALL), IDM_SIZE_SMALL, L"小");
    AppendMenuW(sub, Checked(g_app.cfg.size == SIZE_MIXED), IDM_SIZE_MIXED, L"大小相混");
    AppendMenuW(group, MF_POPUP, (UINT_PTR)sub, L"大小");

    sub = CreateMenu();
    AppendMenuW(sub, Checked(g_app.cfg.count == COUNT_HIGH), IDM_COUNT_HIGH, L"较多");
    AppendMenuW(sub, Checked(g_app.cfg.count == COUNT_NORMAL), IDM_COUNT_NORMAL, L"普通");
    AppendMenuW(sub, Checked(g_app.cfg.count == COUNT_LOW), IDM_COUNT_LOW, L"少数");
    AppendMenuW(group, MF_POPUP, (UINT_PTR)sub, L"数量");

    AppendMenuW(menu, MF_POPUP, (UINT_PTR)group, L"粒子效果");

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    group = CreateMenu();
    AppendMenuW(group, Checked(g_app.cfg.crosshair), IDM_CROSSHAIR, L"启用十字线");
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendColorMenu(group, 0);
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)group, L"十字线");

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    group = CreateMenu();
    AppendMenuW(group, Checked(g_app.cfg.highlighter), IDM_HIGHLIGHTER, L"启用荧光笔");
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendColorMenu(group, 1);
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)group, L"荧光笔");

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    group = CreateMenu();
    AppendMenuW(group, Checked(g_app.cfg.clickFx), IDM_CLICK_FX, L"启用点击效果");
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendColorMenu(group, 2);
    AppendColorMenu(group, 3);
    AppendColorMenu(group, 4);
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    {
        HMENU wheel = CreateMenu();
        AppendColorMenu(wheel, 5);
        AppendColorMenu(wheel, 6);
        AppendMenuW(group, MF_POPUP, (UINT_PTR)wheel, L"滚轮效果");
    }
    {
        HMENU drag = CreateMenu();
        AppendColorMenu(drag, 7);
        AppendMenuW(group, MF_POPUP, (UINT_PTR)drag, L"拖拽轨迹");
    }
    AppendMenuW(group, MF_SEPARATOR, 0, NULL);
    AppendColorMenu(group, 8);
    AppendColorMenu(group, 9);
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)group, L"点击效果");

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    group = CreateMenu();
    AppendMenuW(group, Checked(g_app.cfg.spotlight), IDM_SPOTLIGHT,
                L"启用聚光灯");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)group, L"聚光灯模式");

    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);

    AppendMenuW(menu, MF_STRING, IDM_HOMEPAGE, L"打开主页");
    AppendMenuW(menu, MF_STRING, IDM_ABOUT, L"关于");
    AppendMenuW(menu, MF_STRING, IDM_EXIT, L"退出");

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

    case IDM_FADE_DISABLE:
        g_app.cfg.idleFade = !g_app.cfg.idleFade;
        break;
    case IDM_STOP:
        g_app.cfg.particleOn = !g_app.cfg.particleOn;
        if (!g_app.cfg.particleOn)
            Particles_Reset();
        break;
    case IDM_SHAKE_ZOOM:
        g_app.cfg.shakeZoom = !g_app.cfg.shakeZoom;
        if (!g_app.cfg.shakeZoom)
            Render_CursorZoomReset();
        break;
    case IDM_CTRL_LOCATE:
        g_app.cfg.locateCtrl = !g_app.cfg.locateCtrl;
        break;
    case IDM_COLOR_PICKER:
        Picker_Toggle();
        break;
    case IDM_KEY_VIZ:
        g_app.cfg.keyViz = !g_app.cfg.keyViz;
        break;
    case IDM_WINDOW_REVEAL:
        g_app.cfg.windowReveal = !g_app.cfg.windowReveal;
        break;
    case IDM_CROSSHAIR:
        g_app.cfg.crosshair = !g_app.cfg.crosshair;
        break;
    case IDM_HIGHLIGHTER:
        g_app.cfg.highlighter = !g_app.cfg.highlighter;
        break;
    case IDM_SPOTLIGHT:
        g_app.cfg.spotlight = !g_app.cfg.spotlight;
        break;
    case IDM_CLICK_FX:
        g_app.cfg.clickFx = !g_app.cfg.clickFx;
        if (!g_app.cfg.clickFx)
            ClickEffects_Reset();
        break;

    case IDM_AUTOCLICK:
        AutoClick_Toggle();
        return; /* running state is session-only, do not write INI */
    case IDM_AUTOSETTINGS:
        AutoClick_ShowOptions();
        return;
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
