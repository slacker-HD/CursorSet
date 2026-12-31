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
    X(TARGET_SPEED, L"速度线颜色", L"Speed line color") \
    X(TARGET_MARK, L"标注颜色", L"Annotation color") \
    X(QUICK_SHAKE, L"快速晃动放大指针", L"Shake to locate pointer") \
    X(CTRL_LOCATE, L"双击 Ctrl 定位鼠标", L"Double Ctrl to locate pointer") \
    X(TRACK_MOUSE, L"按住 Ctrl+Alt 定位鼠标", L"Hold Ctrl+Alt to locate pointer") \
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
    X(EDGE_BARRIER, L"边缘屏障", L"Edge barrier") \
    X(EDGE_BARRIER_ON, L"启用边缘屏障", L"Enable edge barrier") \
    X(EB_SHIFT_BYPASS, L"按住 Shift 直接穿过", L"Hold Shift to bypass") \
    X(EB_STRENGTH, L"屏障强度", L"Barrier strength") \
    X(EB_W10, L"10 px（轻微）", L"10 px (light)") \
    X(EB_W20, L"20 px", L"20 px") \
    X(EB_W40, L"40 px（中等）", L"40 px (medium)") \
    X(EB_W80, L"80 px", L"80 px") \
    X(EB_W100, L"100 px（强）", L"100 px (strong)") \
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
    X(GRAVITY, L"引力粒子", L"Gravity particles") \
    X(CROSSHAIR_ON, L"启用十字线", L"Enable crosshair") \
    X(CROSSHAIR_PRESS, L"按住鼠标时显示", L"Show while mouse held") \
    X(TIME_MARK, L"点击时显示时间戳", L"Show timestamp on click") \
    X(COORD_DISPLAY, L"坐标显示", L"Coordinates") \
    X(LOCK_FOLLOW, L"锁定跟随", L"Lock follow") \
    X(RULER, L"屏幕标尺", L"Screen ruler") \
    X(LOCKED, L"已锁定鼠标位置", L"Pointer position locked") \
    X(UNLOCKED, L"已取消锁定", L"Lock released") \
    X(HINT_STOP, L"停止", L"to stop") \
    X(HINT_START, L"启动", L"to start") \
    X(HINT_UNLOCK, L"解除锁定", L"to unlock") \
    X(HINT_LOCK, L"重新锁定", L"to lock") \
    X(HINT_RULER_OFF, L"关闭标尺", L"to hide ruler") \
    X(HINT_RULER_ON, L"开启标尺", L"to show ruler") \
    X(RULER_ON, L"屏幕标尺已开启", L"Screen ruler on") \
    X(RULER_OFF, L"屏幕标尺已关闭", L"Screen ruler off") \
    X(MARK_MODE, L"批注模式", L"Annotation mode") \
    X(MARK_GROUP, L"标注绘制", L"Annotations") \
    X(MARK_ON, L"批注模式已开启", L"Annotation mode on") \
    X(MARK_OFF, L"批注模式已关闭", L"Annotation mode off") \
    X(HINT_MARK_OFF, L"退出批注", L"to exit") \
    X(HINT_MARK_ON, L"进入批注", L"to start") \
    X(MARK_UNDO, L"撤销一笔", L"Undo last stroke") \
    X(MARK_CLEAR, L"清空全部标注", L"Clear all annotations") \
    X(MARK_TOOL, L"绘制工具", L"Drawing tool") \
    X(MARK_LINE, L"自由画线", L"Freehand line") \
    X(MARK_RECT, L"矩形框", L"Rectangle") \
    X(MARK_ARROW, L"箭头", L"Arrow") \
    X(MARK_WIDTH, L"线条粗细", L"Line width") \
    X(MARK_W1, L"细", L"Thin") \
    X(MARK_W3, L"中", L"Medium") \
    X(MARK_W5, L"粗", L"Thick") \
    X(MARK_FADE, L"临时渐隐笔迹", L"Temporary fading strokes") \
    X(CROSSHAIR, L"十字线", L"Crosshair") \
    X(HIGHLIGHTER_ON, L"启用荧光笔", L"Enable highlighter") \
    X(HIGHLIGHTER, L"荧光笔", L"Highlighter") \
    X(CLICKFX_ON, L"启用点击效果", L"Enable click effects") \
    X(CLICK_FIREWORK, L"点击烟花", L"Click fireworks") \
    X(CLICK_FIREWORK_ON, L"启用点击烟花", L"Enable click fireworks") \
    X(FIREWORK_COLOR, L"烟花颜色", L"Firework color") \
    X(HIGHLIGHTER_BREATH, L"呼吸", L"Breathing") \
    X(SPEED_LINES, L"速度线", L"Speed lines") \
    X(SPEED_LINES_ON, L"启用速度线", L"Enable speed lines") \
    X(SPEED_LEN, L"速度线长度", L"Speed line length") \
    X(WHEEL_EFFECT, L"滚轮效果", L"Wheel effects") \
    X(CLICK_FX, L"点击效果", L"Click effects") \
    X(CLICK_TEXT, L"显示鼠标字母", L"Show mouse letters") \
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
    X(HOTKEYS, L"快捷键设置", L"Hotkey settings") \
    X(HOTKEY_AUTO, L"自动点击启停：", L"Auto click:") \
    X(HOTKEY_LOCK, L"锁定跟随：", L"Lock follow:") \
    X(HOTKEY_RULER, L"屏幕标尺：", L"Screen ruler:") \
    X(HOTKEY_MARK, L"批注模式：", L"Annotation mode:") \
    X(HOTKEY_MENU, L"托盘菜单：", L"Tray menu:") \
    X(HOTKEY_HINT, L"点击“设置”后按键。Esc 取消，Delete 清除。\n清除后该功能只能从托盘菜单使用。", \
        L"Click Set, then press a key. Esc cancels, Delete clears.\nOnce cleared, use the tray menu only.") \
    X(HOTKEY_CONFLICT, L"该组合已被其他功能占用，请换一个组合。", \
        L"That combination is already used by another function. Choose another.") \
    X(ABOUT_TITLE, L"关于 CursorSet", L"About CursorSet") \
    X(ABOUT_TEXT, L"纯 Win32 鼠标增强工具，无运行时、无外部 DLL。\r\n" \
        L"视觉：粒子（气泡/星星/心形/菱形/雪花/三角）、引力粒子、点击烟花、光标残影、十字线、荧光笔（含呼吸模式）、聚光灯、速度线、按键可视化、边缘窗口回拉。\r\n" \
        L"光标：晃动放大、边缘环绕、边缘屏障、自动隐藏（键盘/闲置）、屏幕取色、双击 Ctrl 定位、按住 Ctrl+Alt 定位。\r\n" \
        L"点击：自动点击（间隔/次数/按压/模式）、点击效果环、鼠标字母、点击时间戳、屏幕坐标。\r\n" \
        L"标注：热键进入批注模式，左键拖画自由线/矩形/箭头；撤销、清屏、颜色/粗细、固定或渐隐；退出自动清屏。\r\n" \
        L"屏幕标尺：拖拽测量像素距离。\r\n" \
        L"所有功能从托盘菜单开关；五个全局热键可在「快捷键设置」中自定义。", \
        L"Pure Win32 mouse enhancer: no runtime, no external DLL.\r\n" \
        L"Visuals: particles (bubble/star/heart/diamond/snow/triangle), gravity, fireworks, cursor trail, crosshair, highlighter (with breathing mode), spotlight, speed lines, key visualization, edge window pull.\r\n" \
        L"Cursor: shake to zoom, edge wrap, edge barrier, auto hide (keyboard/idle), color picker, double-Ctrl locate, hold-Ctrl+Alt locate.\r\n" \
        L"Click: auto click (interval/count/hold/pattern), click FX rings, mouse letters, click timestamp, screen coordinates.\r\n" \
        L"Annotations: hotkey toggles annotation mode; drag to draw lines, rectangles and arrows; undo, clear, color/width, fixed or fading; screen clears on exit.\r\n" \
        L"Screen ruler: drag to measure pixel distance.\r\n" \
        L"All features are toggled from the tray menu; five global hotkeys are configurable in Hotkey settings.") \
    X(AUTO_STOPPED, L"自动点击已停止", L"Auto click stopped") \
    X(AUTO_STARTED, L"自动点击已开始", L"Auto click started") \
    X(START, L"开始", L"Start")

#define LANG_ENUM(id, zh, en) LANG_##id,
enum { LANG_LIST(LANG_ENUM) LANG_TOTAL };
#undef LANG_ENUM

const WCHAR *LangText(int id);
#define UI(id) LangText(LANG_##id)

#endif
