/*
 * FDAT_005.BIN object fdat_005.main (WIP module boundary): the code module of
 * area 1, Ralugo. resource_advance_transition loads FDAT.T entry 5 (area * 3 +
 * 2) whole into the FDAT window at 0x801e8308 and points asset_status.handlers
 * at the module's +4. The RODATA claim covers the handler table (FdatHeader,
 * 0x88 bytes). Code: maps/005_ralugo/map.c.
 */
#include <kf/lib/address.h>

RODATA(0x801e8308, 0x88)

#include "../../maps/005_ralugo/map.c"
