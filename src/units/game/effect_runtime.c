/*
 * GAME.EXE object game.effect_runtime: Effect records, effect_play_spatial_sound
 * (0x800532d4) to effect_pool_sweep (0x8005bc50), 30 functions, KF2's
 * effect_runtime.c (the same functions in the same order, without
 * effect_spawn_radial_ring and with a second, half-step collision backtrack):
 * their sound, collision and hit tests, record allocation and
 * effect_construct_record, which makes a record of an id (with its set-up
 * helpers), steering and speed limits of the current record, spawning further
 * records from it, its step and collision test, effect_update_dispatch, the
 * per-frame update of the current record by its kind (Effect.kind), clearing the
 * records, loading the MagicRecord table and the per-frame update loop. The file
 * edges are KF2's; the .rdata (0x80012cb4..0x800130f0) agrees with one TU: its
 * three jump tables keep one 4 mod 8 alignment.
 * Fragments in link order (game/effect/): effect (sound, hit tests,
 * allocation), effect_spawn (effect_construct_record), effect_move (steering,
 * spawning, collision step), effect_update (effect_update_dispatch), effect_pool
 * (clear, load, the per-frame loop). Stray kept with a neighbour:
 * magic_load_records in effect_pool.c.
 * The small data below stays here, ahead of the code and in retail order:
 * effect_trail_next_slot and effect_sound_cooldown_time (both static, used by
 * effect_spawn.c) and effect_zero_direction (effect_move.c). No other static or
 * macro crosses a fragment.
 */
#include <kf/lib/address.h>
#include <kf/lib/null.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <psyq/sdk.h>
#include <psyq/libc.h>
#include <game/math/math.h>
#include <game/sound/sound.h>
#include <game/cd/cd.h>
#include <game/collision/collision.h>
#include <game/core/data.h>
#include <game/gfx/render.h>
#include <game/actor/actor.h>
#include <game/effect/effect.h>

RODATA(0x80012cb4, 0x43c)

/* Index of the effect_trails_table trail set the next id 5 or 16 record takes. */
DATA(0x8009c338, 0x4, ".sdata")
static s32 effect_trail_next_slot = 0;

/* Zero velocity for the records effect_spawn_zero_direction spawns. */
DATA(0x8009c33c, 0x8, ".sdata")
SVECTOR effect_zero_direction = {0, 0, 0, 0};

/* Frame before which id 112 does not refresh it (cdrom_ctl.frames). */
DATA(0x8009c3f0, 0x4, ".sbss")
static s32 effect_sound_cooldown_time;

#include "../../game/effect/effect.c"
#include "../../game/effect/effect_spawn.c"
#include "../../game/effect/effect_move.c"
#include "../../game/effect/effect_update.c"
#include "../../game/effect/effect_pool.c"
