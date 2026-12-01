/*
 * GAME.EXE: Effect records: their sound, the collision probe, magic impact and
 * damage, vertex sampling, and record allocation with its three initialisers.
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

/* Plays sound effect se at the record. */
ADDRESS(0x800532d4, 0x3c)
s32 effect_play_spatial_sound(Effect *obj, s32 se)
{
    return audio_play_spatial_range(se, &obj->pos, 0x6e, 0x6d60, 0x7148, 0);
}

/* Collision test of the current record at pos, once its delay has run out. */
ADDRESS(0x80053310, 0xd8)
s32 effect_probe_collision_by_type(VECTOR *pos, s32 radius, s32 height)
{
    Effect *obj;
    s32 y;
    s32 mask;

    obj = effect_status.current;
    if (obj->cooldown == 0) {
        y = pos->vy + ((height & 0xfff) >> 1);
        switch (obj->type & 7) {
        case 2:
            mask = 0x31;
            break;
        case 1:
            mask = 0xa1;
            break;
        case 3:
            mask = 0xb1;
            break;
        case 4:
            mask = 1;
            break;
        default:
            return KF_VALUELESS;
        }
        return collision_query_world(pos->vx, y, pos->vz, radius, height, mask);
    }
    obj->cooldown--;
    return 0;
}

/*
 * Hit by the current record: the player (kind 0x80) or the Actor record
 * of map_world.collision_actor_index (0x10). effect_apply_current_magic
 * passes a3 unmasked, so the narrow parameters arrive as int and are
 * narrowed at entry, except the fourth: it stays an int and goes straight to
 * the callees' u16 parameters. Retail spills it as a word (`sw a3,64(sp)`)
 * and reads its low half back from the slot at both calls (`lhu
 * v0,64(sp)`), the 1994-08-07 reload of GAME's compiler
 * (docs/toolchain.md, GAME's compiler revision).
 */
ADDRESS(0x800533e8, 0x23c)
void effect_dispatch_magic_impact(s32 flags, s32 kind, MagicRecord *rec, int a3, int a4_in, int a5_in,
                                  int a6_in, int a7_in, int a8_in, int a9_in, int a10_in, int a11_in,
                                  int a12_in, int a13_in, int a14_in, VECTOR *target)
{
    u16 a4 = a4_in;
    u8 a5 = a5_in;
    u16 a6 = a6_in;
    u16 a7 = a7_in;
    u16 a8 = a8_in;
    u16 a9 = a9_in;
    u16 a10 = a10_in;
    u16 a11 = a11_in;
    u16 a12 = a12_in;
    u16 a13 = a13_in;
    u16 a14 = a14_in;
    s32 mode;
    Actor *obj;
    ActorGroup *def;

    mode = flags & 0xf0000;
    flags &= 0xfff0ffff;
    if (flags == 0x80) {
        player_apply_damage(a6, a7, a8, a9, a10, a11, a12, a13, a14, a3, a5, target);
    } else if (flags == 0x10) {
        obj = &actor_status.objects[map_world.collision_actor_index];
        def = &actor_status.groups[obj->group_index];
        if (target != NULL &&
            !angle_within_tolerance(obj->angle.vy,
                                    vector_xz_to_angle(obj->pos.vx - target->vx,
                                                       obj->pos.vz - target->vz) + 2048,
                                    def->actor_facing_tolerance)) {
            return;
        }
        kind &= 0xc0;
        if (mode & 0x20000) {
            kind |= 0x10;
        } else {
            kind |= 0x20;
        }
        actor_apply_magic_to_actor(map_world.collision_actor_index, a4, a6, a7, a8, a10, a11, a12, a13, a14,
                                   a3, kind, rec, target);
        if (mode & 0x10000) {
            obj->flags |= 0x800;
        }
    }
}

/* Mean of the PlayerState.magic stats the record's MagicRecord.element_mask bits pick (5 without 0x40). */
ADDRESS(0x80053624, 0xd4)
u16 effect_magic_power(Effect *obj)
{
    u16 sum;
    s32 bit;
    s32 n;
    s32 i;
    u8 bits;

    sum = 0;
    if (obj->type & 0x40) {
        bit = 0x10;
        n = 0;
        bits = effect_status.magic_records[obj->kind].element_mask;
        for (i = 4; i != -1; i--) {
            if (!(bits & bit)) {
                bit >>= 1;
            } else {
                n++;
                sum += cur_avatar_status.magic[i];
                bit >>= 1;
            }
        }
        if (n != 0) {
            sum = sum / n;
        }
        return sum;
    }
    return 5;
}

/* effect_dispatch_magic_impact with the current record and its MagicRecord record. */
ADDRESS(0x800536f8, 0xf0)
void effect_apply_current_magic(s32 flags, s32 a1, VECTOR *target)
{
    Effect *obj;
    MagicRecord *rec;

    obj = effect_status.current;
    rec = effect_status.current_magic;
    effect_dispatch_magic_impact(flags, obj->type, rec, a1, effect_magic_power(obj),
                                 obj->damage_multiplier_tenths, rec->damage_slash, rec->damage_blow,
                                 rec->damage_stab, rec->player_status_flags, rec->damage_holy,
                                 rec->damage_fire, rec->damage_earth, rec->damage_wind, rec->damage_water,
                                 target);
}

/* effect_apply_current_magic from the current record's position one step back. */
ADDRESS(0x800537e8, 0x68)
void effect_apply_current_magic_backstep(s32 flags)
{
    Effect *obj;
    VECTOR pos;

    obj = effect_status.current;
    pos.vx = obj->pos.vx - obj->vel.vx * 8;
    pos.vy = obj->pos.vy - obj->vel.vy * 8;
    pos.vz = obj->pos.vz - obj->vel.vz * 8;
    effect_apply_current_magic(flags, 5000, &pos);
}

/*
 * Area hit of the current record: the player (type bit 0) and the Actor
 * records (bit 1). Both callees read flags as a word, but retail passes it
 * masked to 16 bits (andi) to both.
 */
ADDRESS(0x80053850, 0x1bc)
void effect_apply_radial_magic_damage(VECTOR *pos, s32 reach, s32 radius, s32 mode, s32 falloff, s32 flags)
{
    Effect *obj;
    MagicRecord *rec;

    obj = effect_status.current;
    rec = effect_status.current_magic;
    if (obj->type & 1) {
        player_apply_radial_damage(pos, reach, radius, mode, falloff, rec->damage_slash, rec->damage_blow,
                                   rec->damage_stab, rec->player_status_flags, rec->damage_holy,
                                   rec->damage_fire, rec->damage_earth, rec->damage_wind, rec->damage_water,
                                   (u16)flags, obj->damage_multiplier_tenths);
    }
    if (obj->type & 2) {
        actor_apply_area_magic(pos, reach, radius, mode, falloff, effect_magic_power(obj), rec->damage_slash,
                               rec->damage_blow, rec->damage_stab, rec->damage_holy, rec->damage_fire,
                               rec->damage_earth, rec->damage_wind, rec->damage_water, (u16)flags,
                               (obj->type & 0xc0) | 0x20, rec);
    }
}

/* Point vertex of the record's model, scaled and rotated (yaw + 2048). */
ADDRESS(0x80053a0c, 0xe8)
void effect_sample_rotated_vertex(Effect *obj, s32 vertex, VECTOR *out, SVECTOR *scale)
{
    SVECTOR rotation;
    SVECTOR v;

    animation_sample_vertex(obj->render_id + 40, obj->animation_id, obj->animation_phase, vertex, &v);
    v.vx = v.vx * scale->vx >> 12;
    v.vy = v.vy * scale->vy >> 12;
    v.vz = v.vz * scale->vz >> 12;
    rotation.vx = obj->angle.vx;
    rotation.vy = obj->angle.vy + 2048;
    rotation.vz = obj->angle.vz;
    vector_rotate_yxz(&rotation, &v, out);
}

/* effect_sample_rotated_vertex in world coordinates. */
ADDRESS(0x80053af4, 0x70)
void effect_sample_world_vertex(Effect *obj, s32 vertex, VECTOR *out, SVECTOR *scale)
{
    effect_sample_rotated_vertex(obj, vertex, out, scale);
    out->vx += obj->pos.vx;
    out->vy += obj->pos.vy;
    out->vz += obj->pos.vz;
}

/* A free record, or NULL. */
ADDRESS(0x80053b64, 0x44)
Effect *effect_pool_find_free(void)
{
    Effect *obj;
    u16 i;

    obj = effect_status.objects;
    i = 128;
    do {
        if (obj->type == EFFECT_FREE) {
            return obj;
        }
        obj++;
    } while (--i != 0);
    return NULL;
}

ADDRESS(0x80053ba8, 0x3c)
void effect_pool_initialize_scaled_world(Effect *obj, s32 a1, s32 scale, s32 a3)
{
    obj->render_flags = 1;
    obj->animation_id = 0x80;
    obj->lighting_override_index = 0x34;
    obj->base_render_id = a1;
    obj->render_id = a1;
    obj->render_mode = a3;
    obj->lighting_blend = 0x1000;
    obj->scale.vx = obj->scale.vy = obj->scale.vz = scale;
}

ADDRESS(0x80053be4, 0x3c)
void effect_pool_initialize_scaled(Effect *obj, s32 a1, s32 scale, s32 a3)
{
    obj->render_flags = 5;
    obj->animation_id = 0x80;
    obj->lighting_override_index = 0x33;
    obj->base_render_id = a1;
    obj->render_id = a1;
    obj->render_mode = a3;
    obj->lighting_blend = 0x1000;
    obj->scale.vx = obj->scale.vy = obj->scale.vz = scale;
}

ADDRESS(0x80053c20, 0x64)
void effect_pool_initialize_fixed(Effect *obj, s32 a1, s32 a2, s32 y)
{
    obj->render_flags = 0xe;
    obj->animation_id = 0x80;
    obj->render_mode = 5;
    obj->lighting_override_index = 0x34;
    obj->lighting_blend = 0x1000;
    obj->scale.vx = obj->scale.vz = obj->scale.vy = 0x100;
    obj->base_render_id = a1;
    obj->render_id = a1;
    obj->pos.vx = 0xa0;
    obj->pos.vy = y + 120;
    obj->pos.vz = 0;
    obj->angle.vx = a2;
    obj->angle.vy = obj->angle.vz = 0;
}
