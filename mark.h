#ifndef MARK_H
#define MARK_H
#include "main.h"

void Marks_Init(void);
void Marks_Destroy(void);
void Marks_Toggle(void);
void Marks_Tick(void);
BOOL Marks_Visible(void);
BOOL Marks_IsDirty(void);
void Marks_Render(void);
void Marks_Begin(int x, int y);
void Marks_Move(int x, int y);
void Marks_End(int x, int y);
void Marks_Cancel(void);
void Marks_Undo(void);
void Marks_Clear(void);
BOOL Marks_IsDrawing(void);

#endif
