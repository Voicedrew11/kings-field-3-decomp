/*
 * FDAT_032.BIN object fdat_032.main: the code module of area 10, The Field of
 * Ice. resource_advance_transition loads FDAT.T entry 32 (area * 3 + 2) whole
 * into the FDAT window at 0x801e8308 and points asset_status.handlers at the
 * module's +4. The RODATA claim covers the handler table (FdatHeader, 0x88
 * bytes). The module is a single object, so this unit covers the whole image.
 * Code: maps/032_field_of_ice/map.c.
 */
#include <kf/lib/address.h>

RODATA(0x801e8308, 0x88)

#include "../../maps/032_field_of_ice/map.c"
