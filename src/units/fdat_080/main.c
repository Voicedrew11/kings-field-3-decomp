/*
 * FDAT_080.BIN object fdat_080.main (WIP module boundary): the code module of
 * area 26, The Palace of the Wind. resource_advance_transition loads FDAT.T
 * entry 80 (area * 3 + 2) whole into the FDAT window at 0x801e8308 and points
 * asset_status.handlers at the module's +4. The RODATA claim covers the handler
 * table (FdatHeader, 0x88 bytes). Code: maps/080_palace_of_the_wind/map.c.
 */
#include <kf/lib/address.h>

RODATA(0x801e8308, 0x88)

#include "../../maps/080_palace_of_the_wind/map.c"
