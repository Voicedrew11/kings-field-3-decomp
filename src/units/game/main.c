/*
 * GAME.EXE object game.main: main and the game loop, main (0x80014b48) to
 * game_shutdown (0x80015064), 3 functions (KF2's main.c). -G8: the loop's exit
 * word main_end_flag, defined in this object, is reached $gp-relative (ASPSX
 * emits that only for small data of the same file), and the clear RECT is
 * this object's .sdata literal (0x8009c214). Its end is KF2's file boundary
 * (WIP module boundary). Code: game/core/main.c.
 */
#include <kf/lib/address.h>

SDATA(0x8009c214, 0x8)

#include "../../game/core/main.c"
