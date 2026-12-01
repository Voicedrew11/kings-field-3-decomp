/*
 * GAME.EXE: Actor motion: the current record, animation time, movement with
 * collision, jumps and falls, steering by heading, toward a point and by Euler
 * angles (with two uncalled angle helpers), a posed vertex and the aim point.
 * Part of GAME.EXE object game.actor_runtime (src/units/game/actor_runtime.c).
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

/* Makes obj the current record (0 clears the pointers). */
ADDRESS(0x8004da2c, 0xdc)
void actor_bind_current(Actor *obj)
{
    if (obj != NULL) {
        actor_status.current = obj;
        actor_status.current_group = &actor_status.groups[obj->group_index];
        actor_status.current_group_index = obj->group_index;
        if (actor_status.current_group->initial_actor_flags & 0x10) {
            actor_status.other_actor = &actor_status.objects[obj->unk22];
            actor_status.other_group = &actor_status.groups[actor_status.other_actor->group_index];
        }
    } else {
        actor_status.current = NULL;
        actor_status.current_group = NULL;
        actor_status.current_group_index = 0;
        actor_status.other_actor = NULL;
        actor_status.other_group = NULL;
    }
}

/* Steps the animation time, wrapping. */
ADDRESS(0x8004db08, 0x34)
void actor_advance_animation_wrapped(Actor *obj, s16 step)
{
    if (step < 0) {
        obj->animation_step = -step;
    } else {
        obj->animation_step = step;
    }
    obj->animation_phase = (step + obj->animation_phase) & 0xfff;
}

/* Steps the animation time, holding at either end. */
ADDRESS(0x8004db3c, 0x5c)
void actor_advance_animation_clamped(Actor *obj, s16 step)
{
    s16 time;

    if (step < 0) {
        obj->animation_step = -step;
    } else {
        obj->animation_step = step;
    }
    obj->animation_phase = time = step + obj->animation_phase;
    if (time >= 0x1000) {
        obj->animation_phase = 0xfff;
    } else if (time < 0) {
        obj->animation_phase = 0;
    }
}

/* Whether the last time step passed time. */
ADDRESS(0x8004db98, 0x30)
s32 actor_animation_crossed_phase(Actor *obj, u16 time)
{
    s32 passed;

    return time < obj->animation_phase && time >= obj->animation_phase - obj->animation_step;
}

/*
 * Moves the current record horizontally by vel, sliding along walls and
 * turning off slopes as mode allows (bits 0-1 slide, 2 stop at a drop, 3
 * write the final step back, 4 and 5 more wall rules). Returns the hit bits.
 */
ADDRESS(0x8004dbc8, 0x4cc)
s32 actor_move_horizontal_with_collision(SVECTOR *vel, s32 mode)
{
    Actor *obj = actor_status.current;
    s32 dx;
    s32 dz;
    s32 dx0;
    s32 dz0;
    VECTOR p;
    s32 hit;
    s32 slid;
    s32 cornered;
    s32 turns;
    s32 hits = 0;

    if (vel->vx == 0 && vel->vz == 0) {
        return 0;
    }
    turns = 0;
    cornered = 0;
    slid = 0;
    dx0 = dx = vel->vx;
    dz0 = dz = vel->vz;

retry:
    p.vx = obj->pos.vx + dx;
    p.vz = obj->pos.vz + dz;
    hit = collision_query_world(p.vx, obj->pos.vy, p.vz, obj->collision_radius, ACTOR_SHAPE(obj),
                                actor_status.actor_collision_query_flags);
    if (hit == 0) {
    clear:
        if (obj->vertical_motion_state == 0 && (mode & 0x24)) {
            s32 floor = map_world.collision_floor_height;
            s32 step_x;
            s32 step_z;

            if (dx == 0) {
                step_x = 0;
            } else if (dx > 0) {
                step_x = obj->collision_radius * 2;
            } else {
                step_x = -obj->collision_radius * 2;
            }
            if (dz == 0) {
                step_z = 0;
            } else if (dz > 0) {
                step_z = obj->collision_radius * 2;
            } else {
                step_z = -obj->collision_radius * 2;
            }
            collision_query_shapes_with_layer_sample(obj->pos.vx, obj->pos.vy, obj->pos.vz + step_z,
                                                     obj->collision_radius, ACTOR_SHAPE(obj));
            if (floor < map_world.collision_floor_height) {
                floor = map_world.collision_floor_height;
            }
            collision_query_shapes_with_layer_sample(obj->pos.vx + step_x, obj->pos.vy, obj->pos.vz,
                                                     obj->collision_radius, ACTOR_SHAPE(obj));
            if (floor < map_world.collision_floor_height) {
                floor = map_world.collision_floor_height;
            }
            if (obj->pos.vy < floor - 1100) {
                hits |= 0x100;
                if (mode & 4) {
                    goto blocked;
                }
            }
        }
        obj->pos.vx = p.vx;
        obj->pos.vz = p.vz;
        goto finish;
    }

    hits |= hit;
    if (!(mode & 3)) {
        goto finish;
    }
    if (hit & 0xb0) {
        s32 angle;
        s32 heading;
        s32 len;

        turns++;
        if (turns == 2) {
            goto finish;
        }
        collision_cache_load_hit_bounds();
        angle = vector_xz_to_angle(map_world.collision_hit_position.vx - obj->pos.vx,
                                   map_world.collision_hit_position.vz - obj->pos.vz);
        heading = vector_xz_to_angle(dx, dz);
        if (angle_mod_delta_le_half_turn(heading, angle)) {
            angle = (angle + 1024) & 0xfff;
        } else {
            angle = (angle - 1024) & 0xfff;
        }
        len = SquareRoot0(dx * dx + dz * dz);
        dx = -(rsin(angle) * len) >> 13;
        dz = (rcos(angle) * len) >> 13;
        goto retry;
    }
    if (!(mode & 0x10)) {
        if (obj->flags & 0x4000) {
            goto blocked;
        }
        if (!(hit & ~0x205)) {
            if (obj->pos.vy <= map_world.collision_floor_height + 800) {
                goto clear;
            }
            goto blocked;
        }
    }
    if (!(hit & 1)) {
        goto diagonal;
    }

blocked:
    if (slid) {
        dz = 0;
        dx = 0;
        goto finish;
    }
    if (dx != 0) {
        dx = 0;
        if (mode & 1) {
            s32 len = SquareRoot0(dx0 * dx0 + dz0 * dz0);

            dz = len;
            if (dz0 <= 0) {
                dz = -dz;
            }
        } else {
            dz = dz0;
        }
        goto retry;
    }
    if (dz != 0) {
        dz = 0;
        if (mode & 1) {
            s32 len = SquareRoot0(dx0 * dx0 + dz0 * dz0);

            dx = len;
            if (dx0 <= 0) {
                dx = -dx;
            }
        } else {
            dz = dz0;
        }
        slid = 1;
        goto retry;
    }
diagonal:
    if (!(hit & 2)) {
        goto finish;
    }
    if (cornered) {
        goto blocked;
    }
    switch (map_world.collision_layer->quarter_turns & 3) {
    case 0:
    case 2:
        dx = (dx0 + dz0) >> 1;
        dz = dx;
        break;
    default:
        dx = (dx0 - dz0) >> 1;
        dz = -dx;
        break;
    }
    cornered = 1;
    goto retry;

finish:
    if (mode & 8) {
        vel->vx = dx;
        vel->vz = dz;
    }
    return hits;
}

/* Moves the current record by vel; on a hit, reverses the blocked components. */
ADDRESS(0x8004e094, 0x1e8)
s32 actor_move_with_collision(SVECTOR *vel)
{
    Actor *obj;
    VECTOR pos;
    s32 hit;

    obj = actor_status.current;
    pos.vx = vel->vx + obj->pos.vx;
    pos.vy = vel->vy + obj->pos.vy;
    pos.vz = vel->vz + obj->pos.vz;
    hit = collision_query_world(pos.vx, pos.vy, pos.vz, obj->collision_radius, ACTOR_SHAPE(obj),
                                actor_status.actor_collision_query_flags);
    if (hit == 0) {
        obj->pos.vx = pos.vx;
        obj->pos.vy = pos.vy;
        obj->pos.vz = pos.vz;
    } else if (collision_query_world(pos.vx, obj->pos.vy, obj->pos.vz, obj->collision_radius,
                                     ACTOR_SHAPE(obj), actor_status.actor_collision_query_flags)) {
        vel->vx = -vel->vx;
    } else if (collision_query_world(obj->pos.vx, pos.vy, obj->pos.vz, obj->collision_radius,
                                     ACTOR_SHAPE(obj), actor_status.actor_collision_query_flags)) {
        vel->vy = -vel->vy;
    } else if (collision_query_world(obj->pos.vx, obj->pos.vy, pos.vz, obj->collision_radius,
                                     ACTOR_SHAPE(obj), actor_status.actor_collision_query_flags)) {
        vel->vz = -vel->vz;
    }
    return hit;
}

/* Starts a jump of the current record to (x, y, z); returns its time or -1. */
ADDRESS(0x8004e27c, 0xa0)
s32 actor_start_ballistic_motion(s32 high, s32 x, s32 y, s32 z, s32 gravity, s32 speed)
{
    Actor *obj;
    s16 time;

    obj = actor_status.current;
    if (trajectory_solve_motion_between_points(high, obj->pos.vx, obj->pos.vy, obj->pos.vz, x, y, z, gravity,
                                               speed, &time, &obj->ballistic_horizontal_speed,
                                               &obj->ballistic_launch_speed_y) != 0) {
        return -1;
    }
    obj->vertical_motion_state = 0x30;
    obj->vel.vy = 1;
    obj->ballistic_acceleration = gravity;
    obj->ballistic_origin_y = obj->pos.vy;
    return time;
}

ADDRESS(0x8004e31c, 0x14)
void actor_suspend_vertical_motion(void)
{
    actor_status.current->vertical_motion_state = 0x60;
}

/* Falls, lands and jumps the current record (vertical_motion_state 0, 0x10 falling, 0x20 rising, 0x30
 * jumping). */
ADDRESS(0x8004e330, 0x3c8)
void actor_update_vertical_motion(void)
{
    Actor *obj = actor_status.current;
    ActorGroup *def = actor_status.current_group;
    u16 *wet = &map_world.collision_layer_offset;

    collision_probe_floor_height(obj->pos.vx, obj->pos.vy, obj->pos.vz, obj->collision_radius,
                                 ACTOR_SHAPE(obj));
    obj->layer_mask = *wet == 0 ? 1 : 2;
    if (obj->flags & 0x400) {
        map_world.collision_floor_height = map_world.collision_layer_height;
    }
    switch (obj->vertical_motion_state) {
    case 0: {
        s32 dy;

        dy = map_world.collision_floor_height - obj->pos.vy;
        if (dy < 0) {
            obj->vertical_motion_state = 0x20;
            obj->vel.vy = -100;
        } else if (dy > 0) {
            obj->vertical_motion_state = 0x10;
            obj->vel.vy = 0;
        }
        return;
    }
    case 0x10: {
        s32 y;
        s32 hit;

        y = obj->pos.vy + obj->vel.vy;
        hit = collision_query_world(obj->pos.vx, y, obj->pos.vz, obj->collision_radius, ACTOR_SHAPE(obj),
                                    actor_status.actor_collision_query_flags);
        if (hit == 0) {
        fall:
            obj->pos.vy = y;
            obj->vel.vy += def->vertical_acceleration;
            return;
        }
        if (hit == 0x80 && obj->vel.vy > 40) {
            player_apply_damage(0, def->landing_damage, 0, 0, 0, 0, 0, 0, 0, 0x1000, 10, &obj->pos);
        }
        if (hit & 4) {
            if (obj->flags & 0x400) {
                s32 floor = map_world.collision_layer_height;

                if (obj->pos.vy < floor) {
                    goto fall;
                }
                obj->pos.vy = floor;
            } else {
                obj->pos.vy = map_world.collision_floor_height;
            }
            obj->vel.vy = 0;
            goto idle;
        }
        if (obj->flags & 0x400) {
            goto fall;
        }
        goto idle;
    }
    case 0x20:
        obj->pos.vy += obj->vel.vy;
        obj->vel.vy += 5;
        if (map_world.collision_floor_height < obj->pos.vy && obj->vel.vy < 0) {
            return;
        }
        obj->pos.vy = map_world.collision_floor_height;
    idle:
        obj->vertical_motion_state = 0;
        return;
    case 0x30: {
        s32 jump_y;
        s32 jump_hit;

        jump_y = obj->ballistic_origin_y - obj->ballistic_launch_speed_y * obj->vel.vy
            + ((obj->ballistic_acceleration * obj->vel.vy * obj->vel.vy) >> 1);
        jump_hit = collision_query_world(obj->pos.vx, jump_y, obj->pos.vz, obj->collision_radius,
                                         ACTOR_SHAPE(obj), actor_status.actor_collision_query_flags);
        if (jump_hit == 0) {
            obj->pos.vy = jump_y;
            obj->vel.vy++;
            obj->layer_mask = *wet == 0 ? 1 : 2;
            return;
        }
        if (jump_hit == 0x80) {
            player_apply_damage(0, def->landing_damage, 0, 0, 0, 0, 0, 0, 0, 0x1000, 10, &obj->pos);
        }
        obj->vertical_motion_state = 0x10;
        obj->vel.vy = 0;
        return;
    }
    case 0x60:
        break;
    }
}

/* Scales the current record's horizontal velocity toward speed, then moves it. */
ADDRESS(0x8004e6f8, 0x12c)
s32 actor_damp_horizontal_motion(s32 speed, s32 mode)
{
    Actor *obj;
    s32 length;

    obj = actor_status.current;
    if (obj->vertical_motion_state == 0) {
        length = SquareRoot0(obj->vel.vx * obj->vel.vx + obj->vel.vz * obj->vel.vz);
        if (length == 0) {
            return 0;
        }
        obj->vel.vx = value_approach(obj->vel.vx, 0, obj->vel.vx * speed * 2 / length);
        obj->vel.vz = value_approach(obj->vel.vz, 0, obj->vel.vz * speed * 2 / length);
    }
    return actor_move_horizontal_with_collision(&obj->vel, mode);
}

/* Accelerates the current record along angle, then moves it. */
ADDRESS(0x8004e824, 0xc8)
s32 actor_move_along_heading(s32 angle, s32 scale_x, s32 scale_z, s32 mode)
{
    Actor *obj;
    struct {
        s32 v[2];
    } target, step;

    obj = actor_status.current;
    angle_to_forward_xz(angle, target.v);
    step = target;
    vector2i_scale_shift11(scale_x, target.v);
    vector2i_scale_shift11(scale_z, step.v);
    obj->vel.vx = value_approach(obj->vel.vx, target.v[0], step.v[0]);
    obj->vel.vz = value_approach(obj->vel.vz, target.v[1], step.v[1]);
    return actor_move_horizontal_with_collision(&obj->vel, mode);
}

ADDRESS(0x8004e8ec, 0x28)
s32 func_8004e8ec(s32 angle, s32 target)
{
    s16 difference = target - angle;

    if (difference >= 2048) {
        return 0x1000 - difference;
    }
    return difference & 0xfff;
}

ADDRESS(0x8004e914, 0x14)
s32 func_8004e914(s32 angle, s32 target)
{
    s16 difference = angle - target;

    return difference <= 2048;
}

/*
 * Turns obj toward target: the turn rate obj->unk58 grows by accel up to max.
 * target arrives as an int (actor_update_behavior passes vector_xz_to_angle's result
 * and Actor.unk20 unconverted); retail narrows it to 16 bits for each
 * angle helper call.
 */
ADDRESS(0x8004e928, 0x154)
void actor_turn_toward_angle(Actor *obj, int target, s32 max, s32 accel)
{
    s32 yaw;

    if (angle_shortest_delta((s16)target, obj->angle.vy) != 0) {
        if (angle_mod_delta_le_half_turn(target, obj->angle.vy)) {
            obj->turn_rate += accel;
            if (obj->turn_rate > max) {
                obj->turn_rate = max;
            }
        } else {
            obj->turn_rate -= accel;
            if (obj->turn_rate < -max) {
                obj->turn_rate = -max;
            }
        }
        yaw = obj->angle.vy;
        obj->angle.vy += obj->turn_rate;
        if (obj->turn_rate > 0) {
            if (angle_signed_greater_than((s16)target, yaw)
                && !angle_signed_greater_than((s16)target, obj->angle.vy)) {
                obj->angle.vy = target;
            }
        } else {
            if (angle_signed_greater_than(yaw, (s16)target)
                && !angle_signed_greater_than(obj->angle.vy, (s16)target)) {
                obj->angle.vy = target;
            }
        }
    } else {
        obj->turn_rate = 0;
    }
}

ADDRESS(0x8004ea7c, 0x74)
/* Returns actor_move_along_heading's result (FDAT module slot 17 handlers test it). */
s32 actor_turn_and_move_along_heading(s16 target, s32 scale_x, s32 max, s32 scale_z, s32 accel, s32 mode)
{
    Actor *obj;

    obj = actor_status.current;
    actor_turn_toward_angle(obj, target, max, accel);
    return actor_move_along_heading(obj->angle.vy, scale_x, scale_z, mode);
}

/* Walks the current record toward (x, z); -1 when face is set, it is close and not facing. */
ADDRESS(0x8004eaf0, 0x118)
s32 actor_turn_and_move_toward_point(s32 x, s32 z, s32 scale_x, s32 max, s16 face, s32 scale_z, s32 accel,
                                     s32 mode)
{
    Actor *obj = actor_status.current;
    s32 dx = x - obj->pos.vx;
    s32 dz = z - obj->pos.vz;
    s32 angle = vector_xz_to_angle(dx, dz);
    s32 distance = abs(dx) + abs(dz);

    if (face != -1 && distance <= 600 && !angle_within_tolerance(angle, face, 0x320)) {
        return -1;
    }
    actor_turn_and_move_along_heading(angle, scale_x, max, scale_z, accel, mode);
    return angle & 0xfff;
}

/* Accelerates the current record along angle in 3D, then moves it and applies its fall. */
ADDRESS(0x8004ec08, 0x148)
s32 actor_move_along_euler_angles(SVECTOR *angle, s32 scale_a, s32 scale_b, s32 mode)
{
    Actor *obj;
    SVECTOR target;
    SVECTOR step;
    s32 r;
    s32 y;

    obj = actor_status.current;
    pitch_yaw_to_forward_vector(angle, &target);
    step = target;
    vector3s_scale_shift12(scale_a, &target);
    vector3s_scale_shift12(scale_b, &step);
    obj->vel.vx = value_approach(obj->vel.vx, target.vx, step.vx);
    obj->vel.vy = value_approach(obj->vel.vy, target.vy, step.vy);
    obj->vel.vz = value_approach(obj->vel.vz, target.vz, step.vz);
    r = actor_move_horizontal_with_collision(&obj->vel, mode) != 0;
    y = obj->vel.vy + obj->pos.vy;
    if (collision_query_world(obj->pos.vx, y, obj->pos.vz, obj->collision_radius, ACTOR_SHAPE(obj),
                              actor_status.actor_collision_query_flags) == 0) {
        obj->pos.vy = y;
    } else {
        r |= 2;
    }
    return r;
}

/* Returns actor_move_along_euler_angles's result (actor_update_behavior tests it). */
ADDRESS(0x8004ed50, 0x90)
s32 actor_turn_and_move_along_euler_angles(SVECTOR *angle, s32 scale_a, s32 max, s32 scale_b, s32 accel,
                                           s32 mode)
{
    Actor *obj;

    obj = actor_status.current;
    actor_turn_toward_angle(obj, angle->vy, max, accel);
    obj->angle.vx = angle_approach(obj->angle.vx, angle->vx, 8);
    return actor_move_along_euler_angles(&obj->angle, scale_a, scale_b, mode);
}

/* A vertex of obj's posed model relative to its position. */
ADDRESS(0x8004ede0, 0x100)
s32 actor_sample_rotated_animation_vertex(Actor *obj, s32 vertex, VECTOR *out)
{
    SVECTOR rotation;
    SVECTOR v;

    if (animation_sample_vertex(obj->definition_id + 128, obj->animation_id, obj->animation_phase, vertex,
                                &v)) {
        v.vx = 0;
        v.vy = -obj->collision_height >> 1;
        v.vz = -obj->collision_radius;
    } else {
        v.vx = v.vx * obj->scale.vx >> 12;
        v.vy = v.vy * obj->scale.vy >> 12;
        v.vz = v.vz * obj->scale.vz >> 12;
    }
    rotation.vx = obj->angle.vx;
    rotation.vy = obj->angle.vy + 2048;
    rotation.vz = obj->angle.vz;
    vector_rotate_yxz(&rotation, &v, out);
    return 1;
}

/* obj's aim point (Actor.flags bits 0-1: position, offset, rotated offset). */
ADDRESS(0x8004eee0, 0x128)
VECTOR *actor_resolve_group_position(Actor *obj, VECTOR *out)
{
    ActorGroup *def;

    switch (obj->flags & 3) {
    case 0:
        return &obj->pos;
    case 1:
        def = &actor_status.groups[obj->group_index];
        out->vx = obj->pos.vx + def->position_offset_x;
        out->vy = obj->pos.vy + def->position_offset_y;
        out->vz = obj->pos.vz + def->position_offset_z;
        return out;
    case 2:
        def = &actor_status.groups[obj->group_index];
        vector_rotate_yxz(&obj->angle, (SVECTOR *)&def->position_offset_x, out);
        out->vx += obj->pos.vx;
        out->vy += obj->pos.vy;
        out->vz += obj->pos.vz;
        return out;
    default:
        break;
    }
    /* Mode 3 returns whatever is left in the return register. */
}
