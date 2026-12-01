/*
 * FDAT_014.BIN object fdat_014.main: the code module of area 4, Ancient
 * Battleground. resource_advance_transition loads FDAT.T entry 14 (area * 3 +
 * 2) whole into the FDAT window at 0x801e8308 and points asset_status.handlers
 * at the module's +4. The RODATA claim covers the handler table (FdatHeader,
 * 0x88 bytes) and the switch table after it. The module is a single object, so
 * this unit covers the whole image. Code: maps/014_ancient_battleground/map.c.
 */
#include <kf/lib/address.h>

RODATA(0x801e8308, 0x9c)

#include "../../maps/014_ancient_battleground/map.c"
