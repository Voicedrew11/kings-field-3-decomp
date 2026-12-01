/*
 * GAME.EXE: Actor behaviour: the walk animation pick, aiming at the target (the
 * AIM macro, local to this file), group effects, target sounds and the
 * per-frame script interpreter actor_update_behavior.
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

/* Picks the current record's walk animation from its turn rate and climb. */
ADDRESS(0x8004f008, 0x1c8)
void actor_update_motion_animation(s32 idle, s32 left, s32 right, s32 up, s32 down, s32 speed)
{
    Actor *obj;
    s32 anim;
    s32 turn;

    obj = actor_status.current;
    anim = idle;
    turn = 0;
    if (obj->turn_rate > 0) {
        anim = right;
        turn = obj->turn_rate;
    } else if (obj->turn_rate < 0) {
        anim = left;
        turn = -obj->turn_rate;
    }
    if (obj->vel.vy > 10) {
        if (turn < obj->vel.vy) {
            anim = up;
        }
    } else if (obj->vel.vy < 10 && turn < -obj->vel.vy) {
        anim = down;
    }
    if (obj->animation_id == idle) {
        actor_advance_animation_wrapped(obj, speed);
        if (actor_animation_crossed_phase(obj, 0)) {
            actor_set_animation_if_changed(anim);
        }
    } else if (obj->animation_id == left) {
        if (obj->animation_phase < 2048) {
            actor_advance_animation_clamped(obj, speed);
        } else if (anim != left) {
            actor_advance_animation_clamped(obj, speed);
            if (obj->animation_phase >= 4095) {
                actor_set_animation(anim);
            }
        }
    } else if (obj->animation_id == right) {
        if (obj->animation_phase < 2048) {
            actor_advance_animation_clamped(obj, speed);
        } else if (anim != right) {
            actor_advance_animation_clamped(obj, speed);
            if (obj->animation_phase >= 4095) {
                actor_set_animation(anim);
            }
        }
    } else if (obj->animation_id == up) {
        if (obj->animation_phase < 2048) {
            actor_advance_animation_clamped(obj, speed);
        } else if (anim != up) {
            actor_advance_animation_clamped(obj, speed);
            if (obj->animation_phase >= 4095) {
                actor_set_animation(anim);
            }
        }
    } else if (obj->animation_id == down) {
        if (obj->animation_phase < 2048) {
            actor_advance_animation_clamped(obj, speed);
        } else if (anim != down) {
            actor_advance_animation_clamped(obj, speed);
            if (obj->animation_phase >= 4095) {
                actor_set_animation(anim);
            }
        }
    }
}

/* Aims from `from` at target, leading the player's motion over steps refinements. */
ADDRESS(0x8004f1d0, 0x244)
s32 actor_compute_target_direction(Actor *obj, VECTOR *from, s32 speed, VECTOR *target, SVECTOR *out,
                                   s32 pitch, s16 turn, s32 steps)
{
    VECTOR at;
    SVECTOR angle;
    s32 d;

    at = *from;
    for (;;) {
        vector_displacement_to_pitch_yaw(at.vx - target->vx, -(target->vy + 1600) + at.vy, at.vz - target->vz,
                                         &angle);
        d = (angle.vy - obj->angle.vy) & 0xfff;
        if (d >= 2048) {
            d = 0x1000 - d;
        }
        d = (d << 12) / turn;
        if (d > 0x1000) {
            d = 0x1000;
        }
        angle.vy = angle_lerp_shortest_q12(angle.vy, obj->angle.vy, d);
        if ((s16)pitch == -1) {
            d = (angle.vx - obj->angle.vx) & 0xfff;
            if (d >= 2048) {
                d = 0x1000 - d;
            }
            angle.vx = angle_lerp_shortest_q12(angle.vx, obj->angle.vx, d);
        } else {
            angle.vx = pitch;
        }
        pitch_yaw_to_forward_vector(&angle, out);
        vector3s_scale_shift12(speed, out);
        if (--steps == 0) {
            break;
        }
        vector_add_scaled_delta(from, &cur_avatar_status.frame_displacement,
                                fixed_vector3_length(target->vx - at.vx, target->vy - at.vy,
                                                     target->vz - at.vz) / speed, &at);
    }
    return angle.vy;
}

/* Aims a shot of speed from pos at target. */
#define AIM(speed) actor_compute_target_direction(obj, target, speed, &pos, &dir, -1, 0x400, 1)

/*
 * Fires effect kind of the current record (damage_multiplier_tenths goes to
 * effect_construct_record with it) from its model vertex (-1: the
 * offset in the next three arguments rotated by its angle; -2: between two
 * vertices, aimed at a point eased toward the player): Effect records
 * through effect_construct_record, aimed at the player. The arguments past vertex
 * are read through its address: retail homes a2/a3 like a `...` function
 * and stores vertex to its slot.
 */
ADDRESS(0x8004f414, 0xb8c)
void actor_dispatch_group_effect(s32 kind, s32 damage_multiplier_tenths, s32 vertex, ...)
{
    Actor *obj;
    Actor *o;
    Effect *shot;
    ActorGroup *def;
    VECTOR *target;
    s32 *args;
    VECTOR pos;
    VECTOR off;
    VECTOR from;
    VECTOR aim;
    SVECTOR dir;
    SVECTOR sv;
    SVECTOR rot;
    VECTOR p;
    s32 time;
    s32 pitch;
    s32 speed;
    s32 i;
    s32 delay;
    u16 n;

    args = &vertex;
    target = &cur_avatar_status.pos;
    obj = actor_status.current;
    if (vertex == -1) {
        rot.vx = args[1];
        rot.vy = args[2];
        rot.vz = args[3];
        args += 3;
        vector_rotate_yxz(&obj->angle, &rot, &off);
    } else if (vertex == -2) {
        actor_sample_rotated_animation_vertex(obj, args[1], &from);
        actor_sample_rotated_animation_vertex(obj, args[2], &off);
        args += 3;
        speed = args[0];
        aim.vx = fixed_lerp_q12(cur_avatar_status.pos.vx, ((off.vx - from.vx) << 8) + obj->pos.vx, speed);
        aim.vy = fixed_lerp_q12(cur_avatar_status.pos.vy, ((off.vy - from.vy) << 8) + obj->pos.vy, speed);
        aim.vz = fixed_lerp_q12(cur_avatar_status.pos.vz, ((off.vz - from.vz) << 8) + obj->pos.vz, speed);
        target = &aim;
    } else {
        actor_sample_rotated_animation_vertex(obj, vertex, &off);
    }
    pos.vx = obj->pos.vx + off.vx;
    pos.vy = obj->pos.vy + off.vy;
    pos.vz = obj->pos.vz + off.vz;
    switch (kind) {
    case 0:
    case 0x56:
    case 0x66:
        audio_play_spatial_default_range(0x31, &pos, 0x6e, 0);
        AIM(500);
        shot = effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir);
        if (shot != NULL) {
            shot->cooldown = 3;
        }
        break;
    case 0xf:
        actor_compute_target_direction(obj, target, 0x200, &pos, &dir, 0, 0x400, 1);
        effect_construct_record((u8)damage_multiplier_tenths, 0x81, (u8)kind, &pos, &dir, 0, 0);
        effect_construct_record((u8)damage_multiplier_tenths, 0x81, (u8)kind, &pos, &dir, 0, 1);
        break;
    case 0x27:
        if (cur_avatar_status.paralysis_timer != 0) {
            obj->flags |= 0x100;
        }
    case 0x26:
        actor_compute_target_direction(obj, target, 0, &pos, &dir, -1, 0x400, 1);
        shot = effect_construct_record((u8)damage_multiplier_tenths, 0x81, (u8)kind, &pos, &dir);
        if (shot != NULL) {
            shot->cooldown = 0;
        }
        break;
    case 0x13:
        kind = 0x71;
        goto lob;
    case 0x29:
    case 0x7d:
        kind = 0x7d;
        goto lob;
    case 0x2d:
    case 0x81:
        kind = 0x81;
    lob:
        AIM(600);
        delay = (fixed_vector3_length(pos.vx - target->vx, pos.vy - target->vy,
                                      pos.vz - target->vz) - 2000) / 600;
        if (delay < 0) {
            delay = 0;
        }
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir, delay);
        break;
    case 0xd:
        AIM(0x2a8);
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir);
        break;
    case 0xb:
        for (i = 0; i < 4; i++) {
            AIM(200);
            effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir, i);
        }
        break;
    case 0x32:
        for (i = 0; i < 4; i++) {
            AIM(200);
            effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir);
        }
        break;
    case 0x2a:
        AIM(600);
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir, &obj->angle);
        break;
    case 0x2c:
        AIM(0x1a4);
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir);
        break;
    case 0x35:
        AIM(300);
        effect_construct_record((u8)damage_multiplier_tenths, 0x81, (u8)kind, &pos, &dir);
        break;
    case 0x31:
        AIM(600);
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir);
        break;
    case 0x44:
        AIM(0x226);
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, 0x7c, &pos, &dir);
        break;
    case 0x45:
        AIM(700);
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, 0x7b, &pos, &dir);
        break;
    case 0x42:
        vector_displacement_to_pitch_yaw(target->vx - pos.vx, -(pos.vy + 1600) + target->vy,
                                         target->vz - pos.vz, &sv);
        pitch_yaw_to_forward_vector(&sv, &dir);
        vector3s_scale_shift12(0x400, &dir);
        pos.vx += dir.vx;
        pos.vy += dir.vy;
        pos.vz += dir.vz;
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir, &sv);
        break;
    case 2:
    case 0x57:
        AIM(400);
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir, 0xfe, 2);
        break;
    case 0x2e:
        kind = 100;
    case 0x64:
        AIM(0x3c0);
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir);
        break;
    case 0x2f:
        AIM(0x1a4);
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir);
        break;
    case 0x30:
        AIM(0x1e0);
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir);
        break;
    case 7:
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir, 0x1000, 0x100,
                                0x1000, 1);
        break;
    case 0x55:
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, NULL,
                                actor_status.current_index, vertex,
                                SCRIPT_U16((u8 *)args[1], 4));
        break;
    case 0x28:
        pitch_yaw_to_forward_vector(&obj->angle, &dir);
        vector3s_scale_shift12(0x226, &dir);
        shot = effect_construct_record((u8)damage_multiplier_tenths, 0x83, 0x28, &pos, &dir);
        if (shot != NULL) {
            shot->cooldown = 3;
        }
        break;
    case 6:
    case 0x33:
    case 0x34:
        AIM(300);
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir);
        break;
    case 0x1f:
    case 0x20:
    case 0x21:
    case 0x22:
    case 0x23:
    case 0x24:
    case 0x25:
        AIM(300);
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir, &obj->angle);
        break;
    case 0x12:
    case 0x14:
        vector_displacement_to_pitch_yaw(target->vx - pos.vx, -(pos.vy + 1600) + target->vy,
                                         target->vz - pos.vz, &sv);
        pitch_yaw_to_forward_vector(&sv, &dir);
        if (kind == 0x12) {
            vector3s_scale_shift12(200, &dir);
        } else {
            vector3s_scale_shift12(20, &dir);
        }
        effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir, &obj->angle, 600,
                                60, 0x80, 0x8c, 0xa0);
        break;
    case 0x76:
        n = SCRIPT_U16((u8 *)args[1], 4);
        o = actor_pool_find_free();
        if (o == NULL) {
            break;
        }
        AIM(400);
        o->slot_state = 5;
        o->group_index = n;
        o->unk4 = 0;
        o->placement_flags = 0;
        o->layer_mask = obj->home_layer_mask;
        o->lifecycle = 1;
        def = &actor_status.groups[n];
        o->flags = def->initial_actor_flags;
        o->render_depth_offset = def->render_depth_offset;
        o->pos.vx = pos.vx;
        o->pos.vy = pos.vy + 4096;
        o->pos.vz = pos.vz;
        actor_initialize_from_group(o);
        o->vel = dir;
        o->angle = obj->angle;
        actor_select_target_type_in_own_group(o, 0x1d);
        break;
    case 0x50:
    case 0x53:
        p = *target;
        i = 6;
        for (;;) {
            if (trajectory_solve_time_angle(0, fixed_vector2_length(p.vx - pos.vx, p.vz - pos.vz),
                                            pos.vy + (1400 - p.vy), 10, 800, &time, &pitch)) {
                pitch = 0x100;
            }
            if (--i == 0) {
                break;
            }
            vector_add_scaled_delta(target, &cur_avatar_status.frame_displacement, time >> 6, &p);
        }
        sv.vy = actor_compute_target_direction(obj, &p, 800, &pos, &dir, (s16)pitch, 0xc00, 1);
        sv.vx = pitch;
        sv.vz = 0;
        shot = effect_construct_record((u8)damage_multiplier_tenths, 0x83, (u8)kind, &pos, &dir, &sv);
        if (shot != NULL) {
            shot->arg.h.unk44 = pos.vy;
            shot->updates_remaining = 0x32;
            shot->phase = 0;
        }
        break;
    }
}

/* Note offset for obj's sound: lower for a larger record, plus a little noise. */
ADDRESS(0x8004ffa0, 0x70)
s32 actor_sound_note_offset(Actor *obj)
{
    s32 note = 16 - (s8)(obj->scale.vy >> 8);

    if (note > 12) {
        note = 12;
    } else if (note < -12) {
        note = -12;
    }
    return note + (((rand() * 5) >> 15) - 2);
}

/* Plays the sound effect of obj's running script record at obj. */
ADDRESS(0x80050010, 0x98)
void actor_play_target_sound(Actor *obj)
{
    u8 *script;

    script = obj->target;
    if (obj->flags & 0x800000) {
        audio_play_spatial_range(script[4] + 240, &obj->pos, 0x7f, 0x6000, 0x7800,
                                 actor_sound_note_offset(obj));
    } else {
        audio_play_spatial_default_range(script[4] + 240, &obj->pos, 0x6e, actor_sound_note_offset(obj));
    }
}

/*
 * Runs one frame of the current record's script record (actor_status.current
 * and .def): its sound and light fade first, then the record's behaviour by
 * target type (Actor.target_type; target_action_state 0 starts it), FDAT slot 17 for the ids this
 * module does not know, and last the ride on its target record (flag 0x10).
 * The angles passed to actor_move_along_heading are narrowed to s16 here; the FDAT
 * callers pass theirs as int.
 */
ADDRESS(0x800500a8, 0x2db4)
void actor_update_behavior(void)
{
    Actor *obj;
    ActorGroup *def;
    u8 *script;
    s32 phase;
    SVECTOR dir;
    VECTOR at;
    SVECTOR target;
    SVECTOR step;

    obj = actor_status.current;
    def = actor_status.current_group;
    script = obj->target;
    if (obj->flags & 4) {
        actor_status.actor_collision_query_flags = 3;
    } else {
        actor_status.actor_collision_query_flags = 0x93;
    }
    map_cell_add_layer_occupancy(obj->pos.vx, obj->pos.vz, obj->collision_radius, -1);
    if (script[4] != 0xff) {
        s32 n;
        s32 slot;

        n = SCRIPT_U16(script, 10) % 0x4000;
        if (script[0] != 0x15 || obj->target_phase == 2) {
            switch (SCRIPT_U16(script, 10) & 0xc000) {
            case 0:
                if (actor_animation_crossed_phase(obj, n)) {
                    actor_play_target_sound(obj);
                }
                break;
            case 0x8000:
                if ((rand() >> 3) < n) {
                    actor_play_target_sound(obj);
                }
                break;
            case 0x4000:
                slot = n * actor_status.current_index / 3 % n;
                if (actor_status.actor_update_frame_count % n == slot) {
                    actor_play_target_sound(obj);
                }
                break;
            }
        }
    }
    if (obj->flags & 0x200000) {
        u8 *light;

        light = actor_find_target_of_type(def, 2);
        if (light != NULL) {
            switch (obj->hit_flash_phase) {
            case 0:
                obj->lighting_override_index = 0x3b;
                obj->lighting_blend = 0;
                obj->render_mode &= 0xf8;
                obj->render_mode |= light[14];
                obj->hit_flash_phase++;
                break;
            case 1:
                obj->lighting_blend += 512;
                if (obj->lighting_blend >= 4096) {
                    obj->lighting_blend = 0xfff;
                    obj->hit_flash_phase++;
                }
                break;
            case 2:
                obj->lighting_blend -= 512;
                if (obj->lighting_blend < 0) {
                    obj->lighting_blend = 0;
                    obj->hit_flash_phase++;
                }
                break;
            case 3:
                if (obj->definition_id < 50) {
                    obj->lighting_override_index = 0x3e;
                } else {
                    obj->lighting_override_index = 0x37;
                }
                if (obj->flags & 0x80) {
                    obj->render_mode |= 7;
                } else {
                    obj->render_mode &= 0xfb;
                }
                obj->lighting_blend = 0x800;
                obj->flags &= ~0x200000;
                break;
            }
        }
    }
    switch (obj->target_type) {
    case 2:
        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            obj->target_phase = 0;
            actor_set_animation(script[1]);
        }
        phase = obj->target_phase;
        if (phase < 2 || !(obj->flags & 0x800)) {
            actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
        }
        switch (phase) {
        case 0:
            obj->lighting_override_index = 0x3b;
            obj->lighting_blend = 0;
            obj->render_mode &= 0xf8;
            obj->render_mode |= script[14];
            obj->target_phase++;
            break;
        case 1:
            if (obj->lighting_blend < 4096) {
                obj->lighting_blend += 512;
            }
            if (obj->animation_phase >= 2047) {
                obj->target_phase++;
            }
            break;
        case 2:
            if (obj->lighting_blend > 0) {
                obj->lighting_blend -= 512;
            }
            if (obj->animation_phase >= 4095) {
                obj->target_phase++;
            }
            break;
        case 3:
            if (obj->definition_id < 50) {
                obj->lighting_override_index = 0x3e;
            } else {
                obj->lighting_override_index = 0x37;
            }
            if (obj->flags & 0x80) {
                obj->render_mode |= 7;
            } else {
                obj->render_mode &= 0xfb;
            }
            obj->lighting_blend = 0x800;
            break;
        }
        if (phase == 3) {
            actor_reset_target_and_reselect();
        }
        actor_damp_horizontal_motion(def->unk1[2] * 2, 10);
        break;
    case 3: {
        u8 *light;

        phase = obj->target_phase;
        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation(script[1]);
            obj->flags &= ~0x10000;
            obj->target_phase = 0;
            light = actor_find_target_of_type(def, 2);
            if (light != NULL) {
                obj->lighting_override_index = 0x3b;
                obj->lighting_blend = 0;
                obj->render_mode &= 0xf8;
                obj->render_mode |= light[14];
            }
        }
        if (obj->target_phase == 0) {
            if (obj->animation_phase >= 1024 && (obj->flags & 0x800)) {
                break;
            }
            actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
            if (actor_find_target_of_type(def, 2) != NULL) {
                if (obj->animation_phase < 2048) {
                    if (obj->lighting_blend < 4096) {
                        obj->lighting_blend += 512;
                    }
                } else if (obj->lighting_blend > 0) {
                    obj->lighting_blend -= 512;
                }
            }
            if (actor_animation_crossed_phase(obj, 0x800)) {
                u16 drop;

                drop = def->gold_drop_center + random_centered_triangular_scaled(def->gold_drop_center);
                if (drop != 0) {
                    map_object_spawn_gold_drop(drop, &obj->pos, -(obj->collision_height >> 1));
                }
                if (obj->slot_state == 0 || obj->slot_state == 4) {
                    if (script[12] != 0xff && (rand() >> 7) < script[13]) {
                        map_object_spawn_effect(1, script[12], &obj->pos, -(obj->collision_height >> 1));
                    }
                } else if (obj->slot_state == 1) {
                    if (obj->death_drop_object_id != 0xff) {
                        map_object_spawn_effect(0, obj->death_drop_object_id, &obj->pos,
                                                -(obj->collision_height >> 1));
                    }
                }
            }
            if (obj->animation_phase >= 4095 || SCRIPT_U16(script, 8) == 0) {
                obj->target_phase = 15;
                if (actor_find_target_of_type(def, 2) != NULL) {
                    if (obj->definition_id < 50) {
                        obj->lighting_override_index = 0x3e;
                    } else {
                        obj->lighting_override_index = 0x37;
                    }
                    if (obj->flags & 0x80) {
                        obj->render_mode |= 7;
                    } else {
                        obj->render_mode &= 0xfb;
                    }
                    obj->lighting_blend = 0x800;
                }
            }
        } else {
            if (obj->target_phase == 99) {
                break;
            }
            obj->target_phase++;
            if (phase >= 20) {
                if (phase == 20) {
                    obj->lighting_override_index = 0x32;
                    obj->lighting_blend = 0x400;
                    obj->render_mode = (obj->render_mode & 7) | 5;
                } else if (phase < 38) {
                    if (obj->lighting_blend < 4096) {
                        obj->lighting_blend += 192;
                    } else {
                        obj->lighting_blend = 0x1000;
                    }
                } else {
                    asset_status.handlers->on_actor_removed(obj);
                    if (obj->slot_state == 1) {
                        actor_set_lifecycle_and_home_position(obj);
                    } else if (obj->slot_state == 2) {
                        obj->lifecycle = 0;
                        actor_set_home_position(obj);
                    } else if (obj->slot_state == 5) {
                        obj->slot_state = 0xff;
                        obj->lifecycle = 0;
                    } else {
                        obj->lifecycle = 2;
                        actor_set_home_position(obj);
                    }
                }
            }
        }
        actor_damp_horizontal_motion(def->unk1[2] * 2, 10);
        break;
    }
    case 0:
        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation(script[1]);
        }
        actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
        actor_damp_horizontal_motion(def->unk1[2], 10);
        if (obj->animation_phase >= 4095) {
            actor_reset_target_and_reselect();
        }
        break;
    case 1:
        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation(script[1]);
            obj->movement_yaw = rand() >> 3;
        } else if (actor_turn_and_move_along_heading(obj->movement_yaw, SCRIPT_U16(script, 12),
                                                     SCRIPT_U16(script, 14), def->unk1[2], def->unk1[3], 5) ||
                   (rand() >> 5) < script[20]) {
            obj->movement_yaw = rand() >> 3;
        }
        actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
        if (obj->animation_phase >= 4095) {
            actor_reset_target_and_reselect();
        }
        break;
    case 12:
    case 16: {
        s32 flags;

        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf1;
            obj->unk72.vz = 0;
            obj->unk72.vy = 0;
            obj->unk72.vx = 0;
            obj->unk72.pad = collision_sample_map_layer_height(obj->home_layer_mask,
                                                               (obj->home_cell_x << 11) + obj->unk24,
                                                               (obj->home_cell_z << 11) + obj->unk22,
                                                               obj->collision_radius, obj->collision_height) +
                             obj->vertical_anchor_offset;
            actor_set_animation_if_changed(script[1]);
            flags = 3;
            actor_suspend_vertical_motion();
        } else {
            flags = actor_turn_and_move_along_euler_angles(&obj->unk72, SCRIPT_U16(script, 12),
                                                           SCRIPT_U16(script, 14), def->unk1[2], def->unk1[3],
                                                           0x11);
            if ((rand() >> 5) < script[19]) {
                flags |= 1;
            }
            if ((rand() >> 5) < script[19]) {
                flags |= 2;
            }
            if (obj->unk72.pad + SCRIPT_U16(script, 16) < obj->pos.vy) {
                obj->vel.vy -= script[18];
            } else if (obj->pos.vy < obj->unk72.pad - SCRIPT_U16(script, 16)) {
                obj->vel.vy += script[18];
            }
        }
        if (flags & 1) {
            obj->unk72.vy = rand() >> 3;
        }
        if (flags & 2) {
            obj->unk72.vx = (rand() >> 5) - 512;
        }
        if (obj->target_type == 16) {
            actor_update_motion_animation(script[1], script[20], script[21], script[22], script[23],
                                          SCRIPT_U16(script, 8));
        } else {
            actor_advance_animation_wrapped(obj, SCRIPT_U16(script, 8));
        }
        break;
    }
    case 5: {
        s32 r;
        s32 mode;
        s32 dist;

        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation(script[1]);
            switch (obj->previous_target_type) {
            case 4:
            case 18:
            case 23:
            case 24:
                ACTOR_B70(obj) = 1;
                break;
            default:
                ACTOR_B70(obj) = 0;
                break;
            }
            ACTOR_B71(obj) = 0;
        }
        if (rand() < 6000) {
            dist = fixed_vector2_length(cur_avatar_status.pos.vx - obj->pos.vx,
                                        cur_avatar_status.pos.vz - obj->pos.vz);
            if (dist >= SCRIPT_U16(script, 22)) {
                ACTOR_B70(obj) = 0;
            } else if (dist <= SCRIPT_U16(script, 20)) {
                ACTOR_B70(obj) = 1;
            }
        }
        obj->movement_yaw = vector_xz_to_angle(cur_avatar_status.pos.vx - obj->pos.vx,
                                               cur_avatar_status.pos.vz - obj->pos.vz);
        mode = 0x21;
        if (ACTOR_B71(obj) == 0) {
            mode = 5;
        }
        if (ACTOR_B70(obj) == 0) {
            r = actor_turn_and_move_along_heading(obj->movement_yaw, SCRIPT_U16(script, 12),
                                                  SCRIPT_U16(script, 14), def->unk1[2], def->unk1[3], mode);
        } else {
            r = actor_move_along_heading((s16)(obj->movement_yaw + 2048), SCRIPT_U16(script, 12),
                                         def->unk1[2], mode);
        }
        if (r & 0x100) {
            if (ACTOR_B71(obj) == 0) {
                if (rand() < SCRIPT_U16(script, 24)) {
                    ACTOR_B71(obj) = 1;
                } else if (r != 0) {
                    ACTOR_B70(obj) = ACTOR_B70(obj) == 0;
                }
            }
        } else {
            ACTOR_B71(obj) = 0;
            if (r != 0) {
                ACTOR_B70(obj) = ACTOR_B70(obj) == 0;
            }
        }
        actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
        if (obj->animation_phase >= 4095) {
            actor_reset_target_and_reselect();
        }
        break;
    }
    case 13:
    case 17: {
        s32 dx;
        s32 dy;
        s32 dz;
        s32 dist;

        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation_if_changed(script[1]);
            obj->target_phase = 0;
        }
        dx = cur_avatar_status.pos.vx - obj->pos.vx;
        dy = cur_avatar_status.pos.vy - obj->pos.vy - 1600;
        dz = cur_avatar_status.pos.vz - obj->pos.vz;
        dist = fixed_vector3_length(dx, dy, dz);
        vector_displacement_to_pitch_yaw(dx, dy, dz, &obj->unk72);
        if (obj->unk72.vx > 0xe00) {
            obj->unk72.vx = 0xe00;
        } else if (obj->unk72.vx > 0x200) {
            obj->unk72.vx = 0x200;
        }
        if (dist >= SCRIPT_U16(script, 22)) {
            obj->target_phase = 0;
            obj->target_action_state = 0xf1;
        } else if (dist <= SCRIPT_U16(script, 20)) {
            obj->target_phase = 1;
            obj->target_action_state = 0xf0;
        }
        if (obj->target_phase == 0) {
            actor_turn_and_move_along_euler_angles(&obj->unk72, SCRIPT_U16(script, 12),
                                                   SCRIPT_U16(script, 14), def->unk1[2], def->unk1[3], 0x11);
        } else {
            dir.vx = -512;
            dir.vy = obj->unk72.vy + 2048;
            dir.vz = 0;
            actor_turn_and_move_along_euler_angles(&dir, SCRIPT_U16(script, 12), SCRIPT_U16(script, 14),
                                                   def->unk1[2], def->unk1[3], 0x11);
        }
        if (obj->target_type == 17) {
            actor_update_motion_animation(script[1], script[24], script[25], script[26], script[27],
                                          SCRIPT_U16(script, 8));
        } else {
            actor_advance_animation_wrapped(obj, SCRIPT_U16(script, 8));
        }
        break;
    }
    case 9:
        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            obj->target_phase = 0;
            actor_set_animation(script[20]);
        }
        switch (obj->target_phase) {
        case 0:
            if (actor_move_along_heading((s16)(obj->angle.vy + 2048), SCRIPT_U16(script, 18), def->unk1[2],
                                         5) == 0) {
                actor_advance_animation_wrapped(obj, SCRIPT_U16(script, 8));
                if (fixed_vector2_length(cur_avatar_status.pos.vx - obj->pos.vx,
                                         cur_avatar_status.pos.vz - obj->pos.vz) <
                    SCRIPT_U16(script, 14)) {
                    break;
                }
            }
            obj->target_phase = 1;
            actor_set_animation(script[1]);
            break;
        case 1:
            actor_advance_animation_clamped(obj, script[22]);
            if (obj->animation_phase < 4095) {
                actor_damp_horizontal_motion(def->unk1[2] * 2, 10);
                break;
            }
            if ((s16)actor_start_ballistic_motion(1, cur_avatar_status.pos.vx, cur_avatar_status.pos.vy - 500,
                                                  cur_avatar_status.pos.vz, script[23],
                                                  SCRIPT_U16(script, 16)) > 0) {
                obj->target_phase = 2;
                actor_damp_horizontal_motion(def->unk1[2] * 2, 10);
                break;
            }
            obj->target_phase = 3;
            actor_set_animation(script[21]);
            break;
        case 2:
            if (obj->vertical_motion_state == 0) {
                obj->target_phase = 3;
                actor_set_animation(script[21]);
                break;
            }
            actor_turn_and_move_along_heading(obj->angle.vy, obj->ballistic_horizontal_speed, 0,
                                              obj->ballistic_horizontal_speed, def->unk1[3], 10);
            break;
        case 3:
            actor_advance_animation_clamped(obj, script[22]);
            if (obj->animation_phase >= 4095) {
                actor_reset_target_and_reselect();
            }
            actor_damp_horizontal_motion(obj->ballistic_horizontal_speed >> 4, 10);
            break;
        }
        break;
    case 10: {
        s32 r;

        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf1;
            actor_set_animation_if_changed(script[1]);
            actor_suspend_vertical_motion();
        }
        r = rand();
        if (r < 2048) {
            obj->vel.vx += SCRIPT_U16(script, 16);
            if (obj->vel.vx > SCRIPT_U16(script, 12)) {
                obj->vel.vx = SCRIPT_U16(script, 12);
            }
        } else if (r < 4096) {
            obj->vel.vx -= SCRIPT_U16(script, 16);
            if (obj->vel.vx < -SCRIPT_U16(script, 12)) {
                obj->vel.vx = -SCRIPT_U16(script, 12);
            }
        }
        r = rand();
        if (r < 2048) {
            obj->vel.vz += SCRIPT_U16(script, 16);
            if (obj->vel.vz > SCRIPT_U16(script, 12)) {
                obj->vel.vz = SCRIPT_U16(script, 12);
            }
        } else if (r < 4096) {
            obj->vel.vz -= SCRIPT_U16(script, 16);
            if (obj->vel.vz < -SCRIPT_U16(script, 12)) {
                obj->vel.vz = -SCRIPT_U16(script, 12);
            }
        }
        r = rand();
        if (r < 2048) {
            obj->vel.vy += SCRIPT_U16(script, 16);
            if (obj->vel.vy > SCRIPT_U16(script, 12)) {
                obj->vel.vy = SCRIPT_U16(script, 12);
            }
        } else if (r < 4096) {
            obj->vel.vy -= SCRIPT_U16(script, 16);
            if (obj->vel.vy < -SCRIPT_U16(script, 12)) {
                obj->vel.vy = -SCRIPT_U16(script, 12);
            }
        }
        actor_move_with_collision(&obj->vel);
        actor_advance_animation_wrapped(obj, SCRIPT_U16(script, 8));
        actor_turn_toward_angle(obj, vector_xz_to_angle(obj->vel.vx, obj->vel.vz), SCRIPT_U16(script, 14),
                                def->unk1[3]);
        break;
    }
    case 132: {
        s16 *p;
        s32 c;
        s32 tries;
        u16 time;
        VECTOR *player;

        tries = 1;
        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            obj->target_phase = SCRIPT_U16(script, 24);
            obj->unk72.vx = 0;
            obj->unk72.vy = 0;
            actor_set_animation(script[1]);
        }
        actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
        p = (s16 *)(script + 28) + obj->unk72.vx;
        for (;;) {
            c = *p;
            obj->unk72.vx++;
            p++;
            if (c == 0x8000) {
                p = (s16 *)(script + 28);
                obj->unk72.vx = 0;
                continue;
            }
            if (c == 0x8001) {
                tries = *p++;
                obj->unk72.vx++;
                continue;
            }
            if (c == 0x8003) {
                p += *p + 1;
                continue;
            }
            if (c == 0x8002) {
                at.vx = *p++;
                obj->unk72.vx++;
                at.vy = *p++;
                obj->unk72.vx++;
                at.vz = *p++;
                obj->unk72.vx++;
            } else {
                actor_sample_rotated_animation_vertex(obj, c, &at);
            }
            at.vx += obj->pos.vx;
            at.vy += obj->pos.vy;
            at.vz += obj->pos.vz;
            if (vector_distance_to_point(&at, cur_avatar_status.pos.vx, cur_avatar_status.pos.vy,
                                         cur_avatar_status.pos.vz, script[14], script[15], 0x6a4) != -1) {
                time = obj->animation_phase;
                obj->animation_phase -= obj->animation_step << 2;
                if ((s16)obj->animation_phase < 0) {
                    obj->animation_phase = 0;
                }
                actor_sample_rotated_animation_vertex(obj, c, &at);
                at.vx += obj->pos.vx;
                at.vy += (script[15] << 4) + obj->pos.vy;
                at.vz += obj->pos.vz;
                player_apply_damage(SCRIPT_U16(script, 18), SCRIPT_U16(script, 20), SCRIPT_U16(script, 22),
                                    script[17], 0, 0, 0, 0, 0, 0x1000, 10, &at);
                obj->animation_phase = time;
                break;
            }
            if (--tries == 0) {
                break;
            }
        }
        if (obj->animation_phase >= 4095) {
            actor_reset_target_and_reselect();
        }
        actor_damp_horizontal_motion(script[13], 10);
        break;
    }
    case 4:
        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation(script[1]);
        }
        actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
        if (actor_animation_crossed_phase(obj, SCRIPT_U16(script, 24))) {
            actor_try_damage_player_in_cone(0, script[14], script[15], script[16], SCRIPT_U16(script, 18),
                                            SCRIPT_U16(script, 20), SCRIPT_U16(script, 22), script[17]);
        }
        if (obj->animation_phase >= 4095) {
            actor_reset_target_and_reselect();
        }
        actor_damp_horizontal_motion(script[13], 10);
        break;
    case 23:
        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            obj->target_phase = SCRIPT_U16(script, 24);
            actor_set_animation(script[1]);
        }
        actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
        if (actor_animation_crossed_phase(obj, obj->target_phase)) {
            obj->target_phase += SCRIPT_U16(script, 40);
            if (obj->target_phase > SCRIPT_U16(script, 38)) {
                obj->target_phase = 0;
            }
            actor_try_damage_player_in_cone(0, script[14], script[15], script[16], SCRIPT_U16(script, 18),
                                            SCRIPT_U16(script, 20), SCRIPT_U16(script, 22),
                                            script[17] | 0x80);
        }
        if (SCRIPT_U16(script, 42) != 0 && actor_animation_crossed_phase(obj, SCRIPT_U16(script, 42))) {
            actor_try_damage_player_in_cone(0, script[28], script[29], script[30], SCRIPT_U16(script, 32),
                                            SCRIPT_U16(script, 34), SCRIPT_U16(script, 36), script[31]);
        }
        if (obj->animation_phase >= 4095) {
            actor_reset_target_and_reselect();
        }
        actor_damp_horizontal_motion(script[13], 10);
        break;
    case 24: {
        s32 speed;
        s32 turn;

        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation(script[1]);
        }
        actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
        if (obj->animation_phase >= SCRIPT_U16(script, 34)) {
            speed = 0;
            turn = SCRIPT_S16(script, 38);
        } else if (obj->animation_phase >= SCRIPT_U16(script, 32)) {
            speed = SCRIPT_U16(script, 28);
            turn = SCRIPT_S16(script, 36);
        } else {
            speed = SCRIPT_U16(script, 28);
            turn = script[13];
        }
        obj->movement_yaw = vector_xz_to_angle(cur_avatar_status.pos.vx - obj->pos.vx,
                                               cur_avatar_status.pos.vz - obj->pos.vz);
        actor_turn_and_move_along_heading(obj->movement_yaw, speed, SCRIPT_U16(script, 30), turn,
                                          def->unk1[3], 4);
        if (actor_animation_crossed_phase(obj, SCRIPT_U16(script, 24))) {
            actor_try_damage_player_in_cone(0, script[14], script[15], script[16], SCRIPT_U16(script, 18),
                                            SCRIPT_U16(script, 20), SCRIPT_U16(script, 22), script[17]);
        }
        if (obj->animation_phase >= 4095) {
            actor_reset_target_and_reselect();
        }
        break;
    }
    case 11: {
        s32 hit;
        u16 spin;

        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation_if_changed(script[1]);
            obj->target_phase = 0;
            actor_suspend_vertical_motion();
        }
        switch (obj->target_phase) {
        case 0:
            actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
            if (obj->animation_phase >= 4095) {
                vector_displacement_to_pitch_yaw(cur_avatar_status.pos.vx - obj->pos.vx,
                                                 cur_avatar_status.pos.vy - obj->pos.vy,
                                                 cur_avatar_status.pos.vz - obj->pos.vz, &dir);
                pitch_yaw_to_forward_vector(&dir, &obj->unk72);
                obj->target_phase = 1;
            }
            actor_move_with_collision(&obj->vel);
            break;
        case 1:
            target = step = obj->unk72;
            vector3s_scale_shift12(SCRIPT_U16(script, 20), &target);
            vector3s_scale_shift12(SCRIPT_U16(script, 24), &step);
            obj->vel.vx = value_approach(obj->vel.vx, target.vx, step.vx);
            obj->vel.vy = value_approach(obj->vel.vy, target.vy, step.vy);
            obj->vel.vz = value_approach(obj->vel.vz, target.vz, step.vz);
            hit = actor_move_with_collision(&obj->vel);
            if (hit != 0) {
                if (hit & 0x80) {
                    player_apply_damage(SCRIPT_U16(script, 14), SCRIPT_U16(script, 16), SCRIPT_U16(script, 18),
                                        script[13], 0, 0, 0, 0, 0, 0x1000, 10, &obj->pos);
                }
                obj->target_phase = 2;
            }
            obj->angle.vx = (obj->angle.vx + 256) & 0xfff;
            break;
        case 2:
            spin = (obj->angle.vx + 256) & 0xfff;
            obj->angle.vx = spin;
            if (spin < 256) {
                obj->angle.vx = 0;
                obj->target_phase = 3;
            }
            actor_move_with_collision(&obj->vel);
            break;
        case 3:
            actor_advance_animation_clamped(obj, -SCRIPT_U16(script, 8));
            if (obj->animation_phase == 0) {
                actor_reset_target_and_reselect();
            }
            actor_move_with_collision(&obj->vel);
            break;
        }
        actor_turn_toward_angle(obj, vector_xz_to_angle(obj->vel.vx, obj->vel.vz), SCRIPT_U16(script, 22),
                                def->unk1[3]);
        break;
    }
    case 18: {
        s32 dx;
        s32 dy;
        s32 dz;

        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation_if_changed(script[1]);
        }
        dx = cur_avatar_status.pos.vx - obj->pos.vx;
        dy = cur_avatar_status.pos.vy - obj->pos.vy - 1600;
        dz = cur_avatar_status.pos.vz - obj->pos.vz;
        fixed_vector3_length(dx, dy, dz);
        vector_displacement_to_pitch_yaw(dx, dy, dz, &obj->unk72);
        actor_turn_and_move_along_euler_angles(&obj->unk72, SCRIPT_U16(script, 28), SCRIPT_U16(script, 30),
                                               script[13], def->unk1[3], 6);
        actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
        if (actor_animation_crossed_phase(obj, SCRIPT_U16(script, 24))) {
            actor_try_damage_player_in_cone(0, script[14], script[15], script[16], SCRIPT_U16(script, 18),
                                            SCRIPT_U16(script, 20), SCRIPT_U16(script, 22), script[17]);
        }
        if (obj->animation_phase >= 4095) {
            actor_reset_target_and_reselect();
        }
        break;
    }
    case 14: {
        Actor *target;

        target = actor_status.other_actor;
        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf1;
            obj->target_phase = 0;
        }
        switch (obj->target_phase) {
        case 0:
            if (target->turn_rate > 0) {
                actor_set_animation(script[13]);
                obj->target_phase = 1;
            } else if (target->turn_rate < 0) {
                actor_set_animation(script[12]);
                obj->target_phase = 2;
            }
            break;
        case 1:
            if (obj->animation_phase < 2048) {
                obj->animation_phase += 128;
            } else if (target->turn_rate <= 0) {
                obj->target_phase = 3;
            }
            break;
        case 2:
            if (obj->animation_phase < 2048) {
                obj->animation_phase += 128;
            } else if (target->turn_rate >= 0) {
                obj->target_phase = 3;
            }
            break;
        case 3:
            obj->animation_phase -= 128;
            if (obj->animation_phase == 0) {
                obj->target_phase = 0;
            }
            break;
        }
        break;
    }
    case 15:
        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation_if_changed(script[1]);
        }
        actor_turn_and_move_along_heading(obj->movement_yaw, SCRIPT_U16(script, 12), SCRIPT_U16(script, 14),
                                          def->unk1[2], def->unk1[3], 5);
        actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
        if (obj->animation_phase >= 4095) {
            actor_reset_target_and_reselect();
        }
        break;
    case 19:
        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            obj->target_phase = 0;
            actor_set_animation_if_changed(script[1]);
        }
        switch (obj->target_phase) {
        case 0:
            actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
            if (obj->animation_phase >= SCRIPT_U16(script, 16)) {
                obj->target_phase = 16;
            }
            break;
        case 16:
            if (cur_avatar_status.weapon_attack_phase == -1) {
                obj->target_phase = 32;
            }
            break;
        case 32:
            actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
            if (obj->animation_phase >= 4095) {
                actor_reset_target_and_reselect();
            }
            break;
        }
        actor_damp_horizontal_motion(def->unk1[2], 10);
        break;
    case 20:
        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            obj->target_phase = SCRIPT_U16(script, 18);
            actor_set_animation_if_changed(script[1]);
        }
        if (actor_move_along_heading((s16)(obj->angle.vy + 2048), SCRIPT_U16(script, 16), 1000, 5)) {
            obj->target_phase = 1;
        }
        actor_advance_animation_wrapped(obj, SCRIPT_U16(script, 8));
        if (obj->animation_phase >= 0xfff - SCRIPT_U16(script, 8) && --obj->target_phase == 0) {
            obj->animation_phase = 0xfff;
            actor_reset_target_and_reselect();
        }
        break;
    case 22:
        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation(script[1]);
        }
        actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
        if (obj->animation_phase >= 4095) {
            actor_reset_target_and_reselect();
        }
        actor_damp_horizontal_motion(def->unk1[2], 10);
        break;
    case 21: {
        s32 mask;

        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            obj->target_phase = 0;
            actor_set_animation(script[1]);
            obj->collision_radius = SCRIPT_U16(script, 20);
            obj->collision_height = SCRIPT_U16(script, 22);
        }
        switch (obj->target_phase) {
        case 0:
            if (fixed_vector2_length(cur_avatar_status.pos.vx - obj->pos.vx,
                                     cur_avatar_status.pos.vz - obj->pos.vz) <
                SCRIPT_U16(script, 12)) {
                obj->target_phase = 2;
            }
            break;
        case 2:
            actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
            obj->collision_radius = fixed_lerp_q12(SCRIPT_U16(script, 20), def->collision_radius,
                                                   obj->animation_phase);
            obj->collision_height = fixed_lerp_q12(SCRIPT_U16(script, 22), def->collision_height,
                                                   obj->animation_phase);
            if (obj->animation_phase >= 4095) {
                obj->collision_radius = def->collision_radius;
                obj->collision_height = def->collision_height;
                obj->target_phase = 3;
                obj->unk72.vx = SCRIPT_U16(script, 16);
                actor_set_animation(script[24]);
            }
            if (obj->animation_phase >= SCRIPT_U16(script, 18)) {
                mask = actor_status.actor_collision_query_flags;
                actor_status.actor_collision_query_flags = mask & ~0x20;
                actor_turn_and_move_along_heading(obj->movement_yaw, SCRIPT_U16(script, 14), 0, 0xff, 0, 5);
                actor_status.actor_collision_query_flags = mask;
            }
            break;
        case 3:
            mask = actor_status.actor_collision_query_flags;
            actor_status.actor_collision_query_flags = mask & ~0x20;
            actor_turn_and_move_along_heading(obj->movement_yaw, SCRIPT_U16(script, 14), 0, 0xff, 0, 5);
            if (--obj->unk72.vx == -1) {
                actor_reset_target_and_reselect();
            }
            actor_status.actor_collision_query_flags = mask;
            actor_advance_animation_wrapped(obj, script[25]);
            break;
        }
        break;
    }
    case 6: {
        s32 mask;

        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            obj->target_phase = 0;
            actor_set_animation(script[1]);
            obj->collision_radius = SCRIPT_U16(script, 22);
            obj->collision_height = SCRIPT_U16(script, 24);
            if (SCRIPT_U16(script, 14) != 0) {
                obj->movement_yaw = rand() >> 3;
            }
        }
        switch (obj->target_phase) {
        case 0:
            actor_advance_animation_wrapped(obj, SCRIPT_U16(script, 8));
            if (fixed_vector2_length(cur_avatar_status.pos.vx - obj->pos.vx,
                                     cur_avatar_status.pos.vz - obj->pos.vz) <
                    SCRIPT_U16(script, 12) &&
                obj->animation_phase >= 0xfff - SCRIPT_U16(script, 8)) {
                obj->target_phase = 2;
                obj->animation_phase = 0;
                actor_set_animation(script[26]);
            }
            if (actor_turn_and_move_along_heading(obj->movement_yaw, SCRIPT_U16(script, 14),
                                                  SCRIPT_U16(script, 16),
                                                  def->unk1[2], def->unk1[3],
                                                  5) ||
                (rand() >> 5) < script[28]) {
                obj->movement_yaw = rand() >> 3;
            }
            break;
        case 2:
            actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
            obj->collision_radius = fixed_lerp_q12(SCRIPT_U16(script, 22), def->collision_radius,
                                                   obj->animation_phase);
            obj->collision_height = fixed_lerp_q12(SCRIPT_U16(script, 24), def->collision_height,
                                                   obj->animation_phase);
            if (obj->animation_phase >= 4095) {
                obj->collision_radius = def->collision_radius;
                obj->collision_height = def->collision_height;
                obj->target_phase = 3;
                obj->unk72.vx = SCRIPT_U16(script, 18);
            } else if (obj->animation_phase >= SCRIPT_U16(script, 20)) {
                mask = actor_status.actor_collision_query_flags;
                actor_status.actor_collision_query_flags = mask & ~0x20;
                actor_turn_and_move_along_heading(obj->movement_yaw, SCRIPT_U16(script, 14), 0, 0xff, 0, 5);
                actor_status.actor_collision_query_flags = mask;
            }
            break;
        case 3:
            mask = actor_status.actor_collision_query_flags;
            actor_status.actor_collision_query_flags = mask & ~0x20;
            actor_turn_and_move_along_heading(obj->movement_yaw, SCRIPT_U16(script, 14), 0, 0xff, 0, 5);
            if (--obj->unk72.vx == -1) {
                actor_reset_target_and_reselect();
            }
            actor_status.actor_collision_query_flags = mask;
            actor_advance_animation_clamped(obj, script[27]);
            break;
        }
        break;
    }
    case 26: {
        MapObject *door;

        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            obj->target_phase = 0;
            actor_set_animation(script[1]);
            obj->scale.vz = 0;
            obj->scale.vy = 0;
            obj->scale.vx = 0;
        }
        switch (obj->target_phase) {
        case 0:
            door = &map_objects_slots.objects[obj->unk20];
            if (door->action_state < 2 || door->angle.vx == 0 || door->angle.vx >= 3072) {
                break;
            }
            obj->target_phase = 2;
            obj->unk72.vx = 8;
            obj->collision_radius = def->collision_radius;
            obj->collision_height = def->collision_height;
            obj->pos.vy += 2048;
            obj->scale.vx = obj->scale.vy = obj->scale.vz = def->initial_model_scale_q12;
            obj->angle.vy = door->angle.vy;
        case 2:
            obj->vertical_motion_state = 0;
            obj->pos.vy -= 256;
            if (--obj->unk72.vx == 0) {
                actor_reset_target_and_reselect();
            }
            break;
        }
        break;
    }
    case 25: {
        u16 *p;
        s32 c;
        s32 tries;
        s16 x;
        s16 y;
        s16 z;
        s32 a;
        s32 b;
        s32 d;

        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation(script[1]);
            obj->target_phase = SCRIPT_U16(script, 14);
            obj->unk72.vx = 0;
            obj->unk72.vy = 0;
            if (script[7] == 1) {
                obj->vertical_motion_state = 0x10;
            }
        }
        actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
        if (actor_animation_crossed_phase(obj, obj->target_phase)) {
            obj->target_phase += SCRIPT_U16(script, 18);
            if (obj->target_phase > SCRIPT_U16(script, 16)) {
                obj->target_phase = 0;
            }
            tries = 1;
            p = (u16 *)(script + 26) + obj->unk72.vx;
            for (;;) {
                c = *p;
                obj->unk72.vx++;
                p++;
                if (c == 0x8000) {
                    p = (u16 *)(script + 26);
                    obj->unk72.vx = 0;
                    continue;
                }
                if (c == 0x8001) {
                    tries = *p++;
                    obj->unk72.vx++;
                    continue;
                }
                if (c == 0x8003) {
                    p += *p + 1;
                    continue;
                }
                if (c == 0x8002) {
                    x = *p++;
                    obj->unk72.vx++;
                    y = *p++;
                    obj->unk72.vx++;
                    z = *p++;
                    obj->unk72.vx++;
                    actor_dispatch_group_effect(script[12], SCRIPT_U16(script, 24), -1, x, y, z, p);
                } else if (c == 0x8004) {
                    a = *p++;
                    b = *p++;
                    d = *p++;
                    obj->unk72.vx += 3;
                    actor_dispatch_group_effect(script[12], SCRIPT_U16(script, 24), -2, a, b, d);
                } else {
                    actor_dispatch_group_effect(script[12], SCRIPT_U16(script, 24), c, p + tries - 1,
                                                obj->unk72.vy);
                }
                if (--tries == 0) {
                    break;
                }
            }
            obj->unk72.vy++;
        }
        if (obj->animation_phase >= 4095) {
            actor_reset_target_and_reselect();
        }
        actor_damp_horizontal_motion(def->unk1[2], 10);
        break;
    }
    case 27: {
        u8 *next;

        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf1;
            obj->target_phase = 0;
            obj->unk72.vx = -1;
            actor_set_animation(script[22]);
        }
        switch (obj->target_phase) {
        case 0:
            if (SCRIPT_U16(script, 14) == 0) {
                obj->target_phase = 1;
            } else {
                obj->unk72.vx = actor_turn_and_move_toward_point((obj->home_cell_x << 11) + obj->unk24,
                                                                 (obj->home_cell_z << 11) + obj->unk22,
                                                                 SCRIPT_U16(script, 14), SCRIPT_U16(script, 16),
                                                                 obj->unk72.vx, def->unk1[2], def->unk1[3], 5);
                if (obj->unk72.vx == -1) {
                    obj->target_phase = 1;
                }
            }
            actor_advance_animation_wrapped(obj, script[23]);
            break;
        case 1:
            actor_turn_toward_angle(obj, obj->unk20, SCRIPT_U16(script, 16), def->unk1[3]);
            if (obj->angle.vy == obj->unk20) {
                actor_set_animation(script[1]);
                obj->target_phase = 2;
            }
            break;
        case 2:
            actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
            obj->collision_radius = fixed_lerp_q12(def->collision_radius, SCRIPT_U16(script, 18),
                                                   obj->animation_phase);
            obj->collision_height = fixed_lerp_q12(def->collision_height, SCRIPT_U16(script, 20),
                                                   obj->animation_phase);
            if (obj->animation_phase >= 4095) {
                obj->collision_radius = SCRIPT_U16(script, 18);
                obj->collision_height = SCRIPT_U16(script, 20);
                next = actor_find_target_of_type(def, 0x15);
                if (next != NULL) {
                    actor_set_target(obj, next);
                } else {
                    actor_reset_target_and_reselect();
                }
            }
            break;
        }
        break;
    }
    case 29:
        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation(script[1]);
            actor_suspend_vertical_motion();
            obj->unk72.vx = 16;
        }
        obj->angle.vx += 128;
        obj->angle.vy += 64;
        obj->pos.vy -= 256;
        if (--obj->unk72.vx == 0) {
            actor_reset_target_and_reselect();
        }
        break;
    case 28: {
        s32 hit;

        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation(script[1]);
            actor_suspend_vertical_motion();
            audio_play_spatial_default_range(0x32, &obj->pos, 0x78, 0);
        }
        obj->angle.vx += 128;
        obj->angle.vy += 64;
        hit = actor_move_with_collision(&obj->vel);
        if (hit != 0) {
            if (hit & 0x80) {
                player_apply_damage(SCRIPT_U16(script, 14), SCRIPT_U16(script, 16), SCRIPT_U16(script, 18),
                                    SCRIPT_U16(script, 12), SCRIPT_U16(script, 20), SCRIPT_U16(script, 22),
                                    SCRIPT_U16(script, 24), SCRIPT_U16(script, 26), SCRIPT_U16(script, 28),
                                    0x1000, 10, &obj->pos);
            }
            actor_select_target_type_in_own_group(obj, 3);
            obj->vel.vx = obj->vel.vy = obj->vel.vz = 0;
            obj->vertical_motion_state = 0x10;
        }
        break;
    }
    case 30: {
        VECTOR next;
        s32 hit;

        if (obj->target_action_state == 0) {
            obj->target_action_state = 0xf0;
            actor_set_animation(script[1]);
            actor_suspend_vertical_motion();
        }
        next.vx = obj->vel.vx + obj->pos.vx;
        next.vy = obj->vel.vy + obj->pos.vy;
        next.vz = obj->vel.vz + obj->pos.vz;
        hit = collision_query_world(next.vx, next.vy, next.vz, obj->collision_radius, ACTOR_SHAPE(obj),
                                    actor_status.actor_collision_query_flags);
        if (hit == 0) {
        move:
            obj->pos.vx = next.vx;
            obj->pos.vy = next.vy;
            obj->pos.vz = next.vz;
        } else if (hit & 0x80) {
            player_apply_damage(SCRIPT_U16(script, 14), SCRIPT_U16(script, 16), SCRIPT_U16(script, 18),
                                SCRIPT_U16(script, 12), SCRIPT_U16(script, 20), SCRIPT_U16(script, 22),
                                SCRIPT_U16(script, 24), SCRIPT_U16(script, 26), SCRIPT_U16(script, 28),
                                0x1000, 10, &obj->pos);
            goto move;
        } else {
            obj->vel.vx = obj->vel.vy = obj->vel.vz = 0;
        }
        actor_advance_animation_clamped(obj, SCRIPT_U16(script, 8));
        if (obj->animation_phase >= 4095) {
            actor_select_target_type_in_own_group(obj, 3);
            obj->vertical_motion_state = 0x10;
        }
        break;
    }
    case 31:
        phase = obj->fade_out_phase;
        if (phase == 0 && SCRIPT_U16(script, 14) != 0) {
            obj->fade_out_phase++;
            obj->angle.vy = cur_avatar_status.camera_rotation.vy + 2048;
            actor_select_target_type_in_own_group(obj, 0x19);
        } else {
            obj->flags &= ~0x1000000;
            obj->fade_out_phase++;
            if (phase > 0) {
                if (phase == 1) {
                    obj->lighting_override_index = 0x32;
                    obj->lighting_blend = 0x400;
                    obj->render_mode = (obj->render_mode & 7) | 5;
                } else if (phase < 38) {
                    if (obj->lighting_blend < 4096) {
                        obj->lighting_blend += 192;
                    } else {
                        obj->lighting_blend = 0x1000;
                    }
                } else if (obj->slot_state == 1) {
                    actor_set_lifecycle_and_home_position(obj);
                } else if (obj->slot_state == 2) {
                    obj->lifecycle = 0;
                    actor_set_home_position(obj);
                } else if (obj->slot_state == 5) {
                    obj->slot_state = 0xff;
                    obj->lifecycle = 0;
                } else {
                    obj->lifecycle = 2;
                    actor_set_home_position(obj);
                }
            }
        }
        actor_damp_horizontal_motion(def->unk1[2] * 2, 10);
        break;
    case 240:
        actor_suspend_vertical_motion();
        break;
    default:
        asset_status.handlers->update_actor_target();
        break;
    }
    if (obj->flags & 0x10) {
        Actor *target;
        SVECTOR rot;
        VECTOR from;
        VECTOR to;
        s32 hit;

        target = actor_status.other_actor;
        if (obj->slot_state == 3) {
            obj->layer_mask = 0;
            if (target->lifecycle != 1) {
                obj->lifecycle = 0;
                goto done;
            }
            if (target->target_type == 3) {
                obj->target_type = 3;
                obj->target_action_state = 0xf0;
                obj->target_phase = 99;
                goto done;
            }
        } else {
            obj->layer_mask = target->layer_mask;
            if (target->lifecycle != 1) {
                obj->flags = (obj->flags & ~0x10) | 0x100;
                hit = collision_query_world(obj->pos.vx, obj->pos.vy, obj->pos.vz, obj->collision_radius,
                                            obj->collision_height, 0x81);
                if (hit & 0x80) {
                    obj->pos.vx += 800 + obj->collision_radius;
                }
                if (hit & 0xf) {
                    obj->flags |= 0x400;
                }
                if (obj->flags & 0x200) {
                    actor_select_target_type_in_own_group(obj, 3);
                }
                obj->vel.vx = target->vel.vx;
                obj->vel.vy = target->vel.vy;
                obj->vel.vz = target->vel.vz;
                goto done;
            }
        }
        obj->angle.vx = target->angle.vx;
        obj->angle.vz = target->angle.vz;
        rot.vx = target->angle.vx;
        rot.vy = target->angle.vy;
        rot.vz = target->angle.vz;
        vector_rotate_yxz(&rot, (SVECTOR *)&def->position_offset_x, &from);
        actor_sample_rotated_animation_vertex(target, obj->unk24, &to);
        obj->pos.vx = target->pos.vx + to.vx - from.vx;
        obj->pos.vy = target->pos.vy + to.vy - from.vy;
        obj->pos.vz = target->pos.vz + to.vz - from.vz;
    } else if (!(obj->flags & 0x10000)) {
        actor_update_vertical_motion();
    }
done:
    if (obj->lifecycle == 1) {
        map_cell_add_layer_occupancy(obj->pos.vx, obj->pos.vz, obj->collision_radius, 1);
    }
}
