# CursorSet

一个纯 Win32 C 编写的托盘驻留鼠标增强工具，无第三方依赖、无 CRT 依赖。程序只有一个小 EXE，配置文件与 EXE 放在一起。

## 功能

- 鼠标粒子特效：气泡、星星、心形、菱形、雪花、三角形，支持颜色、大小、数量配置
- 光标残影：用真实光标形状留下逐渐淡出的拖影，支持短/中/长三档
- 十字线：跟随鼠标，断点间距按显示器 DPI 缩放；可选仅在按住鼠标时显示
- 荧光笔：半透明高亮圈，半径按显示器 DPI 缩放
- 聚光灯：暗化屏幕并突出鼠标周围区域，半径按显示器 DPI 缩放
- 锁定跟随：把聚光灯/高亮圈固定在当前位置，鼠标可自由移动；再次触发取消
- 屏幕标尺：托盘开启后按住左键拖拽测量像素距离
- 标注绘制：热键进入批注模式，左键拖画自由线、矩形框、箭头；支持撤销、清空、颜色/粗细设置，并可切换固定标注与临时渐隐笔迹；退出批注模式时自动清屏
- 全局热键：自动点击启停、锁定跟随、屏幕标尺、批注模式、托盘菜单五个热键均可在托盘菜单「快捷键设置」中自定义，避免与其他程序冲突；托盘图标被系统折叠隐藏时，仍可用「托盘菜单」热键直接呼出菜单
- 双击 Ctrl 定位鼠标
- 点击效果：左键/右键/中键、滚轮、拖拽、双击、长按的视觉环，可附 L/R/M/U/D/2 鼠标字母，颜色独立可调
- 点击时间戳：点击时显示 `#序号 时:分:秒.毫秒`（序号递增、重启归零），录屏剪辑便于对齐
- 坐标显示：光标旁实时显示屏幕坐标
- 点击烟花：左键点击时迸发一圈粒子，向外飞散并逐渐淡出，颜色可选多彩或单色
- 呼吸光晕：光标周围常驻柔光球，缓慢明暗呼吸，颜色独立可调（8 色）
- 速度线：快速移动鼠标时沿运动反方向拉出流线，越快越明显，颜色与长度可调
- 屏幕取色：显示 RGB / HSV / HEX
- 按键可视化：显示键盘按键（Ctrl/Shift+A 等），与鼠标按键字母是两个功能
- 窗口边缘回拉
- 鼠标边缘环绕：按 PowerToys CursorWrap 方式在多显示器外轮廓边缘循环（与窗口边缘回拉功能互斥）
- 自动隐藏光标：键盘输入后或闲置后隐藏，移动/点击/滚轮恢复
- 自动点击：间隔、次数、按住时长、连击模式、倒计时、自定义启停热键
- 快速晃动放大指针
- 界面语言：简体中文 / English（托盘菜单切换，写入 `Language` 配置项）
- 降级渲染：当 `UpdateLayeredWindow` 失败时自动回退普通 GDI 窗口绘制，避免特效完全消失

所有功能都在托盘右键菜单中开关或配置。

## 构建

使用 Microsoft Visual Studio 的 `nmake` 构建。推荐在 “Developer Command Prompt for VS” 中执行。

```bat
nmake /nologo /f Makefile ARCH=x86 CONFIG=release
nmake /nologo /f Makefile ARCH=x64 CONFIG=release
```

可选配置：

- `ARCH=x86`：PE32，子系统 5.01，兼容 Windows XP
- `ARCH=x64`：64 位版本
- `CONFIG=debug`：调试版，带符号
- `CONFIG=release`：发布版，已开启 LTCG、优化和节区合并

输出位置：

```text
build\x86\release\cursorset.exe
build\x64\release\cursorset.exe
```

清理构建产物：

```bat
nmake /nologo /f Makefile clean
```

## 配置

首次运行后会在 EXE 同目录生成 `cursorset.ini`。退出程序或切换部分菜单项时会写回配置。

## 项目结构

| 文件 | 说明 |
| --- | --- |
| `main.c` / `main.h` | 程序入口、主窗口、消息循环、全局钩子 |
| `tray.c` / `tray.h` / `resource.h` | 托盘菜单、命令分发、资源 ID 与版本常量 |
| `config.c` / `config.h` | INI 读写、默认值与配置校验 |
| `hotkey_dialog.c` / `hotkey_dialog.h` | 五个全局热键的设置对话框 |
| `autoclick.c` / `autoclick.h` | 自动点击运行时状态机：倒计时、连发、按压释放与计数 |
| `autoclick_dialog.c` / `autoclick_dialog.h` | 自动点击设置对话框 |
| `status.c` / `status.h` | 托盘气泡状态提示与热键提示 |
| `about.c` / `about.h` / `lang.c` / `lang.h` | 关于对话框与中英文文案表 |
| `overlay.c` / `overlay.h` / `layer_window.c` / `layer_window.h` | 全屏 DIB 表面与分层窗口通用封装 |
| `blend.c` / `blend.h` / `palette.c` / `palette.h` | 像素混合、调色板 |
| `particles.c` / `particles.h` / `particle_window.c` / `particle_window.h` / `particle_render.c` / `particle_render.h` | 粒子生成、窗口与形状绘制 |
| `effect_window.c` / `effect_window.h` | 十字线、荧光笔、点击效果、残影、时间戳等小窗口 |
| `mark.c` / `mark.h` | 标注绘制、撤销、清屏 |
| `ruler.c` / `ruler.h` | 屏幕标尺 |
| `spotlight.c` / `spotlight.h` | 聚光灯绘制 |
| `cursor_zoom.c` / `cursor_zoom.h` | 晃动放大指针 |
| `cursor_wrap.c` / `cursor_wrap.h` | 鼠标穿屏环绕 |
| `cursor_hide.c` / `cursor_hide.h` | 系统光标隐藏与恢复 |
| `color_picker.c` / `color_picker.h` | 屏幕取色 |
| `keyviz.c` / `keyviz.h` | 按键可视化 |
| `clickfx.c` / `clickfx.h` | 点击粒子、烟花与点击标记 |
| `window_reveal.c` / `window_reveal.h` | 边缘窗口回拉 |
| `textlabel.c` / `textlabel.h` / `smallfont.c` / `smallfont.h` | 轻量文本标签与小字体 |
| `util.c` / `util.h` | 字符串、DPI、热键格式化等公共工具 |
| `Makefile` | nmake 构建脚本 |

