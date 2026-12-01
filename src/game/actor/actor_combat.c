/*
 * GAME.EXE: Actor magic hits on records and areas, the attack cone on the
 * player, and the cone and overlap searches over the 200 records.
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

ADDRESS(0x8004c5ec, 0x7c)
s32 actor_magic_component_curve(s32 a, s32 b, s32 c)
{
    s32 d;

    a <<= 4;
    b <<= 4;
    c <<= 4;
    if (b == 0) {
        return 0;
    }
    b += a;
    d = b - c;
    if (d < 0) {
        d = 0;
    }
    if (c == 0) {
        c = 16;
    }
    return d + (b * b) / (c * 2);
}

/*
 * Hits record index: attack stats a2..a9 of power a1 against the record's
 * resistances (actor_magic_component_curve each), strength a10 and flags a11 (bits 6-7
 * the attacker kind, bits 4-5 the hit kind); FDAT slot 18 adjusts the
 * damage. Starts the record's hurt or death script and pushes it away from
 * target (NULL: no push).
 */
ADDRESS(0x8004c668, 0x844)
void actor_apply_magic_to_actor(u16 index, u16 a1, u16 a2, u16 a3, u16 a4, u16 a5, u16 a6, u16 a7, u16 a8,
                                u16 a9, u16 a10, u16 a11, MagicRecord *rec, VECTOR *target)
{
    Actor *obj;
    Actor *link;
    ActorGroup *def;
    u8 **scripts;
    u8 *script;
    u8 *dodge;
    SVECTOR dir;
    s32 dmg;
    s32 hp;
    s32 mass;
    s32 kind;
    s32 mode;
    s32 i;
    u8 chance;

    obj = &actor_status.objects[index];
    if (obj->definition_id == 0x6e) {
        return;
    }
    if (obj->definition_id == 1) {
        return;
    }
    if (obj->definition_id == 2) {
        return;
    }
    if (obj->definition_id == 0x1d) {
        return;
    }
    if (obj->definition_id == 0x16) {
        return;
    }
    if (obj->slot_state == 3) {
        obj = &actor_status.objects[obj->unk22];
    }
    def = &actor_status.groups[obj->group_index];
    if (obj->target_type == 3 && obj->animation_phase >= 1548) {
        return;
    }
    if (obj->target_type == 0x15) {
        if (obj->target_phase == 0) {
            obj->target_phase = 2;
        }
        return;
    }
    if (obj->target_type == 6 && obj->target_phase == 0) {
        obj->target_phase = 2;
    }
    if (obj->target_type == 0x1a) {
        return;
    }
    kind = a11 & 0xc0;
    mode = a11 & 0x30;
    if (kind == 0x80 && (obj->flags & 0x100000)) {
        return;
    }
    dmg = actor_magic_component_curve(a1, a2, def->defense_components[0]);
    dmg += actor_magic_component_curve(a1, a3, def->defense_components[1]);
    dmg += actor_magic_component_curve(a1, a4, def->defense_components[2]);
    dmg += actor_magic_component_curve(a1, a5, def->defense_components[3]);
    dmg += actor_magic_component_curve(a1, a6, def->defense_components[4]);
    dmg += actor_magic_component_curve(a1, a7, def->defense_components[5]);
    dmg += actor_magic_component_curve(a1, a8, def->defense_components[6]);
    dmg += actor_magic_component_curve(a1, a9, def->defense_components[7]);
    if (dmg > 0x68db7) {
        dmg = 0x68db7;
    }
    dmg = (dmg * a10 / 5000 + 128) >> 4;
    asset_status.handlers->adjust_actor_magic_damage(obj, &dmg, a2, a3, a4, a5, a6, a7, a8, a9);
    if (dmg == 0) {
        return;
    }
    if (obj->health != 0 && (kind & 0x40)) {
        if (mode & 0x20) {
            player_increment_magic_training(rec);
        } else if ((mode & 0x10) && a10 >= 2500) {
            player_increment_physical_power_training();
        }
    }
    if (mode & 0x10) {
        if (obj->target_type == 0x13 && obj->target_phase == 0x10) {
            goto push;
        }
    } else if (mode & 0x20) {
        if (obj->flags & 0x40000) {
            goto push;
        }
        dodge = actor_find_target_of_type(def, 0x16);
        if (dodge != NULL &&
            angle_within_tolerance(obj->angle.vy, vector_xz_to_angle(obj->pos.vx - target->vx,
                                                                     obj->pos.vz - target->vz), 0x200)) {
            actor_set_target(obj, dodge);
            goto push;
        }
    }
    if ((kind & 0x40) && (mode & 0x10)) {
        switch (cur_avatar_status.equipped_weapon_id) {
        case 0x1f:
            player_adjust_hp_on_weapon_hit((rand() * 9 >> 15) + 1);
            break;
        case 0x20:
            if (obj->definition_id == 59 || obj->definition_id == 60 || obj->definition_id == 61
                || obj->definition_id == 63 || obj->definition_id == 66 ||
                obj->definition_id == 67 || obj->definition_id == 79 || obj->definition_id == 88
                || obj->definition_id == 89 || obj->definition_id == 91) {
                if (obj->health != 0) {
                    dmg = obj->health;
                }
            }
            break;
        }
    }
    hp = obj->health - dmg;
    scripts = def->targets;
    if (hp <= 0) {
        if (obj->health != 0 && kind == 0x40) {
            player_add_experience(def->experience_reward);
        }
        if (obj->definition_id < 43) {
            if (cur_evt_state.first_kill_flag == 0) {
                cur_evt_state.first_kill_flag = 1;
            }
            cur_evt_state.kill_count++;
        }
        hp = 0;
        actor_select_target_type_in_own_group(obj, 3);
    } else {
        for (i = 15; i != -1; i--) {
            script = *scripts++;
            if (script == NULL) {
                break;
            }
            if (script[0] == 2) {
                if (dmg >= SCRIPT_U16(script, 12)) {
                    chance = script[2];
                    if (chance == 0xff || rand() >> 7 < chance) {
                        actor_set_target(obj, script);
                        break;
                    }
                } else {
                    obj->flags |= 0x200000;
                    obj->hit_flash_phase = 0;
                }
            }
        }
    }
    obj->health = hp;
push:
    if (obj->flags & 0x10) {
        link = &actor_status.objects[obj->unk22];
        mass = (actor_status.groups + link->group_index)->unk1[1];
    } else {
        mass = def->unk1[1];
    }
    if (target != NULL && mass < 240) {
        vector_displacement_to_pitch_yaw(obj->pos.vx - target->vx,
                                         obj->pos.vy - (obj->collision_height >> 1) - target->vy,
                                         obj->pos.vz - target->vz, &dir);
        pitch_yaw_to_forward_vector(&dir, &obj->vel);
        dmg = (SquareRoot0(SquareRoot0(dmg << 11)) << 10) / mass;
        dmg = (dmg << 5) / mass;
        if (dmg > 512) {
            dmg = 512;
        }
        vector3s_scale_shift12(dmg, &obj->vel);
        obj->vel.vx >>= 3;
        obj->vel.vz >>= 3;
        obj->vel.vy >>= 6;
        if (obj->flags & 0x10) {
            link->vel.vx = obj->vel.vx;
            link->vel.vy = obj->vel.vy;
            link->vel.vz = obj->vel.vz;
            if (link->target_type != 3) {
                actor_select_target_type_in_own_group(link, 2);
            }
        }
    }
    obj->vertical_motion_state = 0x10;
}

/*
 * Hits every active record within reach of pos (mode: 0x8000 sphere, 0x8001
 * sphere above its base, 0x8002 sphere outside the cone either side of the
 * yaw kept in pos->pad, otherwise vector_distance_to_point's own mode) with
 * actor_apply_magic_to_actor, its strength falling off to falloff at the edge.
 */
ADDRESS(0x8004ceac, 0x3a8)
void actor_apply_area_magic(VECTOR *pos, s32 near, s32 reach, s32 mode, u16 falloff, u16 a5, u16 a6, u16 a7,
                            u16 a8, u16 a9, u16 a10, u16 a11, u16 a12, u16 a13, u16 flags, u16 a15,
                            MagicRecord *rec)
{
    Actor *obj;
    VECTOR *target;
    s32 dist;
    s32 angle;
    s32 side;
    u16 scale;
    s16 i;

    target = pos;
    if (flags & 0x8000) {
        target = NULL;
    }
    flags &= 0x7fff;
    obj = actor_status.objects;
    for (i = 0; i < 200; i++, obj++) {
        if (obj->lifecycle != 1 || obj == actor_status.current) {
            continue;
        }
        if (mode == 0x8000) {
            dist = vector_distance_between_with_reach(pos, reach, &obj->pos, obj->collision_radius,
                                                      obj->collision_height);
        } else if (mode == 0x8001) {
            if (pos->vy < obj->pos.vy - obj->collision_height) {
                dist = -9999999;
            } else {
                dist = vector_distance_between_with_reach(pos, reach, &obj->pos, obj->collision_radius,
                                                          obj->collision_height);
            }
        } else if (mode == 0x8002) {
            dist = vector_distance_between_with_reach(pos, reach, &obj->pos, obj->collision_radius,
                                                      obj->collision_height);
            angle = (s16)ratan2(obj->pos.vz - pos->vz, obj->pos.vx - pos->vx);
            side = angle_within_tolerance(angle, pos->pad + 1024, 0x40);
            if (side == 1 && angle_within_tolerance(angle, pos->pad - 1024, 0x40) == side) {
                dist = -9999999;
            }
        } else {
            dist = vector_distance_to_point(&obj->pos, pos->vx, pos->vy, pos->vz, reach,
                                            obj->collision_height, mode);
            if (dist == -1) {
                dist = -9999999;
            }
        }
        if (dist < near) {
            continue;
        }
        if (falloff != 0x1000) {
            scale = (dist << 12) / reach;
            scale = (u32)(scale * (0x1000 - falloff)) >> 12;
            scale = 0x1000 - scale;
            scale = flags * scale >> 12;
        } else {
            scale = flags;
        }
        actor_apply_magic_to_actor(i, a5, a6, a7, a8, a9, a10, a11, a12, a13, scale, a15, rec, target);
    }
}

/* Fires (player_apply_damage) at the player when the player is within reach and the cone. */
ADDRESS(0x8004d254, 0x170)
s32 actor_try_damage_player_in_cone(s32 near, s32 range, s32 height, s32 cone, u16 a4, u16 a5, u16 a6, u16 a7)
{
    s32 offset = height << 5;
    Actor *obj = actor_status.current;
    VECTOR *target;
    VECTOR pos;
    s32 dist;
    s32 angle;

    near <<= 6;
    range <<= 6;
    cone <<= 4;
    pos.vx = obj->pos.vx;
    pos.vy = obj->pos.vy - offset;
    pos.vz = obj->pos.vz;
    dist = vector_distance_to_point(&pos, cur_avatar_status.pos.vx, cur_avatar_status.pos.vy,
                                    cur_avatar_status.pos.vz, range, 0, 0x6a4);
    if (dist == -1 || dist < near) {
        return 0;
    }

    target = &cur_avatar_status.pos;
    angle = vector_xz_to_angle(target->vx - pos.vx, target->vz - pos.vz);
    if (!angle_within_tolerance(obj->angle.vy, angle, cone)) {
        return 0;
    }

    player_apply_damage(a4, a5, a6, a7, 0, 0, 0, 0, 0, 0x1000, 10, &pos);
    return 1;
}

/* The active record best inside the cone from pos (yaw, pitch); its distance in *dist. */
ADDRESS(0x8004d3c4, 0x280)
Actor *actor_find_best_in_cone(VECTOR *pos, s16 yaw, s16 pitch, s32 range, s32 max_yaw, s32 max_pitch,
                               s32 *dist, s32 jitter)
{
    Actor *obj;
    Actor *best;
    SVECTOR angle;
    s32 best_score;
    s32 best_dist;
    s32 d;
    s32 r;
    s32 score;
    u16 i;

    best_score = 30000;
    best_dist = -1;
    best = NULL;
    obj = actor_status.objects;
    i = 200;
    while (i--) {
        if (obj->lifecycle == 1 && obj->target_type != 3 && obj != actor_status.current) {
            r = range;
            if (obj->flags & 0x20000) {
                r <<= 1;
            }
            d = vector_distance_to_point(&obj->pos, pos->vx, 0xffff, pos->vz, r, 0, 0);
            if (d != -1) {
                vector_displacement_to_pitch_yaw(obj->pos.vx - pos->vx, obj->pos.vy - pos->vy,
                                                 obj->pos.vz - pos->vz, &angle);
                angle.vy = (angle.vy - yaw) & 0xfff;
                if (angle.vy >= 2048) {
                    angle.vy = 0x1000 - angle.vy;
                }
                angle.vx = (angle.vx - pitch) & 0xfff;
                if (angle.vx >= 2048) {
                    angle.vx = 0x1000 - angle.vx;
                }
                if ((obj->flags & 0x20000) && jitter >= 0) {
                    d >>= 2;
                    angle.vx -= 512;
                    angle.vy -= 512;
                } else if (angle.vy > max_yaw || angle.vx > max_pitch) {
                    goto next;
                }
                score = angle.vy + angle.vx + (d >> 7);
                if (jitter > 0) {
                    score += (rand() * jitter) >> 15;
                }
                if (score < best_score) {
                    best_score = score;
                    best = obj;
                    best_dist = d;
                }
            }
        }
    next:
        obj++;
    }
    *dist = best_dist;
    return best;
}

/* The first active record (not current) whose reach holds the point; -1 for none. */
ADDRESS(0x8004d644, 0x1f4)
s32 actor_find_overlap_excluding_target_type3(s32 x, s32 y, s32 z, s32 radius, s32 reach_up)
{
    Actor *obj;
    ActorGroup *def;
    VECTOR pos;
    s32 i;

    obj = actor_status.objects;
    for (i = 0; i < 200; i++, obj++) {
        if (obj->lifecycle != 1) {
            continue;
        }
        if (obj->target_type == 3) {
            continue;
        }
        if (actor_status.actor_overlap_exclusion_flags & obj->flags) {
            continue;
        }
        if (obj == actor_status.current) {
            continue;
        }
        if (obj->flags & 0x10) {
            if (obj->unk22 == actor_status.current_index) {
                continue;
            }
            pos.vx = obj->pos.vx;
            pos.vz = obj->pos.vz;
            pos.vy = obj->vertical_anchor_offset + obj->pos.vy;
            if (vector_distance_to_point(&pos, x, y, z, obj->collision_radius + radius, obj->collision_height,
                                         reach_up) != -1) {
                return i;
            }
        } else if (obj->flags & 0x400000) {
            def = &actor_status.groups[obj->group_index];
            actor_sample_rotated_animation_vertex(obj, def->definition_id == 0x6a ? 0x46 : 0, &pos);
            pos.vx += obj->pos.vx;
            pos.vz += obj->pos.vz;
            pos.vy += obj->pos.vy;
            if (vector_distance_to_point(&pos, x, y, z, obj->collision_radius + radius, obj->collision_height,
                                         reach_up) != -1) {
                return i;
            }
        } else if (vector_distance_to_point(&obj->pos, x, y, z, obj->collision_radius + radius,
                                            obj->collision_height, reach_up) != -1) {
            return i;
        }
    }
    return -1;
}

/* As actor_find_overlap_excluding_target_type3, for every active record that is not of kind 0x6e. */
ADDRESS(0x8004d838, 0x1f4)
s32 actor_find_overlap(s32 x, s32 y, s32 z, s32 radius, s32 reach_up)
{
    Actor *obj;
    ActorGroup *def;
    VECTOR pos;
    s32 i;

    obj = actor_status.objects;
    for (i = 0; i < 200; i++, obj++) {
        if (obj->lifecycle != 1) {
            continue;
        }
        if (actor_status.actor_overlap_exclusion_flags & obj->flags) {
            continue;
        }
        if (obj->definition_id == 0x6e) {
            continue;
        }
        if (obj == actor_status.current) {
            continue;
        }
        if (obj->flags & 0x10) {
            if (obj->unk22 == actor_status.current_index) {
                continue;
            }
            pos.vx = obj->pos.vx;
            pos.vz = obj->pos.vz;
            pos.vy = obj->vertical_anchor_offset + obj->pos.vy;
            if (vector_distance_to_point(&pos, x, y, z, obj->collision_radius + radius, obj->collision_height,
                                         reach_up) != -1) {
                return i;
            }
        } else if (obj->flags & 0x400000) {
            def = &actor_status.groups[obj->group_index];
            actor_sample_rotated_animation_vertex(obj, def->definition_id == 0x6a ? 0x46 : 0, &pos);
            pos.vx += obj->pos.vx;
            pos.vz += obj->pos.vz;
            pos.vy += obj->pos.vy;
            if (vector_distance_to_point(&pos, x, y, z, obj->collision_radius + radius, obj->collision_height,
                                         reach_up) != -1) {
                return i;
            }
        } else if (vector_distance_to_point(&obj->pos, x, y, z, obj->collision_radius + radius,
                                            obj->collision_height, reach_up) != -1) {
            return i;
        }
    }
    return -1;
}
