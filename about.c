/* About box: use the native MessageBox so XP stays responsive. */
#include "main.h"
#include "about.h"
#include "util.h"
#include "lang.h"

void Dlg_About(HWND parent)
{
    WCHAR text[256];
    g_app.modalOpen = TRUE;
    WcsCpy(text, L"CursorSet " APP_VERSION L"\r\n\r\n");
    WcsCat(text, UI(ABOUT_TEXT));
    MessageBoxW(parent, text, UI(ABOUT_TITLE), MB_OK | MB_ICONINFORMATION);
    g_app.modalOpen = FALSE;
}
