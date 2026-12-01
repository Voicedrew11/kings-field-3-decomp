/*
 * FDAT_074.BIN object fdat_074.main (WIP module boundary): the code module of
 * area 24, The Second Floor of the Castle. resource_advance_transition loads
 * FDAT.T entry 74 (area * 3 + 2) whole into the FDAT window at 0x801e8308 and
 * points asset_status.handlers at the module's +4. The RODATA claim covers the
 * handler table (FdatHeader, 0x88 bytes). Code:
 * maps/074_second_floor_of_the_castle/map.c.
 */
#include <kf/lib/address.h>

RODATA(0x801e8308, 0x88)

#include "../../maps/074_second_floor_of_the_castle/map.c"
