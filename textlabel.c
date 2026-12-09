/* Small standalone text label on its own layered window (XP-friendly). */
#include "main.h"
#include "textlabel.h"
#include "layer_window.h"
#include "blend.h"
#include "smallfont.h"
#include "util.h"

#define LABEL_PAD_X 8
#define LABEL_PAD_Y 6

static void LabelText(const char *src, char *dst, int max)
{
    int i = 0;
    while (src[i] != 0 && i < max - 1)
    {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

void TextLabel_Init(TextLabel *label)
{
    ZeroStruct(label, sizeof(*label));
    Layer_RegisterClass();
}

void TextLabel_Show(TextLabel *label, const char *text, int screenX, int screenY)
{
    int w, h, i, j, fontScale, padX, padY, lineH;
    LabelText(text, label->text, sizeof(label->text));
    fontScale = EffectFontScale();
    padX = EffectScale(LABEL_PAD_X);
    padY = EffectScale(LABEL_PAD_Y);
    lineH = EffectScale(18);
    w = SmallTextWidth(label->text, fontScale) + padX * 2;
    h = lineH + padY * 2;
    if (w < 24) w = 24;
    if (!Layer_Ensure(&label->win, w, h))
        return;
    label->w = w;
    label->h = h;

    Layer_Begin(&label->win);
    /* Dark translucent backing keeps the text legible on any wallpaper. */
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            BlendPixel(i, j, 0, 0, 0, 180);
    for (i = 0; i < w; i++)
    {
        BlendPixel(i, 0, 200, 200, 200, 200);
        BlendPixel(i, h - 1, 200, 200, 200, 200);
    }
    for (j = 0; j < h; j++)
    {
        BlendPixel(0, j, 200, 200, 200, 200);
        BlendPixel(w - 1, j, 200, 200, 200, 200);
    }
    DrawSmallText(padX, padY, label->text, fontScale);
    Layer_Present(&label->win, screenX, screenY);
}

void TextLabel_Hide(TextLabel *label)
{
    if (label->win.used)
        Layer_Destroy(&label->win);
}

void TextLabel_Destroy(TextLabel *label)
{
    TextLabel_Hide(label);
}
