/*
 * FDAT_041.BIN object fdat_041.main: the code module of area 13, The Cave of
 * Shudom. resource_advance_transition loads FDAT.T entry 41 (area * 3 + 2)
 * whole into the FDAT window at 0x801e8308 and points asset_status.handlers at
 * the module's +4. The RODATA claim covers the handler table (FdatHeader, 0x88
 * bytes). The module is a single object, so this unit covers the whole image.
 * Code: maps/041_cave_of_shudom/map.c.
 */
#include <kf/lib/address.h>

RODATA(0x801e8308, 0x88)

#include "../../maps/041_cave_of_shudom/map.c"
