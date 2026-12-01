/*
 * GAME.EXE object game.player_runtime: player state,
 * player_update_collision_bounds (0x80028d54) to collision_sample_map_cell_layer
 * (0x800324f0), 72 functions: KF2's player_collision_bounds.c and
 * player_runtime.c in their order, closed by collision_sample_map_cell_layer
 * (KF2's collision_grid_sample.c). One TU: the jump tables of
 * player_dispatch_magic_effect, player_select_magic_action, item_id_is_consumable
 * and player_update_frame share one .rdata (the 4-byte pads at 0x8001191c,
 * 0x80011a74 and 0x80011abc align them inside it);
 * collision_evaluate_shape_records' table at 0x80011b0c (4 mod 8, no pad) starts
 * the next TU.
 * Fragments in link order (game/player/): player_reload (bounds, view reset,
 * area reload), player_stats, player_damage, player_init, player_equipment,
 * player_attack, player_motion, player_actions, player_reaction, player_status,
 * player_update (the player frame).
 * Strays kept with a neighbour: player_update_collision_bounds,
 * player_distance_to_point_with_margin (KF2's player_collision_bounds.c) and
 * resource_mark_area_models_reclaimable in player_reload.c;
 * game_initialize_session, player_distance_to_point_in_cone and
 * player_distance_to_point in player_init.c; item_id_is_consumable in
 * player_actions.c; collision_sample_map_cell_layer in player_update.c.
 * The .data below stays here, ahead of the code and in retail order:
 * action_button_masks (player_init, player_attack, player_motion,
 * player_actions, player_update), magic_element_learn_levels/_ids
 * (player_stats), player_magic_spawn_offsets (player_attack) and
 * collision_default_cell (player_update). Across fragments: the static
 * player_magic_attack_masks (.sbss) is defined in player_motion.c and also used
 * by player_actions.c (it stays static: a global would become COMMON).
 */
/* player_update_frame polls asset_status.step, which the CD callbacks set
 * asynchronously (game/core/data.h SCENE_STEP_SHARED). */
#define GAME_FLOOR_SELECT_MODULE
#include <kf/lib/address.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <psyq/sdk.h>
#include <stdarg.h>
#include <psyq/libc.h>
#include <game/math/math.h>
#include <game/sound/sound.h>
#include <game/gfx/render.h>
#include <game/core/data.h>
#include <game/menu/menu.h>
#include <game/effect/effect.h>
#include <game/core/misc.h>
#include <game/map_object/map_object.h>
#include <game/core/funcs.h>
#include <game/player/player.h>
#include <game/actor/actor.h>
#include <game/map/scene.h>
#include <kf/lib/null.h>
#include <game/collision/collision.h>
#include <psyq/audio.h>
#include <game/core/memory.h>

RODATA(0x80011760, 0x3ac)

/* Pad bit per action (WIP); player_clear_motion keeps four of them held. */
DATA(0x80081868, 0x1c, ".data")
u16 action_button_masks[14] = {
    0x1000, 0x4000, 0x8000, 0x2000, 0x10, 0x40, 0x80, 0x20, 4, 1, 8, 2, 0x100, 0x800,
};

/* Per magic element: the levels at which player_learn_element_magic teaches spells. */
DATA(0x80081884, 0x3c, ".data")
s16 magic_element_learn_levels[5][6] = {
    { 20, 35, 50, 65, 80, 0 },
    { 20, 35, 50, 65, 80, 0 },
    { 20, 35, 50, 65, 80, 0 },
    { 20, 35, 50, 65, 80, 0 },
    { 10, 35, 50, 85, 115, 0 },
};

/* Per magic element: the MagicRecord indices of its spells, 0xff ended. */
DATA(0x800818c0, 0x23, ".data")
u8 magic_element_learn_ids[5][7] = {
    { 0x00, 0x01, 0x02, 0x04, 0x05, 0xff, 0x00 },
    { 0x17, 0x06, 0x07, 0x08, 0x09, 0xff, 0x00 },
    { 0x19, 0x1a, 0x0b, 0x0c, 0x1b, 0xff, 0x00 },
    { 0x0d, 0x1c, 0x0f, 0x10, 0x11, 0xff, 0x00 },
    { 0x1d, 0x1e, 0x13, 0x14, 0x15, 0xff, 0x00 },
};

/* Offsets (magic_origin_offset) of the five shots of spells 72..74 (player_dispatch_magic_effect). */
DATA(0x800818e4, 0x28, ".data")
static SVECTOR player_magic_spawn_offsets[5] = {
    { 0, 0, 100, 0 }, { -1500, 0, 0, 0 }, { -3000, 0, -2000, 0 }, { 1500, 0, 0, 0 }, { 3000, 0, -2000, 0 }
};

/* The map cell outside the 0x28000 square map. */
DATA(0x8008190c, 0xa, ".data")
static MapCell collision_default_cell =
    { { { 0xff, 0x00, 0x00, 0x3f, 0x00 }, { 0xff, 0x00, 0x00, 0x3f, 0x00 } } };

#include "../../game/player/player_reload.c"
#include "../../game/player/player_stats.c"
#include "../../game/player/player_damage.c"
#include "../../game/player/player_init.c"
#include "../../game/player/player_equipment.c"
#include "../../game/player/player_attack.c"
#include "../../game/player/player_motion.c"
#include "../../game/player/player_actions.c"
#include "../../game/player/player_reaction.c"
#include "../../game/player/player_status.c"
#include "../../game/player/player_update.c"
