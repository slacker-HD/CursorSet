/* Edge Barrier: KDE-style sticky zone along internal monitor edges.
 * Call UpdateMonitors/ResetState when the display layout changes, and Poll
 * once per UI tick. */
#ifndef EDGE_BARRIER_H
#define EDGE_BARRIER_H

void EdgeBarrier_UpdateMonitors(void);
void EdgeBarrier_ResetState(void);
void EdgeBarrier_Poll(void);

#endif
