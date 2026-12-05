#ifndef CURSOR_HIDE_H
#define CURSOR_HIDE_H
#include "main.h"

void CursorHide_Init(void);
void CursorHide_Poll(void);
void CursorHide_OnKey(DWORD vk, BOOL injected);
void CursorHide_OnMouseMove(int x, int y);
void CursorHide_OnMouseActivity(void);
void CursorHide_Sync(void);
void CursorHide_Reset(void);
void CursorHide_Shutdown(void);
HCURSOR CursorHide_CurrentCursor(void);

#endif
