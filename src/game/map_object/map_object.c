/*
 * Part of GAME.EXE object game.map_object (src/units/game/map_object.c).
 * The MapObject records: pool, set-up from the placement table, map cell
 * markers, collision and interaction searches, the spawned effect and gold
 * pools, switch events, the view aim; with three player and scene helpers.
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

/* Plays sound effect se at the record. */
ADDRESS(0x8004482c, 0x30)
void map_object_play_spatial_sound(MapObject *obj, s32 se)
{
    audio_play_spatial_default_range(se, &obj->pos, 0x78, 0);
}

/* Frees every record. */
ADDRESS(0x8004485c, 0x5c)
void map_object_pool_reset(void)
{
    MapObject *obj;
    u16 i;

    obj = map_objects_slots.objects;
    i = 396;
    while (i--) {
        obj->action = obj->object_id = 0xff;
        obj->arg.w.animation_cache = obj->arg.w.unk38 = obj->arg.w.unk3c = 0;
        obj++;
    }
    map_objects_slots.scatter_pool_sequence = map_objects_slots.definition_drop_sequence =
        map_objects_slots.placement_drop_sequence = 0;
}

/* Resets a record's state, angle and scale. */
ADDRESS(0x800448b8, 0x48)
void map_object_reset(MapObject *obj)
{
    obj->animation_id = 0x80;
    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
    obj->animation_phase = 0;
    obj->render_mode = 0;
    obj->layer_mask = 0;
    obj->angle.vy = obj->angle.vx = obj->angle.vz = 0;
    obj->action = 0xff;
    obj->render_depth_offset = 0;
    obj->lighting_override_index = 0xff;
    obj->lighting_blend = 0;
}

/*
 * Sets the state of record id by the type of its MapObjectDef: mode 0 stops
 * it, 1 sets layer_mask to the byte argument, 2 marks it, 3 sets render_depth_offset to the
 * halfword argument.
 */
ADDRESS(0x80044900, 0x240)
void map_object_set_property(s32 id, s32 mode, ...)
{
    va_list args;
    MapObject *obj;
    MapObjectDef *def;

    va_start(args, mode);
    if (id == 0xffff) {
        return;
    }
    obj = &map_objects_slots.objects[id];
    def = &map_objects_slots.defs[obj->object_id];
    switch (mode) {
    case 0:
        switch (def->action) {
        case 0xd:
        case 0x53:
            obj->layer_mask = 0;
            /* fall through */
        case 0x14:
            obj->arg.b.unk3d[1] = 0;
            break;
        case 9:
        case 0x15:
            obj->layer_mask = 0;
            obj->arg.b.unk3c = 0;
            break;
        case 0x40:
            obj->layer_mask = 0;
            obj->arg.b.unk38 = 0;
            if (obj->object_id != 0x95) {
                if (obj->arg.b.unk3a.bytes[0] != 0xff) {
                    obj->angle.vx = obj->arg.b.unk3a.bytes[0] << 6;
                }
                if (obj->arg.b.unk3a.bytes[1] != 0xff) {
                    obj->angle.vy = obj->arg.b.unk3a.bytes[1] << 6;
                }
                if (obj->arg.b.unk3c != 0xff) {
                    obj->angle.vz = obj->arg.b.unk3c << 6;
                }
                if (obj->arg.b.unk39 == 0) {
                    obj->action = 0x10;
                    obj->arg.w.unk40 = obj->pos.vy;
                }
            }
            break;
        default:
            obj->layer_mask = 0;
            obj->arg.b.unk38 = 0;
            break;
        }
        break;
    case 1:
        switch (def->action) {
        case 0x14:
        case 0x15:
            break;
        default:
            obj->layer_mask = va_arg(args, u8);
            break;
        }
        break;
    case 2:
        switch (def->action) {
        case 0xd:
        case 0x14:
        case 0x53:
            obj->arg.b.unk3d[1] = 0xff;
            break;
        case 9:
        case 0x15:
            obj->arg.b.unk3c = 0xff;
            break;
        default:
            obj->arg.b.unk38 = 0xff;
            break;
        }
        break;
    case 3:
        obj->render_depth_offset = va_arg(args, u16);
        break;
    }
    va_end(args);
}

/*
 * Writes the record's map cell byte for its area layer: value with no scale
 * when mode is 0 and PlayerState.map_marker_visual_effect_timer is clear, else 0xfc with full scale.
 */
ADDRESS(0x80044b40, 0xf4)
void map_object_set_cell_marker(MapObject *obj, s32 mode, u8 value)
{
    MapCell *cell;
    MapLayer *layer;

    if (mode == 0 && cur_avatar_status.map_marker_visual_effect_timer == 0) {
        {
            MapCell *row = map_world.cells[obj->pos.vz >> 11];

            cell = &row[obj->pos.vx >> 11];
        }
        layer = cell->layer;
        if (obj->layer_mask != 1) {
            layer++;
        }
        layer->object_index = value;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
    } else {
        {
            MapCell *row = map_world.cells[obj->pos.vz >> 11];

            cell = &row[obj->pos.vx >> 11];
        }
        layer = cell->layer;
        if (obj->layer_mask != 1) {
            layer++;
        }
        layer->object_index = 0xfc;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
    }
}

/* Brings the map cell bytes of kinds 7, 0x51 and 0x52 in line with mode. */
ADDRESS(0x80044c34, 0x168)
void map_object_refresh_cell_markers(s32 mode)
{
    MapObject *obj;
    MapObjectDef *def;
    s32 i;

    obj = map_objects_slots.objects;
    for (i = 396; i != 0; i--) {
        switch (obj->action) {
        case 0x51:
            if (obj->arg.b.unk3a.bytes[1] != 0xff) {
                def = &map_objects_slots.defs[obj->object_id];
                map_object_set_cell_marker(obj, mode, def->arg.b.unk17);
            }
            break;
        case 0x52:
            if (obj->arg.b.unk3d[0] != 0xff) {
                def = &map_objects_slots.defs[obj->object_id];
                map_object_set_cell_marker(obj, mode, def->arg.b.unk17);
            }
            break;
        case 7:
            if (obj->arg.b.unk38 != 0xfe) {
                map_object_set_property(obj->arg.h.unk3a, mode, obj->layer_mask);
                def = &map_objects_slots.defs[obj->object_id];
                if (def->arg.b.unkc != 0xff) {
                    map_object_set_cell_marker(obj, mode, def->arg.b.unkc);
                }
            }
            break;
        }
        obj++;
    }
}

/*
 * Sets up the area's 350 MapObject records from its placement table: def,
 * position on the map cell, radius on the cell grid, then per MapObjectDef
 * type the kind and its state (map patches, timers, cell bytes); types
 * without a case go to FDAT handler 8.
 */
ADDRESS(0x80044d9c, 0xd2c)
void map_object_initialize_from_placements(MapObjectPlacement *place)
{
    MapObject *obj;
    MapObjectDef *def;
    u32 radius;
    s32 i;
    u32 frames;
    s32 extent;

    frames = cdrom_ctl.frames;
    obj = map_objects_slots.objects;
    for (i = 349; i != -1; place++, obj++, i--) {
        if (place->object_id == 0xffff) {
            obj->object_id = 0xff;
        } else {
            obj->object_id = place->object_id;
        }
        obj->action = 0xff;
        if (obj->object_id == 0xff) {
            continue;
        }
        def = &map_objects_slots.defs[obj->object_id];
        obj->action_state = 0;
        obj->animation_id = 0x80;
        obj->animation_phase = 0;
        obj->render_mode = 0;
        obj->angle.vz = 0;
        obj->angle.vx = 0;
        obj->angle.vy = -place->rotation_y & 0xfff;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
        obj->layer_mask = place->layer_mask;
        obj->flags = def->flags;
        obj->render_depth_offset = def->initial_render_depth_offset;
        obj->lighting_override_index = 0xff;
        obj->lighting_blend = 0;
        if (obj->flags & 0x20) {
            obj->render_mode |= 0x80;
        }
        if (obj->flags & 0x10) {
            extent = def->collision_height;
            obj->collision_height = (extent * place->arg_bytes[0]) >> 7;
            obj->scale.vx = obj->scale.vy = obj->scale.vz = place->arg_bytes[0] << 5;
        } else {
            obj->collision_height = def->collision_height;
        }
        obj->pos.vx = (place->cell_x << 11) + place->local_x;
        obj->pos.vz = (place->cell_z << 11) + place->local_z;
        {
            MapCell *row = map_world.cells[place->cell_z];
            MapLayer *layer = row[place->cell_x].layer;

            if (obj->layer_mask != 1) {
                layer++;
            }
            obj->pos.vy = place->height - (layer->elevation << 7);
        }
        resource_copy_words((u32 *)&obj->arg.b.unk38, (u32 *)place->arg_bytes, 2);
        repeat_store_word((u32 *)&obj->arg.w.unk40, 0xff, 1);
        radius = def->collision_radius;
        if (radius != 0) {
            if (obj->flags & 0x10) {
                map_cell_add_layer_occupancy(obj->pos.vx, obj->pos.vz, radius * obj->arg.b.unk38 >> 7, 1);
            } else {
                map_cell_add_layer_occupancy(obj->pos.vx, obj->pos.vz, radius, 1);
            }
        } else if (obj->flags & 4) {
            extent = def->arg.h.unke;
            radius = def->arg.h.unk10;
            if (radius < extent) {
                radius = extent;
            }
            map_cell_add_layer_occupancy(obj->pos.vx, obj->pos.vz, radius, 1);
        }
        switch (def->action) {
        case 1:
            map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1] + 1, obj->arg.b.unk3c,
                                         obj->arg.b.unk39, obj->arg.b.unk3a.bytes[0], def->arg.b.unkd,
                                         def->arg.b.unke, obj->angle.vy, 45);
            obj->action = 1;
            obj->action_state = 2;
            obj->arg.h.unk40 = 999;
            obj->arg.h.base_yaw = obj->angle.vy;
            map_cell_add_layer_occupancy(obj->pos.vx, obj->pos.vz, 1500, 1);
            break;
        case 27:
            map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1] + 3, obj->arg.b.unk3c,
                                         obj->arg.b.unk39, obj->arg.b.unk3a.bytes[0], 3, 2, obj->angle.vy,
                                         45);
            obj->action = 0x1b;
            obj->action_state = 2;
            obj->arg.h.unk40 = 999;
            obj->arg.h.base_yaw = obj->angle.vy;
            map_cell_add_layer_occupancy(obj->pos.vx, obj->pos.vz, 3000, 1);
            break;
        case 0:
            map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1] + 3, obj->arg.b.unk3c,
                                         obj->arg.b.unk39, obj->arg.b.unk3a.bytes[0], 3, 2, obj->angle.vy,
                                         45);
            obj->action = 0;
            obj->action_state = 2;
            obj->arg.h.unk40 = 999;
            obj->arg.h.base_yaw = obj->angle.vy;
            map_cell_add_layer_occupancy(obj->pos.vx, obj->pos.vz, 3000, 1);
            break;
        case 3:
            obj->action = 3;
            obj->animation_id = 0;
            map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                           map_object_door_shape_pattern, 0, 0xff);
            map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                           map_object_door3_object_pattern, 0, 0xff);
            obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
            break;
        case 4:
            obj->action = 4;
            obj->animation_id = 0;
            map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                           map_object_door_shape_pattern, 0, 0xff);
            map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                           map_object_door4_object_pattern, 0, 0xff);
            obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
            break;
        case 5:
            obj->action = 5;
            obj->animation_id = 0;
            map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                           map_object_door5_shape_pattern, 0, 0xff);
            map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                           map_object_door5_object_pattern, 0, 0xff);
            obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
            break;
        case 2:
            obj->action = 2;
            obj->animation_id = 0;
            map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1] + def->arg.b.unkd * 2,
                                         obj->arg.b.unk3c, obj->arg.b.unk39, obj->arg.b.unk3a.bytes[0],
                                         def->arg.b.unkd, def->arg.b.unke, obj->angle.vy, 45);
            map_cell_add_layer_occupancy(obj->pos.vx, obj->pos.vz, 4400, 1);
            break;
        case 23:
            obj->action = 0x17;
            break;
        case 6:
            obj->action = 6;
            break;
        case 7:
            obj->action = 7;
            obj->animation_id = 0;
            if (def->arg.b.unkc != 0xff) {
                map_object_set_cell_marker(obj, 0, def->arg.b.unkc);
            }
            break;
        case 8:
            obj->action = 8;
            break;
        case 9:
            obj->action = 9;
            obj->arg.b.unk40 = obj->layer_mask;
            break;
        case 21:
            obj->action = 9;
            obj->arg.b.unk40 = obj->layer_mask;
            obj->layer_mask = 0;
            break;
        case 83:
            obj->action = 0x53;
            obj->animation_id = 0;
            obj->action_state = 9;
            break;
        case 84:
            obj->animation_id = 0;
            obj->arg.b.unk40 = obj->layer_mask;
            obj->layer_mask = 2;
            obj->action = 0x54;
            map_cell_apply_rotated_pattern(obj->arg.b.unk40, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                           map_object_cell_patterns[def->arg.b.unke * 2
                                           + (obj->arg.b.unk3d[1] & 1)], 0,
                                           0);
            obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
            break;
        case 95:
            obj->layer_mask = 0;
            obj->action = 0x5f;
            obj->action_state = 1;
            break;
        case 81:
            obj->animation_id = 0;
            obj->action = 0x51;
            obj->arg.b.unk40 = 0;
            if (obj->arg.b.unk3a.bytes[1] != 0xff) {
                map_object_set_cell_marker(obj, 0, def->arg.b.unk17);
            }
            break;
        case 87:
            obj->animation_id = 0;
            obj->layer_mask = 2;
            obj->action = 0x57;
            map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1] + obj->arg.b.unk3d[0],
                                         obj->arg.b.unk3c, obj->arg.b.unk39, obj->arg.b.unk3a.bytes[0],
                                         obj->arg.b.unk3d[0], obj->arg.b.unk3d[1], obj->angle.vy, 45);
            obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
            break;
        case 90:
            obj->animation_id = 0;
            obj->layer_mask = 2;
            obj->action = 0x5a;
            map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1] + obj->arg.b.unk3d[0],
                                         obj->arg.b.unk3c, obj->arg.b.unk39, obj->arg.b.unk3a.bytes[0],
                                         obj->arg.b.unk3d[0], obj->arg.b.unk3d[1], obj->angle.vy, 45);
            break;
        case 82:
            obj->animation_id = 0;
            obj->action = 0x52;
            obj->arg.b.unk40 = 0;
            if (obj->arg.b.unk3d[0] != 0xff) {
                map_object_set_cell_marker(obj, 0, def->arg.b.unk17);
            }
            break;
        case 85:
            obj->animation_id = 0;
            obj->action = 0x55;
            obj->arg.b.unk40 = 0;
            if (obj->arg.b.unk3a.bytes[1] == obj->arg.b.unk3d[0]) {
                if (obj->arg.b.unk3c < obj->arg.b.unk3d[1]) {
                    obj->arg.b.unk41[1] = 0;
                } else {
                    u8 t;

                    obj->arg.b.unk41[1] = 1;
                    t = obj->arg.b.unk3c;
                    obj->arg.b.unk3c = obj->arg.b.unk3d[1];
                    obj->arg.b.unk3d[1] = t;
                }
            } else if (obj->arg.b.unk3c == obj->arg.b.unk3d[1]) {
                if (obj->arg.b.unk3a.bytes[1] < obj->arg.b.unk3d[0]) {
                    obj->arg.b.unk41[1] = 2;
                } else {
                    u8 t;

                    obj->arg.b.unk41[1] = 3;
                    t = obj->arg.b.unk3a.bytes[1];
                    obj->arg.b.unk3a.bytes[1] = obj->arg.b.unk3d[0];
                    obj->arg.b.unk3d[0] = t;
                }
            }
            obj->arg.b.unk41[2] = 1;
            break;
        case 86:
            obj->action = 0x56;
            obj->action_state = 0;
            break;
        case 231:
            obj->layer_mask = 0;
            obj->action = 0xe7;
            obj->arg.b.unk40 = 0;
            break;
        case 235:
            obj->action = 0xeb;
            obj->arg.b.unk40 = 1;
            break;
        case 234:
            obj->layer_mask = 0;
            obj->action = 0xea;
            obj->arg.b.unk40 = 0;
            break;
        case 232:
            obj->animation_id = 0x80;
            obj->action = 0xe8;
            obj->animation_phase = 0;
            obj->arg.b.unk40 = 0xff;
            break;
        case 224:
            obj->layer_mask = 0;
            obj->action = 0xe0;
            obj->pos.vx -= place->local_x;
            obj->pos.vz -= place->local_z;
            obj->pos.vy -= place->height;
            if (place->local_x == 0xff) {
                obj->arg.b.unk40 = obj->arg.b.unk41[0] = obj->arg.b.unk41[1] = 0x7f;
            } else {
                obj->arg.b.unk40 = (u8)place->local_x - place->cell_x;
                obj->arg.b.unk41[0] = (u8)place->local_z - place->cell_z;
                obj->arg.b.unk41[1] = (u8)place->height - (-obj->pos.vy >> 7);
            }
            break;
        case 225:
            obj->layer_mask = 0;
            obj->action = 0xe1;
            obj->arg.b.unk40 = 0;
            break;
        case 227:
            obj->layer_mask = 0;
            obj->action = 0xe3;
            if (player_camera_within_map_region(obj->pos.vx >> 11, obj->pos.vz >> 11, obj->arg.b.unk38,
                                                obj->arg.b.unk39, 0x8000) != 0) {
                scene_display_sys.view_range = obj->arg.b.unk3a.bytes[0];
                scene_display_sys.unk15996 = obj->arg.b.unk3a.bytes[1];
            }
            break;
        case 228:
            obj->layer_mask = 0;
            obj->action = 0xe4;
            break;
        case 229:
            obj->action = 0xe5;
            break;
        case 230:
            obj->layer_mask = 0;
            obj->action = 0xe6;
            obj->arg.b.unk40 = 0;
            break;
        case 31:
            obj->layer_mask = 0;
            obj->action = 0x1f;
            obj->arg.w.unk40 = frames + (u16)obj->arg.h.unk3e * 6;
            break;
        case 240:
            obj->action = 0xf0;
            break;
        case 242:
            obj->action = 0xf2;
            break;
        case 233:
            obj->action = 0xe9;
            break;
        case 13:
            if (obj->arg.b.unk3a.bytes[0] != 0xff) {
                obj->angle.vx = obj->arg.b.unk3a.bytes[0] << 6;
            }
            if (obj->arg.b.unk3a.bytes[1] != 0xff) {
                obj->angle.vy = obj->arg.b.unk3a.bytes[1] << 6;
            }
            if (obj->arg.b.unk3c != 0xff) {
                obj->angle.vz = obj->arg.b.unk3c << 6;
            }
            break;
        case 226:
            obj->arg.b.unk40 = obj->layer_mask;
        case 11:
        case 20:
        clear_area:
            obj->layer_mask = 0;
            break;
        case 88:
            obj->animation_id = 0;
            obj->action = 0x58;
            obj->action_state = 1;
            break;
        case 89:
            obj->action = 0x59;
            obj->lighting_override_index = 0x32;
            obj->lighting_blend = 0x1000;
            obj->render_mode = (obj->render_mode & 0xf8) | 5;
            obj->pos.vy += 256;
            {
                MapCell *row = map_world.cells[obj->pos.vz >> 11];
                MapLayer *layer = row[obj->pos.vx >> 11].layer;

                if (obj->layer_mask != 1) {
                    layer++;
                }
                layer->collision_shape_id = 0x75;
            }
            obj->arg.b.unk41[1] = obj->layer_mask;
            goto clear_area;
        case 15:
            obj->action = 0xf;
            break;
        case 17:
            obj->action = 0x11;
            break;
        case 24:
            obj->action = 0x18;
            break;
        case 26:
            obj->action = 0x1a;
            break;
        case 25:
            obj->action = 0x19;
            break;
        case 49:
            obj->action = 0x31;
            break;
        case 50:
            obj->action = 0x32;
            obj->animation_id = 0;
            obj->action_state = 0;
            break;
        case 64:
            if (def->kind != 0x20) {
                if (obj->arg.b.unk3a.bytes[0] != 0xff) {
                    obj->angle.vx = obj->arg.b.unk3a.bytes[0] << 6;
                }
                if (obj->arg.b.unk3a.bytes[1] != 0xff) {
                    obj->angle.vy = obj->arg.b.unk3a.bytes[1] << 6;
                }
                if (obj->arg.b.unk3c != 0xff) {
                    obj->angle.vz = obj->arg.b.unk3c << 6;
                }
                if (obj->arg.b.unk39 == 0) {
                    obj->action = 0x10;
                    obj->arg.w.unk40 = obj->pos.vy;
                }
            }
            break;
        case 19:
            obj->action = 0x13;
            break;
        case 48:
            obj->action = 0x30;
            obj->render_mode = (obj->render_mode & 0xf8) | 5;
            obj->pos.vy -= obj->arg.b.unk3c << 8;
            break;
        case 22:
            obj->action = 0x16;
            obj->arg.w.unk40 = frames + 30;
            break;
        case 18:
            obj->action = 0x12;
            obj->arg.w.unk40 = frames + 30;
            break;
        default:
            asset_status.handlers->init_map_object(obj, def);
            break;
        case 33:
        case 255:
            break;
        }
    }
}

/* Index of the first record a shape at (x, y, z) hits, -1 for none. */
ADDRESS(0x80045ac8, 0x1b4)
s32 map_object_find_collision_at_point(s32 x, s32 y, s32 z, s32 radius, s32 shape)
{
    MapObject *obj;
    MapObjectDef *def;
    s32 i;
    s32 r;

    obj = map_objects_slots.objects;
    for (i = 0; i < 396; i++, obj++) {
        if (obj->object_id == 0xff) {
            continue;
        }
        if (obj->layer_mask == 0) {
            continue;
        }
        if (obj == map_objects_slots.current) {
            continue;
        }
        def = &map_objects_slots.defs[obj->object_id];
        if (def->flags & 0x10) {
            r = def->collision_radius * obj->arg.b.unk38 >> 7;
        } else {
            r = def->collision_radius;
        }
        if (r != 0) {
            if (vector_distance_to_point(&obj->pos, x, y, z, r + radius, obj->collision_height,
                                         shape) != -1) {
                return i;
            }
        } else if (obj->flags & 4) {
            if (vector_distance_to_point_in_rotated_box(&obj->angle, &obj->pos, x, y, z,
                                                        def->arg.h.unke + radius, def->arg.h.unk10 + radius,
                                                        obj->collision_height, shape) != -1) {
                return i;
            }
        }
    }
    return -1;
}

/*
 * Index of the first record from start that the point at pos (radius
 * widened by height) touches and that faces it within range of angle, -1 for
 * none. Types 0x1b, 0 and 1 are tested 0x700, -0x700 and -0x400 along their
 * yaw.
 */
ADDRESS(0x80045c7c, 0x398)
s32 map_object_find_interaction_target(s32 start, VECTOR *pos, s32 height, s32 reach_up, int angle_in,
                                       int range_in)
{
    s16 angle = angle_in;
    s16 range = range_in;
    SVECTOR offset;
    VECTOR at;
    MATRIX m;
    MapObject *obj;
    MapObjectDef *def;
    s16 i;

    obj = &map_objects_slots.objects[start];
    for (i = start; i < 396; i++, obj++) {
        if (obj->object_id == 0xff) {
            continue;
        }
        def = &map_objects_slots.defs[obj->object_id];
        if (def->action == 0x1b) {
            offset.vx = 0x700;
            offset.vy = 0;
            offset.vz = 0;
            matrix_set_rotation_y(obj->angle.vy, &m);
            ApplyMatrix(&m, &offset, &at);
            at.vx += pos->vx;
            at.vz += pos->vz;
            if (vector_distance_to_point(&obj->pos, at.vx, pos->vy, at.vz, def->interaction_radius + height,
                                         obj->collision_height, reach_up) == -1) {
                continue;
            }
            if (angle_within_tolerance(angle, vector_xz_to_angle(obj->pos.vx - at.vx, obj->pos.vz - at.vz),
                                       range)) {
                return i;
            }
        } else if (def->action == 0) {
            offset.vx = -0x700;
            offset.vy = 0;
            offset.vz = 0;
            matrix_set_rotation_y(obj->angle.vy, &m);
            ApplyMatrix(&m, &offset, &at);
            at.vx += pos->vx;
            at.vz += pos->vz;
            if (vector_distance_to_point(&obj->pos, at.vx, pos->vy, at.vz, def->interaction_radius + height,
                                         obj->collision_height, reach_up) == -1) {
                continue;
            }
            if (angle_within_tolerance(angle, vector_xz_to_angle(obj->pos.vx - at.vx, obj->pos.vz - at.vz),
                                       range)) {
                return i;
            }
        } else if (def->action == 1) {
            offset.vx = -0x400;
            offset.vy = 0;
            offset.vz = 0;
            matrix_set_rotation_y(obj->angle.vy, &m);
            ApplyMatrix(&m, &offset, &at);
            at.vx += pos->vx;
            at.vz += pos->vz;
            if (vector_distance_to_point(&obj->pos, at.vx, pos->vy, at.vz, def->interaction_radius + height,
                                         obj->collision_height, reach_up) == -1) {
                continue;
            }
            if (angle_within_tolerance(angle, vector_xz_to_angle(obj->pos.vx - at.vx, obj->pos.vz - at.vz),
                                       range)) {
                return i;
            }
        } else {
            if (vector_distance_to_point(&obj->pos, pos->vx, pos->vy, pos->vz,
                                         def->interaction_radius + height, def->collision_height,
                                         reach_up) == -1) {
                continue;
            }
            if (obj->object_id == 0x95
                || angle_within_tolerance(angle, vector_xz_to_angle(obj->pos.vx - pos->vx,
                                                                    obj->pos.vz - pos->vz),
                                          range)) {
                return i;
            }
        }
    }
    return -1;
}

/* Gives a record without a kind the kind `kind`. */
ADDRESS(0x80046014, 0x20)
void map_object_start_action_if_idle(MapObject *obj, u8 kind)
{
    if (obj->action == 0xff) {
        obj->action = kind;
        obj->action_state = 0;
    }
}

/*
 * A free record among the count from first, else (stamp not -1) the one
 * whose arg.h.unk3c stamp is oldest, else NULL.
 */
ADDRESS(0x80046034, 0x88)
MapObject *map_object_effect_pool_acquire(s32 first, s32 count, s32 stamp)
{
    MapObject *obj;
    MapObject *oldest;
    s32 best;
    s32 age;

    obj = &map_objects_slots.objects[first];
    oldest = NULL;
    best = 0;
    do {
        if (obj->object_id == 0xff) {
            return obj;
        }
        if (stamp != -1) {
            age = stamp - obj->arg.h.unk3c;
            if (age < 0) {
                age += 0x10000;
            }
            if (best < age) {
                oldest = obj;
                best = age;
            }
        }
        obj++;
    } while (--count != 0);
    return oldest;
}

/*
 * Spawns a record of MapObjectDef def_id at pos raised by dy in one of the
 * two ten-record pools (which 0: from 370, else from 360), replacing the
 * oldest when the pool is full.
 */
ADDRESS(0x800460bc, 0x1d8)
void map_object_spawn_effect(u8 which, u8 def_id, VECTOR *pos, s32 dy)
{
    MapObject *obj;
    MapObjectDef *def;

    if (which == 0) {
        obj = map_object_effect_pool_acquire(370, 10, map_objects_slots.placement_drop_sequence);
        obj->arg.h.unk3c = map_objects_slots.placement_drop_sequence++;
        obj->object_id = def_id;
    } else {
        obj = map_object_effect_pool_acquire(360, 10, map_objects_slots.definition_drop_sequence);
        obj->arg.h.unk3c = map_objects_slots.definition_drop_sequence++;
        obj->object_id = def_id;
    }
    map_object_reset(obj);
    def = &map_objects_slots.defs[obj->object_id];
    if (def->flags & 0x10) {
        obj->scale.vx <<= 1;
        obj->scale.vy <<= 1;
        obj->scale.vz <<= 1;
    }
    obj->pos.vx = pos->vx;
    obj->pos.vy = dy + pos->vy;
    obj->pos.vz = pos->vz;
    obj->angle.vy = rand() >> 3;
    switch (def->kind) {
    case 16:
    case 19:
    case 22:
        map_object_start_action_if_idle(obj, 0x60);
        break;
    case 23:
        map_object_start_action_if_idle(obj, 0x61);
        break;
    case 17:
    case 18:
    case 20:
    case 21:
    case 24:
    case 25:
    case 32:
        map_object_start_action_if_idle(obj, 0x62);
        if (def_id == 0x5c || def_id == 0x86 || def_id == 0x88 || def_id == 0x8d || def_id == 0x8f) {
            obj->angle.pad = 0;
        } else {
            obj->angle.pad = 0x400;
        }
        break;
    }
    obj->arg.sh.motion_velocity = 0;
    obj->arg.b.unk38 = 0xff;
}

/*
 * Spawns a gold pickup (MapObjectDef 0x95, action 0x62) holding gold_amount
 * (arg.h.unk3a, added to the player's gold when picked up) in the ten-record
 * pool from 350, at a random point 600 from pos raised by dy.
 */
ADDRESS(0x80046294, 0x128)
void map_object_spawn_gold_drop(u16 gold_amount, VECTOR *pos, s32 dy)
{
    MapObject *obj;
    u16 angle;

    obj = map_object_effect_pool_acquire(350, 10, map_objects_slots.scatter_pool_sequence);
    map_object_reset(obj);
    obj->arg.h.unk3c = map_objects_slots.scatter_pool_sequence++;
    obj->object_id = 0x95;
    obj->arg.h.unk3a = gold_amount;
    angle = rand() >> 3;
    obj->pos.vx = (rsin(angle) * 600 >> 12) + pos->vx;
    obj->pos.vy = dy + pos->vy;
    obj->pos.vz = (rcos(angle) * 600 >> 12) + pos->vz;
    obj->angle.vy = rand() >> 3;
    obj->arg.b.unk38 = 0xff;
    map_object_start_action_if_idle(obj, 0x62);
    obj->arg.sh.motion_velocity = -120;
}

/* Passes the switch event id to every record whose kind listens for it. */
ADDRESS(0x800463bc, 0x24c)
void map_object_apply_marker_signal(u8 id)
{
    MapObject *obj;
    u16 i;
    u8 v;

    obj = map_objects_slots.objects;
    if (id == 0xff) {
        return;
    }
    i = 396;
    while (i--) {
        switch (obj->action) {
        case 0x54:
        case 162:
        case 163:
            if (obj->arg.b.unk38 == id) {
                obj->arg.b.unk38 = 0xff;
            }
            break;
        case 0x5f:
            if (obj->arg.b.unk38 == id) {
                obj->action_state = 1;
                obj->arg.b.unk3f = obj->arg.b.unk3f == 0;
            }
            break;
        case 0x58:
            if (obj->arg.b.unk39 == id) {
                obj->action_state = 1;
                obj->arg.b.unk38 = obj->arg.b.unk38 == 0;
            }
            break;
        case 0x51:
            if (obj->arg.b.unk3d[0] == id) {
                obj->arg.b.unk38 = obj->arg.b.unk38 == 0 ? 0xff : 0;
            }
            break;
        case 0x52:
        case 0x55:
        case 0x5a:
            if (obj->arg.b.unk3f == id) {
                obj->arg.b.unk38 = obj->arg.b.unk38 == 0 ? 0xff : 0;
            }
            break;
        case 0x59:
            if (obj->arg.b.unk38 == id) {
                obj->action_state = 1;
            }
            break;
        case 0x56:
            if (obj->arg.b.unk3a.bytes[0] == id) {
                obj->arg.b.unk39 = obj->arg.b.unk39 == 0 ? 0xff : 0;
            }
            break;
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 0x1b:
            if (id >= 150 && id < 199) {
                v = obj->arg.b.unk38;
                if ((v & 0xfe) == id) {
                    obj->arg.b.unk38 = v ^ 1;
                }
            } else {
                v = obj->arg.b.unk38;
                if (v == id) {
                    if (v < 200) {
                        if (obj->action_state != 0) {
                            break;
                        }
                        obj->action_state = 1;
                        if (v < 100) {
                            break;
                        }
                    }
                    obj->arg.b.unk38 = 0xff;
                }
            }
            break;
        }
        obj++;
    }
}

/*
 * Answers switch event id for one record: 0 no switch (or a used one-shot),
 * 1 it was waiting for id (now cleared), 2 none pending, 3 another id,
 * 4 a kind that always reacts.
 */
ADDRESS(0x80046608, 0xe0)
s32 map_object_check_and_consume_marker(MapObject *obj, s32 id)
{
    switch (obj->action) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 0x1b:
        if (obj->action_state != 0) {
            return 0;
        }
        /* fall through */
    case 6:
    case 7:
    case 8:
    case 0x17:
    case 0x18:
    case 0x1a:
        if (obj->arg.b.unk38 >= 254) {
            return 2;
        }
        if (obj->arg.b.unk38 == id) {
            obj->arg.b.unk38 = 0xff;
            return 1;
        }
        return 3;
    case 0xf:
    case 0x11:
    case 0xa7:
        return 4;
    }
    return 0;
}

/* map_object_check_and_consume_marker for every record. */
ADDRESS(0x800466e8, 0x78)
void map_object_process_marker_all(u8 id)
{
    MapObject *obj;
    u16 i;

    obj = map_objects_slots.objects;
    if (id == 0xff) {
        return;
    }
    i = 396;
    while (i--) {
        map_object_check_and_consume_marker(obj, id);
        obj++;
    }
}

/* World position of vertex of the record's animated model. */
ADDRESS(0x80046760, 0x124)
void map_object_sample_world_vertex(MapObject *obj, s32 vertex, VECTOR *out)
{
    SVECTOR rot;
    SVECTOR v;

    animation_sample_vertex(map_object_asset_index(obj->object_id), obj->animation_id, obj->animation_phase,
                            vertex, &v);
    v.vx = v.vx * obj->scale.vx >> 12;
    v.vy = v.vy * obj->scale.vy >> 12;
    v.vz = v.vz * obj->scale.vz >> 12;
    rot.vx = obj->angle.vx;
    rot.vy = obj->angle.vy + 2048;
    rot.vz = obj->angle.vz;
    vector_rotate_yxz(&rot, &v, out);
    out->vx += obj->pos.vx;
    out->vy += obj->pos.vy;
    out->vz += obj->pos.vz;
}

/*
 * 1 when the player stands in the map cell rectangle (x, z, w, h) and, unless
 * y is 0x8000, between 2048 above and 3200 below y.
 */
ADDRESS(0x80046884, 0x90)
s32 player_camera_within_map_region(s32 x, s32 z, s32 w, s32 h, s32 y)
{
    s32 px;
    s32 pz;

    px = cur_avatar_status.pos.vx >> 11;
    pz = cur_avatar_status.pos.vz >> 11;
    if (x <= px && px < x + w && z <= pz && pz < z + h) {
        if (y != 0x8000) {
            if (y + 2048 < cur_avatar_status.pos.vy) {
                return 0;
            }
            if (cur_avatar_status.pos.vy < y - 3200) {
                return 0;
            }
        }
        return 1;
    }
    return 0;
}

/*
 * Moves record dst (made kind 0x70 on the first call) from offset from to
 * offset to of record src in steps calls, fading it in when fade is set.
 * Returns 1 on the last step.
 */
ADDRESS(0x80046914, 0x2ec)
s32 map_object_step_offset_motion(MapObject *src, MapObject *dst, SVECTOR *from, SVECTOR *to, s32 fade,
                                  s32 steps)
{
    VECTOR a;
    VECTOR b;
    s32 t;

    switch (src->action_state) {
    case 0:
        if (src->arg.b.unk38 == 0xff) {
            return 0;
        }
        if (dst->arg.b.unk38 == 0) {
            src->arg.b.unk40 = 0;
        } else {
            src->arg.b.unk40 = steps - 1;
        }
        src->action_state = 1;
        map_object_reset(dst);
        dst->action = 0x70;
        dst->layer_mask = src->layer_mask;
        switch (dst->object_id) {
        case 0x88:
            dst->angle.vx = 0x400;
            dst->render_depth_offset = 100;
            break;
        case 0x85:
            dst->render_depth_offset = -220;
            break;
        }
        if (fade) {
            dst->animation_id = 0;
        } else {
            dst->animation_id = 0x80;
        }
        vector_rotate_yxz(&src->angle, from, &dst->pos);
        dst->pos.vx += src->pos.vx;
        dst->pos.vy += src->pos.vy;
        dst->pos.vz += src->pos.vz;
        dst->angle.vy = src->angle.vy;
        dst->arg.h.unk40 = src - map_objects_slots.objects;
        /* fall through */
    case 1:
        if (fade) {
            dst->animation_phase += 204;
            if (dst->animation_phase >= 4096) {
                dst->animation_phase = 0xfff;
            }
        }
        vector_rotate_yxz(&src->angle, from, &a);
        vector_rotate_yxz(&src->angle, to, &b);
        src->arg.b.unk40++;
        t = (src->arg.b.unk40 << 12) / steps;
        dst->pos.vx = fixed_lerp_q12(a.vx, b.vx, t) + src->pos.vx;
        dst->pos.vy = fixed_lerp_q12(a.vy, b.vy, t) + src->pos.vy;
        dst->pos.vz = fixed_lerp_q12(a.vz, b.vz, t) + src->pos.vz;
        if (src->arg.b.unk40 < steps) {
            return 0;
        }
        if (fade) {
            dst->animation_phase = 0xfff;
        }
        if ((s16)asset_status.loading == 0) {
            map_object_play_spatial_sound(dst, 0x12);
        }
        dst->arg.b.unk38 = 0xff;
        src->action_state = 0x63;
        return 1;
    }
    return 0;
}

/* Runs frames while the screen tint (mode) steps its level from phase to last. */
ADDRESS(0x80046c00, 0xb0)
void render_frames_with_color_overlay(int mode, s32 phase, s32 last, s32 step)
{
    VECTOR pos;
    SVECTOR angle;
    s32 end = last;
    s32 increment = step;
    s32 level = phase;

    for (;;) {
        s32 v = level * level >> 16;

        if (v >= 256) {
            v = 0xff;
        }
        render_set_color_overlay(mode, v, v, v);
        cd_request_service_vab();
        cd_request_service_stream();
        player_get_camera_pose(&pos, &angle);
        render_game_frame(&pos, &angle);
        if (level == end) {
            break;
        }
        level += increment;
    }
}

/* Moves the player, the Effect and the Actor records by (dx, dy, dz). */
ADDRESS(0x80046cb0, 0x11c)
void translate_player_effects_and_actors(s32 dx, s32 dy, s32 dz)
{
    Effect *o4c;
    Actor *o88;
    u16 i;

    cur_avatar_status.pos.vx += dx;
    cur_avatar_status.pos.vz += dz;
    cur_avatar_status.pos.vy += dy;
    o4c = effect_status.objects;
    i = 128;
    while (i--) {
        if (o4c->type != 0xff && (o4c->render_flags & 0xc) != 0xc) {
            o4c->pos.vx += dx;
            o4c->pos.vz += dz;
            o4c->pos.vy += dy;
        }
        o4c++;
    }
    o88 = actor_status.objects;
    i = 200;
    while (i--) {
        if (o88->slot_state != 0xff) {
            o88->pos.vx += dx;
            o88->pos.vz += dz;
            o88->pos.vy += dy;
        }
        o88++;
    }
}

/*
 * Turns the view at from toward to (1600 above it) in count steps, the yaw
 * eased from obj's by rate per step and the pitch fixed unless pitch is -1;
 * out is the view direction scaled by dist. Returns the last yaw.
 */
ADDRESS(0x80046dcc, 0x244)
s16 map_object_compute_aim_vector(MapObject *obj, VECTOR *from, s32 dist, VECTOR *to, SVECTOR *out, s16 pitch,
                                  s16 rate, s32 count)
{
    VECTOR pos;
    SVECTOR rot;
    s32 d;

    pos = *from;
    for (;;) {
        vector_displacement_to_pitch_yaw(pos.vx - to->vx, -(to->vy + 1600) + pos.vy, pos.vz - to->vz, &rot);
        d = (rot.vy - obj->angle.vy) & 0xfff;
        if (d >= 2048) {
            d = 4096 - d;
        }
        d = (d << 12) / rate;
        if (d > 4096) {
            d = 4096;
        }
        rot.vy = angle_lerp_shortest_q12(rot.vy, obj->angle.vy, d);
        if (pitch == -1) {
            d = (rot.vx - obj->angle.vx) & 0xfff;
            if (d >= 2048) {
                d = 4096 - d;
            }
            rot.vx = angle_lerp_shortest_q12(rot.vx, obj->angle.vx, d);
        } else {
            rot.vx = pitch;
        }
        pitch_yaw_to_forward_vector(&rot, out);
        vector3s_scale_shift12(dist, out);
        if (--count == 0) {
            break;
        }
        vector_add_scaled_delta(from, &cur_avatar_status.frame_displacement,
                                fixed_vector3_length(to->vx - pos.vx, to->vy - pos.vy,
                                                     to->vz - pos.vz) / dist, &pos);
    }
    return rot.vy;
}
