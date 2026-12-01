/*
 * GAME.EXE: steering of the current Effect record (offsets, move probes, aim,
 * target motion, speed), spawning further records from it (with the wrapper's
 * effect_zero_direction), and its collision step with the two backtracks.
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

/* dir's x and z scaled by scale and turned by yaw into out. */
ADDRESS(0x80055b4c, 0x8c)
void effect_rotate_scale_offset_y(SVECTOR *dir, VECTOR *out, s32 yaw, s32 scale)
{
    SVECTOR v;
    SVECTOR rotation;
    MATRIX m;

    v.vx = dir->vx * scale >> 12;
    v.vy = 0;
    v.vz = dir->vz * scale >> 12;
    rotation.vx = 0;
    rotation.vy = yaw;
    rotation.vz = 0;
    RotMatrix(&rotation, &m);
    ApplyMatrix(&m, &v, out);
}

/* Accelerates the current record by accel (scaled), limits its speed to max, moves it and tests it. */
ADDRESS(0x80055bd8, 0x1d8)
s32 effect_move_probe(s32 scale, s32 max, s32 radius, s32 height, SVECTOR *accel)
{
    Effect *obj;
    s32 speed;

    obj = effect_status.current;
    vector3s_scale_shift12(scale, accel);
    obj->vel.vx += accel->vx;
    obj->vel.vy += accel->vy;
    obj->vel.vz += accel->vz;
    speed = fixed_vector3_length(obj->vel.vx, obj->vel.vy, obj->vel.vz);
    if (max < speed) {
        obj->vel.vx = obj->vel.vx * max / speed;
        obj->vel.vy = obj->vel.vy * max / speed;
        obj->vel.vz = obj->vel.vz * max / speed;
    }
    obj->pos.vx += obj->vel.vx;
    obj->pos.vy += obj->vel.vy;
    obj->pos.vz += obj->vel.vz;
    if (height == -1) {
        return 0;
    }
    if (effect_probe_collision_by_type(&obj->pos, radius, height) != 0) {
        return -1;
    }
    return 0;
}

/* Homing: turns the current record toward an Actor record (type bit 6) or the player, then
 * effect_move_probe. */
ADDRESS(0x80055db0, 0x1c4)
s32 effect_aim_and_move(s32 max, s32 scale, s32 turn, s32 radius, s32 height, s32 range, s32 near_scale,
                        s32 cone)
{
    Effect *obj;
    VECTOR target;
    SVECTOR dir;
    SVECTOR accel;
    s32 dist;
    Actor *found;

    obj = effect_status.current;
    if (obj->type & 0x40) {
        found = actor_find_best_in_cone(&obj->pos, obj->angle.vy, obj->angle.vx, 24000, cone, cone, &dist, 0);
        if (found != NULL) {
            target.vx = found->pos.vx;
            target.vy = found->pos.vy - (found->collision_height >> 1);
            target.vz = found->pos.vz;
        aim:
            vector_displacement_to_pitch_yaw(target.vx - obj->pos.vx, target.vy - obj->pos.vy,
                                             target.vz - obj->pos.vz, &dir);
            obj->angle.vx = angle_approach(obj->angle.vx, dir.vx, turn);
            obj->angle.vy = angle_approach(obj->angle.vy, dir.vy, turn);
        }
    } else {
        dist = player_distance_to_point_in_cone(&obj->pos, obj->angle.vy, 24000, 0x1000);
        if (dist != -1) {
            target.vx = cur_avatar_status.pos.vx;
            target.vy = cur_avatar_status.pos.vy - 1600;
            target.vz = cur_avatar_status.pos.vz;
            goto aim;
        }
    }
    pitch_yaw_to_forward_vector(&obj->angle, &accel);
    if (dist >= 0 && dist <= range) {
        scale = near_scale;
    }
    return effect_move_probe(scale, max, radius, height, &accel);
}

/* Steers the current record straight at target; -2 once within near, braking within slow. */
ADDRESS(0x80055f74, 0x1c0)
s32 effect_target_motion(VECTOR *target, s32 max, s32 scale, s32 slow, s32 near, s32 radius, s32 height)
{
    Effect *obj;
    VECTOR d;
    SVECTOR accel;
    s32 dist;

    obj = effect_status.current;
    d.vx = target->vx - obj->pos.vx;
    d.vy = target->vy - obj->pos.vy;
    d.vz = target->vz - obj->pos.vz;
    dist = fixed_vector3_length(d.vx, d.vy, d.vz);
    if (dist <= near) {
        return -2;
    }
    if (dist <= slow) {
        obj->vel.vx = fixed_lerp_q12(0, obj->vel.vx, 0xc00);
        obj->vel.vy = fixed_lerp_q12(0, obj->vel.vy, 0xc00);
        obj->vel.vz = fixed_lerp_q12(0, obj->vel.vz, 0xc00);
    }
    accel.vx = (d.vx << 12) / dist;
    accel.vy = (d.vy << 12) / dist;
    accel.vz = (d.vz << 12) / dist;
    return effect_move_probe(scale, max, radius, height, &accel);
}

/* Grows the current record by grow, hits around it, frees it at limit. */
ADDRESS(0x80056134, 0xa4)
void effect_scale_step(s32 rate, s32 limit, s32 grow, s32 falloff, s32 mode)
{
    Effect *obj;
    s32 r;

    obj = effect_status.current;
    obj->scale.vy = obj->scale.vz = obj->scale.vx += grow;
    r = rate * obj->scale.vx >> 12;
    effect_apply_radial_magic_damage(&obj->pos, r - (rate * grow >> 12), r - 1, mode, falloff, 0x1000);
    if (obj->scale.vx >= limit) {
        obj->type = EFFECT_FREE;
    }
}

/* Spawns record 0x6e at vertex of obj, yaw jittered. */
ADDRESS(0x800561d8, 0x90)
void effect_spawn_zero_direction(Effect *obj, s32 vertex)
{
    VECTOR pos;
    SVECTOR angle;
    Effect *made;

    effect_sample_world_vertex(obj, vertex, &pos, &obj->scale);
    angle.vx = obj->angle.vx;
    angle.vy = obj->angle.vy + (rand() >> 7) - 128;
    angle.vz = obj->angle.vz;
    made = effect_construct_record(10, obj->type, 0x6e, &pos, &effect_zero_direction, &angle);
    if (made != NULL) {
        made->phase = 2;
    }
}

/* Spawns record 0x70 on the floor below pos if pos is no more than height above it. */
ADDRESS(0x80056268, 0x88)
s32 effect_spawn_at_lower_bound(VECTOR *pos, s32 a1, s32 a2, s32 height)
{
    VECTOR p;
    SVECTOR v;
    s32 floor;

    floor = map_world.collision_bounds[0];
    if (pos->vy < floor) {
        return 0;
    }
    if (height + floor < pos->vy) {
        return 0;
    }
    p.vx = pos->vx;
    p.vz = pos->vz;
    p.vy = floor;
    effect_construct_record(10, 0, 0x70, &p, &v, a1, a2);
    return 1;
}

/*
 * Spawns record 0x6f at vertex of obj (-1: its position). mode picks the
 * velocity and how many of the arguments after a7 it reads: -2 three random
 * ranges and bases, -1 a speed and a vertex and scale, -3 a speed, other
 * values are a speed backwards along the record's angle.
 */
ADDRESS(0x800562f0, 0x290)
void effect_spawn_motion(Effect *obj, s32 vertex, s32 mode, s32 a3, s32 a4, s32 a5, s32 a6, s32 a7)
{
    s32 *args;
    SVECTOR dir;
    VECTOR off;
    VECTOR p;

    args = &a7;
    if (vertex == -1) {
        off.vx = off.vy = off.vz = 0;
    } else {
        effect_sample_rotated_vertex(obj, vertex, &off, &obj->scale);
    }
    switch (mode) {
    case -1:
        effect_sample_rotated_vertex(obj, args[2], &p, (SVECTOR *)args[3]);
        dir.vx = p.vx;
        dir.vy = p.vy;
        dir.vz = p.vz;
        mode = args[1];
        break;
    case -2:
        dir.vx = (rand() * args[1] >> 15) + args[2];
        dir.vy = (rand() * args[3] >> 15) + args[4];
        dir.vz = (rand() * args[5] >> 15) + args[6];
        goto spawn;
    case -3:
        dir.vx = dir.vy = dir.vz = 0;
        mode = args[1];
        break;
    default:
        pitch_yaw_to_forward_vector(&obj->angle, &dir);
        vector3s_scale_shift12(30, &dir);
        dir.vx = -dir.vx;
        dir.vy = -dir.vy;
        dir.vz = -dir.vz;
        break;
    }
    dir.vx += obj->vel.vx * mode >> 12;
    dir.vy += obj->vel.vy * mode >> 12;
    dir.vz += obj->vel.vz * mode >> 12;
spawn:
    off.vx += obj->pos.vx;
    off.vy += obj->pos.vy;
    off.vz += obj->pos.vz;
    effect_construct_record(10, 0, 0x6f, &off, &dir, a3, a4, a5, a6, a7, 1, 0);
}

/* Spawns count records 0x70 on the floor around pos, scattered by spread. */
ADDRESS(0x80056580, 0x154)
s32 effect_scatter_lower_bound(VECTOR *pos, s32 count, s32 spread, s32 a3, s32 a4, s32 range)
{
    VECTOR p;
    SVECTOR v;
    s32 dx;
    s32 dz;
    s32 r;
    s32 floor;

    dx = 0;
    dz = 0;
    floor = map_world.collision_bounds[0];
    if (pos->vy >= floor && floor + 500 >= pos->vy) {
        while (--count != -1) {
            p.vx = dx + pos->vx;
            p.vz = dz + pos->vz;
            p.vy = map_world.collision_bounds[0];
            r = random_centered_triangular_scaled(range) + 4096;
            effect_construct_record(10, 0, 0x70, &p, &v, a3 * r >> 12, a4 * r >> 12);
            dx = (rand() * spread >> 14) - spread;
            dz = (rand() * spread >> 14) - spread;
        }
        return 1;
    }
    return 0;
}

/* Moves the current record one step, tests it (also half a step back when midpoint_collision_enabled), spins
 * it. */
ADDRESS(0x800566d4, 0x12c)
s32 effect_collision_step(s32 radius, s32 height, s32 spin)
{
    Effect *obj;
    VECTOR p;
    s32 hit;

    obj = effect_status.current;
    obj->pos.vx += obj->vel.vx;
    obj->pos.vy += obj->vel.vy;
    obj->pos.vz += obj->vel.vz;
    hit = effect_probe_collision_by_type(&obj->pos, radius, height);
    if (obj->midpoint_collision_enabled != 0 && hit == 0) {
        p.vx = obj->pos.vx - (obj->vel.vx >> 1);
        p.vy = obj->pos.vy - (obj->vel.vy >> 1);
        p.vz = obj->pos.vz - (obj->vel.vz >> 1);
        hit = effect_probe_collision_by_type(&p, radius, height);
    }
    obj->layer_mask = map_world.collision_layer_offset == 0 ? 1 : 2;
    obj->angle.vz = (obj->angle.vz - spin) & 0xfff;
    return hit;
}

/* Moves the current record one step back. */
ADDRESS(0x80056800, 0x40)
void effect_collision_backtrack(void)
{
    Effect *obj;

    obj = effect_status.current;
    obj->pos.vx -= obj->vel.vx;
    obj->pos.vy -= obj->vel.vy;
    obj->pos.vz -= obj->vel.vz;
}

/* Moves the current record half a step back. */
ADDRESS(0x80056840, 0x7c)
void effect_collision_backtrack_half(void)
{
    Effect *obj;

    obj = effect_status.current;
    obj->pos.vx -= obj->vel.vx / 2;
    obj->pos.vy -= obj->vel.vy / 2;
    obj->pos.vz -= obj->vel.vz / 2;
}
