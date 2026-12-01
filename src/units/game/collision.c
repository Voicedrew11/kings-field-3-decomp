/*
 * GAME.EXE object game.collision: the collision shape interpreter and its
 * front ends, collision_evaluate_shape_records (0x8003260c) to
 * collision_query_world (0x80033f38), 7 functions, with
 * map_cell_add_layer_occupancy kept among them (KF2's
 * collision_shape_mask_runtime.c up to collision_query_world). Its .rdata is
 * 0x80011b0c; the edge with game.view, which holds the rest of KF2's file, is
 * not proven (WIP module boundary). Code: game/collision/collision.c.
 */
#include <kf/lib/address.h>

RODATA(0x80011b0c, 0xc4)

#include "../../game/collision/collision.c"
