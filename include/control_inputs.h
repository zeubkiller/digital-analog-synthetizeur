#pragma once

#include <stdint.h>

extern int in_Drive;
extern int in_Decay;
extern int in_Reso;
extern int in_Cutoff;
extern int in_Tempo;
extern int in_Pattern;
extern int in_Backing;

void initControlInputs();
void readControlInputs();
bool controlPotIsActive(uint8_t index);
