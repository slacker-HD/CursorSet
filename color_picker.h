#ifndef COLOR_PICKER_H
#define COLOR_PICKER_H
#include "main.h"

void Picker_Toggle(void);
void Picker_Cancel(void);
BOOL Picker_HandleMouseDown(void);
void Picker_UpdatePreview(void);
void Render_ColorPicker(void);

#endif
