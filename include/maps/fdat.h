#ifndef FDAT_FDAT_H
#define FDAT_FDAT_H

/*
 * The FDAT.T area modules: GAME.EXE loads one code entry whole at
 * 0x801e8308 and calls through the handler table at its +4
 * (asset_status.handlers). A module calls GAME.EXE's functions and reads its
 * data in place, so it spells them with their GAME.EXE identities.
 *
 * A body that several modules repeat is one fragment under src/maps/common/,
 * included at its place in each module's map.c and named after its
 * function. That function carries one shared identity name in every module,
 * and the module units bind their claims by name.
 */

/* Marks the declarations whose FDAT view differs from GAME.EXE's (game/actor/actor.h). */
#define FDAT_MODULE
#include <kf/lib/null.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <psyq/sdk.h>
#include <game/core/data.h>
#include <game/core/funcs.h>
#include <game/math/math.h>
#include <game/sound/sound.h>
#include <game/cd/cd_stream.h>
#include <game/cd/cd.h>
#include <game/gfx/render.h>
#include <game/player/player.h>
#include <game/actor/actor.h>
#include <game/core/misc.h>
#include <game/menu/menu.h>
#include <game/map/map_cell_pattern.h>
#include <game/map_object/map_object.h>

/* The table at the module's first byte (WIP layout). */
typedef struct FdatHeader {
    s32 id;                 /* +0x00: 5, 6, ... 0x20, one per module */
    FdatHandlers handlers;  /* +0x04: asset_status.handlers points here (game/core/data.h) */
    s32 unk84;              /* +0x84: id + 0x20 in every module */
} FdatHeader;

/* GAME.EXE .sdata word ($gp+0x8, owner unit unknown): FDAT_002's light-flicker step. */
extern s32 light_flicker_step;

/*
 * GAME.EXE function the modules call (game.event_pose_interpolate; no GAME header
 * prototype yet). Varargs: with obj NULL it takes the object index from the
 * second argument. event_target_stream_execute comes from game/core/misc.h.
 */
void event_map_object_interact(MapObject *obj, ...);

/* src/maps/common/light_blend_records.c (4 modules) */
void light_blend_records(LightSourceRecord *from, LightSourceRecord *to, LightSourceRecord *out, s32 t);
/* src/maps/common/area_interact_item_containers.c (slot 0 in 17 modules) */
void area_interact_item_containers(VECTOR *pos, SVECTOR *angle);
/* src/maps/common/area_use_item_notify_no_target.c (slot 2 in 2 modules) */
void area_use_item_notify_no_target(VECTOR *pos, SVECTOR *angle, s32 item);
/* src/maps/common/area_disable_actor_range.c (2 modules) */
void area_disable_actor_range(s32 index, s32 count);
/* src/maps/common/area_actor_target_check_approach_range.c (slot 16 in 2 modules) */
s32 area_actor_target_check_approach_range(u8 *script, s32 dist);
/* src/maps/common/area_update_actor_target_fade_approach.c (slot 17 in 2 modules) */
void area_update_actor_target_fade_approach(void);

#endif
