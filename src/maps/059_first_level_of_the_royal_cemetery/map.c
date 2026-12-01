/*
 * FDAT_059.BIN (WIP module): the handler table, then its code.
 * Part of FDAT_059.BIN object fdat_059.main (src/units/fdat_059/main.c).
 */
#include <kf/lib/address.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <psyq/sdk.h>
#include <game/core/data.h>
#include <game/gfx/render.h>
#include <maps/fdat.h>

void area_handler_noop(void);
void area_update_noop(void);
void area_use_item_noop(VECTOR *pos, SVECTOR *angle, s32 item);
void area_adjust_actor_magic_damage_noop(Actor *obj, s32 *damage, s32 component0, s32 component1,
                                         s32 component2, s32 component3, s32 component4, s32 component5,
                                         s32 component6, s32 component7);
void area_on_actor_removed_show_object(Actor *obj);
void area_region_trigger_noop(MapObject *obj);
void area_init_map_object_noop(MapObject *obj, MapObjectDef *def);
void area_update_map_object_noop(void);
void area_actor_target_check_noop(void);
void area_update_actor_target_noop(void);
void area_on_item_added_noop(void);
void area_talk_event_noop(Actor *obj, s32 event);
void area_on_load_restore_actor_and_object(void);

const FdatHeader fdat_header = {
    0x18,
    {
        /*  0 */ area_interact_item_containers,
        /*  1 */ area_update_noop,
        /*  2 */ area_use_item_noop,
        /*  3 */ area_region_trigger_noop,
        /*  4 */ area_talk_event_noop,
        /*  5 */ area_on_load_restore_actor_and_object,
        /*  6 */ area_on_item_added_noop,
        /*  7 */ (FdatMovieHandler)area_handler_noop,
        /*  8 */ area_init_map_object_noop,
        /*  9 */ area_update_map_object_noop,
        /* 10 */ (FdatMovieHandler)area_handler_noop,
        /* 11 */ area_handler_noop,
        /* 12 */ area_handler_noop,
        /* 13 */ area_handler_noop,
        /* 14 */ area_handler_noop,
        /* 15 */ area_handler_noop,
        /* 16 */ (FdatActorTargetCheckHandler)area_actor_target_check_noop,
        /* 17 */ area_update_actor_target_noop,
        /* 18 */ area_adjust_actor_magic_damage_noop,
        /* 19 */ area_on_actor_removed_show_object,
        /* 20 */ area_handler_noop,
        /* 21 */ area_handler_noop,
        /* 22 */ area_handler_noop,
        /* 23 */ area_handler_noop,
        /* 24 */ area_handler_noop,
        /* 25 */ area_handler_noop,
        /* 26 */ area_handler_noop,
        /* 27 */ area_handler_noop,
        /* 28 */ area_handler_noop,
        /* 29 */ area_handler_noop,
        /* 30 */ area_handler_noop,
        /* 31 */ area_handler_noop,
    },
    0x38,
};

ADDRESS(0x801e8390, 0x8)
void area_handler_noop(void)
{
}

#include "../common/area_interact_item_containers.c"

ADDRESS(0x801e85a0, 0x8)
void area_update_noop(void)
{
}

ADDRESS(0x801e85a8, 0x8)
void area_use_item_noop(VECTOR *pos, SVECTOR *angle, s32 item)
{
}

ADDRESS(0x801e85b0, 0x8)
void area_adjust_actor_magic_damage_noop(Actor *obj, s32 *damage, s32 component0, s32 component1,
                                         s32 component2, s32 component3, s32 component4, s32 component5,
                                         s32 component6, s32 component7)
{
}

/* Slot 19: object record 20 opens the way (sets the flag and object 85). */
ADDRESS(0x801e85b8, 0x60)
void area_on_actor_removed_show_object(Actor *obj)
{
    if (obj - actor_status.objects == 20) {
        cur_evt_state.unk32[0x27] = 1;
        map_objects_slots.objects[85].arg.b.unk3f = 0xff;
        map_objects_slots.objects[85].layer_mask = 2;
    }
}

ADDRESS(0x801e8618, 0x8)
void area_region_trigger_noop(MapObject *obj)
{
}

ADDRESS(0x801e8620, 0x8)
void area_init_map_object_noop(MapObject *obj, MapObjectDef *def)
{
}

ADDRESS(0x801e8628, 0x8)
void area_update_map_object_noop(void)
{
}

ADDRESS(0x801e8630, 0x8)
void area_actor_target_check_noop(void)
{
}

ADDRESS(0x801e8638, 0x8)
void area_update_actor_target_noop(void)
{
}

ADDRESS(0x801e8640, 0x8)
void area_on_item_added_noop(void)
{
}

ADDRESS(0x801e8648, 0x8)
void area_talk_event_noop(Actor *obj, s32 event)
{
}

/* Slot 5, called after the module loads. */
ADDRESS(0x801e8650, 0x74)
void area_on_load_restore_actor_and_object(void)
{
    if (cur_evt_state.unk32[0x2b] != 0) {
        actor_status.objects[17].slot_state = 8;
    } else {
        actor_status.objects[17].slot_state = 1;
    }
    if (cur_evt_state.unk32[0x27] != 0) {
        map_objects_slots.objects[85].arg.b.unk3f = 0xff;
        map_objects_slots.objects[85].layer_mask = 2;
    } else {
        map_objects_slots.objects[85].arg.b.unk3f = 0;
        map_objects_slots.objects[85].layer_mask = 0;
    }
    cur_evt_state.unk84[5] = 0x13;
}
