#ifndef LUFIA2_MENU_WRAM_HDMA_H
#define LUFIA2_MENU_WRAM_HDMA_H

#include "snes/snes.h"

static inline bool Lufia2MenuWramHdmaSafe(const Snes *snes) {
    if (snes->hdmaBeamOff || snes->vPos >= 225u)
        return true;
    if (snes->dma->hdmaPendingInit)
        return false;
    for (unsigned index = 0u; index < 8u; ++index) {
        const DmaChannel *channel = snes->dma->channel + index;
        if (!channel->hdmaActive || channel->terminated)
            continue;
        if (channel->fromB || channel->bAdr > 0x3cu ||
            (channel->aBank != 0x7eu && channel->aBank != 0x7fu) ||
            (channel->indirect && channel->indBank != 0x7eu && channel->indBank != 0x7fu))
            return false;
    }
    return true;
}

#endif
