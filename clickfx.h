#ifndef CLICKFX_H
#define CLICKFX_H
#include "main.h"
void ClickEffects_Reset(void);
void ClickEffects_Add(int x, int y, int kind);
void ClickEffects_Update(int dt);
void Render_ClickEffectOne(int index, int cx, int cy);
#endif
