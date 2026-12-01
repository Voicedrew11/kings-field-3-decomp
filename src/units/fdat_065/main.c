/*
 * FDAT_065.BIN object fdat_065.main: the code module of area 21, which has no
 * place name (no Truth Glass place region in its objects; an unused or test
 * map). resource_advance_transition loads FDAT.T entry 65 (area * 3 + 2) whole
 * into the FDAT window at 0x801e8308 and points asset_status.handlers at the
 * module's +4. The RODATA claim covers the handler table (FdatHeader, 0x88
 * bytes). The module is a single object, so this unit covers the whole image.
 * Code: maps/065_unused/map.c.
 */
#include <kf/lib/address.h>

RODATA(0x801e8308, 0x88)

#include "../../maps/065_unused/map.c"
