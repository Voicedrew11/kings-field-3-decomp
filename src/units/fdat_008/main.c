/*
 * FDAT_008.BIN object fdat_008.main: the code module of area 2, Lake Noel.
 * resource_advance_transition loads FDAT.T entry 8 (area * 3 + 2) whole into
 * the FDAT window at 0x801e8308 and points asset_status.handlers at the
 * module's +4. The RODATA claim covers the handler table (FdatHeader, 0x88
 * bytes) and the switch tables after it. The module is a single object, so this
 * unit covers the whole image. Code: maps/008_lake_noel/map.c.
 */
#include <kf/lib/address.h>

RODATA(0x801e8308, 0xb8)

#include "../../maps/008_lake_noel/map.c"
