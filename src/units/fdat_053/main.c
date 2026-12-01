/*
 * FDAT_053.BIN object fdat_053.main: the code module of area 17, The Place of
 * the Beginning. resource_advance_transition loads FDAT.T entry 53 (area * 3 +
 * 2) whole into the FDAT window at 0x801e8308 and points asset_status.handlers
 * at the module's +4. The RODATA claim covers the handler table (FdatHeader,
 * 0x88 bytes) and the switch table after it. The module is a single object, so
 * this unit covers the whole image. Code:
 * maps/053_place_of_the_beginning/map.c.
 */
#include <kf/lib/address.h>

RODATA(0x801e8308, 0x140)

#include "../../maps/053_place_of_the_beginning/map.c"
