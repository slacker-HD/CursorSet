# CursorSet

一个纯 Win32 C 编写的托盘驻留鼠标增强工具，无第三方依赖、无 CRT 依赖。程序只有一个小 EXE，配置文件与 EXE 放在一起。

## 功能

- 鼠标粒子特效：气泡、星星、心形、菱形、雪花、三角形，支持颜色、大小、数量配置
- 光标残影：用真实光标形状留下逐渐淡出的拖影，支持短/中/长三档
- 十字线：跟随鼠标，断点间距按显示器 DPI 缩放
- 荧光笔：半透明高亮圈，半径按显示器 DPI 缩放
- 聚光灯：暗化屏幕并突出鼠标周围区域，半径按显示器 DPI 缩放
- 双击 Ctrl 定位鼠标
- 点击效果：左键/右键/中键、滚轮、拖拽、双击、长按，可选附 L/R/M、2、U/D 文字提示
- 点击烟花：左键点击时迸发一圈粒子，向外飞散并逐渐淡出，颜色可选多彩或单色
- 呼吸光晕：光标周围常驻柔光球，缓慢明暗呼吸，颜色独立可调（8 色）
- 速度线：快速移动鼠标时沿运动反方向拉出流线，越快越明显，颜色与长度可调
- 屏幕取色：显示 RGB / HSV / HEX
- 按键可视化
- 窗口边缘回拉
- 鼠标边缘环绕：按 PowerToys CursorWrap 方式在多显示器外轮廓边缘循环（与窗口边缘回拉功能互斥）
- 自动隐藏光标：键盘输入后或闲置后隐藏，移动/点击/滚轮恢复
- 自动点击：间隔、次数、按住时长、连击模式、倒计时、自定义启停热键
- 快速晃动放大指针
- 界面语言：简体中文 / English（托盘菜单切换，写入 `Language` 配置项）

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
| `main.c` / `main.h` | 程序入口、主窗口、消息循环、自动点击 |
| `tray.c` | 托盘图标、右键菜单、命令分发 |
| `overlay.c` | 全屏分层窗口和 32bpp DIB 表面 |
| `particles.c` | 鼠标粒子生成与工作线程 |
| `particle_window.c` / `particle_render.c` | 粒子窗口与绘制 |
| `effect_window.c` | 十字线、荧光笔、点击效果等小窗口 |
| `spotlight.c` | 聚光灯绘制 |
| `cursor_zoom.c` | 晃动放大指针 |
| `color_picker.c` | 屏幕取色 |
| `keyviz.c` | 按键可视化 |
| `window_reveal.c` | 边缘窗口回拉 |
| `autoclick_dialog.c` | 自动点击设置对话框 |
| `config.c` | INI 读写 |
| `blend.c` / `palette.c` / `smallfont.c` / `util.c` | 绘制与通用工具 |
| `lang.c` / `lang.h` | 硬编码中英文界面字符串表 |
| `Makefile` | nmake 构建脚本 |

