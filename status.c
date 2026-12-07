/* Tray status notifications. Pure Win32, no CRT. */
#include "main.h"
#include "status.h"
#include "util.h"
#include "lang.h"

void Status_Balloon(const WCHAR *text)
{
    NOTIFYICONDATAW nid;
    if (g_app.hwndMain == NULL)
        return;
    ZeroStruct(&nid, sizeof(nid));
    /* Keep the XP-compatible layout; NIF_INFO exists in V2 already. */
    nid.cbSize = NOTIFYICONDATA_V2_SIZE;
    nid.hWnd = g_app.hwndMain;
    nid.uID = TRAY_ID;
    nid.uFlags = NIF_INFO;
    WcsCpy(nid.szInfoTitle, APP_TITLE);
    WcsCpy(nid.szInfo, text);
    nid.dwInfoFlags = NIIF_INFO;
    nid.uTimeout = 5000;
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

/* Append " (Press X to ...)" so the user knows how to toggle back.
 * A cleared hotkey (vk==0) only shows the action text. */
void Status_HotkeyBalloon(const WCHAR *action, int mod, int vk,
                          const WCHAR *hint)
{
    WCHAR key[64];
    WCHAR text[192];
    if (vk == 0)
    {
        Status_Balloon(action);
        return;
    }
    FormatHotkey(key, mod, vk);
    text[0] = 0;
    WcsCat(text, action);
    WcsCat(text, L" (");
    WcsCat(text, key);
    WcsCat(text, L" ");
    WcsCat(text, hint);
    WcsCat(text, L")");
    Status_Balloon(text);
}
