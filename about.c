/* About box: use the native MessageBox so XP stays responsive. */
#include "main.h"
#include "about.h"
#include "util.h"
#include "lang.h"

void Dlg_About(HWND parent)
{
    WCHAR text[2048];
    WCHAR hk[64];
    g_app.modalOpen = TRUE;
    WcsCpy(text, L"CursorSet " APP_VERSION L"\r\n\r\n");
    WcsCat(text, UI(ABOUT_TEXT));
    WcsCat(text, L"\r\n\r\n");

    FormatHotkey(hk, g_app.cfg.autoHotkeyMod, g_app.cfg.autoHotkeyVk);
    WcsCat(text, UI(HOTKEY_AUTO)); WcsCat(text, hk); WcsCat(text, L"\r\n");
    FormatHotkey(hk, g_app.cfg.lockHotkeyMod, g_app.cfg.lockHotkeyVk);
    WcsCat(text, UI(HOTKEY_LOCK)); WcsCat(text, hk); WcsCat(text, L"\r\n");
    FormatHotkey(hk, g_app.cfg.rulerHotkeyMod, g_app.cfg.rulerHotkeyVk);
    WcsCat(text, UI(HOTKEY_RULER)); WcsCat(text, hk); WcsCat(text, L"\r\n");
    FormatHotkey(hk, g_app.cfg.markHotkeyMod, g_app.cfg.markHotkeyVk);
    WcsCat(text, UI(HOTKEY_MARK)); WcsCat(text, hk); WcsCat(text, L"\r\n");
    FormatHotkey(hk, g_app.cfg.menuHotkeyMod, g_app.cfg.menuHotkeyVk);
    WcsCat(text, UI(HOTKEY_MENU)); WcsCat(text, hk);

    MessageBoxW(parent, text, UI(ABOUT_TITLE), MB_OK | MB_ICONINFORMATION);
    g_app.modalOpen = FALSE;
}
