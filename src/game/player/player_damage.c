/*
 * GAME.EXE: damage components, hp loss, the damage reaction, the status caps,
 * damage and radial damage.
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

ADDRESS(0x8002a5f8, 0xa8)
s32 player_calculate_damage_component(s32 power, s32 defense, s32 attack)
{
    s32 resisted;
    s32 left;

    resisted = power * cur_avatar_status.damage_scale >> 8;
    attack <<= 4;
    defense <<= 4;
    if (attack == 0) {
        return 0;
    }
    resisted += defense;
    left = attack - resisted;
    if (left < 0) {
        left = 0;
    }
    if (resisted == 0) {
        resisted = 16;
    }
    return (left + attack * attack / (resisted * 2)) / 5;
}

ADDRESS(0x8002a6a0, 0x54)
void player_adjust_hp_unclamped(s32 amount)
{
    s32 hp = cur_avatar_status.hp + amount;

    if (hp <= 0) {
        hp = 0;
        player_death_begin(0);
    }
    cur_avatar_status.hp = hp;
}

/*
 * Knocks the player back from from (NULL: in place) after damage, scaled by
 * the share of hp_max it took; 0 left is death.
 */
ADDRESS(0x8002a6f4, 0x360)
void player_apply_damage_reaction(VECTOR *from, s32 damage, s32 flags)
{
    SVECTOR push;
    SVECTOR dir;
    s32 hp;
    s32 ratio;
    s32 force;
    s32 y;
    s16 lift;

    if (cur_avatar_status.reaction_mode == 0x11) {
        return;
    }
    if (damage == 0) {
        return;
    }
    hp = cur_avatar_status.hp - damage;
    if (hp <= 0) {
        hp = 0;
    }
    ratio = (damage << 12) / cur_avatar_status.hp_max;
    cur_avatar_status.hp = hp;
    if (ratio > 950) {
        ratio = 950;
    }
    force = ratio >> 2;
    if (from != NULL) {
        y = from->vy + 850;
        vector_displacement_to_pitch_yaw(cur_avatar_status.pos.vx - from->vx, cur_avatar_status.pos.vy - y,
                                         cur_avatar_status.pos.vz - from->vz, &push);
        if (force < 80) {
            force = 80;
        }
        if (flags & 0x40) {
            force += force * 4;
            if (force > 600) {
                force = 600;
            }
        } else if (force > 450) {
            force = 450;
        }
        pitch_yaw_to_forward_vector(&push, &dir);
        vector3s_scale_shift12(force, &dir);
        if (dir.vy > 200) {
            dir.vy = 200;
        } else if (dir.vy < -200) {
            dir.vy = -200;
        }
    } else {
        dir.vz = 0;
        dir.vy = 0;
        dir.vx = 0;
    }
    lift = (1300 - (ratio >> 1)) >> 2;
    if (lift < 71) {
        lift = 70;
    }
    if (hp == 0) {
        player_death_begin(&dir);
        cur_avatar_status.damage_red_overlay_scale = 3500;
        cur_avatar_status.damage_red_overlay_decay = lift;
    } else if (from == NULL) {
        cur_avatar_status.damage_red_overlay_scale = 3500;
        cur_avatar_status.damage_red_overlay_decay = lift;
    } else {
        ratio = SquareRoot0(ratio << 2);
        if (ratio < 16) {
            ratio = 16;
        } else if (ratio >= 43) {
            ratio = 42;
        }
        if (flags & 0x40) {
            ratio <<= 1;
        }
        if (flags & 0x80) {
            push.vx = 0;
            if (rand() > 16384) {
                push.vz = ratio;
            } else {
                push.vz = -ratio;
            }
            push.vy = 0;
            player_begin_rotation_only_damage_reaction(&dir, &push, lift);
        } else {
            switch ((push.vy - cur_avatar_status.camera_rotation.vy + 256) >> 9 & 7) {
            case 0:
                push.vx = -ratio;
                push.vz = 0;
                break;
            case 1:
                push.vx = -ratio;
                push.vz = ratio;
                break;
            case 2:
                push.vx = 0;
                push.vz = ratio;
                break;
            case 3:
                push.vx = ratio;
                push.vz = ratio;
                break;
            case 4:
                push.vx = ratio;
                push.vz = 0;
                break;
            case 5:
                push.vx = ratio;
                push.vz = -ratio;
                break;
            case 6:
                push.vx = 0;
                push.vz = -ratio;
                break;
            case 7:
                push.vx = -ratio;
                push.vz = -ratio;
                break;
            }
            push.vy = 0;
            player_begin_moving_damage_reaction(&dir, &push, lift);
        }
    }
}

ADDRESS(0x8002aa54, 0xc4)
void player_cap_status_components(s32 flags)
{
    if (flags & 1) {
        if (cur_avatar_status.curse_strength > 64) {
            cur_avatar_status.curse_strength = 64;
        }
        cur_avatar_status.curse_phase_limit = 0;
    }
    if (flags & 2) {
        if (cur_avatar_status.darkness_phase > 64) {
            cur_avatar_status.darkness_phase = 64;
        }
        cur_avatar_status.darkness_phase_limit = 0;
    }
    if (flags & 3) {
        cur_avatar_status.poison_timer = 0;
    }
    if (flags & 5) {
        if (cur_avatar_status.slow_timer > 64) {
            cur_avatar_status.slow_timer = 64;
        }
    }
    if (flags & 4) {
        cur_avatar_status.paralysis_timer = 0;
    }
}

/* Damage to the player: three physical and five elemental attack values. */
ADDRESS(0x8002ab18, 0x5fc)
void player_apply_damage(u16 slash, u16 blow, u16 stab, u16 status_flags, u16 element0, u16 element1,
                         u16 element2, u16 element3, u16 element4, u16 scale, u16 damage_multiplier_tenths,
                         VECTOR *from)
{
    s32 time2;
    s32 time3;
    s32 time4;
    s32 time5;
    s32 time6;
    s32 damage;
    s32 v;

    if (cur_avatar_status.weapon_guard_active != 0) {
        return;
    }
    if (cur_avatar_status.damage_immunity_timer != 0) {
        return;
    }
    time2 = 1350;
    time3 = 2700;
    time4 = 900;
    time5 = 200;
    time6 = 450;
    if (cur_avatar_status.equipped_arm_id == 0x41) {
        time5 = 150;
    }
    if (cur_avatar_status.equipped_leg_id == 0x4a) {
        time4 = 675;
    }
    if (cur_avatar_status.equipped_leg_id == 0x4c) {
        time5 >>= 1;
        time3 = 1350;
        time2 = 675;
        time6 = 225;
    }
    if (cur_avatar_status.equipped_accessory_id == 0x53 || cur_avatar_status.equipped_extra_id == 0x53) {
        time4 >>= 2;
    }
    if (cur_avatar_status.equipped_accessory_id == 0x56 || cur_avatar_status.equipped_extra_id == 0x56) {
        time5 >>= 2;
    }
    if (cur_avatar_status.equipped_accessory_id == 0x58 || cur_avatar_status.equipped_extra_id == 0x58) {
        time3 >>= 1;
        time2 >>= 1;
        time6 >>= 1;
    }
    if (cur_avatar_status.equipped_accessory_id == 0x5b || cur_avatar_status.equipped_extra_id == 0x5b) {
        time3 >>= 2;
        time2 >>= 2;
        time6 >>= 2;
    }
    if (cur_avatar_status.equipped_head_id == 0x29) {
        time3 >>= 2;
        time2 >>= 2;
        time6 >>= 2;
    }
    if (cur_avatar_status.equipped_leg_id == 0x4f) {
        time5 >>= 2;
        time4 >>= 2;
    }
    if (cur_avatar_status.equipped_body_id == 0x2d) {
        element1 = 0;
    }
    if (cur_avatar_status.equipped_head_id == 0x27 && rand() < 8192) {
        slash = 0;
        blow = 0;
        stab = 0;
    }
    if (*(u32 *)&cur_avatar_status.equipped_head_id == 0x453b2f28
        && cur_avatar_status.equipped_leg_id == 0x4e) {
        slash = 0;
        blow = 0;
        stab = 0;
    }
    if (cur_avatar_status.equipped_body_id == 0x30 && rand() < 8192) {
        slash = 0;
        blow = 0;
        stab = 0;
    }
    if (cur_avatar_status.equipped_body_id == 0x31 && rand() < 8192) {
        slash = 0;
        blow = 0;
        stab = 0;
    }
    if (cur_avatar_status.equipped_shield_id == 0x3a && rand() < 8192) {
        element1 = 0;
        element0 = 0;
        element2 = 0;
        element3 = 0;
        element4 = 0;
    }
    if (cur_avatar_status.equipped_shield_id == 0x3c && rand() < 8192) {
        element1 = 0;
        element0 = 0;
        element2 = 0;
        element3 = 0;
        element4 = 0;
    }
    if ((cur_avatar_status.equipped_accessory_id == 0x55 || cur_avatar_status.equipped_extra_id == 0x55)
        && rand() < 16384) {
        element1 = 0;
        element0 = 0;
        element2 = 0;
        element3 = 0;
        element4 = 0;
    }
    switch (status_flags & 0xf) {
    case 1:
        cur_avatar_status.curse_phase_limit = time2;
        cur_avatar_status.curse_strength = 1;
        player_recalculate_combat_stats();
        break;
    case 2:
        cur_avatar_status.darkness_phase_limit = time3;
        cur_avatar_status.magic_tint_phase_limit = 0;
        break;
    case 3:
        if (cur_avatar_status.poison_resistance < rand() * 100 >> 15) {
            cur_avatar_status.poison_timer = time4;
        }
        break;
    case 4:
        cur_avatar_status.paralysis_timer = time5;
        break;
    case 5:
        cur_avatar_status.slow_timer = time6;
        break;
    case 7:
        cur_avatar_status.poison_timer = 0;
        break;
    case 6:
        v = cur_avatar_status.mp_max >> 4;
        if (v < cur_avatar_status.mp) {
            cur_avatar_status.mp -= v;
        } else {
            cur_avatar_status.mp = 0;
        }
        break;
    }
    damage = player_calculate_damage_component(cur_avatar_status.physical_power,
                                               cur_avatar_status.defense_slash, slash);
    damage += player_calculate_damage_component(cur_avatar_status.physical_power,
                                                cur_avatar_status.defense_blow, blow);
    damage += player_calculate_damage_component(cur_avatar_status.physical_power,
                                                cur_avatar_status.defense_stab, stab);
    damage += player_calculate_damage_component(cur_avatar_status.physical_power,
                                                cur_avatar_status.defense_holy, element0);
    damage += player_calculate_damage_component(cur_avatar_status.physical_power,
                                                cur_avatar_status.defense_fire, element1);
    damage += player_calculate_damage_component(cur_avatar_status.physical_power,
                                                cur_avatar_status.defense_earth, element2);
    damage += player_calculate_damage_component(cur_avatar_status.physical_power,
                                                cur_avatar_status.defense_wind, element3);
    damage += player_calculate_damage_component(cur_avatar_status.physical_power,
                                                cur_avatar_status.defense_water, element4);
    damage = scale * damage + 0x8000 >> 16;
    player_apply_damage_reaction(from, damage_multiplier_tenths * damage / 10, status_flags);
}

ADDRESS(0x8002b114, 0x21c)
void player_apply_radial_damage(VECTOR *pos, s32 reach, s32 radius, s32 mode, u16 falloff, u16 slash,
                                u16 blow, u16 stab, u16 type, u16 element0, u16 element1, u16 element2,
                                u16 element3, u16 element4, s32 flags, u16 damage_multiplier_tenths)
{
    VECTOR *from = pos;
    u32 strength;
    u32 ratio;
    u32 scale;
    s32 hit;

    if (flags & 0x8000) {
        from = NULL;
    }
    strength = flags & 0x7fff;
    if (mode == 0x8000) {
        hit = vector_distance_between_with_reach(pos, radius, &cur_avatar_status.pos, 800, 1700);
    } else if (mode == 0x8001) {
        if (pos->vy < cur_avatar_status.pos.vy - 1700) {
            hit = -9999999;
        } else {
            hit = vector_distance_between_with_reach(pos, radius, &cur_avatar_status.pos, 800, 1700);
        }
    } else {
        hit = player_distance_to_point(pos->vx, pos->vy, pos->vz, radius, mode);
        if (hit == -1) {
            hit = -9999999;
        }
    }
    if (hit < reach) {
        return;
    }
    if (falloff != 0x1000) {
        ratio = (u16)((hit << 12) / radius);
        scale = strength * (u16)(0x1000 - (ratio * (0x1000 - falloff) >> 12)) >> 12;
    } else {
        scale = strength;
    }
    player_apply_damage(slash, blow, stab, type, element0, element1, element2, element3, element4,
                        scale, damage_multiplier_tenths, from);
}
