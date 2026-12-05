#ifndef LUFIA2_DSP_STATE_H
#define LUFIA2_DSP_STATE_H

#include "snes/dsp.h"

void Lufia2SaveLoadDspState(Dsp *dsp, SaveLoadInfo *sli);
void Lufia2RejectDspState(SaveLoadInfo *sli);

#endif
