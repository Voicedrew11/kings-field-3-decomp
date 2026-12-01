/*
 * GAME.EXE object game.actor_runtime: Actor records, actor_pool_find_free
 * (0x8004b524) to actor_load_records (0x800530f8), 56 functions, KF2's
 * actor_runtime.c (the same functions in the same order, plus two uncalled angle
 * helpers): allocation, placement on the map from the record's cell and offsets,
 * set-up from its ActorGroup record, target record scoring and selection, wake
 * and sleep, magic hits, the searches over all 200 records, animation time,
 * movement and steering, attacks and sound, the per-frame script interpreter,
 * the per-frame update and the records made from an area's placement records.
 * One TU: actor_score_target_candidate's and actor_dispatch_group_effect's jump
 * tables share one .rdata (the 4-byte pad at 0x800126e4 aligns the second table
 * inside it).
 * Fragments in link order (game/actor/): actor (pool, set-up, targets,
 * animation ids, lifecycle), actor_combat (magic, damage, cone and overlap
 * queries), actor_motion, actor_behavior (the script interpreter), actor_update
 * (the per-frame update). No strays; the only file-scope macro, AIM, is defined
 * and used in actor_behavior.c, and no static crosses a fragment.
 */
#include <kf/lib/address.h>
#include <kf/lib/null.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <psyq/sdk.h>
#include <psyq/libc.h>
#include <game/math/math.h>
#include <game/core/data.h>
#include <game/gfx/render.h>
#include <game/actor/actor.h>
#include <game/sound/sound.h>
#include <game/map_object/map_object.h>
#include <game/effect/effect.h>

RODATA(0x800124d0, 0x7e4)

#include "../../game/actor/actor.c"
#include "../../game/actor/actor_combat.c"
#include "../../game/actor/actor_motion.c"
#include "../../game/actor/actor_behavior.c"
#include "../../game/actor/actor_update.c"
