/*
 * GAME.EXE object game.memory_card_events: memory card saves in the shape of
 * Sony's memory card sample, memory_card_initialize (0x80027f2c) to
 * memory_card_clear_events (0x80028d0c), 14 functions (KF2's
 * memory_card_events.c). It has its own .rdata (0x8001173c) and .sdata
 * literals (0x8009c2c4); its edges are KF2's file boundaries (WIP module
 * boundary). Code: game/save/memory_card_events.c.
 */
#include <kf/lib/address.h>

RODATA(0x8001173c, 0x22)
SDATA(0x8009c2c4, 0xb)

#include "../../game/save/memory_card_events.c"
