/*
 * FDAT_062.BIN object fdat_062.main: the code module of area 20, Sleeping
 * Quarters of Guyra. resource_advance_transition loads FDAT.T entry 62 (area *
 * 3 + 2) whole into the FDAT window at 0x801e8308 and points
 * asset_status.handlers at the module's +4. The RODATA claim covers the handler
 * table (FdatHeader, 0x88 bytes). The module is a single object, so this unit
 * covers the whole image. Code: maps/062_sleeping_quarters_of_guyra/map.c.
 */
#include <kf/lib/address.h>

RODATA(0x801e8308, 0x88)

#include "../../maps/062_sleeping_quarters_of_guyra/map.c"
