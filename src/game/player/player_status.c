/*
 * GAME.EXE: the status effect counters, hp and mp changes (with the weapon-hit
 * and equipment ticks) and the status visuals.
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
 * Steps an effect counter towards *timer (up while below it, else down with
 * the timer cleared); returns count scaled to scale over range frames, -1 when
 * both are 0.
 */
ADDRESS(0x80030b24, 0xbc)
s16 status_phase_step_scaled(s16 *count, s16 *timer, s32 range, s32 scale)
{
    s16 v;
    s16 n = *count;
    s16 t = 0;

    if (timer != NULL) {
        t = *timer;
    }
    if (n != 0 || t != 0) {
        if (n < t) {
            n++;
        } else {
            t = 0;
            n--;
        }
        if (n < range) {
            v = n * scale / range;
        } else {
            v = scale;
        }
        *count = n;
        if (timer != NULL) {
            *timer = t;
        }
        return v;
    }
    return -1;
}

ADDRESS(0x80030be0, 0x6c)
void player_adjust_hp(s32 amount)
{
    s32 hp = cur_avatar_status.hp;

    hp += amount;
    if (hp <= 0) {
        cur_avatar_status.hp = 0;
        player_death_begin(NULL);
    } else if (hp > cur_avatar_status.hp_max) {
        cur_avatar_status.hp = cur_avatar_status.hp_max;
    } else {
        cur_avatar_status.hp = hp;
    }
}

ADDRESS(0x80030c4c, 0x20)
void player_adjust_hp_on_weapon_hit(s32 amount)
{
    player_adjust_hp(amount);
}

ADDRESS(0x80030c6c, 0x50)
void player_adjust_mp(s32 amount)
{
    s32 v = cur_avatar_status.mp;

    v += amount;
    if (v <= 0) {
        cur_avatar_status.mp = 0;
    } else if (v > cur_avatar_status.mp_max) {
        cur_avatar_status.mp = cur_avatar_status.mp_max;
    } else {
        cur_avatar_status.mp = v;
    }
}

ADDRESS(0x80030cbc, 0xac)
void player_apply_equipment_hp_tick(EquipmentRecord *r)
{
    if (r->hp_regen_interval != 0 && cur_avatar_status.equipment_effect_ticks % r->hp_regen_interval == 0) {
        player_adjust_hp(1);
    }
    if (r->hp_drain_interval != 0 && cur_avatar_status.equipment_effect_ticks % r->hp_drain_interval == 0) {
        player_adjust_hp(-1);
    }
}

ADDRESS(0x80030d68, 0xac)
void player_apply_equipment_mp_tick(EquipmentRecord *r)
{
    if (r->mp_regen_interval != 0 && cur_avatar_status.equipment_effect_ticks % r->mp_regen_interval == 0) {
        player_adjust_mp(1);
    }
    if (r->mp_drain_interval != 0 && cur_avatar_status.equipment_effect_ticks % r->mp_drain_interval == 0) {
        player_adjust_mp(-1);
    }
}

ADDRESS(0x80030e14, 0x1b8)
void player_update_status_visuals(void)
{
    s16 v;
    s16 t;

    v = status_phase_step_scaled(&cur_avatar_status.darkness_phase, &cur_avatar_status.darkness_phase_limit,
                                 0x40, 0xc00);
    if (v != -1) {
        light_interpolate_color_and_fog(10, 10, 10, 5000, 6000, v);
        set_accumulated_color_overlay(0x80, 0x80, 0x80, v >> 2, 2);
    }
    v = status_phase_step_scaled(&cur_avatar_status.magic_tint_phase,
                                 &cur_avatar_status.magic_tint_phase_limit, 0x40, 0xe10);
    if (v != -1) {
        light_interpolate_color_and_fog(0xdc, 0xdc, 0xa0, 0xffff, 18000, v);
    }
    if (cur_avatar_status.damage_red_overlay_scale != 0) {
        cur_avatar_status.damage_red_overlay_scale -= cur_avatar_status.damage_red_overlay_decay;
        if (cur_avatar_status.damage_red_overlay_scale < 0) {
            cur_avatar_status.damage_red_overlay_scale = 0;
        }
        if (cur_avatar_status.damage_red_overlay_scale >= 4096) {
            t = 4096;
        } else {
            t = cur_avatar_status.damage_red_overlay_scale;
        }
        accumulate_color_overlay(0x3c, 0, 0, t, 1);
    }
    v = status_phase_step_scaled(&cur_avatar_status.curse_strength, &cur_avatar_status.curse_phase_limit,
                                 0x40, 0xc00);
    if (v != -1) {
        if (cur_avatar_status.curse_strength == 0) {
            player_recalculate_combat_stats();
        }
        accumulate_color_overlay(0x1e, 0x1e, 10, v, 1);
    }
}
