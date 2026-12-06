#ifndef RULER_H
#define RULER_H
#include "main.h"

void Ruler_Init(void);
void Ruler_Destroy(void);
void Ruler_Stop(void);
BOOL Ruler_IsDragging(void);
void Ruler_Tick(void);
void Ruler_Start(int x, int y);
void Ruler_End(void);

#endif
