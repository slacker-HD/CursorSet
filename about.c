/* About box: use the native MessageBox so XP stays responsive. */
#include "main.h"
#include "about.h"

void Dlg_About(HWND parent)
{
    g_app.modalOpen = TRUE;
    MessageBoxW(parent,
        L"CursorSet " APP_VERSION L"\r\n"
        L"\r\n"
        L"鼠标增强工具：粒子跟随、指针放大、十字线、荧光笔\r\n"
        L"点击/滚轮/拖拽/双击/长按特效与聚光灯模式",
        L"关于 CursorSet",
        MB_OK | MB_ICONINFORMATION);
    g_app.modalOpen = FALSE;
}
