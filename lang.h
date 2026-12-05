#ifndef LANG_H
#define LANG_H

/* One entry per user-visible string. First is Simplified Chinese, second English. */
#define LANG_LIST(X) \
    X(WHITE, L"白色", L"White") \
    X(RED, L"红色", L"Red") \
    X(GREEN, L"绿色", L"Green") \
    X(BLUE, L"蓝色", L"Blue") \
    X(YELLOW, L"黄色", L"Yellow") \
    X(CYAN, L"青色", L"Cyan") \
    X(MAGENTA, L"品红", L"Magenta") \
    X(ORANGE, L"橙色", L"Orange") \
    X(TARGET_CROSS, L"十字线颜色", L"Crosshair color") \
    X(TARGET_HIGH, L"荧光笔颜色", L"Highlighter color") \
    X(TARGET_LEFT, L"左键颜色", L"Left click color") \
    X(TARGET_RIGHT, L"右键颜色", L"Right click color") \
    X(TARGET_MIDDLE, L"中键颜色", L"Middle click color") \
    X(TARGET_WHEELUP, L"上滚颜色", L"Wheel up color") \
    X(TARGET_WHEELDN, L"下滚颜色", L"Wheel down color") \
    X(TARGET_DRAG, L"拖拽颜色", L"Drag color") \
    X(TARGET_DOUBLE, L"双击颜色", L"Double click color") \
    X(TARGET_LONG, L"长按颜色", L"Long press color") \
    X(TARGET_GLOW, L"光晕颜色", L"Glow color") \
    X(TARGET_SPEED, L"速度线颜色", L"Speed line color") \
    X(QUICK_SHAKE, L"快速晃动放大指针", L"Shake to locate pointer") \
    X(CTRL_LOCATE, L"双击 Ctrl 定位鼠标", L"Double Ctrl to locate pointer") \
    X(CURSOR_TRAIL_ON, L"启用光标残影", L"Enable cursor trail") \
    X(CURSOR_TRAIL, L"光标残影", L"Cursor trail") \
    X(TRAIL_LEN, L"残影长度", L"Trail length") \
    X(TRAIL_SHORT, L"短", L"Short") \
    X(TRAIL_MEDIUM, L"中", L"Medium") \
    X(TRAIL_LONG, L"长", L"Long") \
    X(PICKER_STOP, L"停止屏幕取色", L"Stop color picker") \
    X(PICKER_START, L"启动屏幕取色", L"Start color picker") \
    X(KEY_VIZ, L"按键可视化", L"Key visualization") \
    X(WINDOW_REVEAL, L"边缘移出窗口回拉", L"Pull window from edge") \
    X(CURSOR_WRAP, L"鼠标边缘环绕", L"Cursor wrap") \
    X(CURSOR_HIDE, L"自动隐藏光标", L"Cursor hide") \
    X(HIDE_ON_KEYBOARD, L"键盘输入后隐藏", L"Hide after keyboard input") \
    X(HIDE_ON_IDLE, L"闲置后隐藏", L"Hide after inactivity") \
    X(HIDE_IDLE, L"闲置秒数", L"Idle delay (seconds)") \
    X(HIDE_SEC_1, L"1 秒", L"1 second") \
    X(HIDE_SEC_3, L"3 秒", L"3 seconds") \
    X(HIDE_SEC_5, L"5 秒", L"5 seconds") \
    X(HIDE_SEC_10, L"10 秒", L"10 seconds") \
    X(HIDE_SEC_30, L"30 秒", L"30 seconds") \
    X(HIDE_SEC_60, L"60 秒", L"60 seconds") \
    X(AUTO_STOP, L"停止自动点击", L"Stop auto click") \
    X(AUTO_START, L"启动自动点击", L"Start auto click") \
    X(AUTO_SETTINGS, L"自动点击设置...", L"Auto click settings...") \
    X(AUTO, L"自动点击", L"Auto click") \
    X(PARTICLES_ON, L"启用粒子效果", L"Enable particles") \
    X(IDLE_PARTICLES, L"启用静止时粒子", L"Idle particles") \
    X(BUBBLE, L"汽泡", L"Bubble") \
    X(STAR, L"星星", L"Star") \
    X(HEART, L"心形", L"Heart") \
    X(DIAMOND, L"菱形", L"Diamond") \
    X(SNOW, L"雪花", L"Snow") \
    X(TRIANGLE, L"三角", L"Triangle") \
    X(ALL_SHAPES, L"全部形状", L"All shapes") \
    X(SHAPE, L"形状", L"Shapes") \
    X(RED_ALT, L"赤色", L"Red") \
    X(MULTI_COLOR, L"多种颜色", L"Multi color") \
    X(COLOR, L"颜色", L"Colors") \
    X(LARGE, L"大", L"Large") \
    X(SMALL, L"小", L"Small") \
    X(MIXED_SIZE, L"大小相混", L"Mixed size") \
    X(SIZE, L"大小", L"Size") \
    X(COUNT_HIGH, L"较多", L"Many") \
    X(COUNT_NORMAL, L"普通", L"Normal") \
    X(COUNT_LOW, L"少数", L"Few") \
    X(COUNT, L"数量", L"Count") \
    X(PARTICLE, L"粒子效果", L"Particles") \
    X(CROSSHAIR_ON, L"启用十字线", L"Enable crosshair") \
    X(CROSSHAIR, L"十字线", L"Crosshair") \
    X(HIGHLIGHTER_ON, L"启用荧光笔", L"Enable highlighter") \
    X(HIGHLIGHTER, L"荧光笔", L"Highlighter") \
    X(CLICKFX_ON, L"启用点击效果", L"Enable click effects") \
    X(CLICK_FIREWORK, L"点击烟花", L"Click fireworks") \
    X(CLICK_FIREWORK_ON, L"启用点击烟花", L"Enable click fireworks") \
    X(FIREWORK_COLOR, L"烟花颜色", L"Firework color") \
    X(BREATH_GLOW, L"呼吸光晕", L"Breathing glow") \
    X(BREATH_GLOW_ON, L"启用呼吸光晕", L"Enable breathing glow") \
    X(SPEED_LINES, L"速度线", L"Speed lines") \
    X(SPEED_LINES_ON, L"启用速度线", L"Enable speed lines") \
    X(SPEED_LEN, L"速度线长度", L"Speed line length") \
    X(WHEEL_EFFECT, L"滚轮效果", L"Wheel effects") \
    X(CLICK_FX, L"点击效果", L"Click effects") \
    X(CLICK_TEXT, L"显示按键文字", L"Show button text") \
    X(SPOTLIGHT_ON, L"启用聚光灯", L"Enable spotlight") \
    X(SPOTLIGHT, L"聚光灯模式", L"Spotlight mode") \
    X(HOMEPAGE, L"打开主页", L"Open homepage") \
    X(ABOUT, L"关于", L"About") \
    X(EXIT, L"退出", L"Exit") \
    X(LANGUAGE, L"语言 / Language", L"Language / 语言") \
    X(LANG_ZH, L"简体中文", L"Simplified Chinese") \
    X(LANG_EN, L"English", L"English") \
    X(DLG_KEY, L"按键：", L"Key:") \
    X(BTN_LEFT, L"左键", L"Left") \
    X(BTN_RIGHT, L"右键", L"Right") \
    X(BTN_MIDDLE, L"中键", L"Middle") \
    X(DLG_INTERVAL, L"间隔（50-60000 毫秒）：", L"Interval (50-60000 ms):") \
    X(DLG_COUNT, L"次数（0 = 无限）：", L"Count (0 = unlimited):") \
    X(DLG_HOLD, L"按住（0-1000 毫秒）：", L"Hold (0-1000 ms):") \
    X(DLG_PATTERN, L"点击方式：", L"Click pattern:") \
    X(PATTERN_SINGLE, L"单击", L"Single") \
    X(PATTERN_DOUBLE, L"双击", L"Double") \
    X(PATTERN_TRIPLE, L"三击", L"Triple") \
    X(DLG_COUNTDOWN, L"启动前 3-2-1 倒计时", L"3-2-1 countdown before start") \
    X(DLG_HOTKEY, L"启停快捷键：", L"Toggle hotkey:") \
    X(BTN_SET, L"设置...", L"Set...") \
    X(OK, L"确定", L"OK") \
    X(CANCEL, L"取消", L"Cancel") \
    X(PRESS_KEY, L"请按键（Esc 取消）", L"Press a key (Esc to cancel)") \
    X(INVALID_VALUE, L"请输入有效数值。\n间隔 50-60000，次数 0-100000，按住 0-1000。", \
        L"Enter a valid value.\nInterval 50-60000, count 0-100000, hold 0-1000.") \
    X(DLG_TITLE, L"自动点击设置", L"Auto click settings") \
    X(ABOUT_TITLE, L"关于 CursorSet", L"About CursorSet") \
    X(ABOUT_TEXT, L"鼠标增强工具：粒子跟随、指针放大、十字线、荧光笔\r\n点击/滚轮/拖拽/双击/长按特效与聚光灯模式", \
        L"Mouse enhancement tool: particles, pointer zoom, crosshair, highlighter\r\nClick/wheel/drag/double/long press effects and spotlight mode") \
    X(AUTO_STOPPED, L"自动点击已停止", L"Auto click stopped") \
    X(AUTO_STARTED, L"自动点击已开始", L"Auto click started") \
    X(START, L"开始", L"Start")

#define LANG_ENUM(id, zh, en) LANG_##id,
enum { LANG_LIST(LANG_ENUM) LANG_TOTAL };
#undef LANG_ENUM

const WCHAR *LangText(int id);
#define UI(id) LangText(LANG_##id)

#endif
