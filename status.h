#ifndef STATUS_H
#define STATUS_H

/* Tray status balloons shared by every feature. */
void Status_Balloon(const WCHAR *text);
void Status_HotkeyBalloon(const WCHAR *action, int mod, int vk,
                          const WCHAR *hint);

#endif
