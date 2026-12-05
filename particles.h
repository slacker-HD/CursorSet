#ifndef PARTICLES_H
#define PARTICLES_H
#include "main.h"
DWORD WINAPI ParticleThread(LPVOID unused);
void Particles_Update(int dt);
void Particles_Reset(void);
void ClickEffects_Reset(void);
void ClickEffects_Add(int x, int y, int kind);
void ClickEffects_Update(int dt);
unsigned int Particles_Rand(void);
void Fireworks_Burst(int x, int y);
#endif
