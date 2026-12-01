/*
 * GAME.EXE object game.event_pose_interpolate: KF2's event_pose_interpolate.c
 * from scene_position_from_camera_offset (0x8005be28) to
 * event_world_state_restore_slot (0x8005f444), 26 functions: a point relative to
 * the player and MapObject position/angle interpolation, Actor script record
 * scanning, an Actor's talk script (event_target_stream_execute), a MapObject
 * spawn helper, the player's move to one of 14 start positions, the item use
 * dispatcher (event_scene_command_dispatch), the item counts, a timed screen
 * tint fade and the item pick-up shown in front of the viewer, clearing the
 * script flags and the event arena, the ending, and the event arena's 32 saved
 * pointers with an area's saved object states. One TU: the .rdata is
 * player_warp_to_destination's local table initializer, then the jump tables of
 * event_target_stream_execute, event_scene_command_dispatch,
 * event_world_state_save_slot and event_world_state_restore_slot (GCC 2.6 emits
 * a TU's initializers ahead of its jump tables, and the 4-byte pad at 0x80013294
 * aligns event_world_state_save_slot's table inside the same .rdata). KF2's file
 * also holds the memory card payload, which is a -G0 TU here
 * (src/game/save/card_payload.c).
 * Fragments in link order (game/event/): event_pose, event_stream (talk
 * scripts), event_scene (item use), event_interact (pick-up and world
 * interaction), event_state (event state, ending, saved area states). Strays
 * kept with a neighbour: actor_animation_seek_phase in event_pose.c;
 * event_spawn_effect_object and player_warp_to_destination in event_stream.c;
 * game_counter_is_nonzero/_decrement/_increment, color_overlay_transition and
 * func_8005da94 in event_scene.c; game_update_ending in event_state.c. No static
 * or macro crosses a fragment.
 */
#include <kf/lib/address.h>
#include <kf/lib/null.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <psyq/sdk.h>
#include <game/math/math.h>
#include <game/core/data.h>
#include <game/core/misc.h>
#include <game/gfx/render.h>
#include <game/core/funcs.h>
#include <game/cd/cd.h>
#include <game/actor/actor.h>
#include <game/player/player.h>
#include <game/menu/menu.h>
#include <game/map_object/map_object.h>
#include <game/map/scene.h>
#include <game/cd/cd_stream.h>
#include <game/sound/sound.h>
#include <game/core/memory.h>
#include <psyq/libc.h>
#include <stdarg.h>

RODATA(0x800130f0, 0x590)

#include "../../game/event/event_pose.c"
#include "../../game/event/event_stream.c"
#include "../../game/event/event_scene.c"
#include "../../game/event/event_interact.c"
#include "../../game/event/event_state.c"
