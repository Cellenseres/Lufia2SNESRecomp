#ifndef LUFIA2_PLAIN_ROM_CART_H
#define LUFIA2_PLAIN_ROM_CART_H

#include "common_cpu_infra.h"
#include "snes/cart.h"
#include "snes/snes.h"

static inline const Cart *Lufia2PlainLoRomCart(void) {
    const Cart *cart = g_snes ? g_snes->cart : NULL;
    return cart && cart->type == CART_LOROM && cart->rom &&
        !cart->superfx && !cart->cx4 && !cart->dsp1 && !cart->sdd1 && !cart->sa1
        ? cart : NULL;
}

#endif
