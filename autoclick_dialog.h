#ifndef AUTOCLICK_DIALOG_H
#define AUTOCLICK_DIALOG_H

/* Public auto-click API (implemented across main.c and autoclick_dialog.c). */
void AutoClick_Toggle(void);
void AutoClick_Stop(void);
void AutoClick_ConfigChanged(void);
void AutoClick_ShowOptions(void);

#endif
