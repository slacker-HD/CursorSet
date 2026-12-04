#ifndef CURSOR_WRAP_H
#define CURSOR_WRAP_H
#include "main.h"

void CursorWrap_UpdateMonitors(void);
void CursorWrap_ResetState(void);
BOOL CursorWrap_HandleMove(int x, int y, int *outX, int *outY);
void CursorWrap_Poll(void);

#endif
