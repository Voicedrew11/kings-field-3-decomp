/*
 * FDAT_023.BIN object fdat_023.main: the code module of area 7, The Ruin of the
 * High Elves. resource_advance_transition loads FDAT.T entry 23 (area * 3 + 2)
 * whole into the FDAT window at 0x801e8308 and points asset_status.handlers at
 * the module's +4. The RODATA claim covers the handler table (FdatHeader, 0x88
 * bytes). The module is a single object, so this unit covers the whole image.
 * Code: maps/023_ruin_of_the_high_elves/map.c.
 */
#include <kf/lib/address.h>

RODATA(0x801e8308, 0x88)

#include "../../maps/023_ruin_of_the_high_elves/map.c"
