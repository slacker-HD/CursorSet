#ifndef TEXTLABEL_H
#define TEXTLABEL_H
#include "main.h"
#include "layer_window.h"

/* A small standalone layered window showing one short text label. */
typedef struct
{
    LayerWin win;
    int w, h;
    char text[40];
} TextLabel;

void TextLabel_Init(TextLabel *label);
void TextLabel_Show(TextLabel *label, const char *text, int screenX, int screenY);
void TextLabel_Hide(TextLabel *label);
void TextLabel_Destroy(TextLabel *label);

#endif
