/*
 * FDAT_077.BIN object fdat_077.main (WIP module boundary): the code module of
 * area 25, Seath's Space (area 27, FDAT_083.BIN, has the same title).
 * resource_advance_transition loads FDAT.T entry 77 (area * 3 + 2) whole into
 * the FDAT window at 0x801e8308 and points asset_status.handlers at the
 * module's +4. The RODATA claim covers the handler table (FdatHeader, 0x88
 * bytes). Code: maps/077_seaths_space/map.c.
 */
#include <kf/lib/address.h>

RODATA(0x801e8308, 0x88)

#include "../../maps/077_seaths_space/map.c"
