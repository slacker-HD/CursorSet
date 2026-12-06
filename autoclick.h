#ifndef AUTOCLICK_H
#define AUTOCLICK_H

/* Auto-click runtime state machine (dialog lives in autoclick_dialog.c). */
void AutoClick_Toggle(void);
void AutoClick_Stop(void);
void AutoClick_ConfigChanged(void);
void AutoClick_Tick(void);
void AutoClick_Shutdown(void);

#endif
