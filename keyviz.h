#ifndef KEYVIZ_H
#define KEYVIZ_H
#include "main.h"
void KeyViz_OnKey(DWORD vk, BOOL down);
void Render_KeyViz(void);
BOOL KeyViz_IsActive(void);
DWORD KeyViz_GetStamp(void);
void KeyViz_PanelOrigin(int *x, int *y);
#endif
