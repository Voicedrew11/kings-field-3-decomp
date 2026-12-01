/*
 * FDAT_020.BIN object fdat_020.main: the code module of area 6, The Village of
 * Cason. resource_advance_transition loads FDAT.T entry 20 (area * 3 + 2) whole
 * into the FDAT window at 0x801e8308 and points asset_status.handlers at the
 * module's +4. The RODATA claim covers the handler table (FdatHeader, 0x88
 * bytes) and the switch table after it. The module is a single object, so this
 * unit covers the whole image. Code: maps/020_village_of_cason/map.c.
 */
#include <kf/lib/address.h>

RODATA(0x801e8308, 0xa0)

#include "../../maps/020_village_of_cason/map.c"
