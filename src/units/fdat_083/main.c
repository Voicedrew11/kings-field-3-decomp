/*
 * FDAT_083.BIN object fdat_083.main: the code module of area 27, Seath's Space
 * (area 25, FDAT_077.BIN, has the same title). movie_update_state warps the
 * player here: start position 12 of player_warp_to_destination's table.
 * resource_advance_transition loads FDAT.T entry 83 (area * 3 + 2) whole into
 * the FDAT window at 0x801e8308 and points asset_status.handlers at the
 * module's +4. The RODATA claim covers the handler table (FdatHeader, 0x88
 * bytes). The module is a single object, so this unit covers the whole image.
 * Code: maps/083_seaths_space/map.c.
 */
#include <kf/lib/address.h>

RODATA(0x801e8308, 0x88)

#include "../../maps/083_seaths_space/map.c"
