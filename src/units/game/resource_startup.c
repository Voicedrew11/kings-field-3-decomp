/*
 * GAME.EXE object game.resource_startup: area set-up and the area loader's
 * step machine, resource_initialize_game_assets (0x80017664) to
 * resource_advance_transition (0x80018358), 10 functions (KF2's
 * resource_startup.c). One object: its .rdata at 0x80011000 holds the first
 * function's COM archive names ahead of the last function's jump table, and
 * cc1 emits a TU's literals ahead of its tables; -G8, the handler-table
 * pointer fdat_window_handlers is a $gp-relative .sbss word of this object.
 * Code: game/map/resource_startup.c.
 */
#include <kf/lib/address.h>

RODATA(0x80011000, 0x8c)

#include "../../game/map/resource_startup.c"
