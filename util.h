#ifndef UTIL_H
#define UTIL_H

#include "main.h"

int  WcsLen(const WCHAR *s);
void WcsCpy(WCHAR *d, const WCHAR *s);
void WcsCat(WCHAR *d, const WCHAR *s);
void WcsGetDir(const WCHAR *path, WCHAR *out, int outLen);
void ZeroStruct(void *p, int n);
void IntToW(int v, WCHAR *out);
int  EffectDpiAtCursor(void);
int  EffectScale(int value);
void EffectDpi_Reset(void);
HCURSOR CreateBlankCursor(void);

#endif
