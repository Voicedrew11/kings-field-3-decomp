/*
 * OPEN.EXE object open.card: the memory card checks in the shape of Sony's
 * memory card sample, card_init (0x80014014) to card_clear_events
 * (0x800144ac), 8 functions. One object: the last explicit object before
 * MALLOC.OBJ in the retail link, with its own .rdata (0x8001108c) and .sdata
 * literals (0x80040428) after open.movie's. Code: frontend/title/card.c.
 */
#include <kf/lib/address.h>

RODATA(0x8001108c, 0x1a)
SDATA(0x80040428, 0xb)

#include "../../frontend/title/card.c"
