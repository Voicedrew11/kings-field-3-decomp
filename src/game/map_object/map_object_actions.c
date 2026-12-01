/*
 * Part of GAME.EXE object game.map_object (src/units/game/map_object.c).
 * map_object_update_actions, the per-frame action update of every record
 * (KF2's map_object_action_update.c), with the door view-yaw statics and
 * OBJ44_ADVANCE only it uses.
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

/* Frame-time reference yaws of the door kinds 0x1b, 0 and 1 while they swing (map_object_update_actions). */
DATA(0x8009c3d4, 0x2, ".sbss")
static s16 map_object_door1b_view_yaw;
DATA(0x8009c3d8, 0x2, ".sbss")
static s16 map_object_door0_view_yaw;
DATA(0x8009c3dc, 0x2, ".sbss")
static s16 map_object_door1_view_yaw;

/* Moves a MapObject forward along its yaw by DIST (vector2i_scale_shift11 scale). */
#define OBJ44_ADVANCE(obj, dist)                            \
    {                                                       \
        s32 dir[2];                                         \
                                                            \
        angle_to_forward_xz((obj)->angle.vy + 2048, dir);         \
        vector2i_scale_shift11(dist, dir);                           \
        (obj)->pos.vx += dir[0];                            \
        (obj)->pos.vz += dir[1];                            \
    }

/*
 * Steps every live MapObject record by its kind (doors, lifts, levers, switches,
 * warps, falling items); kinds without a case go to FDAT handler 9 with the
 * record and its def in map_objects_slots.current / current_def.
 */
ADDRESS(0x80047010, 0x4514)
void map_object_update_actions(void)
{
    MapObject *obj;
    MapObjectDef *def;
    s32 i;

    obj = map_objects_slots.objects;
    i = 0x18c;
    do {
        if (obj->action == 0xff) {
            continue;
        }
        map_objects_slots.current = obj;
        def = &map_objects_slots.defs[obj->object_id];
        map_objects_slots.current_def = def;
        switch (obj->action) {
        case 3:
            switch (obj->action_state) {
            case 0:
                break;
            case 1:
                if (obj->animation_phase == 0) {
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                    map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                                   map_object_door3_object_pattern, 1, 0xff);
                    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
                }
                obj->animation_phase += 72;
                if (obj->animation_phase == 0xc18) {
                    map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                                   map_object_door_shape_pattern, 1, 0xff);
                }
                if (obj->animation_phase >= 0x1000) {
                    obj->animation_phase = 0xfff;
                    obj->action_state = 2;
                }
                break;
            case 20:
                if (collision_query_world(obj->pos.vx, obj->pos.vy, obj->pos.vz, 0x700, 0xc80, 0xc0) == 0) {
                    map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                                   map_object_door_shape_pattern, 0, 0xff);
                    obj->action_state = 21;
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                }
                break;
            case 21:
                obj->animation_phase -= 72;
                if ((s16)obj->animation_phase <= 0) {
                    map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                                   map_object_door3_object_pattern, 0, 0xff);
                    obj->animation_phase = 0;
                    obj->action_state = 0;
                    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
                }
                break;
            default:
                obj->action_state++;
                break;
            }
            break;
        case 4:
            switch (obj->action_state) {
            case 0:
                break;
            case 1:
                if (obj->animation_phase == 0) {
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                    map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                                   map_object_door4_object_pattern, 1, 0xff);
                    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
                }
                obj->animation_phase += 72;
                if (obj->animation_phase == 0xc18) {
                    map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                                   map_object_door_shape_pattern, 1, 0xff);
                }
                if (obj->animation_phase >= 0x1000) {
                    obj->animation_phase = 0xfff;
                    obj->action_state = 2;
                }
                break;
            case 20:
                if (collision_query_world(obj->pos.vx, obj->pos.vy, obj->pos.vz, 0x700, 0xc80, 0xc0) == 0) {
                    map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                                   map_object_door_shape_pattern, 0, 0xff);
                    obj->action_state = 21;
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                }
                break;
            case 21:
                obj->animation_phase -= 72;
                if ((s16)obj->animation_phase <= 0) {
                    map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                                   map_object_door4_object_pattern, 0, 0xff);
                    obj->animation_phase = 0;
                    obj->action_state = 0;
                    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
                }
                break;
            default:
                obj->action_state++;
                break;
            }
            break;
        case 5:
            switch (obj->action_state) {
            case 0:
                break;
            case 1:
                if (obj->animation_phase == 0) {
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                    map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                                   map_object_door5_object_pattern, 1, 0xff);
                    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
                }
                obj->animation_phase += 72;
                if (obj->animation_phase == 0xc18) {
                    map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                                   map_object_door5_shape_pattern, 1, 0xff);
                }
                if (obj->animation_phase >= 0x1000) {
                    obj->animation_phase = 0xfff;
                    obj->action_state = 2;
                }
                break;
            case 20:
                if (collision_query_world(obj->pos.vx, obj->pos.vy, obj->pos.vz, 0x700, 0xc80, 0xc0) == 0) {
                    map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                                   map_object_door5_shape_pattern, 0, 0xff);
                    obj->action_state = 21;
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                }
                break;
            case 21:
                obj->animation_phase -= 72;
                if ((s16)obj->animation_phase <= 0) {
                    map_cell_apply_rotated_pattern(obj->layer_mask, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                                                   map_object_door5_object_pattern, 0, 0xff);
                    obj->animation_phase = 0;
                    obj->action_state = 0;
                    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
                }
                break;
            default:
                obj->action_state++;
                break;
            }
            break;
        case 2:
            switch (obj->action_state) {
            case 0:
                obj->flags |= 2;
                if (obj->arg.b.unk38 >= 150 && obj->arg.b.unk38 <= 198 && (obj->arg.b.unk38 & 1)) {
                    obj->action_state = 1;
                }
                break;
            case 1:
                if (obj->animation_phase == 0) {
                    obj->flags &= ~2;
                    map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1] + def->arg.b.unkd,
                                                 obj->arg.b.unk3c, obj->arg.b.unk39,
                                                 obj->arg.b.unk3a.bytes[0], def->arg.b.unkd, def->arg.b.unke,
                                                 obj->angle.vy, 45);
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                }
                obj->animation_phase += 72;
                if (obj->animation_phase == 0xc18) {
                    map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1], obj->arg.b.unk3c,
                                                 obj->arg.b.unk39, obj->arg.b.unk3a.bytes[0], def->arg.b.unkd,
                                                 def->arg.b.unke, obj->angle.vy, 45);
                }
                if (obj->animation_phase >= 0x1000) {
                    obj->animation_phase = 0xfff;
                    obj->action_state = 2;
                }
                break;
            case 20:
                if (obj->arg.b.unk38 >= 150 && obj->arg.b.unk38 <= 198 && (obj->arg.b.unk38 & 1)) {
                    break;
                }
                if (collision_query_world(obj->pos.vx, obj->pos.vy, obj->pos.vz, 0x1130, 0xc80, 0xc0) == 0) {
                    obj->action_state = 21;
                    map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1] + def->arg.b.unkd,
                                                 obj->arg.b.unk3c, obj->arg.b.unk39,
                                                 obj->arg.b.unk3a.bytes[0], def->arg.b.unkd, def->arg.b.unke,
                                                 obj->angle.vy, 45);
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                }
                break;
            case 21:
                obj->animation_phase -= 72;
                if ((s16)obj->animation_phase <= 0) {
                    obj->animation_phase = 0;
                    obj->action_state = 0;
                    map_cell_copy_rotated_fields(obj->layer_mask,
                                                 obj->arg.b.unk3a.bytes[1] + def->arg.b.unkd * 2,
                                                 obj->arg.b.unk3c, obj->arg.b.unk39,
                                                 obj->arg.b.unk3a.bytes[0], def->arg.b.unkd, def->arg.b.unke,
                                                 obj->angle.vy, 45);
                }
                break;
            default:
                obj->action_state++;
                break;
            }
            break;
        case 27:
            {
                MapObject *other;
                MapObjectDef *odef;
                s32 t;
                u32 turn;

                if (obj->arg.h.unk3e != 0xffff) {
                    other = &map_objects_slots.objects[obj->arg.h.unk3e];
                    odef = &map_objects_slots.defs[other->object_id];
                }
                if (obj->action_state == 0) {
                    break;
                }
                if (obj->flags & 0x80) {
                    turn = (vector_xz_to_angle(cur_avatar_status.pos.vx - obj->pos.vx,
                                               cur_avatar_status.pos.vz - obj->pos.vz) -
                            obj->arg.h.base_yaw) & 0xfff;
                    if (turn <= 2048) {
                        obj->render_depth_offset = -48;
                    } else {
                        obj->render_depth_offset = 0xf0;
                    }
                }
                if (obj->arg.h.unk3e != 0xffff) {
                    other = &map_objects_slots.objects[obj->arg.h.unk3e];
                    if (other->flags & 0x80) {
                        turn = (vector_xz_to_angle(cur_avatar_status.pos.vx - other->pos.vx,
                                                   cur_avatar_status.pos.vz - other->pos.vz) -
                            obj->arg.h.base_yaw) & 0xfff;
                    if (turn <= 2048) {
                            other->render_depth_offset = 0xf0;
                        } else {
                            other->render_depth_offset = -48;
                        }
                    }
                } else {
                    other = NULL;
                }
                if (obj->action_state == 1) {
                    obj->action_state = 2;
                    obj->arg.h.unk40 = 0;
                    map_object_door1b_view_yaw = scene_display_sys.view_rotation.vy;
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                }
                t = obj->arg.sh.unk40++;
                if (t < 32) {
                    if (t < 21 && angle_within_tolerance(map_object_door1b_view_yaw + 2048,
                                                         obj->arg.h.base_yaw, 900)) {
                        if ((other != NULL &&
                             angle_within_tolerance(map_object_door1b_view_yaw,
                                                    vector_xz_to_angle(other->pos.vx
                                                                       - cur_avatar_status.pos.vx,
                                                                       other->pos.vz
                                                                       - cur_avatar_status.pos.vz),
                                                    0x400)) ||
                            angle_within_tolerance(cur_avatar_status.camera_rotation.vy,
                                                   vector_xz_to_angle(obj->pos.vx - cur_avatar_status.pos.vx,
                                                                      obj->pos.vz - cur_avatar_status.pos.vz),
                                                   0x400)) {
                            {
                            MATRIX m;
                            SVECTOR v;
                            VECTOR out;

                            v.vx = 0;
                            v.vy = 0;
                            v.vz = -76;
                            matrix_set_rotation_y(obj->arg.h.base_yaw + 2048, &m);
                            ApplyMatrix(&m, &v, &out);
                            cur_avatar_status.strafe_velocity = 0;
                            cur_avatar_status.forward_velocity = -76;
                            cur_avatar_status.pos.vx += out.vx;
                            cur_avatar_status.pos.vz += out.vz;
                            }
                        }
                    }
                    obj->animation_id = 0x81;
                    obj->angle.vy -= 32;
                    if (other != NULL) {
                        other->angle.vy += 32;
                        other->animation_id = 0x81;
                    }
                    if (t == 24) {
                        map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1],
                                                     obj->arg.b.unk3c, obj->arg.b.unk39,
                                                     obj->arg.b.unk3a.bytes[0], 3, 2, obj->arg.sh.base_yaw,
                                                     45);
                    } else if (t == 31) {
                        obj->animation_id = 0x82;
                        obj->arg.h.unk40 = 280;
                        if (other != NULL) {
                            other->animation_id = 0x82;
                        }
                    }
                } else if (t >= 300) {
                    if (t < 332) {
                        if (t == 300) {
                            SVECTOR v;
                            VECTOR out;
                            MATRIX m;

                            v.vx = -1792;
                            v.vy = 0;
                            v.vz = 0;
                            matrix_set_rotation_y(obj->arg.h.base_yaw, &m);
                            ApplyMatrix(&m, &v, &out);
                            out.vx += obj->pos.vx;
                            out.vz += obj->pos.vz;
                            if (collision_query_world(out.vx, obj->pos.vy, out.vz, 3000,
                                                      obj->collision_height, 0xc0) != 0) {
                                obj->arg.h.unk40 = 300;
                                break;
                            }
                            map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1] + 3,
                                                         obj->arg.b.unk3c, obj->arg.b.unk39,
                                                         obj->arg.b.unk3a.bytes[0], 3, 2,
                                                         obj->arg.sh.base_yaw, 45);
                            map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                        }
                        obj->animation_id = 0x81;
                        obj->angle.vy += 32;
                        if (other != NULL) {
                            other->angle.vy -= 32;
                            other->animation_id = 0x81;
                        }
                    } else {
                        obj->action_state = 0;
                        obj->animation_id = 0x80;
                        obj->render_depth_offset = -50;
                        if (other != NULL) {
                            odef->action = 0x24;
                            other->animation_id = 0x80;
                            other->render_depth_offset = -50;
                        }
                    }
                }
            }
            break;
        case 0:
            {
                MapObject *other;
                MapObjectDef *odef;
                s32 t;
                u32 turn;

                if (obj->arg.h.unk3e != 0xffff) {
                    other = &map_objects_slots.objects[obj->arg.h.unk3e];
                    odef = &map_objects_slots.defs[other->object_id];
                }
                if (obj->action_state == 0) {
                    break;
                }
                if (obj->flags & 0x80) {
                    turn = (vector_xz_to_angle(cur_avatar_status.pos.vx - obj->pos.vx,
                                               cur_avatar_status.pos.vz - obj->pos.vz) -
                            obj->arg.h.base_yaw) & 0xfff;
                    if (turn <= 2048) {
                        obj->render_depth_offset = -48;
                    } else {
                        obj->render_depth_offset = 0xf0;
                    }
                }
                if (obj->arg.h.unk3e != 0xffff) {
                    other = &map_objects_slots.objects[obj->arg.h.unk3e];
                    if (other->flags & 0x80) {
                        turn = (vector_xz_to_angle(cur_avatar_status.pos.vx - other->pos.vx,
                                                   cur_avatar_status.pos.vz - other->pos.vz) -
                            obj->arg.h.base_yaw) & 0xfff;
                    if (turn <= 2048) {
                            other->render_depth_offset = 0xf0;
                        } else {
                            other->render_depth_offset = -48;
                        }
                    }
                } else {
                    other = NULL;
                }
                if (obj->action_state == 1) {
                    obj->action_state = 2;
                    obj->arg.h.unk40 = 0;
                    map_object_door0_view_yaw = scene_display_sys.view_rotation.vy;
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                }
                t = obj->arg.sh.unk40++;
                if (t < 32) {
                    if (t < 21 && angle_within_tolerance(map_object_door0_view_yaw + 2048,
                                                         obj->arg.h.base_yaw, 900)) {
                        if ((other != NULL &&
                             angle_within_tolerance(map_object_door0_view_yaw,
                                                    vector_xz_to_angle(other->pos.vx
                                                                       - cur_avatar_status.pos.vx,
                                                                       other->pos.vz
                                                                       - cur_avatar_status.pos.vz),
                                                    0x400)) ||
                            angle_within_tolerance(cur_avatar_status.camera_rotation.vy,
                                                   vector_xz_to_angle(obj->pos.vx - cur_avatar_status.pos.vx,
                                                                      obj->pos.vz - cur_avatar_status.pos.vz),
                                                   0x400)) {
                            {
                            MATRIX m;
                            SVECTOR v;
                            VECTOR out;

                            v.vx = 0;
                            v.vy = 0;
                            v.vz = -76;
                            matrix_set_rotation_y(obj->arg.h.base_yaw + 2048, &m);
                            ApplyMatrix(&m, &v, &out);
                            cur_avatar_status.strafe_velocity = 0;
                            cur_avatar_status.forward_velocity = -76;
                            cur_avatar_status.pos.vx += out.vx;
                            cur_avatar_status.pos.vz += out.vz;
                            }
                        }
                    }
                    obj->animation_id = 0x81;
                    obj->angle.vy += 32;
                    if (other != NULL) {
                        other->angle.vy -= 32;
                        other->animation_id = 0x81;
                    }
                    if (t == 24) {
                        map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1],
                                                     obj->arg.b.unk3c, obj->arg.b.unk39,
                                                     obj->arg.b.unk3a.bytes[0], 3, 2, obj->arg.sh.base_yaw,
                                                     45);
                    } else if (t == 31) {
                        obj->animation_id = 0x82;
                        obj->arg.h.unk40 = 280;
                        if (other != NULL) {
                            other->animation_id = 0x82;
                        }
                    }
                } else if (t >= 300) {
                    if (t < 332) {
                        if (t == 300) {
                            SVECTOR v;
                            VECTOR out;
                            MATRIX m;

                            v.vx = 0x700;
                            v.vy = 0;
                            v.vz = 0;
                            matrix_set_rotation_y(obj->arg.h.base_yaw, &m);
                            ApplyMatrix(&m, &v, &out);
                            out.vx += obj->pos.vx;
                            out.vz += obj->pos.vz;
                            if (collision_query_world(out.vx, obj->pos.vy, out.vz, 3000,
                                                      obj->collision_height, 0xc0) != 0) {
                                obj->arg.h.unk40 = 300;
                                break;
                            }
                            map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1] + 3,
                                                         obj->arg.b.unk3c, obj->arg.b.unk39,
                                                         obj->arg.b.unk3a.bytes[0], 3, 2,
                                                         obj->arg.sh.base_yaw, 45);
                            map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                        }
                        obj->animation_id = 0x81;
                        obj->angle.vy -= 32;
                        if (other != NULL) {
                            other->angle.vy += 32;
                            other->animation_id = 0x81;
                        }
                    } else {
                        obj->action_state = 0;
                        obj->animation_id = 0x80;
                        obj->render_depth_offset = -50;
                        if (other != NULL) {
                            odef->action = 0x24;
                            other->animation_id = 0x80;
                            other->render_depth_offset = -50;
                        }
                    }
                }
            }
            break;
        case 1:
            {
                s32 t;
                u32 turn;

                if (obj->action_state == 0) {
                    break;
                }
                if (obj->flags & 0x80) {
                    turn = (vector_xz_to_angle(cur_avatar_status.pos.vx - obj->pos.vx,
                                               cur_avatar_status.pos.vz - obj->pos.vz) -
                            obj->arg.h.base_yaw) & 0xfff;
                    if (turn <= 2048) {
                        obj->render_depth_offset = -48;
                    } else {
                        obj->render_depth_offset = 0xf0;
                    }
                }
                if (obj->action_state == 1) {
                    obj->action_state = 2;
                    obj->arg.h.unk40 = 0;
                    map_object_door1_view_yaw = scene_display_sys.view_rotation.vy;
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                }
                t = obj->arg.sh.unk40++;
                if (t < 32) {
                    if (t < 21 && angle_within_tolerance(map_object_door1_view_yaw + 2048,
                                                         obj->arg.h.base_yaw,
                                                         900) &&
                        angle_within_tolerance(map_object_door1_view_yaw,
                                               vector_xz_to_angle(obj->pos.vx - cur_avatar_status.pos.vx,
                                                                  obj->pos.vz - cur_avatar_status.pos.vz),
                                               0x400)) {
                        {
                            MATRIX m;
                            SVECTOR v;
                            VECTOR out;

                            v.vx = 0;
                            v.vy = 0;
                            v.vz = -76;
                            matrix_set_rotation_y(obj->arg.h.base_yaw + 2048, &m);
                            ApplyMatrix(&m, &v, &out);
                            cur_avatar_status.strafe_velocity = 0;
                            cur_avatar_status.forward_velocity = -76;
                            cur_avatar_status.pos.vx += out.vx;
                            cur_avatar_status.pos.vz += out.vz;
                            }
                    }
                    obj->animation_id = 0x81;
                    obj->angle.vy += 32;
                    if (t == 24) {
                        map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1],
                                                     obj->arg.b.unk3c, obj->arg.b.unk39,
                                                     obj->arg.b.unk3a.bytes[0], def->arg.b.unkd,
                                                     def->arg.b.unke, obj->arg.sh.base_yaw, 45);
                    } else if (t == 31) {
                        obj->arg.h.unk40 = 280;
                    }
                } else if (t >= 300) {
                    if (t < 332) {
                        if (t == 300) {
                            SVECTOR v;
                            VECTOR out;
                            MATRIX m;

                            v.vx = 0x400;
                            v.vy = 0;
                            v.vz = 0;
                            matrix_set_rotation_y(obj->arg.h.base_yaw, &m);
                            ApplyMatrix(&m, &v, &out);
                            out.vx += obj->pos.vx;
                            out.vz += obj->pos.vz;
                            if (collision_query_world(out.vx, obj->pos.vy, out.vz, 1500,
                                                      obj->collision_height, 0xc0) != 0) {
                                obj->arg.h.unk40 = 300;
                                break;
                            }
                            map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1] + 2,
                                                         obj->arg.b.unk3c, obj->arg.b.unk39,
                                                         obj->arg.b.unk3a.bytes[0], def->arg.b.unkd,
                                                         def->arg.b.unke, obj->arg.sh.base_yaw, 45);
                            map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                        }
                        obj->angle.vy -= 32;
                    } else {
                        obj->animation_id = 0x80;
                        obj->action_state = 0;
                        obj->render_depth_offset = -50;
                    }
                }
            }
            break;
        case 23:
            {
                MapObject *o1;
                MapObject *o2;
                VECTOR a;
                VECTOR b;
                s32 f;
                s32 n;
                static SVECTOR start = {0, -512, 0, 0};
                static SVECTOR end = {0, 0, 0, 0};

                o1 = &map_objects_slots.objects[obj->arg.h.unk3c];
                o2 = &map_objects_slots.objects[obj->arg.h.unk3a];
                switch (obj->action_state) {
                case 0:
                    if (obj->arg.b.unk38 == 0xfe) {
                        obj->action = 0xff;
                        obj->layer_mask = 0;
                        obj->action_state = 8;
                    } else {
                        map_object_set_property(obj->arg.h.unk3a, 0);
                        map_object_set_property(obj->arg.h.unk3a, 3, 0);
                        obj->action_state = 1;
                    }
                    break;
                case 1:
                    if (obj->arg.b.unk38 != 0xfe) {
                        break;
                    }
                    map_object_set_property(obj->arg.h.unk3a, 1, obj->layer_mask);
                    obj->arg.b.unk40 = 0;
                    o1->pos.vy -= 30000;
                    o1->arg.b.unk38 = 0;
                    obj->action_state = 2;
                    o1->render_depth_offset = -180;
                    break;
                case 2:
                    vector_rotate_yxz(&obj->angle, &start, &a);
                    vector_rotate_yxz(&obj->angle, &end, &b);
                    obj->arg.b.unk40++;
                    n = 40;
                    f = (obj->arg.b.unk40 << 12) / n;
                    o1->pos.vx = fixed_lerp_q12(a.vx, b.vx, f) + obj->pos.vx;
                    o1->pos.vy = fixed_lerp_q12(a.vy, b.vy, f) + obj->pos.vy;
                    o1->pos.vz = fixed_lerp_q12(a.vz, b.vz, f) + obj->pos.vz;
                    o1->angle.vy += 256;
                    if (obj->arg.b.unk40 >= n) {
                        map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                        obj->arg.b.unk40 = 0;
                        obj->action_state = 3;
                    }
                    break;
                case 3:
                    obj->arg.b.unk40++;
                    if (obj->arg.b.unk40 > 20) {
                        obj->action_state = 4;
                    }
                    break;
                case 4:
                    obj->lighting_override_index = 50;
                    obj->lighting_blend = 0x400;
                    obj->action_state = 5;
                    obj->render_mode = (obj->render_mode & 0xf8) | 5;
                    o1->lighting_override_index = 50;
                    o1->render_mode = (o1->render_mode & 0xf8) | 5;
                    break;
                case 5:
                    if (obj->lighting_blend < 0x1000) {
                        obj->lighting_blend += 192;
                        break;
                    }
                    o1->action = 0xff;
                    o1->layer_mask = 0;
                    o1->object_id = 0xff;
                    obj->lighting_blend = 0x1000;
                    obj->layer_mask = 0;
                    obj->arg.b.unk40 = 0;
                    obj->action_state = 6;
                    break;
                case 6:
                    obj->arg.b.unk40++;
                    if (obj->arg.b.unk40 < 32) {
                        o2->pos.vy -= 48;
                        break;
                    }
                    o2->action = 0x10;
                    o2->arg.w.unk40 = o2->pos.vy;
                    obj->action_state = 7;
                    break;
                case 7:
                    map_object_set_property(obj->arg.h.unk3a, 2);
                    map_object_set_property(obj->arg.h.unk3a, 3, 0);
                    obj->action = 0xff;
                    obj->action_state = 8;
                    break;
                }
            }
            break;
        case 6:
            {
            EffectTrailRow spark;

            switch (obj->action_state) {
            case 0:
                if (obj->arg.b.unk38 == 0xfe) {
                    obj->angle.vx = 0xa00;
                    obj->action_state = 3;
                } else {
                    map_object_set_property(obj->arg.h.unk3a, 0);
                    map_object_set_property(obj->arg.h.unk3a, 3, 0);
                    obj->action_state = 1;
                }
                break;
            case 1:
                if (obj->arg.b.unk38 == 0xfe) {
                    obj->arg.sh.unk40 = -16;
                    obj->action_state = 2;
                    map_object_set_property(obj->arg.h.unk3a, 1, obj->layer_mask);
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                }
                break;
            case 2:
                {
                    if (obj->arg.b.unk3c != 0xff) {
                        spark.pos.vx = obj->pos.vx + (rcos(obj->angle.vy - 1024) * -160 >> 12);
                        spark.pos.vy = obj->pos.vy + 320;
                        spark.pos.vz = obj->pos.vz - (rsin(obj->angle.vy - 1024) * -160 >> 12);
                        map_object_compute_aim_vector(obj, &cur_avatar_status.pos, 400, &spark.pos,
                                                      &spark.angle, -1, 0x400, 1);
                        effect_construct_record(10, 0x83, 0x23, &spark.pos, &spark.angle, &obj->angle);
                    }
                    obj->arg.sh.unk40 = angle_velocity_step(0xa00, obj->angle.vx, obj->arg.sh.unk40, 8, 4);
                    obj->angle.vx = (obj->angle.vx + obj->arg.sh.unk40) & 0xfff;
                    if (obj->angle.vx < 3072) {
                        map_object_set_property(obj->arg.h.unk3a, 2);
                    }
                    if (obj->arg.sh.unk40 == 0 && obj->angle.vx == 0xa00) {
                        obj->action_state = 3;
                    }
                }
                break;
            }
            }
            break;
        case 7:
            switch (obj->action_state) {
            case 0:
                if (obj->arg.h.unk3a != 0xffff) {
                    MapObject *o;

                    o = &map_objects_slots.objects[obj->arg.h.unk3a];
                    o->render_depth_offset += 200;
                }
                if (obj->arg.b.unk38 == 0xfe) {
                    if (def->arg.b.unkc != 0xff) {
                        map_object_set_cell_marker(obj, 1, def->arg.b.unkc);
                    }
                    obj->animation_phase = 0xfff;
                    obj->action_state = 3;
                } else {
                    map_object_set_property(obj->arg.h.unk3a, 0);
                    map_object_set_property(obj->arg.h.unk3a, 3, 0);
                    obj->action_state = 1;
                }
                break;
            case 1:
                if (obj->arg.b.unk38 == 0xfe) {
                    obj->action_state = 2;
                    map_object_set_property(obj->arg.h.unk3a, 1, obj->layer_mask);
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                    if (def->arg.b.unkc != 0xff) {
                        map_object_set_cell_marker(obj, 1, def->arg.b.unkc);
                    }
                }
                break;
            case 2:
                obj->animation_phase += 128;
                if (obj->animation_phase >= 4095) {
                    obj->animation_phase = 0xfff;
                    map_object_set_property(obj->arg.h.unk3a, 2);
                    obj->action_state = 3;
                }
                break;
            }
            break;
        case 8:
            switch (obj->action_state) {
            case 0:
                if (obj->arg.b.unk38 == 0xfe) {
                    obj->angle.vx = 0xd44;
                    OBJ44_ADVANCE(obj, 160);
                    obj->action_state = 3;
                } else {
                    map_object_set_property(obj->arg.h.unk3a, 0);
                    map_object_set_property(obj->arg.h.unk3a, 3, 0);
                    obj->action_state = 1;
                }
                break;
            case 1:
                if (obj->arg.b.unk38 == 0xfe) {
                    obj->arg.h.unk40 = 16;
                    obj->action_state = 2;
                    map_object_set_property(obj->arg.h.unk3a, 1, obj->layer_mask);
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                }
                break;
            case 2:
                {
                    OBJ44_ADVANCE(obj, 10);
                    if (--obj->arg.h.unk40 == 0) {
                        map_object_set_property(obj->arg.h.unk3a, 2);
                        obj->action_state = 3;
                    }
                }
                break;
            case 3:
                obj->angle.vx = angle_approach(obj->angle.vx, 0xd44, 50);
                if (obj->angle.vx == 0xd44) {
                    obj->action_state = 4;
                }
                break;
            }
            break;
        case 9:
            if (obj->arg.h.unk3a != 0xffff) {
                MapObject *o;

                o = &map_objects_slots.objects[obj->arg.h.unk3a];
                if (o->object_id != 0xff) {
                    o->layer_mask = 0;
                    o->arg.b.unk38 = 0;
                }
            }
            obj->action = 0xff;
            break;
        case 83:
            {
                s32 step;
                s32 se;

                step = 0x100;
                if (asset_status.active_resource_ids[0] == 13) {
                    se = def->arg.b.sound_id + 496;
                } else {
                    se = def->arg.b.sound_id;
                }
                if (obj->arg.h.unk3a != 0xffff) {
                    step = obj->arg.h.unk3a;
                }
                switch (obj->action_state) {
                case 1:
                    if (se != 15) {
                        map_object_play_spatial_sound(obj, se);
                    }
                    if (obj->arg.b.unk3c == 1) {
                        map_object_apply_marker_signal(obj->arg.b.unk39);
                    }
                    switch (obj->arg.b.unk38) {
                    case 0:
                    case 1:
                        obj->action_state = 2;
                        break;
                    case 2:
                        obj->action_state = 2;
                        obj->arg.b.unk38 = 3;
                        break;
                    case 3:
                        obj->action_state = 3;
                        obj->arg.b.unk38 = 2;
                        break;
                    }
                    break;
                case 2:
                    obj->animation_phase += step;
                    if (se == 15 && obj->animation_phase > 1024 && obj->animation_phase <= step + 1024) {
                        map_object_play_spatial_sound(obj, 15);
                    }
                    if (obj->animation_phase < 0x1000) {
                        break;
                    }
                    obj->animation_phase = 0xfff;
                arrived:
                    if (obj->arg.b.unk3c != 1) {
                        map_object_apply_marker_signal(obj->arg.b.unk39);
                    }
                    switch (obj->arg.b.unk38) {
                    case 1:
                        map_object_play_spatial_sound(obj, se);
                        obj->action_state = 4;
                        break;
                    case 0:
                        obj->action_state = 99;
                        break;
                    case 2:
                    case 3:
                        obj->action_state = 0;
                        break;
                    }
                    break;
                case 3:
                    if (se == 15 && obj->animation_phase > 3072 && obj->animation_phase <= step + 3072) {
                        map_object_play_spatial_sound(obj, 15);
                    }
                    obj->animation_phase -= step;
                    if ((s16)obj->animation_phase <= 0) {
                        obj->animation_phase = 0;
                        goto arrived;
                    }
                    break;
                case 4:
                    obj->animation_phase -= step;
                    if ((s16)obj->animation_phase <= 0) {
                        obj->action_state = 99;
                    }
                    break;
                case 9:
                    if (obj->arg.b.unk38 == 3) {
                        obj->animation_phase = 0xfff;
                    }
                    obj->action_state = 0;
                    break;
                }
            }
            break;
        case 84:
            switch (obj->action_state) {
            case 0:
                if (player_camera_within_map_region(obj->arg.b.unk39 - ((obj->arg.b.unk3a.bytes[1] - 1) >> 1),
                                                    obj->arg.b.unk3a.bytes[0] - ((obj->arg.b.unk3c - 1) >> 1),
                                                    obj->arg.b.unk3a.bytes[1], obj->arg.b.unk3c,
                                                    -obj->arg.b.unk3d[0] << 7) != 0 ||
                    obj->arg.b.unk38 == 0xff) {
                    map_cell_apply_rotated_pattern(
                        obj->arg.b.unk40, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                        map_object_cell_patterns[def->arg.b.unke * 2 + (obj->arg.b.unk3d[1] & 1)], 1, 0x80);
                    obj->action_state = 1;
                    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
                }
                break;
            case 1:
                obj->animation_phase += 256;
                if (obj->animation_phase < 1024) {
                    break;
                }
                if (obj->arg.b.unk3d[1] & 2) {
                    obj->action_state = 99;
                    obj->arg.b.unk38 = 0xff;
                } else {
                    obj->action_state = 2;
                }
                break;
            case 32:
                obj->animation_phase += 128;
                if (obj->animation_phase >= 4095) {
                    obj->animation_id = 0;
                    obj->animation_phase = 0;
                    obj->action_state = 0;
                    map_cell_apply_rotated_pattern(
                        obj->arg.b.unk40, obj->pos.vx, obj->pos.vz, obj->angle.vy,
                        map_object_cell_patterns[def->arg.b.unke * 2 + (obj->arg.b.unk3d[1] & 1)], 0, 0);
                    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
                }
                break;
            case 99:
                break;
            default:
                obj->action_state++;
                break;
            }
            break;
        case 95:
            switch (obj->action_state) {
            case 1:
                switch (obj->arg.b.unk3f) {
                case 0:
                    obj->action_state = 2;
                    break;
                case 1:
                    obj->action_state = 3;
                    break;
                }
                map_cell_copy_rotated_fields(2, obj->arg.b.unk3a.bytes[1] + obj->arg.b.unk3d[0],
                                             obj->arg.b.unk3c, obj->arg.b.unk39, obj->arg.b.unk3a.bytes[0],
                                             obj->arg.b.unk3d[0], obj->arg.b.unk3d[1], obj->angle.vy, 45);
                break;
            case 2:
                obj->action_state = 99;
                map_cell_copy_rotated_fields(2, obj->arg.b.unk3a.bytes[1], obj->arg.b.unk3c, obj->arg.b.unk39,
                                             obj->arg.b.unk3a.bytes[0], obj->arg.b.unk3d[0],
                                             obj->arg.b.unk3d[1], obj->angle.vy, 45);
                break;
            case 3:
                obj->action_state = 99;
                break;
            }
            break;
        case 81:
            {
                s32 speed;
                s32 hit;
                VECTOR p;
                VECTOR q;
                VECTOR r;

                speed = obj->arg.b.unk3a.bytes[0] << 2;
                if (obj->object_id == 222) {
                    speed = obj->arg.b.unk3a.bytes[0] << 4;
                }
                switch (obj->action_state) {
                case 0:
                    if (obj->arg.b.unk38 == 0) {
                        obj->action_state = 2;
                        obj->animation_id = 1;
                        obj->animation_phase = 0;
                        break;
                    }
                    if (obj->arg.b.unk3a.bytes[1] == 0xfe) {
                        break;
                    }
                    if (obj->arg.b.unk3a.bytes[1] == 0xff ||
                        player_camera_within_map_region(obj->pos.vx >> 11, obj->pos.vz >> 11,
                                                        obj->arg.b.unk3a.bytes[1],
                                                        obj->arg.b.unk3c, obj->pos.vy) != 0) {
                        obj->action_state = 1;
                        obj->animation_id = 0;
                        obj->animation_phase = 0;
                        obj->arg.b.unk40 = 0;
                        if (def->arg.b.collision_sound_id != 0xff) {
                            map_object_play_spatial_sound(obj, def->arg.b.collision_sound_id + 496);
                        } else {
                            map_object_play_spatial_sound(obj, 30);
                        }
                    }
                    break;
                case 1:
                    if (obj->arg.b.unk3a.bytes[1] != 0xff && obj->animation_phase == 0) {
                        map_object_set_cell_marker(obj, 1, def->arg.b.unk17);
                        map_object_play_spatial_sound(obj, 30);
                    }
                    if (obj->arg.b.unk38 == 0 && obj->animation_phase >= 0x1000 - speed) {
                        obj->action_state = 2;
                        obj->animation_id = 1;
                        obj->animation_phase = 0;
                        break;
                    }
                    obj->animation_phase += speed;
                    if (obj->animation_phase >= 4095) {
                        if (obj->arg.b.unk3a.bytes[1] == 0xff) {
                            if (def->arg.b.collision_sound_id != 0xff) {
                                map_object_play_spatial_sound(obj, def->arg.b.collision_sound_id + 496);
                            } else {
                                map_object_play_spatial_sound(obj, 30);
                            }
                            obj->animation_phase &= 0xfff;
                        } else {
                            obj->animation_phase = 0;
                            obj->action_state = 0;
                            map_object_set_cell_marker(obj, 0, def->arg.b.unk17);
                            break;
                        }
                    }
                    if (obj->animation_phase >= 2048 && obj->animation_phase < speed + 2048
                        && obj->arg.b.unk3a.bytes[1] == 0xff &&
                        def->arg.b.collision_sound_id != 0xff) {
                        map_object_play_spatial_sound(obj, def->arg.b.collision_sound_id + 496);
                    }
                    map_object_sample_world_vertex(obj, def->arg.b.unkc, &p);
                    hit = collision_query_world(p.vx, p.vy, p.vz, def->arg.h.unke, def->arg.h.unk10, 0x90);
                    if (hit == 0) {
                        map_object_sample_world_vertex(obj, def->arg.b.unkd, &p);
                        hit = collision_query_world(p.vx, p.vy, p.vz, def->arg.h.unke, def->arg.h.unk10,
                                                    0x90);
                    }
                    if (hit != 0) {
                        if (obj->arg.b.unk40 == 0) {
                            obj->arg.b.unk40 = 1;
                            effect_dispatch_magic_impact(hit, 0x80, NULL, 5000, 5, obj->arg.b.unk39,
                                                         def->arg.b.impact_magic_values[0],
                                                         def->arg.b.impact_magic_values[1],
                                                         def->arg.b.impact_magic_values[2],
                                                         def->arg.b.impact_magic_values[3], 0, 0, 0, 0, 0,
                                                         &p);
                        }
                    } else {
                        obj->arg.b.unk40 = 0;
                    }
                    break;
                case 2:
                    {
                        obj->animation_phase += 64;
                        if (obj->animation_phase >= 4095) {
                            obj->animation_phase = 0xfff;
                            if (obj->arg.b.unk38 == 0xff) {
                                obj->action_state = 3;
                                obj->animation_id = 1;
                                obj->animation_phase = 0xfff;
                            }
                        }
                        map_object_sample_world_vertex(obj, def->arg.b.unkc, &q);
                        hit = collision_query_world(q.vx, q.vy, q.vz, def->arg.h.unke, def->arg.h.unk10,
                                                    0x90);
                        if (hit == 0) {
                            map_object_sample_world_vertex(obj, def->arg.b.unkd, &q);
                            hit = collision_query_world(q.vx, q.vy, q.vz, def->arg.h.unke, def->arg.h.unk10,
                                                        0x90);
                        }
                        if (hit != 0) {
                            if (obj->arg.b.unk40 == 0) {
                                obj->arg.b.unk40 = 1;
                                effect_dispatch_magic_impact(hit, 0x80, NULL, 5000, 5, obj->arg.b.unk39,
                                                             def->arg.b.impact_magic_values[0],
                                                             def->arg.b.impact_magic_values[1],
                                                             def->arg.b.impact_magic_values[2],
                                                             def->arg.b.impact_magic_values[3], 0, 0, 0, 0, 0,
                                                             &q);
                            }
                        } else {
                            obj->arg.b.unk40 = 0;
                        }
                    }
                    break;
                case 3:
                    {
                        obj->animation_phase -= 64;
                        if (obj->animation_phase >= 0x8000) {
                            obj->action_state = 0;
                            obj->animation_phase = 0;
                        }
                        map_object_sample_world_vertex(obj, def->arg.b.unkc, &r);
                        hit = collision_query_world(r.vx, r.vy, r.vz, def->arg.h.unke, def->arg.h.unk10,
                                                    0x90);
                        if (hit == 0) {
                            map_object_sample_world_vertex(obj, def->arg.b.unkd, &r);
                            hit = collision_query_world(r.vx, r.vy, r.vz, def->arg.h.unke, def->arg.h.unk10,
                                                        0x90);
                        }
                        if (hit != 0) {
                            if (obj->arg.b.unk40 == 0) {
                                obj->arg.b.unk40 = 1;
                                effect_dispatch_magic_impact(hit, 0x80, NULL, 5000, 5, obj->arg.b.unk39,
                                                             def->arg.b.impact_magic_values[0],
                                                             def->arg.b.impact_magic_values[1],
                                                             def->arg.b.impact_magic_values[2],
                                                             def->arg.b.impact_magic_values[3], 0, 0, 0, 0, 0,
                                                             &r);
                            }
                        } else {
                            obj->arg.b.unk40 = 0;
                        }
                    }
                    break;
                }
            }
            break;
        case 87:
            switch (obj->action_state) {
            case 1:
                map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1], obj->arg.b.unk3c,
                                             obj->arg.b.unk39, obj->arg.b.unk3a.bytes[0], obj->arg.b.unk3d[0],
                                             obj->arg.b.unk3d[1], obj->angle.vy, 45);
                obj->action_state = 2;
                obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
                map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                break;
            case 2:
                obj->animation_phase += 256;
                if (obj->animation_phase >= 2048) {
                    obj->action_state = 3;
                }
                break;
            case 3:
                obj->animation_phase += 64;
                if (obj->animation_phase >= 4095) {
                    obj->animation_phase = 0;
                    obj->action_state = 0;
                    map_cell_copy_rotated_fields(obj->layer_mask,
                                                 obj->arg.b.unk3a.bytes[1] + obj->arg.b.unk3d[0],
                                                 obj->arg.b.unk3c, obj->arg.b.unk39,
                                                 obj->arg.b.unk3a.bytes[0], obj->arg.b.unk3d[0],
                                                 obj->arg.b.unk3d[1], obj->angle.vy, 45);
                    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
                }
                break;
            case 0:
                break;
            }
            break;
        case 90:
            switch (obj->action_state) {
            case 0:
                if (obj->arg.b.unk38 == 0) {
                    obj->action_state = 1;
                    obj->animation_phase = 0;
                } else {
                    s32 w;
                    s32 h;

                    switch (obj->angle.vy) {
                    case 0:
                    case 0x800:
                        w = obj->arg.b.unk3d[0];
                        h = obj->arg.b.unk3d[1];
                        break;
                    case 0x400:
                    case 0xc00:
                        w = obj->arg.b.unk3d[1];
                        h = obj->arg.b.unk3d[0];
                        break;
                    }
                    if (player_camera_within_map_region(obj->arg.b.unk39, obj->arg.b.unk3a.bytes[0], w, h,
                                                        obj->pos.vy) != 0) {
                        obj->arg.b.unk38 = 0;
                        obj->action_state = 1;
                        obj->animation_phase = 0;
                        map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                    }
                }
                break;
            case 1:
                if (collision_query_world(obj->pos.vx, obj->pos.vy, obj->pos.vz, 0x1130, 0xc80, 0xc0) == 0) {
                    obj->action_state = 2;
                    map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3a.bytes[1], obj->arg.b.unk3c,
                                                 obj->arg.b.unk39, obj->arg.b.unk3a.bytes[0],
                                                 obj->arg.b.unk3d[0], obj->arg.b.unk3d[1], obj->angle.vy, 45);
                    map_object_play_spatial_sound(obj, def->arg.b.sound_id);
                }
                break;
            case 2:
                if (obj->animation_phase < 2048) {
                    obj->animation_phase += 256;
                } else if (obj->animation_phase < 4095) {
                    obj->animation_phase += 64;
                } else {
                    obj->animation_phase = 0xfff;
                    obj->action_state = 9;
                }
                break;
            }
            break;
        case 82:
            {
                s32 speed;
                s32 hit;

                speed = obj->arg.b.unk3a.bytes[0] << 2;
                switch (obj->action_state) {
                case 0:
                    if (obj->arg.b.unk38 == 0) {
                        obj->action_state = 2;
                        obj->animation_id = 1;
                        obj->animation_phase = 0;
                        break;
                    }
                    if (obj->arg.b.unk3a.bytes[1] == 0xfe) {
                        break;
                    }
                    if (obj->arg.b.unk3a.bytes[1] == 0xff ||
                        player_camera_within_map_region(obj->arg.b.unk3a.bytes[1], obj->arg.b.unk3c,
                                                        obj->arg.b.unk3d[0],
                                                        obj->arg.b.unk3d[1], obj->pos.vy) != 0) {
                        obj->action_state = 1;
                        obj->animation_id = 0;
                        obj->animation_phase = 0;
                        obj->arg.b.unk40 = 0;
                        map_object_play_spatial_sound(obj, def->arg.b.collision_sound_id);
                    }
                    break;
                case 1:
                    {
                    VECTOR p;

                    if (obj->arg.b.unk3d[0] != 0xff) {
                        if (obj->animation_phase == 0) {
                            map_object_set_cell_marker(obj, 1, def->arg.b.unk17);
                            map_object_play_spatial_sound(obj, def->arg.b.collision_sound_id);
                        } else if (obj->animation_phase >= 1500 && obj->animation_phase < speed + 1500) {
                            map_object_play_spatial_sound(obj, 30);
                        }
                    }
                    if (obj->arg.b.unk38 == 0 && obj->animation_phase >= 0x1000 - speed) {
                        obj->action_state = 2;
                        obj->animation_id = 1;
                        obj->animation_phase = 0;
                        break;
                    }
                    obj->animation_phase += speed;
                    if (obj->animation_phase >= 4095) {
                        if (obj->arg.b.unk3d[0] != 0xff) {
                            obj->animation_phase = 0;
                            obj->action_state = 0;
                            map_object_set_cell_marker(obj, 0, def->arg.b.unk17);
                            break;
                        }
                        map_object_play_spatial_sound(obj, def->arg.b.collision_sound_id);
                        obj->animation_phase &= 0xfff;
                    }
                    map_object_sample_world_vertex(obj, def->arg.h.vertex_index, &p);
                    hit = collision_query_world(p.vx, p.vy, p.vz, def->arg.h.unke, def->arg.h.unk10, 0x90);
                    if (hit != 0) {
                        if (obj->arg.b.unk40 == 0) {
                            obj->arg.b.unk40 = 1;
                            effect_dispatch_magic_impact(hit, 0x80, NULL, 5000, 5, obj->arg.b.unk39,
                                                         def->arg.b.impact_magic_values[0],
                                                         def->arg.b.impact_magic_values[1],
                                                         def->arg.b.impact_magic_values[2],
                                                         def->arg.b.impact_magic_values[3], 0, 0, 0, 0, 0,
                                                         &p);
                        }
                    } else {
                        obj->arg.b.unk40 = 0;
                    }
                    }
                    break;
                case 2:
                    obj->animation_phase += 64;
                    if (obj->animation_phase >= 4095) {
                        obj->animation_phase = 0xfff;
                        if (obj->arg.b.unk38 == 0xff) {
                            obj->action_state = 3;
                            obj->animation_id = 1;
                            obj->animation_phase = 0xfff;
                        }
                    }
                    break;
                case 3:
                    obj->animation_phase -= 64;
                    if (obj->animation_phase >= 0x8000) {
                        obj->action_state = 0;
                        obj->animation_phase = 0;
                    }
                    break;
                }
            }
            break;
        case 85:
            {
                s32 speed;
                s32 hit;
                s32 step;

                speed = obj->arg.b.unk3a.bytes[0] << 3;
                switch (obj->action_state) {
                case 0:
                    if (obj->arg.b.unk38 == 0) {
                        obj->action_state = 2;
                        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
                        obj->animation_phase = 0;
                        break;
                    }
                    obj->action_state = 1;
                    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
                    obj->animation_phase = 0;
                    obj->arg.b.unk40 = 0;
                    map_object_play_spatial_sound(obj, def->arg.b.collision_sound_id + 496);
                    break;
                case 1:
                    {
                    VECTOR p;
                    VECTOR unused; /* never referenced; retail's frame reserves it */

                    if (obj->arg.b.unk38 == 0 && obj->animation_phase >= 0x1000 - speed) {
                        obj->action_state = 2;
                        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
                        obj->animation_phase = 0;
                        break;
                    }
                    obj->animation_phase += speed;
                    if (obj->animation_phase >= 4095) {
                        map_object_play_spatial_sound(obj, def->arg.b.collision_sound_id + 496);
                        obj->animation_phase &= 0xfff;
                    }
                    map_object_sample_world_vertex(obj, def->arg.h.vertex_index, &p);
                    hit = collision_query_world(p.vx, p.vy + 2048, p.vz, def->arg.h.unke, def->arg.h.unk10,
                                                0x90);
                    if (hit != 0) {
                        if (obj->arg.b.unk40 == 0) {
                            effect_dispatch_magic_impact(hit, 0x80, NULL, 5000, 5, obj->arg.b.unk39,
                                                         def->arg.b.impact_magic_values[0],
                                                         def->arg.b.impact_magic_values[1],
                                                         def->arg.b.impact_magic_values[2],
                                                         def->arg.b.impact_magic_values[3], 0, 0, 0, 0, 0,
                                                         &p);
                        }
                    } else {
                        obj->arg.b.unk40 = 0;
                    }
                    if (!(obj->arg.b.unk41[1] & 1)) {
                        step = def->arg.b.unk17 << 4;
                        if (obj->arg.b.unk41[2] != 0) {
                            if (obj->arg.b.unk3a.bytes[1] != obj->pos.vx >> 11 ||
                                obj->arg.b.unk3c != obj->pos.vz >> 11) {
                                obj->arg.b.unk41[2] = 0;
                            } else {
                                step = (step * ((obj->pos.vx - ((obj->arg.b.unk3a.bytes[1] << 11) + 1024)) +
                                                (obj->pos.vz - ((obj->arg.b.unk3c << 11) + 1024))) >> 10) + 8;
                            }
                        } else if (obj->arg.b.unk3d[0] == obj->pos.vx >> 11 &&
                                   obj->arg.b.unk3d[1] == obj->pos.vz >> 11) {
                            s32 dx;
                            s32 dz;

                            dx = ((obj->arg.b.unk3d[0] << 11) + 1024) - obj->pos.vx;
                            dz = ((obj->arg.b.unk3d[1] << 11) + 1024) - obj->pos.vz;
                            if (dx <= 0 && dz <= 0) {
                                obj->arg.b.unk41[2] = 1;
                                if (!(obj->arg.b.unk41[1] & 1)) {
                                    obj->arg.b.unk41[1]++;
                                } else {
                                    obj->arg.b.unk41[1]--;
                                }
                            }
                            step = (step * (dx + dz) >> 10) + 4;
                        }
                    } else {
                        step = -(def->arg.b.unk17 << 4);
                        if (obj->arg.b.unk41[2] != 0) {
                            if (obj->arg.b.unk3d[0] != obj->pos.vx >> 11 ||
                                obj->arg.b.unk3d[1] != obj->pos.vz >> 11) {
                                obj->arg.b.unk41[2] = 0;
                            } else {
                                step = -((def->arg.b.unk17 << 4) *
                                         ((((obj->arg.b.unk3d[0] << 11) + 1024) - obj->pos.vx) +
                                          (((obj->arg.b.unk3d[1] << 11) + 1024) - obj->pos.vz)) >> 10) - 8;
                            }
                        } else if (obj->arg.b.unk3a.bytes[1] == obj->pos.vx >> 11 &&
                                   obj->arg.b.unk3c == obj->pos.vz >> 11) {
                            s32 dx;
                            s32 dz;

                            dx = obj->pos.vx - ((obj->arg.b.unk3a.bytes[1] << 11) + 1024);
                            dz = obj->pos.vz - ((obj->arg.b.unk3c << 11) + 1024);
                            if (dx <= 0 && dz <= 0) {
                                obj->arg.b.unk41[2] = 1;
                                if (!(obj->arg.b.unk41[1] & 1)) {
                                    obj->arg.b.unk41[1]++;
                                } else {
                                    obj->arg.b.unk41[1]--;
                                }
                            }
                            step = -(-step * (dx + dz) >> 10) - 4;
                        }
                    }
                    if (!(obj->arg.b.unk41[1] & 2)) {
                        obj->pos.vz += step;
                    } else {
                        obj->pos.vx += step;
                    }
                    }
                    break;
                case 2:
                    obj->animation_phase += 64;
                    if (obj->animation_phase >= 4095) {
                        obj->animation_phase = 0xfff;
                        if (obj->arg.b.unk38 == 0xff) {
                            obj->action_state = 3;
                            obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
                            obj->animation_phase = 0xfff;
                        }
                    }
                    break;
                case 3:
                    obj->animation_phase -= 64;
                    if (obj->animation_phase >= 0x8000) {
                        obj->action_state = 0;
                        obj->animation_phase = 0;
                    }
                    break;
                }
            }
            break;
        case 86:
            switch (obj->action_state) {
            case 0:
                if (obj->arg.b.unk39 == 0) {
                    obj->action_state = 2;
                    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
                    obj->arg.b.unk38 = 0;
                    obj->layer_mask = 0;
                } else {
                    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
                    obj->arg.b.unk38 = 0x80;
                    obj->action_state = 1;
                    obj->layer_mask = 2;
                }
                break;
            case 1:
                if (obj->arg.b.unk39 == 0) {
                    obj->action_state = 2;
                }
                break;
            case 2:
                obj->scale.vx -= 128;
                obj->scale.vy -= 128;
                obj->scale.vz -= 128;
                if (obj->scale.vx <= 0) {
                    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
                    obj->arg.b.unk38 = 0;
                    obj->layer_mask = 0;
                    if (obj->arg.b.unk39 == 0xff) {
                        obj->action_state = 3;
                    }
                }
                break;
            case 3:
                obj->layer_mask = 2;
                obj->scale.vx += 256;
                obj->scale.vy += 256;
                obj->scale.vz += 256;
                if (obj->scale.vx >= 4096) {
                    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
                    obj->action_state = 0;
                    obj->arg.b.unk38 = 0x80;
                }
                break;
            case 9:
                break;
            }
            break;
        case 231:
            if (player_camera_within_map_region(obj->arg.b.unk38, obj->arg.b.unk39, obj->arg.b.unk3a.bytes[0],
                                                obj->arg.b.unk3a.bytes[1], obj->pos.vy) != 0) {
                if (obj->arg.b.unk40 == 0) {
                    CVECTOR c = {0x80, 0x80, 0x80, 0};
                    s32 n = 0x18c;
                    MapObject *o;

                    render_frames_with_color_overlay(0x82, 0, 0, 0);
                    render_frames_with_color_overlay(0x82, 0, 0x1000, 0x80);
                    o = map_objects_slots.objects;
                    for (; n != 0; n--, o++) {
                        if (o->action == 0xe7) {
                            o->arg.b.unk40 = 1;
                        }
                    }
                    map_cell_add_layer_occupancy(cur_avatar_status.pos.vx, cur_avatar_status.pos.vz, 800, -1);
                    cur_avatar_status.pos.vx = (obj->arg.b.unk3c << 11) + 1024;
                    cur_avatar_status.pos.vz = (obj->arg.b.unk3d[0] << 11) + 1024;
                    cur_avatar_status.map_layer_offset = obj->arg.b.unk3d[1] != 1 ? 5 : 0;
                    cur_avatar_status.camera_rotation_target.vy = -(obj->arg.b.unk3f << 4);
                    player_sync_position_to_map();
                    cur_avatar_status.camera_rotation.vy = cur_avatar_status.camera_rotation_target.vy
                        + cur_avatar_status.reaction_rotation_offset_y +
                                             cur_avatar_status.view_rotation_offset_y
                                                 + cur_avatar_status.camera_yaw_offset;
                    render_frames_with_color_overlay(0x82, 0x1000, 0x1000, 0);
                    cd_request_wait_idle();
                    render_frames_with_color_overlay(0x82, 0x1000, 0, -128);
                    render_set_color_overlay(0xff, 0, 0, 0);
                }
            } else {
                obj->arg.b.unk40 = 0;
            }
            obj->animation_phase = (obj->animation_phase + 64) & 0xfff;
            break;
        case 235:
            if (obj->arg.b.unk3f == 0) {
                break;
            }
            if (obj->arg.b.unk38 != 0xff) {
                if (player_camera_within_map_region(obj->pos.vx >> 11, obj->pos.vz >> 11, 1, 1,
                                                    obj->pos.vy) != 0) {
                    if (obj->arg.b.unk40 == 0) {
                        MapObject *o;
                        s32 n = 0x18c;
                        u8 x;
                        u8 z;
                        u8 y;
                        u8 yaw;
                        u8 area;
                        u8 area3;
                        u8 area4;

                        o = map_objects_slots.objects;
                        for (; n != 0; n--, o++) {
                            if (o->action == 0xeb) {
                                o->arg.b.unk40 = 1;
                            }
                        }
                        x = obj->arg.b.unk3a.bytes[1];
                        z = obj->arg.b.unk3c;
                        y = obj->arg.b.unk3d[0];
                        yaw = obj->arg.b.unk3d[1];
                        render_frames_with_color_overlay(1, 0, 0x1000, 0x100);
                        actor_disable_type3_transition_actors();
                        area = obj->arg.b.unk38;
                        area3 = obj->arg.b.unk39;
                        area4 = obj->arg.b.unk3a.bytes[0];
                        do {
                            cd_request_yield();
                            resource_advance_transition();
                        } while ((s16)asset_status.loading != 0);
                        if (area != asset_status.active_resource_ids[0]) {
                            resource_request_transition(area, area, area, 0xff, 0xff, 0x7f, 0x7f, 0x7f);
                        } else {
                            resource_request_transition(0xff, 0xff, area, 0xff, 0xff, 0x7f, 0x7f, 0x7f);
                            cur_avatar_status.force_actor_lifecycle_refresh = 1;
                        }
                        do {
                            cd_request_yield();
                            resource_advance_transition();
                        } while ((s16)asset_status.loading != 0);
                        cd_request_wait_idle();
                        cur_avatar_status.reaction_mode = 0;
                        cur_avatar_status.view_rotation_offset_z = 0;
                        cur_avatar_status.view_rotation_offset_y = 0;
                        cur_avatar_status.view_rotation_offset_x = 0;
                        cur_avatar_status.camera_rotation = cur_avatar_status.camera_rotation_target;
                        cur_avatar_status.pos.vx = (x << 11) + 1024;
                        cur_avatar_status.pos.vz = (z << 11) + 1024;
                        cur_avatar_status.pos.vy = -(y << 7);
                        cur_avatar_status.camera_rotation.vy = cur_avatar_status.camera_rotation_target.vy =
                            -(yaw << 4);
                        render_frames_with_color_overlay(1, 0x1000, 0x1000, 0);
                        cd_request_wait_idle();
                        render_frames_with_color_overlay(1, 0x1000, 0, -256);
                        resource_request_transition(0xff, 0xff, 0xff, area3, area4, 0x7f, 0x7f, 0x7f);
                    }
                } else {
                    obj->arg.b.unk40 = 0;
                }
            }
            if (asset_status.active_resource_ids[0] == 24) {
                if (obj->object_id == 0x144) {
                    obj->angle.vy += 128;
                }
                if (obj->object_id == 0x145) {
                    obj->angle.vy += 256;
                }
            }
            break;
        case 234:
            if (player_camera_within_map_region(obj->arg.b.unk38, obj->arg.b.unk39, obj->arg.b.unk3a.bytes[0],
                                                obj->arg.b.unk3a.bytes[1], obj->pos.vy) != 0) {
                if (obj->arg.b.unk40 == 0) {
                    MapObject *o;
                    s32 n = 0x18c;

                    o = map_objects_slots.objects;
                    for (; n != 0; n--, o++) {
                        if (o->action == 0xe7) {
                            o->arg.b.unk40 = 1;
                        }
                    }
                    map_cell_add_layer_occupancy(cur_avatar_status.pos.vx, cur_avatar_status.pos.vz, 800, -1);
                    translate_player_effects_and_actors(obj->arg.sb.cell_dx << 11, 0,
                                                        obj->arg.sb.cell_dz << 11);
                    map_cell_add_layer_occupancy(cur_avatar_status.pos.vx, cur_avatar_status.pos.vz, 800, 1);
                }
            } else {
                obj->arg.b.unk40 = 0;
            }
            break;
        case 232:
            if (player_camera_within_map_region(obj->arg.b.unk38, obj->arg.b.unk39, obj->arg.b.unk3a.bytes[0],
                                                obj->arg.b.unk3a.bytes[1], obj->pos.vy) != 0) {
                if (obj->arg.b.unk40 == 0) {
                    CVECTOR c = {0x80, 0x80, 0x80, 0};
                    s32 n = 0x18c;
                    MapObject *o;

                    render_zoom_screen_transition(&c.r, 320, 240, 1);
                    o = map_objects_slots.objects;
                    for (; n != 0; n--, o++) {
                        if (o->action == 0xe8) {
                            o->arg.b.unk40 = 1;
                        }
                    }
                    map_cell_add_layer_occupancy(cur_avatar_status.pos.vx, cur_avatar_status.pos.vz, 800, -1);
                    cur_avatar_status.pos.vx = (obj->arg.b.unk3c << 11) + 1024;
                    cur_avatar_status.pos.vz = (obj->arg.b.unk3d[0] << 11) + 1024;
                    cur_avatar_status.map_layer_offset = obj->arg.b.unk3d[1] != 1 ? 5 : 0;
                    cur_avatar_status.camera_rotation_target.vy = -(obj->arg.b.unk3f << 4);
                    player_sync_position_to_map();
                    cur_avatar_status.camera_rotation.vy = cur_avatar_status.camera_rotation_target.vy
                        + cur_avatar_status.reaction_rotation_offset_y +
                                             cur_avatar_status.view_rotation_offset_y
                                                 + cur_avatar_status.camera_yaw_offset;
                    render_zoom_screen_transition(&c.r, 320, 240, -1);
                }
            } else if (obj->arg.b.unk40 != 0xff) {
                obj->arg.b.unk40 = 0;
            }
            obj->animation_phase = (obj->animation_phase + 64) & 0xfff;
            break;
        case 224:
            if (player_camera_within_map_region(obj->pos.vx >> 11, obj->pos.vz >> 11, obj->arg.b.unk38,
                                                obj->arg.b.unk39, obj->pos.vy) != 0) {
                resource_request_transition(obj->arg.b.unk3a.bytes[0], obj->arg.b.unk3a.bytes[1],
                                            obj->arg.b.unk3c, obj->arg.b.unk3d[0], obj->arg.b.unk3d[1],
                                            obj->arg.sb.shift_x, obj->arg.sb.shift_z, obj->arg.sb.shift_y);
            }
            break;
        case 225:
            if (player_camera_within_map_region(obj->pos.vx >> 11, obj->pos.vz >> 11, obj->arg.b.unk38,
                                                obj->arg.b.unk39, obj->pos.vy) != 0) {
                if (obj->arg.b.unk40 == 0) {
                    if (!(obj->arg.b.unk3a.bytes[0] & 0x80)) {
                        obj->arg.b.unk40 = 1;
                    }
                    switch (obj->arg.b.unk3a.bytes[0] & 0xf) {
                    case 0:
                        asset_status.handlers->region_trigger(obj);
                        break;
                    case 1:
                        map_object_apply_marker_signal(obj->arg.b.unk3a.bytes[1]);
                        break;
                    case 2:
                        cur_evt_state.unkab[obj->arg.b.unk3a.bytes[1]] = obj->arg.b.unk3c;
                        break;
                    }
                }
            } else {
                obj->arg.b.unk40 = 0;
            }
            break;
        case 227:
            if (player_camera_within_map_region(obj->pos.vx >> 11, obj->pos.vz >> 11, obj->arg.b.unk38,
                                                obj->arg.b.unk39, 0x8000) != 0) {
                scene_display_sys.view_range = obj->arg.b.unk3a.bytes[0];
                scene_display_sys.unk15996 = obj->arg.b.unk3a.bytes[1];
            }
            break;
        case 228:
            {
                u8 *movie;

                movie = &movie_state.movie_id;
                if (*movie == 0xff) {
                    if (player_camera_within_map_region(obj->pos.vx >> 11, obj->pos.vz >> 11,
                                                        obj->arg.b.unk38, obj->arg.b.unk39, 0x8000) != 0) {
                        movie_state.state = 1;
                        *movie = obj->arg.b.unk3a.bytes[0];
                    }
                } else if (*movie == obj->arg.b.unk3a.bytes[0]) {
                    if (player_camera_within_map_region(obj->pos.vx >> 11, obj->pos.vz >> 11,
                                                        obj->arg.b.unk38, obj->arg.b.unk39, 0x8000) == 0) {
                        if (movie_state.state == 0) {
                            *movie = 0xff;
                        }
                        if (movie_state.state == 16) {
                            *movie = 0xff;
                        }
                    }
                }
            }
            break;
        case 230:
            {
                MapObject *o;
                s32 n;

                if (player_camera_within_map_region(obj->pos.vx >> 11, obj->pos.vz >> 11, obj->arg.b.unk38,
                                                    obj->arg.b.unk39, obj->pos.vy) != 0) {
                    if (obj->arg.b.unk40 == 0) {
                        n = obj->arg.b.unk3c;
                        obj->arg.b.unk40 = 1;
                        o = &map_objects_slots.objects[obj->arg.h.unk3a];
                        do {
                            o->render_depth_offset += obj->arg.b.unk3d[0];
                            n--;
                            o++;
                        } while (n != 0);
                    }
                } else {
                    if (obj->arg.b.unk40 == 1) {
                        o = &map_objects_slots.objects[obj->arg.h.unk3a];
                        n = obj->arg.b.unk3c;
                        do {
                            o->render_depth_offset -= obj->arg.b.unk3d[0];
                            n--;
                            o++;
                        } while (n != 0);
                    }
                    obj->arg.b.unk40 = 0;
                }
            }
            break;
        case 88:
            switch (obj->action_state) {
            case 1:
                switch (obj->arg.b.unk38) {
                case 0:
                    obj->action_state = 2;
                    map_object_play_spatial_sound(obj, 20);
                    break;
                case 1:
                    obj->action_state = 3;
                    map_object_play_spatial_sound(obj, 20);
                    break;
                }
                map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3c + obj->arg.b.unk3d[1],
                                             obj->arg.b.unk3d[0], obj->arg.b.unk3a.bytes[0],
                                             obj->arg.b.unk3a.bytes[1], obj->arg.b.unk3d[1], obj->arg.b.unk3f,
                                             obj->angle.vy, 45);
                break;
            case 2:
                obj->animation_phase -= 64;
                if ((s16)obj->animation_phase <= 0) {
                    obj->action_state = 99;
                    obj->animation_phase = 0;
                    map_cell_copy_rotated_fields(obj->layer_mask, obj->arg.b.unk3c, obj->arg.b.unk3d[0],
                                                 obj->arg.b.unk3a.bytes[0], obj->arg.b.unk3a.bytes[1],
                                                 obj->arg.b.unk3d[1], obj->arg.b.unk3f, obj->angle.vy, 45);
                }
                break;
            case 3:
                obj->animation_phase += 64;
                if (obj->animation_phase >= 4096) {
                    obj->animation_phase = 0xfff;
                    obj->action_state = 99;
                }
                break;
            }
            break;
        case 89:
            {
                MapLayer *layer;

                switch (obj->action_state) {
                case 1:
                    obj->action_state = 2;
                    obj->arg.h.unk40 = obj->arg.h.unk3a;
                    obj->layer_mask = obj->arg.b.unk41[1];
                    break;
                case 2:
                    if (obj->arg.h.unk40-- == 0) {
                        obj->action_state = 3;
                        {
                            MapCell *row = map_world.cells[obj->pos.vz >> 11];

                            layer = row[obj->pos.vx >> 11].layer;
                        }
                        if (obj->layer_mask != 1) {
                            layer++;
                        }
                        layer->collision_shape_id = 0x74;
                    }
                    break;
                case 3:
                    obj->lighting_blend -= 256;
                    if ((s16)obj->lighting_blend <= 0) {
                        obj->lighting_blend = 0;
                        obj->action_state = 4;
                        obj->arg.h.unk40 = obj->arg.h.unk3c;
                    }
                    break;
                case 4:
                    if (obj->arg.h.unk40-- == 0) {
                        obj->action_state = 5;
                    }
                    break;
                case 5:
                    obj->lighting_blend += 256;
                    if (obj->lighting_blend >= 4096) {
                        obj->lighting_blend = 0x1000;
                        obj->action_state = 0;
                        {
                            MapCell *row = map_world.cells[obj->pos.vz >> 11];

                            layer = row[obj->pos.vx >> 11].layer;
                        }
                        if (obj->layer_mask != 1) {
                            layer++;
                        }
                        layer->collision_shape_id = 0x75;
                        obj->layer_mask = 0;
                    }
                    break;
                }
            }
            break;
        case 17:
            {
                MapObject *o;
                static SVECTOR from = {0, -100, 300, 0};
                static SVECTOR to = {0, 0, 64, 0};

                o = &map_objects_slots.objects[obj->arg.b.unk39 + 380];
                if (obj->action_state != 0 && o->object_id == 0xff) {
                    obj->arg.b.unk38 = 0xff;
                    obj->action_state = 0;
                    (map_objects_slots.objects + obj->arg.b.unk3a.bytes[1])->arg.b.unk38 &=
                        ~obj->arg.b.unk3a.bytes[0];
                }
                if (map_object_step_offset_motion(obj, o, &from, &to, 0, 20) != 0) {
                    (map_objects_slots.objects + obj->arg.b.unk3a.bytes[1])->arg.b.unk38 |=
                        obj->arg.b.unk3a.bytes[0];
                }
            }
            break;
        case 24:
            {
                MapObject *o;
                static SVECTOR from = {0, -1536, 400, 0};
                static SVECTOR to = {0, -1280, 0, 0};
                MapObject *sw;

                o = &map_objects_slots.objects[obj->arg.b.unk39 + 380];
                if (o->object_id == 0x86 &&
                    (asset_status.active_resource_ids[0] == 23 ||
                     ((s16)asset_status.loading == 1 && asset_status.requested_resource_ids[0] == 23))) {
                    to.vy = -1152;
                }
                if (obj->action_state != 0 && o->object_id == 0xff) {
                    obj->arg.b.unk38 = 0xff;
                    obj->action_state = 0;
                    sw = map_objects_slots.objects + obj->arg.b.unk3a.bytes[1];
                    if (obj->arg.b.unk3d[0] != 0xff) {
                        sw->arg.b.unk38 &= ~obj->arg.b.unk3d[0];
                    } else {
                        sw->arg.b.unk38 &= ~obj->arg.b.unk3a.bytes[0];
                    }
                }
                if (map_object_step_offset_motion(obj, o, &from, &to, 0, 20) != 0) {
                    (map_objects_slots.objects + obj->arg.b.unk3a.bytes[1])->arg.b.unk38 |=
                        obj->arg.b.unk3a.bytes[0];
                }
            }
            break;
        case 26:
            {
                MapObject *o;
                static SVECTOR from = {0, -100, 300, 0};
                static SVECTOR to = {0, 0, 64, 0};
                MapObject *sw;

                o = &map_objects_slots.objects[obj->arg.b.unk39 + 350];
                if (map_object_step_offset_motion(obj, o, &from, &to, 0, 20) != 0) {
                    sw = map_objects_slots.objects + obj->arg.b.unk3a.bytes[1];
                    o->arg.b.unk38 = 0;
                    sw->arg.b.unk38 |= obj->arg.b.unk3a.bytes[0];
                    obj->action_state = 3;
                }
                switch (obj->action_state) {
                case 3:
                    obj->lighting_override_index = 50;
                    obj->render_mode = (obj->render_mode & 0xf8) | 5;
                    o->lighting_override_index = 50;
                    o->render_mode = (o->render_mode & 0xf8) | 5;
                    obj->action_state = 4;
                    break;
                case 4:
                    obj->lighting_blend += 256;
                    o->lighting_blend += 256;
                    if (obj->lighting_blend >= 4095) {
                        obj->lighting_blend = 0xfff;
                        o->lighting_blend = 0xfff;
                        obj->action_state = 5;
                    }
                    break;
                case 5:
                    obj->object_id = 0xff;
                    o->object_id = 0xff;
                    obj->action_state = 99;
                    break;
                }
            }
            break;
        case 49:
            obj->angle.vz -= 32;
            break;
        case 50:
            {
                Actor *e;

                e = NULL;
                if (obj->arg.h.unk3a != 0xffff) {
                    e = &actor_status.objects[obj->arg.h.unk3a];
                }
                if (obj->action_state == 0) {
                    if (e != NULL) {
                        obj->animation_phase = (e->animation_phase + obj->arg.h.unk3c) & 0xfff;
                    } else {
                        obj->animation_phase = (obj->animation_phase + obj->arg.h.unk38) & 0xfff;
                    }
                }
            }
            break;
        case 16:
            obj->angle.vy += 128;
            obj->pos.vy = (rsin(obj->angle.vy) >> 6) + obj->arg.w.unk40;
            break;
        case 18:
        case 22:
            if (obj->arg.w.unk40 - (s32)cdrom_ctl.frames < 0) {
                obj->arg.w.unk40 = cdrom_ctl.frames + 30;
            }
            break;
        case 96:
            switch (obj->action_state) {
            case 0:
                {
                    s32 floor;

                    floor = collision_probe_floor_height(obj->pos.vx, obj->pos.vy, obj->pos.vz,
                                                         def->collision_radius, def->collision_height);
                    obj->layer_mask = map_world.collision_layer_offset == 0 ? 1 : 2;
                    obj->pos.vy += obj->arg.sh.motion_velocity;
                    obj->arg.sh.motion_velocity += 20;
                    if (obj->pos.vy >= floor) {
                        obj->pos.vy = floor;
                        obj->arg.sh.motion_velocity = 16;
                        obj->action_state = 1;
                    }
                }
                break;
            case 1:
                obj->angle.vx += obj->arg.sh.motion_velocity;
                obj->arg.sh.motion_velocity += 16;
                if (obj->angle.vx >= 1024) {
                    obj->angle.vx = 0x400;
                    obj->action_state = 99;
                }
                break;
            }
            break;
        case 97:
            if (obj->action_state == 0) {
                s32 floor;

                floor = collision_probe_floor_height(obj->pos.vx, obj->pos.vy, obj->pos.vz,
                                                     def->collision_radius, def->collision_height);
                obj->layer_mask = map_world.collision_layer_offset == 0 ? 1 : 2;
                obj->pos.vy += 20;
                obj->angle.vy = (obj->angle.vy + 256) & 0xfff;
                if (obj->pos.vy >= floor) {
                    obj->pos.vy = floor;
                    obj->action_state = 99;
                }
            }
            break;
        case 98:
            if (obj->action_state < 2) {
                s32 floor;
                s32 ang;

                floor = collision_probe_floor_height(obj->pos.vx, obj->pos.vy, obj->pos.vz,
                                                     def->collision_radius, def->collision_height);
                obj->layer_mask = map_world.collision_layer_offset == 0 ? 1 : 2;
                obj->pos.vy += obj->arg.sh.motion_velocity;
                effect_spawn_at_lower_bound(&obj->pos, 0x1000, 6000, 300);
                ang = obj->angle.vx;
                obj->angle.vx = (obj->action_state == 0 ? ang + 160 : ang - 160) & 0xfff;
                obj->arg.sh.motion_velocity += 30;
                if (obj->arg.sh.motion_velocity >= 0 && obj->pos.vy >= floor) {
                    if (obj->arg.sh.motion_velocity < 80) {
                        obj->pos.vy = floor;
                        obj->action_state = 2;
                    } else {
                        obj->arg.sh.motion_velocity = -(obj->arg.sh.motion_velocity >> 1);
                        obj->action_state = obj->action_state == 0;
                    }
                }
            } else if (obj->action_state == 2) {
                obj->angle.vx = angle_approach(obj->angle.vx, obj->angle.pad, 160);
                if (obj->angle.vx == obj->angle.pad) {
                    obj->action_state = 99;
                }
            }
            break;
        default:
            asset_status.handlers->update_map_object();
            break;
        case 229:
        case 233:
            break;
        }
    } while (obj++, --i != 0);
    map_objects_slots.current = NULL;
}
