/*
 * GAME.EXE object game.map_object: the MapObject records,
 * map_object_play_spatial_sound (0x8004482c) to map_object_update_actions
 * (0x80047010), 23 functions, KF2's map_object.c and
 * map_object_action_update.c in order: the 396 records after the
 * MapObjectDef table in map_objects_slots, their set-up, per-kind state and
 * the map cell bytes some kinds keep in step with their state, the
 * collision search over the records, the facing test, the pools of spawned
 * records at the end of the table and the per-frame action update. One TU
 * (unlike KF2's two files): map_object_spawn_effect's and
 * map_object_update_actions' jump tables share one .rdata (the 4-byte pad
 * at 0x80012098 aligns the second table inside it). The SDATA claim sat
 * after map_object_initialize_from_placements; claims emit nothing, so it
 * lives here with the RODATA one.
 *
 * Fragments in link order (the cut is KF2's file boundary):
 *   game/map_object/map_object.c: map_object_play_spatial_sound ..
 *     map_object_compute_aim_vector (22)
 *   game/map_object/map_object_actions.c: map_object_update_actions (1)
 * Strays kept with a neighbour (too small to split):
 * player_camera_within_map_region, render_frames_with_color_overlay and
 * translate_player_effects_and_actors in map_object.c.
 * The door view-yaw statics and OBJ44_ADVANCE are used only in
 * map_object_actions.c and live there.
 */
#include <kf/lib/address.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <stdarg.h>
#include <psyq/sdk.h>
#include <game/core/data.h>
#include <game/sound/sound.h>
#include <game/cd/cd.h>
#include <game/core/memory.h>
#include <game/collision/collision.h>
#include <game/gfx/render.h>
#include <game/map/map_cell_pattern.h>
#include <game/map_object/map_object.h>
#include <kf/lib/null.h>
#include <RAND.H>
#include <game/math/math.h>
#include <game/cd/cd_stream.h>
#include <game/player/player.h>
#include <game/actor/actor.h>
#include <game/effect/effect.h>
#include <game/map/scene.h>

RODATA(0x80011c54, 0x87c)

SDATA(0x8009c2f4, 0x44)

#include "../../game/map_object/map_object.c"
#include "../../game/map_object/map_object_actions.c"
