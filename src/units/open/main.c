/*
 * OPEN.EXE object open.main: the boot logo, attract movies and title screen,
 * main (0x80011e14) to play_sound (0x8001362c), 18 functions. One object:
 * OPEN.EXE's first explicit object, followed by Sony's NONE2.OBJ in the retail
 * link (docs/executable-linking.md); its literals open .rdata at 0x80011000
 * and its .sdata literals sit at 0x80040414. Code: frontend/title/main.c.
 */
#include <kf/lib/address.h>

RODATA(0x80011000, 0x13)
SDATA(0x80040414, 0xb)

#include "../../frontend/title/main.c"
