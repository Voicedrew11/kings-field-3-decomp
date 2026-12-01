/*
 * GAME.EXE: effect_construct_record, which makes a record of a kind (its
 * MagicRecord index); it uses the wrapper's effect_trail_next_slot and
 * effect_sound_cooldown_time.
 * Part of GAME.EXE object game.effect_runtime (src/units/game/effect_runtime.c).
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

/*
 * Makes a record of the given kind (its MagicRecord index) from a free one
 * (NULL when none is free): damage_multiplier_tenths and type are stored, pos
 * and vel are copied (vel may be NULL). Each kind sets its model, size, life
 * and payload; some read further arguments after vel through &vel (callers
 * pass 5 to 12 arguments). Unknown kinds free the record again. The first
 * three arguments arrive as int and are narrowed at entry.
 */
ADDRESS(0x80053c84, 0x1ec8)
Effect *effect_construct_record(int damage_multiplier_tenths_in, int type_in, int kind_in, VECTOR *pos,
                                SVECTOR *vel, ...)
{
    u8 damage_multiplier_tenths = damage_multiplier_tenths_in;
    u8 type = type_in;
    u8 kind = kind_in;
    Effect *obj;
    s32 *args;
    EffectTrailRow *trail;
    VECTOR p;
    s32 i;
    s32 n;

    args = (s32 *)&vel;
    obj = effect_pool_find_free();
    if (obj == NULL) {
        goto end;
    }
    obj->type = type;
    obj->kind = kind;
    if (pos != NULL) {
        obj->pos = *pos;
    }
    obj->layer_mask = 3;
    if (vel != NULL) {
        obj->vel = *vel;
    } else {
        obj->vel.vx = obj->vel.vy = obj->vel.vz = 0;
    }
    obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
    obj->phase = 0;
    obj->damage_multiplier_tenths = damage_multiplier_tenths;
    obj->angle.vx = obj->angle.vy = obj->angle.vz = 0;
    obj->animation_phase = 0;
    obj->unk5 = 0;
    obj->render_flags = 1;
    if ((obj->type & 0x40) && cur_avatar_status.reaction_mode == 1) {
        obj->cooldown = 8;
    } else {
        obj->cooldown = 1;
    }
    obj->lighting_blend = 0;
    obj->render_mode = 0;
    obj->lighting_override_index = 0xff;
    obj->updates_remaining = -1;
    if (obj->vel.vx * obj->vel.vx + obj->vel.vy * obj->vel.vy + obj->vel.vz * obj->vel.vz > 810000) {
        obj->midpoint_collision_enabled = 1;
    } else {
        obj->midpoint_collision_enabled = 0;
    }
    obj->clut_offset = 0;
    switch (obj->kind) {
    case 86:
        effect_pool_initialize_scaled(obj, 9, 0x1000, 5);
        obj->clut_offset = 0x80;
        obj->cooldown = 3;
        goto common0;
    case 40:
        effect_pool_initialize_scaled(obj, 9, 0x1000, 5);
        obj->clut_offset = 0x80;
        goto common0;
    case 62:
        effect_pool_initialize_scaled(obj, 0x3b, 0x1000, 5);
        obj->clut_offset = 0x40;
        effect_play_spatial_sound(obj, 0x31);
        goto common0;
    case 0:
        effect_pool_initialize_scaled(obj, 9, 0x1000, 5);
        obj->clut_offset = 0x40;
        effect_play_spatial_sound(obj, 0x31);
    common0:
        obj->updates_remaining = 50;
        obj->midpoint_collision_enabled = 1;
        break;
    case 100:
        obj->render_flags = 0;
        obj->render_mode = 5;
        obj->animation_id = 0;
        obj->arg.h.unk44 = 0;
        obj->arg.h.unk46 = 0;
        obj->updates_remaining = 250;
        break;
    case 47:
        effect_pool_initialize_scaled_world(obj, 0x40, 0x1000, 5);
        obj->updates_remaining = 50;
        obj->clut_offset = 0;
        obj->midpoint_collision_enabled = 1;
        obj->angle.vx = ratan2(obj->vel.vy, fixed_vector2_length(obj->vel.vx, obj->vel.vz));
        obj->angle.vy = ratan2(obj->vel.vz, obj->vel.vx) - 1024;
        obj->angle.vz = 0;
        obj->arg.h.unk44 = 0;
        break;
    case 48:
        effect_pool_initialize_scaled_world(obj, 0x41, 0x100, 5);
        obj->updates_remaining = 50;
        obj->angle.vx = ratan2(obj->vel.vy, fixed_vector2_length(obj->vel.vx, obj->vel.vz));
        obj->angle.vz = 0;
        obj->angle.vy = ratan2(obj->vel.vz, obj->vel.vx) - 1024;
        obj->clut_offset = 0x140;
        break;
    case 1:
        obj->render_flags = 1;
        obj->render_mode = 5;
        obj->base_render_id = 40;
        obj->render_id = 40;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x1000;
        obj->animation_id = 0;
        obj->scale.vx = 2000;
        obj->scale.vy = 10;
        obj->scale.vz = 2000;
        obj->angle = *(SVECTOR *)args[1];
        obj->angle.vx = 0;
        obj->angle.vz = 0;
        obj->vel.vy = 0;
        obj->arg.h.unk44 = 0;
        obj->updates_remaining = 120;
        obj->clut_offset = 0;
        obj->midpoint_collision_enabled = 1;
        effect_play_spatial_sound(obj, 0x31);
        break;
    case 108:
        obj->render_flags = 1;
        obj->render_mode = 5;
        obj->base_render_id = 0x38;
        obj->render_id = 0x38;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x1000;
        obj->animation_id = 0;
        obj->scale.vx = 4000;
        obj->scale.vy = 0x100;
        obj->scale.vz = 4000;
        obj->angle.vy = args[1];
        obj->angle.vx = 0;
        obj->angle.vz = 0;
        obj->arg.h.unk44 = 0;
        obj->updates_remaining = 50;
        obj->clut_offset = 0;
        obj->vel.vx = 0;
        obj->vel.vy = 0;
        obj->vel.vz = 0;
        break;
    case 2:
        effect_pool_initialize_scaled(obj, 9, 7000, 5);
        obj->vel.vx += (rand() >> 8) - 64;
        obj->vel.vy += (rand() >> 8) - 64;
        obj->vel.vz += (rand() >> 8) - 64;
        obj->arg.b.unk44 = args[1];
        obj->updates_remaining = 80;
        obj->cooldown = 3;
        obj->clut_offset = 0x40;
        if (args[2] == 2) {
            effect_play_spatial_sound(obj, 0x2d);
        }
        break;
    case 3:
        effect_pool_initialize_scaled(obj, 0x45, 0x1000, 5);
        obj->updates_remaining = 12;
        obj->scale.vy = 0;
        obj->clut_offset = 0x40;
        break;
    case 75:
        effect_pool_initialize_scaled_world(obj, 0x44, 0x1400, 5);
        obj->angle = cur_avatar_status.camera_rotation;
        obj->midpoint_collision_enabled = 1;
        obj->updates_remaining = 100;
        obj->cooldown = 5;
        obj->arg.b.unk44 = 0;
        obj->clut_offset = 0;
        effect_play_spatial_sound(obj, 0x66);
        break;
    case 51:
        obj->clut_offset = 0;
        goto common6;
    case 6:
        obj->clut_offset = 0x40;
    common6:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->base_render_id = 15;
        obj->render_id = 15;
        obj->arg.b.unk44 = 0;
        obj->updates_remaining = 70;
        effect_play_spatial_sound(obj, 0x32);
        break;
    case 76:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->base_render_id = 15;
        obj->render_id = 15;
        obj->updates_remaining = 80;
        obj->clut_offset = 0x80;
        effect_play_spatial_sound(obj, 0x36);
        break;
    case 52:
        effect_pool_initialize_scaled_world(obj, 0x3d, 3600, 5);
        obj->scale.vx = 0x1400;
        obj->scale.vz = 0x1400;
        obj->updates_remaining = 70;
        obj->clut_offset = 0x100;
        break;
    case 15:
        /* args[2] (0 or 1) is read once for the size, the yaw and the sound. */
        n = args[2];
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->base_render_id = 8;
        obj->render_id = 8;
        obj->render_mode = 5;
        obj->updates_remaining = 50;
        obj->scale.vy = 3200;
        obj->arg.b.unk44 = 0;
        obj->midpoint_collision_enabled = 1;
        obj->clut_offset = 0x40;
        obj->scale.vx = n * 2000 + 3200;
        obj->scale.vz = n * 2000 + 3200;
        obj->angle.vy = n << 11;
        if (n == 0) {
            effect_play_spatial_sound(obj, 0x96);
        }
        break;
    case 39:
        effect_pool_initialize_scaled_world(obj, 0x24, 0x400, 5);
        obj->clut_offset = 0x80;
        obj->updates_remaining = 50;
        obj->midpoint_collision_enabled = 1;
        obj->arg.h.unk44 = 20;
        obj->pos.vy -= 200;
        break;
    case 38:
        effect_pool_initialize_scaled_world(obj, 0x24, 0x400, 5);
        obj->clut_offset = 0x40;
        obj->updates_remaining = 50;
        obj->midpoint_collision_enabled = 1;
        obj->arg.h.unk44 = 20;
        obj->pos.vy -= 200;
        break;
    case 102:
        effect_pool_initialize_scaled(obj, 10, 0xc00, 5);
        obj->updates_remaining = 50;
        obj->midpoint_collision_enabled = 1;
        effect_play_spatial_sound(obj, 0x31);
        break;
    case 58:
        effect_pool_initialize_scaled(obj, 10, 0xc00, 5);
        obj->updates_remaining = 50;
        obj->midpoint_collision_enabled = 1;
        obj->clut_offset = 0x40;
        effect_play_spatial_sound(obj, 100);
        break;
    case 21:
        effect_pool_initialize_scaled(obj, 0x37, 0x1800, 5);
        obj->updates_remaining = 120;
        obj->midpoint_collision_enabled = 1;
        obj->arg.h.unk44 = 0;
        obj->clut_offset = 0x40;
        effect_play_spatial_sound(obj, 0x9a);
        break;
    case 50:
        effect_pool_initialize_scaled(obj, 0x42, 0x800, 5);
        obj->updates_remaining = 70;
        obj->cooldown = 3;
        obj->clut_offset = 0;
        obj->vel.vx += (rand() * 20 >> 15) - 10;
        obj->vel.vy += (rand() * 20 >> 15) - 10;
        obj->vel.vz += (rand() * 20 >> 15) - 10;
        break;
    case 13:
    case 56:
        effect_play_spatial_sound(obj, 0x2b);
        effect_pool_initialize_scaled_world(obj, 13, 0x1400, 5);
        obj->updates_remaining = 45;
        obj->arg.b.unk44 = 0;
        obj->midpoint_collision_enabled = 1;
        obj->angle = cur_avatar_status.camera_rotation;
        obj->scale.vx = 0x1800;
        obj->scale.vy = 0x1000;
        obj->angle.vx = 0;
        obj->angle.vz = 0;
        obj->scale.vz = 0x2000;
        break;
    case 54:
        effect_pool_initialize_scaled_world(obj, 0x3d, 0x1000, 5);
        obj->scale.vx = args[1] * 1024 + 0x1800;
        obj->scale.vz = args[1] * 1024 + 0x1800;
        obj->scale.vy = args[1] * 1024 + 0xc00;
        obj->updates_remaining = 40;
        obj->arg.b.unk44 = 0;
        obj->midpoint_collision_enabled = 0;
        obj->angle = cur_avatar_status.camera_rotation;
        obj->clut_offset = 0x40;
        break;
    case 55:
        effect_pool_initialize_scaled_world(obj, 0x39, 7000, 5);
        obj->updates_remaining = 48;
        obj->arg.b.unk44 = 0;
        obj->midpoint_collision_enabled = 0;
        obj->clut_offset = 0x40;
        obj->angle.vx = ratan2(obj->vel.vy, fixed_vector2_length(obj->vel.vx, obj->vel.vz));
        obj->angle.vz = 0;
        obj->angle.vy = ratan2(obj->vel.vz, obj->vel.vx) - 1024;
        effect_play_spatial_sound(obj, 99);
        break;
    case 49:
        effect_pool_initialize_scaled_world(obj, 0x39, 6000, 5);
        obj->updates_remaining = 48;
        obj->arg.b.unk44 = 0;
        obj->midpoint_collision_enabled = 0;
        obj->clut_offset = 0xc0;
        obj->angle.vx = ratan2(obj->vel.vy, fixed_vector2_length(obj->vel.vx, obj->vel.vz));
        obj->angle.vz = 0;
        obj->angle.vy = ratan2(obj->vel.vz, obj->vel.vx) - 1024;
        break;
    case 70:
        effect_pool_initialize_scaled_world(obj, 0x3f, 0x800, 5);
        obj->scale.vz = 0xc00;
        obj->updates_remaining = 60;
        obj->midpoint_collision_enabled = 1;
        obj->cooldown = 3;
        obj->angle = cur_avatar_status.camera_rotation;
        obj->arg.h.unk44 = 0;
        obj->arg.h.unk46 = args[1];
        obj->clut_offset = 0x100;
        effect_play_spatial_sound(obj, 0x2d);
        break;
    case 44:
        effect_pool_initialize_scaled_world(obj, 0x3f, 0x800, 5);
        obj->updates_remaining = 55;
        obj->midpoint_collision_enabled = 1;
        obj->arg.h.unk44 = 0;
        obj->clut_offset = 0x40;
        effect_play_spatial_sound(obj, 4);
        break;
    case 64:
        effect_pool_initialize_scaled(obj, 0x43, 0x1400, 5);
        obj->updates_remaining = 70;
        obj->arg.b.unk44 = 0;
        obj->midpoint_collision_enabled = 0;
        obj->clut_offset = 0;
        effect_play_spatial_sound(obj, 0x67);
        break;
    case 60:
        effect_pool_initialize_scaled_world(obj, 30, 100, 0);
        obj->scale.vx = 100;
        obj->scale.vy = 0x800;
        obj->scale.vz = 100;
        obj->updates_remaining = 45;
        obj->angle = cur_avatar_status.camera_rotation;
        obj->vel.vy = -30;
        obj->angle.vx = 0;
        obj->angle.vz = 0;
        obj->cooldown = 5;
        obj->clut_offset = 0;
        obj->arg.h.unk44 = 0;
        obj->pos.vy -= 200;
        break;
    case 17:
        obj->render_flags = 1;
        obj->render_mode = 5;
        obj->base_render_id = 50;
        obj->render_id = 50;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x1000;
        obj->animation_id = 0;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 3000;
        obj->angle = *(SVECTOR *)args[1];
        obj->angle.vx = 0;
        obj->angle.vz = 0;
        obj->vel.vy = 0;
        obj->updates_remaining = 150;
        obj->arg.h.unk44 = 0;
        effect_play_spatial_sound(obj, 0x98);
        break;
    case 89:
        obj->render_flags = 1;
        obj->animation_id = 0;
        obj->render_mode = 5;
        obj->base_render_id = 0x1f;
        obj->render_id = 0x1f;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x1000;
        obj->scale.vx = 40;
        obj->scale.vy = 2000;
        obj->scale.vz = 40;
        obj->updates_remaining = 80;
        obj->arg.h.unk44 = 0;
        obj->cooldown = 5;
        break;
    case 88:
        effect_pool_initialize_scaled_world(obj, 0x15, 0, 5);
        obj->scale.vx = args[1];
        obj->scale.vy = args[1];
        obj->scale.vz = args[1];
        obj->updates_remaining = 45;
        obj->angle.vx = 0;
        obj->angle.vy = 0;
        obj->angle.vz = 0;
        obj->clut_offset = args[2] << 6;
        break;
    case 66:
        if (obj->type & 0x40) {
            effect_play_spatial_sound(obj, 0x62);
        } else {
            effect_play_spatial_sound(obj, 0x2c);
        }
    case 42:
        effect_pool_initialize_scaled_world(obj, 0x2d, 0x1000, 5);
        obj->scale.vz = 0x1400;
        obj->updates_remaining = 50;
        obj->arg.b.unk44 = 0;
        obj->midpoint_collision_enabled = 1;
        obj->angle.vx = ratan2(obj->vel.vy, fixed_vector2_length(obj->vel.vx, obj->vel.vz));
        obj->angle.vz = 0;
        obj->angle.vy = ratan2(obj->vel.vz, obj->vel.vx) - 1024;
        obj->clut_offset = 0x40;
        break;
    case 46:
        effect_pool_initialize_scaled_world(obj, 0x2d, 0x1000, 5);
        obj->scale.vz = 0x2000;
        obj->updates_remaining = 80;
        obj->arg.b.unk44 = 0;
        obj->angle.vx = ratan2(obj->vel.vy, fixed_vector2_length(obj->vel.vx, obj->vel.vz));
        obj->angle.vz = 0;
        obj->angle.vy = ratan2(obj->vel.vz, obj->vel.vx) - 1024;
        obj->clut_offset = 0x80;
        break;
    case 53:
        effect_pool_initialize_scaled_world(obj, 0x41, 0x100, 5);
        obj->updates_remaining = 50;
        obj->angle.vx = ratan2(obj->vel.vy, fixed_vector2_length(obj->vel.vx, obj->vel.vz));
        obj->angle.vz = 0;
        obj->angle.vy = ratan2(obj->vel.vz, obj->vel.vx) - 1024;
        obj->clut_offset = 0x40;
        break;
    case 12:
        effect_pool_initialize_scaled_world(obj, 0x1f, 2800, 5);
        obj->updates_remaining = 60;
        obj->scale.vy = 0x1400;
        obj->arg.h.unk44 = obj->arg.h.unk46 = obj->arg.h.unk48 = obj->arg.h.unk4a = 0;
        obj->clut_offset = 0x80;
        effect_play_spatial_sound(obj, 0x95);
        break;
    case 101:
        effect_pool_initialize_scaled_world(obj, 0x20, 7000, 5);
        obj->updates_remaining = 60;
        obj->arg.h.unk44 = obj->arg.h.unk48 = obj->arg.h.unk4a = 0;
        obj->arg.h.unk46 = args[1];
        obj->scale.vy = 0;
        obj->clut_offset = 0x40;
        break;
    case 11:
        effect_pool_initialize_scaled(obj, 0x16, 0x1000, 5);
        obj->updates_remaining = 70;
        obj->clut_offset = 0xc0;
        if ((obj->type & 0x40) && args[1] == 3) {
            effect_play_spatial_sound(obj, 0x94);
        }
        break;
    case 34:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->base_render_id = 0x21;
        obj->render_id = 0x21;
        obj->render_mode = 5;
        obj->updates_remaining = 70;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1800;
        obj->angle.vx = ratan2(obj->vel.vy, fixed_vector2_length(obj->vel.vx, obj->vel.vz));
        obj->angle.vz = 0;
        obj->angle.vy = ratan2(obj->vel.vz, obj->vel.vx) - 1024;
        obj->clut_offset = 0;
        break;
    case 94:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->base_render_id = 30;
        obj->render_id = 30;
        obj->updates_remaining = 30;
        obj->render_mode = 0;
        obj->scale.vx = 10;
        obj->scale.vy = 0x1000;
        obj->scale.vz = 10;
        obj->angle.vx = 0x400;
        obj->angle.vz = 0;
        obj->angle.vy = args[1];
        obj->clut_offset = 0;
        effect_play_spatial_sound(obj, 0x26);
        break;
    case 35:
        obj->render_flags = 0;
        obj->updates_remaining = 20;
        obj->angle = *(SVECTOR *)args[1];
        obj->clut_offset = 0xc0;
        obj->midpoint_collision_enabled = 1;
        break;
    case 36:
        obj->render_flags = 0;
        obj->updates_remaining = 60;
        obj->angle = *(SVECTOR *)args[1];
        obj->clut_offset = 0xc0;
        break;
    case 32:
    case 37:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->base_render_id = 0x2b;
        obj->render_id = 0x2b;
        obj->render_mode = 5;
        obj->updates_remaining = 70;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
        obj->angle = *(SVECTOR *)args[1];
        obj->clut_offset = 0x140;
        break;
    case 33:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->base_render_id = 0x2c;
        obj->render_id = 0x2c;
        obj->render_mode = 5;
        obj->updates_remaining = 70;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1800;
        obj->angle.vx = ratan2(obj->vel.vy, fixed_vector2_length(obj->vel.vx, obj->vel.vz));
        obj->angle.vz = 0;
        obj->angle.vy = ratan2(obj->vel.vz, obj->vel.vx) - 1024;
        obj->clut_offset = 0;
        break;
    case 31:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->base_render_id = 0x22;
        obj->render_id = 0x22;
        obj->updates_remaining = 70;
        obj->render_mode = 0;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1800;
        obj->angle.vx = ratan2(obj->vel.vy, fixed_vector2_length(obj->vel.vx, obj->vel.vz));
        obj->angle.vz = 0;
        obj->angle.vy = ratan2(obj->vel.vz, obj->vel.vx) - 1024;
        obj->vel.vy = 0;
        obj->arg.h.unk44 = 1;
        obj->arg.h.unk46 = 0;
        obj->clut_offset = 0;
        break;
    case 4:
        obj->render_flags = 1;
        obj->render_mode = 5;
        obj->base_render_id = 0x29;
        obj->render_id = 0x29;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x1000;
        obj->animation_id = 0;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 3000;
        obj->angle = *(SVECTOR *)args[1];
        obj->updates_remaining = 150;
        obj->arg.b.unk45 = 0;
        obj->clut_offset = 0x80;
        effect_play_spatial_sound(obj, 0x90);
        break;
    case 9:
        obj->render_flags = 1;
        obj->render_mode = 5;
        obj->base_render_id = 0x33;
        obj->render_id = 0x33;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x1000;
        obj->animation_id = 0;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 1200;
        obj->angle = *(SVECTOR *)args[1];
        obj->angle.vx = 0;
        obj->angle.vz = 0;
        obj->vel.vy = 0;
        obj->updates_remaining = 150;
        obj->arg.h.unk44 = 0;
        obj->arg.h.unk46 = cur_avatar_status.camera_rotation.vy;
        obj->clut_offset = 0;
        effect_play_spatial_sound(obj, 0x92);
        break;
    case 7:
    case 22:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->base_render_id = 14;
        obj->render_id = 14;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x1000;
        obj->scale.vz = 0;
        obj->scale.vx = 0;
        obj->arg.h.unk44 = args[1];
        obj->arg.h.unk46 = args[2];
        obj->arg.h.unk48 = args[3];
        obj->clut_offset = args[4] << 6;
        effect_play_spatial_sound(obj, 0x23);
        break;
    case 16:
        obj->animation_id = 0x80;
        obj->render_mode = 5;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
        obj->lighting_override_index = 0x34;
        obj->render_flags = 0;
        obj->base_render_id = 0;
        obj->render_id = 0;
        obj->lighting_blend = 0x800;
        obj->angle = *(SVECTOR *)args[1];
        obj->arg.w.trail_rows = effect_trails_table[effect_trail_next_slot];
        trail = obj->arg.w.trail_rows;
        effect_trail_next_slot = (effect_trail_next_slot + 1) & 3;
        for (i = 23; i != -1; i--) {
            trail->pos = obj->pos;
            trail->angle = obj->angle;
            trail++;
        }
        obj->updates_remaining = 150;
        obj->arg.b.trail_frame_index = 0;
        obj->arg.b.trail_phase_counter = 0;
        obj->clut_offset = 0x40;
        effect_play_spatial_sound(obj, 0x97);
        break;
    case 5:
        obj->animation_id = 0x80;
        obj->render_mode = 4;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
        obj->lighting_override_index = 0x34;
        obj->render_flags = 0;
        obj->base_render_id = 0;
        obj->render_id = 0;
        obj->lighting_blend = 0x800;
        obj->angle = *(SVECTOR *)args[1];
        obj->arg.w.trail_rows = effect_trails_table[effect_trail_next_slot];
        trail = obj->arg.w.trail_rows;
        effect_trail_next_slot = (effect_trail_next_slot + 1) & 3;
        for (i = 23; i != -1; i--) {
            trail->pos = obj->pos;
            trail->angle = obj->angle;
            trail++;
        }
        obj->arg.b.trail_frame_index = 0;
        obj->arg.b.trail_phase_counter = 0;
        obj->updates_remaining = 150;
        obj->clut_offset = 0;
        effect_play_spatial_sound(obj, 0x91);
        break;
    case 116:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->render_mode = 5;
        obj->base_render_id = 0x11;
        obj->render_id = 0x11;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x800;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
        obj->angle = *(SVECTOR *)args[1];
        obj->clut_offset = 0x40;
        break;
    case 103:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->render_mode = 4;
        obj->base_render_id = 0x11;
        obj->render_id = 0x11;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x800;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
        obj->angle = *(SVECTOR *)args[1];
        obj->updates_remaining = 200;
        obj->clut_offset = 0x80;
        break;
    case 125:
        effect_pool_initialize_scaled(obj, 10, 0x1000, 5);
        obj->clut_offset = 0;
        goto common113;
    case 129:
        effect_pool_initialize_scaled(obj, 10, 0x1000, 5);
        obj->clut_offset = 0xc0;
        goto common113;
    case 113:
        effect_pool_initialize_scaled(obj, 10, 0x800, 5);
        obj->clut_offset = 0x40;
    common113:
        obj->updates_remaining = 100;
        obj->arg.h.unk44 = args[1];
        effect_play_spatial_sound(obj, 0x2e);
        break;
    case 114:
    case 126:
    case 128:
        effect_pool_initialize_scaled(obj, 11, 0x1000, 5);
        obj->clut_offset = 0x40;
        obj->scale.vy = args[1];
        obj->updates_remaining = 12;
        break;
    case 41:
        obj->base_render_id = 0x15;
        obj->render_id = 0x15;
        obj->clut_offset = 0xc0;
        goto common19;
    case 45:
        obj->base_render_id = 0x15;
        obj->render_id = 0x15;
        obj->clut_offset = 0;
        goto common19;
    case 19:
        obj->base_render_id = 0x15;
        obj->render_id = 0x15;
        obj->clut_offset = 0x40;
    common19:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->render_mode = 5;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x1000;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
        obj->angle.vx = obj->angle.vy = obj->angle.vz = 0;
        obj->arg.h.unk44 = args[1] / 4;
        effect_play_spatial_sound(obj, 0x26);
        break;
    case 90:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->base_render_id = 30;
        obj->render_id = 30;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x1000;
        obj->scale.vx = 10;
        obj->scale.vz = 10;
        obj->arg.h.unk44 = args[1];
        obj->arg.h.unk46 = args[2];
        obj->arg.h.unk48 = args[3];
        obj->clut_offset = 0;
        effect_play_spatial_sound(obj, 0x23);
        break;
    case 18:
        obj->cooldown = 3;
        obj->clut_offset = 0x140;
        obj->render_flags = 1;
        obj->render_mode = 5;
        obj->animation_id = 0x80;
        obj->base_render_id = 0x23;
        obj->render_id = 0x23;
        obj->lighting_override_index = 0x39;
        obj->lighting_blend = 0x1000;
        obj->angle = *(SVECTOR *)args[1];
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
        obj->arg.h.unk44 = args[2];
        obj->arg.h.unk46 = args[3];
        obj->arg.h.unk48 = args[4];
        obj->arg.h.unk4a = args[5];
        obj->updates_remaining = args[6];
        break;
    case 20:
    case 71:
        obj->clut_offset = 0x100;
        obj->render_flags = 1;
        obj->render_mode = 5;
        obj->animation_id = 0x80;
        obj->base_render_id = 0x23;
        obj->render_id = 0x23;
        obj->lighting_override_index = 0x39;
        obj->lighting_blend = 0x1000;
        obj->angle = *(SVECTOR *)args[1];
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
        obj->arg.h.unk44 = args[2];
        obj->arg.h.unk46 = args[3];
        obj->arg.h.unk48 = args[4];
        obj->arg.h.unk4a = args[5];
        obj->updates_remaining = args[6];
        break;
    case 72:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->render_mode = 5;
        obj->base_render_id = 0x15;
        obj->render_id = 0x15;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x1000;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
        obj->arg.b.unk44 = args[1];
        obj->clut_offset = 0x40;
        break;
    case 120:
    case 122:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->render_mode = 5;
        obj->base_render_id = 0x3a;
        obj->render_id = 0x3a;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x1000;
        obj->updates_remaining = 45;
        obj->angle = *(SVECTOR *)args[1];
        obj->scale.vx = 0x1800;
        obj->scale.vy = 0xa00;
        obj->scale.vz = 0xc00;
        obj->clut_offset = 0;
        effect_play_spatial_sound(obj, 0x66);
        break;
    case 92:
        effect_pool_initialize_scaled(obj, 11, 0x1800, 5);
        obj->scale.vy = 0;
        obj->arg.b.unk44 = 0;
        obj->arg.b.unk45 = args[1];
        obj->vel.vy = 0;
        obj->clut_offset = 0x40;
        break;
    case 93:
        effect_pool_initialize_scaled(obj, 11, 0x1800, 5);
        obj->scale.vy = 0;
        obj->arg.b.unk44 = 0;
        obj->arg.b.unk45 = args[1];
        obj->vel.vy = 0;
        obj->clut_offset = 0;
        break;
    case 68:
    case 69:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->render_mode = 5;
        obj->base_render_id = 0x15;
        obj->render_id = 0x15;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x1000;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0;
        obj->clut_offset = 0xc0;
        obj->arg.h.unk44 = args[1];
        break;
    case 124:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->render_mode = 5;
        obj->base_render_id = 0x20;
        obj->render_id = 0x20;
        obj->lighting_override_index = 0x34;
        obj->lighting_blend = 0x1000;
        obj->updates_remaining = 50;
        obj->angle = cur_avatar_status.camera_rotation;
        obj->scale.vx = 350;
        obj->scale.vy = 0x2000;
        obj->scale.vz = 350;
        obj->angle.vx = 0;
        obj->angle.vz = 0;
        obj->vel.vy = 0;
        obj->clut_offset = 0x40;
        obj->pos.vy += 2400;
        effect_play_spatial_sound(obj, 0x65);
        break;
    case 123:
        obj->render_flags = 0;
        obj->updates_remaining = 20;
        effect_play_spatial_sound(obj, 0x65);
        break;
    case 111:
        effect_pool_initialize_scaled(obj, args[4], args[1], args[6] | 4);
        obj->arg.h.unk44 = args[2];
        obj->updates_remaining = args[3];
        obj->arg.h.unk46 = args[5];
        obj->clut_offset = args[7] << 6;
        break;
    case 91:
        obj->render_flags = 5;
        obj->animation_id = 0x80;
        obj->base_render_id = 11;
        obj->render_id = 11;
        obj->render_mode = 5;
        obj->lighting_override_index = 0x33;
        obj->lighting_blend = 0x1000;
        obj->scale.vx = 0x1000;
        obj->scale.vy = 0xc00;
        obj->scale.vz = 0x1000;
        obj->updates_remaining = 20;
        obj->clut_offset = 0x40;
        break;
    case 112:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->base_render_id = 0x2a;
        obj->render_id = 0x2a;
        obj->scale.vy = 0;
        obj->scale.vx = obj->scale.vz = args[1];
        obj->arg.h.unk44 = args[2];
        if (effect_sound_cooldown_time - (s32)cdrom_ctl.frames < 0) {
            effect_sound_cooldown_time = cdrom_ctl.frames + 30;
            /* A volume that nothing uses any more: retail keeps the multiply. */
            i = (s16)obj->arg.h.unk44 / 45;
            if (i > 0x7f) {
                i = 0x7f;
            }
        }
        break;
    case 26:
        effect_pool_initialize_fixed(obj, 0x18, args[1] << 11, args[1] * 14 - 7);
        obj->clut_offset = 0xc0;
        break;
    case 27:
        effect_pool_initialize_fixed(obj, 0x2f, 0, 0);
        obj->clut_offset = 0x80;
        break;
    case 28:
        effect_pool_initialize_fixed(obj, 0x18, args[1] << 11, args[1] * 14 - 7);
        obj->clut_offset = 0x80;
        break;
    case 23:
        obj->render_flags = 0;
        obj->updates_remaining = 8;
        audio_play_sound(9, 120);
        break;
    case 25:
        obj->render_flags = 0;
        obj->updates_remaining = 16;
        audio_play_sound(9, 120);
        obj->clut_offset = 0x80;
        break;
    case 30:
        obj->render_flags = 0;
        obj->updates_remaining = 16;
        audio_play_sound(9, 120);
        obj->clut_offset = 0x40;
        break;
    case 95:
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->base_render_id = 15;
        obj->render_id = 15;
        obj->updates_remaining = 45;
        obj->arg.w.origin_y = obj->pos.vy;
        p.vx = obj->pos.vx + ((rand() * 2600 >> 15) - 1300);
        p.vz = obj->pos.vz + ((rand() * 2600 >> 15) - 1300);
        if (collision_query_shapes_with_layer_sample(p.vx, obj->pos.vy, p.vz, 10, 10) != 0) {
            p.vx = obj->pos.vx;
            p.vz = obj->pos.vz;
        }
        obj->pos.vx = p.vx - 2520;
        obj->pos.vz = p.vz - 2520;
        obj->pos.vy -= 16384;
        obj->vel.vx = 100;
        obj->vel.vy = 650;
        obj->vel.vz = 100;
        obj->scale.vx = obj->scale.vy = obj->scale.vz = 0x1000;
        obj->clut_offset = 0x80;
        effect_play_spatial_sound(obj, 0x2d);
        break;
    case 82:
        obj->base_render_id = 6;
        obj->clut_offset = 0;
        goto common80;
    case 80:
    case 81:
    case 83:
        obj->base_render_id = 5;
        obj->clut_offset = 0;
    common80:
        obj->render_id = obj->base_render_id;
        obj->render_flags = 1;
        obj->animation_id = 0x80;
        obj->lighting_override_index = 0xff;
        obj->angle = *(SVECTOR *)args[1];
        obj->angle.vz = 0;
        obj->arg.h.unk46 = 0;
        break;
    case 85:
        effect_pool_initialize_scaled(obj, 9, 0x400, 5);
        obj->vel.vx = obj->vel.vy = obj->vel.vz = 0;
        obj->phase = 9;
        obj->arg.h.unk44 = args[1];
        obj->arg.h.unk46 = args[2];
        obj->arg.h.unk48 = args[3];
        obj->clut_offset = 0x40;
        break;
    default:
        obj->type = EFFECT_FREE;
        break;
    }
end:
    return obj;
}
