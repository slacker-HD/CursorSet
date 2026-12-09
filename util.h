#ifndef UTIL_H
#define UTIL_H

#include "main.h"

int  WcsLen(const WCHAR *s);
void WcsCpy(WCHAR *d, const WCHAR *s);
void WcsCat(WCHAR *d, const WCHAR *s);
void WcsGetDir(const WCHAR *path, WCHAR *out, int outLen);
void ZeroStruct(void *p, int n);
void IntToW(int v, WCHAR *out);
int  IntToDec(char *out, int v);
void FormatHotkey(WCHAR out[64], int mod, int vk);
int  EffectFocusX(void);
int  EffectFocusY(void);
int  EffectScale(int value);
int  EffectScaleSigned(int value);
int  EffectScaleSystemToMonitor(int value);
int  EffectScaleSignedSystemToMonitor(int value);
int  EffectFontScale(void);
int  EffectDpi(void);
int  EffectSystemDpi(void);
void EffectDpi_Reset(void);
int  IntAbs(int v);
void CenterWindowOnCursor(int w, int h, int *x, int *y);
HWND MakeControl(HWND parent, DWORD exStyle, const WCHAR *cls,
                 const WCHAR *text, DWORD style,
                 int x, int y, int w, int h, int id);
HCURSOR CreateBlankCursor(void);

#endif
