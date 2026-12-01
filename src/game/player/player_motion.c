/*
 * GAME.EXE: the wall-sliding horizontal mover, fall death, the landing sound,
 * vertical motion, reaction moves, the camera rotation and the pad-driven walk
 * and turn; player_magic_attack_masks sits at its retail place here
 * (player_actions.c uses it too).
 * Part of GAME.EXE object game.player_runtime (src/units/game/player_runtime.c).
 */
#include <kf/lib/address.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <psyq/sdk.h>
#include <stdarg.h>
#include <psyq/libc.h>
#include <game/math/math.h>
#include <game/sound/sound.h>
#include <game/gfx/render.h>
#include <game/core/data.h>
#include <game/menu/menu.h>
#include <game/effect/effect.h>
#include <game/core/misc.h>
#include <game/map_object/map_object.h>
#include <game/core/funcs.h>
#include <game/player/player.h>
#include <game/actor/actor.h>
#include <game/map/scene.h>
#include <kf/lib/null.h>
#include <game/collision/collision.h>
#include <psyq/audio.h>
#include <game/core/memory.h>

/*
 * Moves the player speed units along angle (4096ths of a turn), retrying
 * around what collision_query_world hit: the push of the last test, up to six turns
 * along a pushing MapObject (flags bit 2), around a wall point, shorter steps,
 * one axis at a time, and along the slope of the hit record. Returns 1 when
 * the player moved freely; frame_displacement keeps the last step tried.
 */
ADDRESS(0x8002e3f8, 0x8c4)
s32 player_move_horizontal(s32 angle, s32 speed)
{
    VECTOR p;
    MapObject *obj;
    s32 dx;
    s32 dz;
    s32 hit;
    s32 blocked;
    s32 tries;
    s32 lz;
    s32 step;
    s32 a;
    s32 r;
    s32 dx0;
    s32 dz0;
    s32 pushed;
    s32 cornered;
    s32 stepped;
    s32 walled;
    s32 moved;
    s16 rel;

    dx = rcos(angle) * speed >> 12;
    dz = rsin(angle) * speed >> 12;
    tries = 0;
    moved = 0;
    walled = 0;
    stepped = 0;
    cornered = 0;
    pushed = 0;
    dx0 = dx;
    dz0 = dz;
retry:
    p.vx = dx + cur_avatar_status.pos.vx;
    p.vz = dz + cur_avatar_status.pos.vz;
    hit = collision_query_world(p.vx, cur_avatar_status.pos.vy, p.vz, 800, 1700, 0x31);
    if (hit == 0) {
    free:
        if (map_world.collision_slope_push >= 64) {
            s32 px;
            s32 pz;

            px = rcos(-map_world.collision_slope_angle - 1024) * map_world.collision_slope_push >> 12;
            pz = rsin(-map_world.collision_slope_angle - 1024) * map_world.collision_slope_push >> 12;
            if (!pushed) {
                pushed = 1;
                dx += px;
                dz += pz;
                goto retry;
            }
        }
        moved = 1;
        cur_avatar_status.pos.vx = p.vx;
        cur_avatar_status.pos.vz = p.vz;
        cur_avatar_status.map_layer_offset = map_world.collision_layer_offset;
        goto done;
    }
    blocked = 0;
    if (!(hit & ~0x207)) {
        if (map_world.collision_floor_height + 1280 >= cur_avatar_status.pos.vy
            && cur_avatar_status.reaction_mode == 0
            && map_world.collision_height_limit - map_world.collision_floor_height < -1700) {
            goto free;
        }
        if (!(hit & 2)) {
            blocked = 1;
        }
    }
    if (map_world.collision_object_index != -1) {
        obj = &map_objects_slots.objects[map_world.collision_object_index];
        if (obj->flags & 4) {
            tries++;
            lz = speed;
            if (lz < 0) {
                lz = -lz;
            }
            if (tries == 1) {
                s32 to;

                to = ratan2(dz, dx) - 1024;
                rel = to - obj->angle.vy;
                dz = lz * rcos(rel) >> 12;
                lz = lz * rsin(rel) >> 12;
                if (lz != 0) {
                    dz = 0;
                }
                dx = (dz * rcos(obj->angle.vy + 1024) >> 12) - (lz * rsin(obj->angle.vy + 1024) >> 12);
                dz = (dz * rsin(obj->angle.vy + 1024) >> 12) + (lz * rcos(obj->angle.vy + 1024) >> 12);
                goto retry;
            } else if (tries == 2) {
                dz = lz * rcos(rel) >> 12;
                lz = lz * rsin(rel) >> 12;
                if (dz != 0) {
                    lz = 0;
                }
                dx = (dz * rcos(obj->angle.vy + 1024) >> 12) - (lz * rsin(obj->angle.vy + 1024) >> 12);
                dz = (dz * rsin(obj->angle.vy + 1024) >> 12) + (lz * rcos(obj->angle.vy + 1024) >> 12);
                goto retry;
            } else if (tries == 3) {
                dz = lz * rcos(rel) >> 12;
                lz = lz * rsin(rel) >> 12;
                if (lz != 0) {
                    dz = 0;
                }
                dx = (dz * rcos(obj->angle.vy + 1000) >> 12) - (lz * rsin(obj->angle.vy + 1000) >> 12);
                dz = (dz * rsin(obj->angle.vy + 1000) >> 12) + (lz * rcos(obj->angle.vy + 1000) >> 12);
                goto retry;
            } else if (tries == 4) {
                dz = lz * rcos(rel) >> 12;
                lz = lz * rsin(rel) >> 12;
                if (dz != 0) {
                    lz = 0;
                }
                dx = (dz * rcos(obj->angle.vy + 1000) >> 12) - (lz * rsin(obj->angle.vy + 1000) >> 12);
                dz = (dz * rsin(obj->angle.vy + 1000) >> 12) + (lz * rcos(obj->angle.vy + 1000) >> 12);
                goto retry;
            } else if (tries == 5) {
                dz = lz * rcos(rel) >> 12;
                lz = lz * rsin(rel) >> 12;
                if (lz != 0) {
                    dz = 0;
                }
                dx = (dz * rcos(obj->angle.vy + 1048) >> 12) - (lz * rsin(obj->angle.vy + 1048) >> 12);
                dz = (dz * rsin(obj->angle.vy + 1048) >> 12) + (lz * rcos(obj->angle.vy + 1048) >> 12);
                goto retry;
            } else if (tries == 6) {
                dz = lz * rcos(rel) >> 12;
                lz = lz * rsin(rel) >> 12;
                if (dz != 0) {
                    lz = 0;
                }
                dx = (dz * rcos(obj->angle.vy + 1048) >> 12) - (lz * rsin(obj->angle.vy + 1048) >> 12);
                dz = (dz * rsin(obj->angle.vy + 1048) >> 12) + (lz * rcos(obj->angle.vy + 1048) >> 12);
                goto retry;
            }
        }
    }
    if (hit & 0x30) {
        s32 wx;
        s32 wz;

        if (++walled == 2) {
            goto done;
        }
        collision_cache_load_hit_bounds();
        wx = map_world.collision_hit_position.vx - cur_avatar_status.pos.vx;
        wz = map_world.collision_hit_position.vz - cur_avatar_status.pos.vz;
        a = ratan2(dz - wz, dx - wx);
        r = map_world.collision_hit_radius + 880;
        dx = rcos(a) * r / 4096;
        dz = rsin(a) * r / 4096;
        p.vx = dx + map_world.collision_hit_position.vx;
        dx = p.vx - cur_avatar_status.pos.vx;
        p.vz = dz + map_world.collision_hit_position.vz;
        dz = p.vz - cur_avatar_status.pos.vz;
        goto retry;
    }
    if (!stepped) {
        for (step = speed - 22; step >= 0; step -= 22) {
            p.vx = cur_avatar_status.pos.vx + rcos(angle) * step / 4096;
            p.vz = cur_avatar_status.pos.vz + rsin(angle) * step / 4096;
            if (collision_query_world(p.vx, cur_avatar_status.pos.vy, p.vz, 800, 1700, 0x31) == 0) {
                cur_avatar_status.pos.vx = p.vx;
                cur_avatar_status.pos.vz = p.vz;
                break;
            }
        }
        stepped = 1;
    }
    if (blocked || (hit & 1)) {
    slide:
        if (dx != 0) {
            dx = 0;
            goto retry;
        }
        if (dz != 0) {
            dx = dx0;
            dz = 0;
            goto retry;
        }
    }
    if (hit & 2) {
        s32 slope;

        if (cornered) {
            goto slide;
        }
        slope = map_world.collision_layer->quarter_turns & 3;
        if (slope == 0 || slope == 2) {
            dz = (dx0 + dz0) >> 1;
            dx = dz;
            cornered = 1;
            goto retry;
        }
        dx = (dx0 - dz0) >> 1;
        dz = -dx;
        cornered = 1;
        goto retry;
    }
    moved = 0;
done:
    cur_avatar_status.frame_displacement.vx = dx;
    cur_avatar_status.frame_displacement.vz = dz;
    return moved;
}

/* The pad bits of the sequence player_update_actions_and_charge follows, 0xffff ended (rebuilt
 * every frame). */
DATA(0x8009c3cc, 0x8, ".sbss")
static u16 player_magic_attack_masks[4];

/* A fall from 20480 above the floor at speed 400 or more is death. */
ADDRESS(0x8002ecbc, 0x60)
void player_check_fall_death(void)
{
    if (cur_avatar_status.vertical_velocity >= 400 && map_world.collision_floor_height
        - cur_avatar_status.pos.vy > 20480) {
        player_death_begin(NULL);
        cur_avatar_status.fatal_fall_latch = 1;
    }
}

/* The landing sound, louder with the fall speed. */
ADDRESS(0x8002ed1c, 0x44)
void player_play_landing_sound(s32 speed)
{
    if (speed >= 320) {
        speed -= 320;
        if (speed > 896) {
            speed = 0x380;
        }
        audio_play_sound(7, (speed >> 3) + 32);
    }
}

/* Vertical movement per vertical_motion_state: steps up and down, falls, jumps and landings. */
ADDRESS(0x8002ed60, 0x5c0)
void player_update_vertical_motion(void)
{
    s32 y;
    s32 hit;
    s32 d;
    s32 v;
    s32 speed;
    s32 bob;

    collision_probe_floor_height(cur_avatar_status.pos.vx, cur_avatar_status.pos.vy, cur_avatar_status.pos.vz,
                                 800, 1700);
    cur_avatar_status.frame_displacement.vy = 0;
    switch (cur_avatar_status.vertical_motion_state) {
    case 0x10:
        player_check_fall_death();
        cur_avatar_status.pos.vy += cur_avatar_status.vertical_velocity;
        cur_avatar_status.frame_displacement.vy = cur_avatar_status.vertical_velocity;
        cur_avatar_status.vertical_velocity += 80;
        if (cur_avatar_status.pos.vy > map_world.collision_floor_height + 100) {
            cur_avatar_status.pos.vy = map_world.collision_floor_height;
            cur_avatar_status.vertical_motion_state = 0;
        }
        break;
    case 0x20:
        player_check_fall_death();
        cur_avatar_status.pos.vy += cur_avatar_status.vertical_velocity;
        if (cur_avatar_status.pos.vy <= map_world.collision_floor_height
            || cur_avatar_status.vertical_velocity >= 0) {
            if (cur_avatar_status.pos.vy
                - cur_avatar_status.vertical_velocity > map_world.collision_floor_height) {
                cur_avatar_status.pos.vy = map_world.collision_floor_height;
            }
            cur_avatar_status.vertical_motion_state = 0;
        }
        cur_avatar_status.frame_displacement.vy = cur_avatar_status.vertical_velocity;
        cur_avatar_status.vertical_velocity += 10;
        break;
    case 0x40:
        player_check_fall_death();
        y = cur_avatar_status.vertical_velocity + cur_avatar_status.pos.vy;
        hit = collision_query_world(cur_avatar_status.pos.vx, y, cur_avatar_status.pos.vz, 800, 1700, 0x31);
        if (hit == 0) {
            cur_avatar_status.pos.vy = y;
            cur_avatar_status.frame_displacement.vy = cur_avatar_status.vertical_velocity;
            cur_avatar_status.vertical_velocity += 40;
            cur_avatar_status.vertical_motion_pitch_offset = cur_avatar_status.vertical_velocity >> 1;
            break;
        }
        if (cur_avatar_status.vertical_velocity < 0) {
            cur_avatar_status.vertical_velocity = 0;
            break;
        }
        player_play_landing_sound(cur_avatar_status.vertical_velocity);
        if (cur_avatar_status.vertical_velocity >= 480) {
            v = cur_avatar_status.vertical_velocity * cur_avatar_status.vertical_velocity >> 12;
            player_apply_damage_reaction(NULL, v * v * v / 118000, 0);
        }
        if (hit & 4) {
            cur_avatar_status.pos.vy = map_world.collision_floor_height;
            if (cur_avatar_status.vertical_velocity >= 512) {
                cur_avatar_status.pos.vy = map_world.collision_floor_height
                    - (cur_avatar_status.vertical_velocity >> 1);
            }
        } else {
            collision_cache_load_hit_bounds();
            y = map_world.collision_hit_position.vy - map_world.collision_hit_height - 1;
            hit = collision_query_world(cur_avatar_status.pos.vx, y, cur_avatar_status.pos.vz, 800, 1700,
                                        0x31);
            if (hit == 0) {
                cur_avatar_status.pos.vy = y;
            }
        }
        cur_avatar_status.landing_vertical_offset = 1;
        cur_avatar_status.vertical_motion_state = 0x50;
        /* fall through */
    case 0x50:
        if (cur_avatar_status.landing_vertical_offset > 0) {
            cur_avatar_status.landing_vertical_offset += cur_avatar_status.vertical_velocity >> 2;
        }
        cur_avatar_status.vertical_velocity -= 300;
        if (cur_avatar_status.vertical_motion_pitch_offset > 0) {
            if (cur_avatar_status.vertical_velocity > 0) {
                cur_avatar_status.vertical_motion_pitch_offset += 10;
            } else {
                cur_avatar_status.vertical_motion_pitch_offset -= 30;
            }
        }
        if (cur_avatar_status.landing_vertical_offset <= 0
            && cur_avatar_status.vertical_motion_pitch_offset <= 0) {
            cur_avatar_status.vertical_motion_state = 0;
            cur_avatar_status.vertical_velocity = 0;
            cur_avatar_status.landing_vertical_offset = 0;
            cur_avatar_status.vertical_motion_pitch_offset = 0;
        }
        /* fall through */
    case 0:
        d = map_world.collision_floor_height - cur_avatar_status.pos.vy;
        if (d < 0) {
            if (d >= -256) {
                if (d < -128) {
                    cur_avatar_status.pos.vy -= 128;
                } else {
                    cur_avatar_status.pos.vy = map_world.collision_floor_height;
                }
                break;
            }
            if (d >= -512) {
                cur_avatar_status.pos.vy -= 256;
                break;
            }
            if (d >= -1024) {
                cur_avatar_status.pos.vy -= 512;
                break;
            }
            speed = cur_avatar_status.movement_speed;
            cur_avatar_status.vertical_motion_state = 0x20;
            cur_avatar_status.vertical_velocity = speed > 200 ? -300 : -150;
        } else {
            if (d <= 0) {
                break;
            }
            hit = collision_query_world(cur_avatar_status.pos.vx, cur_avatar_status.pos.vy + 1,
                                        cur_avatar_status.pos.vz, 800, 1700, 0x31);
            if (hit != 0) {
                break;
            }
            if (d <= 256) {
                if (d > 128) {
                    cur_avatar_status.pos.vy += 128;
                } else {
                    cur_avatar_status.pos.vy = map_world.collision_floor_height;
                }
                break;
            }
            if (d <= 512) {
                cur_avatar_status.pos.vy += 256;
                break;
            }
            cur_avatar_status.vertical_motion_state = d <= 1024 ? 0x10 : 0x40;
            cur_avatar_status.vertical_velocity = 40;
        }
        cur_avatar_status.landing_vertical_offset = 0;
        cur_avatar_status.vertical_motion_pitch_offset = 0;
        break;
    }
    if (cur_avatar_status.vertical_motion_state == 0) {
        if (cur_avatar_status.walking_bob_enabled != 0) {
            cur_avatar_status.walking_bob_phase = (cur_avatar_status.walking_bob_phase
                                                   + cur_avatar_status.movement_speed) & 0xfff;
            bob = rsin(cur_avatar_status.walking_bob_phase) >> 5;
            if (bob < 0) {
                bob = -bob;
            }
            cur_avatar_status.camera_vertical_offset = bob - (bob >> 2);
        } else {
            cur_avatar_status.camera_vertical_offset = 0;
        }
    }
    player_update_collision_bounds();
}

/* Mode 0x10 flight: moves the player along reaction.damage.vel, sliding on walls; 1 when it lands. */
ADDRESS(0x8002f320, 0x2a0)
s32 player_move_reaction_with_collision(void)
{
    VECTOR p;
    s32 hit;
    s32 friction;
    s32 d;

    p.vx = cur_avatar_status.pos.vx + cur_avatar_status.reaction.damage.vel.vx;
    p.vy = cur_avatar_status.pos.vy + cur_avatar_status.reaction.damage.vel.vy;
    p.vz = cur_avatar_status.pos.vz + cur_avatar_status.reaction.damage.vel.vz;
    if (collision_query_world(p.vx, p.vy, p.vz, 800, 1700, 0x31) == 0) {
    moved:
        if (cur_avatar_status.reaction.damage.vel.vy >= 300 && map_world.collision_floor_height
            - cur_avatar_status.pos.vy > 20480) {
            player_death_begin(NULL);
            cur_avatar_status.fatal_fall_latch = 1;
        }
        cur_avatar_status.pos.vx = p.vx;
        cur_avatar_status.pos.vy = p.vy;
        cur_avatar_status.pos.vz = p.vz;
        cur_avatar_status.reaction.damage.vel.vy += 32;
    } else {
        p.vy = cur_avatar_status.pos.vy;
        hit = collision_query_world(p.vx, p.vy, p.vz, 800, 1700, 0x31);
        if (hit == 0) {
            cur_avatar_status.reaction.damage.vel.vy = 1;
            hit = collision_query_world(p.vx, p.vy, p.vz, 800, 1700, 0x31);
            if (hit == 0) {
                friction = 0x20;
            slide:
                d = fixed_vector2_length(cur_avatar_status.reaction.damage.vel.vx,
                                         cur_avatar_status.reaction.damage.vel.vz);
                if (d <= friction) {
                    cur_avatar_status.reaction.damage.vel.vz = 0;
                    cur_avatar_status.reaction.damage.vel.vx = 0;
                    goto stop;
                }
                cur_avatar_status.reaction.damage.vel.vx = cur_avatar_status.reaction.damage.vel.vx * (d - friction) / d;
                cur_avatar_status.reaction.damage.vel.vz = cur_avatar_status.reaction.damage.vel.vz * (d - friction) / d;
                goto moved;
            }
        }
        if ((hit & ~0x205) || map_world.collision_floor_height + 256 < cur_avatar_status.pos.vy) {
            return 1;
        }
        p.vy = map_world.collision_floor_height;
        friction = 0x38;
        goto slide;
    stop:
        return 1;
    }
    player_update_collision_bounds();
    return 0;
}

/* Turning (yaw_step into camera_rotation_target.vy) and looking up and down (pitch_step into the pitch). */
ADDRESS(0x8002f5c0, 0x3fc)
void player_update_camera_rotation(void)
{
    s16 pitch;
    s32 limit;

    if (cur_avatar_status.pad_buttons & action_button_masks[2]) {
        cur_avatar_status.yaw_step += cur_avatar_status.turn_step_limit >> 2;
        if (cur_avatar_status.yaw_step > cur_avatar_status.turn_step_limit) {
            cur_avatar_status.yaw_step = cur_avatar_status.turn_step_limit;
        }
    } else if (cur_avatar_status.pad_buttons & action_button_masks[3]) {
        cur_avatar_status.yaw_step -= cur_avatar_status.turn_step_limit >> 2;
        if (cur_avatar_status.yaw_step < -cur_avatar_status.turn_step_limit) {
            cur_avatar_status.yaw_step = -cur_avatar_status.turn_step_limit;
        }
    } else if (cur_avatar_status.yaw_step > 0) {
        cur_avatar_status.yaw_step -= cur_avatar_status.turn_step_limit >> 2;
        if (cur_avatar_status.yaw_step < 0) {
            cur_avatar_status.yaw_step = 0;
        }
    } else if (cur_avatar_status.yaw_step < 0) {
        cur_avatar_status.yaw_step += cur_avatar_status.turn_step_limit >> 2;
        if (cur_avatar_status.yaw_step > 0) {
            cur_avatar_status.yaw_step = 0;
        }
    }
    cur_avatar_status.camera_rotation_target.vy = (cur_avatar_status.camera_rotation_target.vy
                                                   + cur_avatar_status.yaw_step) & 0xfff;
    if (cur_avatar_status.pad_buttons & action_button_masks[11]) {
        if (cur_avatar_status.pad_buttons & action_button_masks[9]) {
            pitch = cur_avatar_status.camera_rotation_target.vx;
            if (pitch > 2048) {
                limit = (0x1000 - pitch) >> 2;
                cur_avatar_status.pitch_step += 8;
                if (cur_avatar_status.pitch_step > limit) {
                    cur_avatar_status.pitch_step = limit;
                    if (limit == 0) {
                        cur_avatar_status.pitch_step = 0x1000 - cur_avatar_status.camera_rotation_target.vx;
                    }
                }
            } else if (pitch < 2048) {
                cur_avatar_status.pitch_step -= 8;
                if (cur_avatar_status.pitch_step < -(pitch >> 2)) {
                    cur_avatar_status.pitch_step = -(pitch >> 2);
                    if (cur_avatar_status.pitch_step == 0) {
                        cur_avatar_status.pitch_step = -cur_avatar_status.camera_rotation_target.vx;
                    }
                }
            }
        } else {
            cur_avatar_status.pitch_step += 3;
            if (cur_avatar_status.pitch_step > 32) {
                cur_avatar_status.pitch_step = 32;
            }
        }
    } else if (cur_avatar_status.pad_buttons & action_button_masks[9]) {
        cur_avatar_status.pitch_step -= 3;
        if (cur_avatar_status.pitch_step < -32) {
            cur_avatar_status.pitch_step = -32;
        }
    } else if (cur_avatar_status.pitch_step > 0) {
        cur_avatar_status.pitch_step -= 3;
        if (cur_avatar_status.pitch_step < 0) {
            cur_avatar_status.pitch_step = 0;
        }
    } else if (cur_avatar_status.pitch_step < 0) {
        cur_avatar_status.pitch_step += 3;
        if (cur_avatar_status.pitch_step > 0) {
            cur_avatar_status.pitch_step = 0;
        }
    }
    if (cur_avatar_status.pitch_step > 0) {
        cur_avatar_status.camera_rotation_target.vx = (cur_avatar_status.camera_rotation_target.vx
                                                       + cur_avatar_status.pitch_step) & 0xfff;
        if (angle_signed_greater_than(cur_avatar_status.camera_rotation_target.vx, 700)) {
            cur_avatar_status.camera_rotation_target.vx = 700;
        }
    } else if (cur_avatar_status.pitch_step < 0) {
        cur_avatar_status.camera_rotation_target.vx = (cur_avatar_status.camera_rotation_target.vx
                                                       + cur_avatar_status.pitch_step) & 0xfff;
        if (angle_signed_greater_than(0xd44, cur_avatar_status.camera_rotation_target.vx)) {
            cur_avatar_status.camera_rotation_target.vx = 0xd44;
        }
    }
}

/* Walking (forward_velocity) and strafing (strafe_velocity), then the move along the yaw. */
ADDRESS(0x8002f9bc, 0x420)
void player_update_horizontal_motion(void)
{
    s16 side;
    s16 ahead;
    s32 sx;
    s32 sz;
    s16 len;

    if (cur_avatar_status.pad_buttons & action_button_masks[0]) {
        ahead = cur_avatar_status.forward_velocity + (cur_avatar_status.movement_step_limit >> 2);
        if (ahead > cur_avatar_status.movement_step_limit) {
            cur_avatar_status.forward_velocity = cur_avatar_status.movement_step_limit;
        } else {
            cur_avatar_status.forward_velocity = ahead;
        }
    } else if (cur_avatar_status.pad_buttons & action_button_masks[1]) {
        ahead = cur_avatar_status.forward_velocity - (cur_avatar_status.movement_step_limit >> 2);
        if (ahead >= -cur_avatar_status.movement_step_limit) {
            cur_avatar_status.forward_velocity = ahead;
        } else {
            cur_avatar_status.forward_velocity = -cur_avatar_status.movement_step_limit;
        }
    } else if (cur_avatar_status.forward_velocity > 0) {
        cur_avatar_status.forward_velocity -= cur_avatar_status.movement_step_limit >> 3;
        if (cur_avatar_status.forward_velocity < 0) {
            cur_avatar_status.forward_velocity = 0;
        }
    } else if (cur_avatar_status.forward_velocity < 0) {
        cur_avatar_status.forward_velocity += cur_avatar_status.movement_step_limit >> 3;
        if (cur_avatar_status.forward_velocity > 0) {
            cur_avatar_status.forward_velocity = 0;
        }
    }
    if (cur_avatar_status.pad_buttons & action_button_masks[10]) {
        side = cur_avatar_status.strafe_velocity + (cur_avatar_status.movement_step_limit >> 2);
        if (side > cur_avatar_status.movement_step_limit) {
            cur_avatar_status.strafe_velocity = cur_avatar_status.movement_step_limit;
        } else {
            cur_avatar_status.strafe_velocity = side;
        }
    } else if (cur_avatar_status.pad_buttons & action_button_masks[8]) {
        side = cur_avatar_status.strafe_velocity - (cur_avatar_status.movement_step_limit >> 2);
        if (side >= -cur_avatar_status.movement_step_limit) {
            cur_avatar_status.strafe_velocity = side;
        } else {
            cur_avatar_status.strafe_velocity = -cur_avatar_status.movement_step_limit;
        }
    } else if (cur_avatar_status.strafe_velocity > 0) {
        cur_avatar_status.strafe_velocity -= cur_avatar_status.movement_step_limit >> 2;
        if (cur_avatar_status.strafe_velocity < 0) {
            cur_avatar_status.strafe_velocity = 0;
        }
    } else if (cur_avatar_status.strafe_velocity < 0) {
        cur_avatar_status.strafe_velocity += cur_avatar_status.movement_step_limit >> 2;
        if (cur_avatar_status.strafe_velocity > 0) {
            cur_avatar_status.strafe_velocity = 0;
        }
    }
    sx = cur_avatar_status.strafe_velocity;
    sx *= sx;
    sz = cur_avatar_status.forward_velocity;
    sz *= sz;
    len = SquareRoot0(sx + sz);
    if (len == 0) {
        ahead = 0;
        side = 0;
    } else {
        side = sx / len;
        if (cur_avatar_status.strafe_velocity < 0) {
            side = -side;
        }
        ahead = sz / len;
        if (cur_avatar_status.forward_velocity < 0) {
            ahead = -ahead;
        }
    }
    cur_avatar_status.movement_speed = SquareRoot0(side * side + ahead * ahead);
    player_move_horizontal((cur_avatar_status.camera_rotation_target.vy + 1024) & 0xfff, ahead);
    player_move_horizontal(cur_avatar_status.camera_rotation_target.vy & 0xfff, side);
}
