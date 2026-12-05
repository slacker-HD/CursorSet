#ifndef CURSOR_ZOOM_H
#define CURSOR_ZOOM_H
#include "main.h"
void Render_RecoverSystemCursors(void);
void Render_CursorZoom(void);
void Render_CursorZoomReset(void);
BYTE *Render_CursorPixels(HICON hIcon, int *outW, int *outH, int *hotX, int *hotY);
void Render_SetCursorRecoveryMarker(BOOL create);
#endif
