/*
 * GAME.EXE: magic charge gain, equipment bonuses and the derived combat stats,
 * the element magic learned by level, physical and magic training, weapon
 * growth and experience.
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

ADDRESS(0x80029390, 0x54)
s32 player_charge_gain_for_rank(s32 magic, s32 weight)
{
    magic = (magic << 6) / (weight + 1) + 1;
    if (magic > 4999) {
        return 5000;
    }
    return magic;
}

ADDRESS(0x800293e4, 0x11c)
void player_add_equipment_bonuses(s32 id)
{
    EquipmentRecord *r;

    if (id == 0xff) {
        return;
    }
    r = &item_gear_recs[id - EQUIPMENT_RECORD_FIRST_ID];
    cur_avatar_status.defense_slash += r->defense_slash;
    cur_avatar_status.defense_blow += r->defense_blow;
    cur_avatar_status.defense_stab += r->defense_stab;
    cur_avatar_status.defense_holy += r->defense_holy;
    cur_avatar_status.defense_fire += r->defense_fire;
    cur_avatar_status.defense_earth += r->defense_earth;
    cur_avatar_status.defense_wind += r->defense_wind;
    cur_avatar_status.defense_water += r->defense_water;
    cur_avatar_status.poison_resistance += r->poison_resistance;
}

ADDRESS(0x80029500, 0xa1c)
void player_recalculate_combat_stats(void)
{
    s32 i;
    s32 v;

    cur_avatar_status.attack_components[0] = 0;
    cur_avatar_status.attack_components[1] = 0;
    cur_avatar_status.attack_components[2] = 0;
    cur_avatar_status.attack_components[3] = 0;
    cur_avatar_status.attack_components[4] = 0;
    cur_avatar_status.attack_components[5] = 0;
    cur_avatar_status.attack_components[6] = 0;
    cur_avatar_status.attack_components[7] = 0;
    cur_avatar_status.defense_slash = 0;
    cur_avatar_status.defense_blow = 0;
    cur_avatar_status.defense_stab = 0;
    cur_avatar_status.defense_holy = 0;
    cur_avatar_status.defense_fire = 0;
    cur_avatar_status.defense_earth = 0;
    cur_avatar_status.defense_wind = 0;
    cur_avatar_status.defense_water = 0;
    cur_avatar_status.poison_resistance = 0;
    cur_avatar_status.physical_power = cur_avatar_status.base_physical_power;
    for (i = 4; i != -1; i--) {
        cur_avatar_status.magic[i] = cur_avatar_status.base_magic[i];
    }
    if (cur_avatar_status.curse_strength != 0) {
        v = cur_avatar_status.physical_power >> 1;
        if (v < 0) {
            v = 0;
        }
        cur_avatar_status.physical_power = v;
        for (i = 4; i != -1; i--) {
            v = cur_avatar_status.magic[i] >> 1;
            cur_avatar_status.magic[i] = v < 0 ? 0 : v;
        }
    }
    if (cur_avatar_status.equipped_weapon_id != 0xff) {
        WeaponRecord *w = &weapon_table[cur_avatar_status.equipped_weapon_id];

        cur_avatar_status.attack_components[0] += w->attack_components[0];
        cur_avatar_status.attack_components[1] += w->attack_components[1];
        cur_avatar_status.attack_components[2] += w->attack_components[2];
        cur_avatar_status.attack_components[3] += w->attack_components[3];
        cur_avatar_status.attack_components[4] += w->attack_components[4];
        cur_avatar_status.attack_components[5] += w->attack_components[5];
        cur_avatar_status.attack_components[6] += w->attack_components[6];
        cur_avatar_status.attack_components[7] += w->attack_components[7];
    }
    player_add_equipment_bonuses(cur_avatar_status.equipped_head_id);
    player_add_equipment_bonuses(cur_avatar_status.equipped_body_id);
    player_add_equipment_bonuses(cur_avatar_status.equipped_shield_id);
    player_add_equipment_bonuses(cur_avatar_status.equipped_arm_id);
    player_add_equipment_bonuses(cur_avatar_status.equipped_leg_id);
    player_add_equipment_bonuses(cur_avatar_status.equipped_accessory_id);
    player_add_equipment_bonuses(cur_avatar_status.equipped_extra_id);
    if (cur_avatar_status.fire_defense_boost_timer != 0) {
        cur_avatar_status.defense_fire += 50;
    }
    if (cur_avatar_status.physical_defense_boost_timer != 0) {
        cur_avatar_status.defense_slash += 30;
        cur_avatar_status.defense_blow += 30;
        cur_avatar_status.defense_stab += 30;
    }
    if (cur_avatar_status.magic_boost_timer != 0) {
        for (i = 4; i != -1; i--) {
            cur_avatar_status.magic[i] += 5;
        }
    }
    if (cur_avatar_status.unka0 != 0) {
        cdrom_ctl.unkc = cur_avatar_status.unka0;
    }
    if (cur_avatar_status.equipped_weapon_id == 0x20) {
        cur_avatar_status.magic[2] += 20;
    }
    if (cur_avatar_status.equipped_weapon_id == 0x21) {
        cur_avatar_status.magic[0] += 20;
    }
    if (cur_avatar_status.equipped_head_id == 0x26) {
        cur_avatar_status.physical_power += 20;
    }
    if (cur_avatar_status.equipped_head_id == 0x29) {
        cur_avatar_status.magic[4] += 20;
    }
    if (cur_avatar_status.equipped_body_id == 0x31) {
        cur_avatar_status.magic[1] += 20;
    }
    if (cur_avatar_status.equipped_shield_id == 0x39) {
        cur_avatar_status.magic[4] += 30;
    }
    if (cur_avatar_status.equipped_shield_id == 0x3c) {
        cur_avatar_status.magic[2] += 20;
    }
    if (cur_avatar_status.equipped_arm_id == 0x43) {
        cur_avatar_status.attack_components[4] += 20;
    }
    if (cur_avatar_status.equipped_arm_id == 0x44) {
        cur_avatar_status.attack_components[0] += 10;
        cur_avatar_status.attack_components[1] += 10;
        cur_avatar_status.attack_components[2] += 10;
        cur_avatar_status.attack_components[4] += 10;
        cur_avatar_status.attack_components[5] += 10;
        cur_avatar_status.attack_components[6] += 10;
        cur_avatar_status.attack_components[7] += 10;
        cur_avatar_status.attack_components[3] += 10;
    }
    if (cur_avatar_status.equipped_arm_id == 0x46) {
        cur_avatar_status.magic[0] += 20;
    }
    if (cur_avatar_status.equipped_leg_id == 0x4f) {
        cur_avatar_status.magic[3] += 20;
    }
    if (cur_avatar_status.equipped_accessory_id == 0x51) {
        cur_avatar_status.physical_power += 5;
    }
    if (cur_avatar_status.equipped_extra_id == 0x51) {
        cur_avatar_status.physical_power += 5;
    }
    if (cur_avatar_status.equipped_accessory_id == 0x52 || cur_avatar_status.equipped_extra_id == 0x52) {
        cur_avatar_status.magic[0] += 8;
        cur_avatar_status.magic[1] += 8;
        cur_avatar_status.magic[2] += 8;
        cur_avatar_status.magic[3] += 8;
        cur_avatar_status.magic[4] += 8;
        cur_avatar_status.physical_power -= 30;
    }
    if (cur_avatar_status.equipped_accessory_id == 0x55 || cur_avatar_status.equipped_extra_id == 0x55) {
        cur_avatar_status.attack_components[4] += 12;
        cur_avatar_status.attack_components[5] += 12;
        cur_avatar_status.attack_components[6] += 12;
        cur_avatar_status.attack_components[7] += 12;
    }
    if (cur_avatar_status.equipped_accessory_id == 0x59 || cur_avatar_status.equipped_extra_id == 0x59) {
        cur_avatar_status.magic[3] += 20;
    }
    if (cur_avatar_status.equipped_accessory_id == 0x5a || cur_avatar_status.equipped_extra_id == 0x5a) {
        cur_avatar_status.magic[1] += 20;
    }
    if (cur_avatar_status.equipped_accessory_id == 0x5b || cur_avatar_status.equipped_extra_id == 0x5b) {
        cur_avatar_status.magic[4] += 20;
    }
    if (cur_evt_state.unk65 == 1 && asset_status.active_resource_ids[0] == 0x1a) {
        cur_avatar_status.magic[3] += 50;
    }
    if (cur_avatar_status.physical_power > 0x7fff) {
        cur_avatar_status.physical_power = 0;
    } else if (cur_avatar_status.physical_power >= 1000) {
        cur_avatar_status.physical_power = 999;
    }
    for (i = 4; i != -1; i--) {
        if (cur_avatar_status.magic[i] > 0x7fff) {
            cur_avatar_status.magic[i] = 0;
        } else if (cur_avatar_status.magic[i] >= 1000) {
            cur_avatar_status.magic[i] = 999;
        }
    }
    if (cur_avatar_status.attack_components[0] >= 0x8000) {
        cur_avatar_status.attack_components[0] = 0;
    }
    if (cur_avatar_status.attack_components[1] >= 0x8000) {
        cur_avatar_status.attack_components[1] = 0;
    }
    if (cur_avatar_status.attack_components[2] >= 0x8000) {
        cur_avatar_status.attack_components[2] = 0;
    }
    if (cur_avatar_status.attack_components[3] >= 0x8000) {
        cur_avatar_status.attack_components[3] = 0;
    }
    if (cur_avatar_status.attack_components[4] >= 0x8000) {
        cur_avatar_status.attack_components[4] = 0;
    }
    if (cur_avatar_status.attack_components[5] >= 0x8000) {
        cur_avatar_status.attack_components[5] = 0;
    }
    if (cur_avatar_status.attack_components[6] >= 0x8000) {
        cur_avatar_status.attack_components[6] = 0;
    }
    if (cur_avatar_status.attack_components[7] > 0x7fff) {
        cur_avatar_status.attack_components[7] = 0;
    }
    if (cur_avatar_status.defense_slash > 0x7fff) {
        cur_avatar_status.defense_slash = 0;
    }
    if (cur_avatar_status.defense_blow > 0x7fff) {
        cur_avatar_status.defense_blow = 0;
    }
    if (cur_avatar_status.defense_stab > 0x7fff) {
        cur_avatar_status.defense_stab = 0;
    }
    if (cur_avatar_status.defense_holy > 0x7fff) {
        cur_avatar_status.defense_holy = 0;
    }
    if (cur_avatar_status.defense_fire > 0x7fff) {
        cur_avatar_status.defense_fire = 0;
    }
    if (cur_avatar_status.defense_earth > 0x7fff) {
        cur_avatar_status.defense_earth = 0;
    }
    if (cur_avatar_status.defense_wind > 0x7fff) {
        cur_avatar_status.defense_wind = 0;
    }
    if (cur_avatar_status.defense_water > 0x7fff) {
        cur_avatar_status.defense_water = 0;
    }
    if (cur_avatar_status.poison_resistance > 0x7fff) {
        cur_avatar_status.poison_resistance = 0;
    }
}

/* Teaches the next spells of magic element once its level reaches them. */
ADDRESS(0x80029f1c, 0x158)
void player_learn_element_magic(u32 element)
{
    u8 *spell;
    MagicRecord *r;
    s32 n;
    s32 k;

    if (element >= 5) {
        return;
    }
    if (element != 4 && cur_evt_state.element_unlocked[element] == 0) {
        return;
    }
    for (n = 0; cur_avatar_status.base_magic[element] >= magic_element_learn_levels[element][n]; n++) {
        if (magic_element_learn_levels[element][n] == 0) {
            return;
        }
        spell = magic_element_learn_ids[element];
        for (k = n; k != -1; k--, spell++) {
            if (*spell == 0xff) {
                return;
            }
            r = &effect_status.magic_records[*spell];
            if (r->menu_available == 0) {
                r->menu_available = 1;
                notify_enqueue(3);
                cur_evt_state.interaction_handled = 1;
                cur_evt_state.element_magic_learned[element] = 1;
                break;
            }
        }
    }
}

ADDRESS(0x8002a074, 0x98)
void player_increment_physical_power_training(void)
{
    cur_avatar_status.physical_power_training++;
    if (cur_avatar_status.physical_power_training >= 100) {
        cur_avatar_status.base_physical_power++;
        cur_avatar_status.physical_power_training = 0;
        if (cur_avatar_status.base_physical_power >= 1000) {
            cur_avatar_status.base_physical_power = 999;
        } else {
            notify_enqueue(1);
        }
        player_recalculate_combat_stats();
    }
}

ADDRESS(0x8002a10c, 0x104)
void player_increment_magic_training(MagicRecord *spell)
{
    s32 mask = 0x10;
    s32 elements = 0;
    s32 i;

    if (spell != NULL) {
        elements = spell->element_mask;
    }
    for (i = 4; i != -1; mask >>= 1, i--) {
        if (elements & mask) {
            cur_avatar_status.magic_training[i] += spell->training_gain;
            if (cur_avatar_status.magic_training[i] >= 400) {
                cur_avatar_status.magic_training[i] = 0;
                cur_avatar_status.base_magic[i]++;
                if (cur_avatar_status.base_magic[i] >= 1000) {
                    cur_avatar_status.base_magic[i] = 999;
                } else {
                    notify_enqueue(i + 18);
                }
                player_learn_element_magic(i);
                player_recalculate_combat_stats();
            }
        }
    }
}

ADDRESS(0x8002a210, 0x100)
void player_grow_weapon_with_experience(void)
{
    if (game_counter_is_nonzero(0) > 0 || game_counter_is_nonzero(1) > 0) {
        if (cur_avatar_status.weapon_growth_experience == -1) {
            cur_avatar_status.weapon_growth_experience = cur_avatar_status.experience;
        } else if (cur_avatar_status.weapon_growth_experience + 13000 < cur_avatar_status.experience) {
            if (cur_avatar_status.equipped_weapon_id < 2) {
                player_equip_weapon(cur_avatar_status.equipped_weapon_id + 1);
            }
            if (game_counter_is_nonzero(1) > 0) {
                game_counter_decrement(1);
                game_counter_increment(2);
            }
            if (game_counter_is_nonzero(0) > 0) {
                game_counter_decrement(0);
                game_counter_increment(1);
            }
            notify_enqueue(4);
            cur_avatar_status.weapon_growth_experience = -1;
        }
    } else {
        cur_avatar_status.weapon_growth_experience = -1;
    }
}

ADDRESS(0x8002a310, 0x2e8)
void player_add_experience(int amount_in)
{
    s16 amount = amount_in;
    PlayerLevelGrowth *r;
    PlayerLevelGrowth *prev;
    s32 i;
    u8 level;

    cur_avatar_status.experience += amount;
    player_grow_weapon_with_experience();
    if (cur_avatar_status.experience > 999999) {
        cur_avatar_status.experience = 999999;
    }
    while (cur_avatar_status.experience >= cur_avatar_status.next_level_experience) {
        level = cur_avatar_status.level;
        if (cur_avatar_status.level >= 255) {
            return;
        }
        cur_avatar_status.level++;
        if (level < 99) {
            r = &player_lv_grow_list[level];
            cur_avatar_status.hp_max = r->hp_max;
            cur_avatar_status.mp_max = r->mp_max;
            cur_avatar_status.base_physical_power += r->physical_power_step;
            for (i = 4; i != -1; i--) {
                if (cur_avatar_status.base_magic[i] != 0 && rand() < 26213) {
                    cur_avatar_status.base_magic[i]++;
                }
            }
            cur_avatar_status.next_level_experience = r->experience_threshold;
        } else {
            r = &player_lv_grow_list[99];
            prev = &player_lv_grow_list[98];
            cur_avatar_status.hp_max += r->hp_max - prev->hp_max;
            cur_avatar_status.mp_max += player_lv_grow_list[99].mp_max - player_lv_grow_list[98].mp_max;
            cur_avatar_status.base_physical_power += player_lv_grow_list[99].physical_power_step;
            for (i = 4; i != -1; i--) {
                if (cur_avatar_status.base_magic[i] != 0 && rand() < 26213) {
                    cur_avatar_status.base_magic[i]++;
                }
            }
            cur_avatar_status.next_level_experience += r->experience_threshold - prev->experience_threshold;
        }
        notify_enqueue(0);
        if (cur_avatar_status.hp_max >= 1000) {
            cur_avatar_status.hp_max = 999;
        }
        if (cur_avatar_status.mp_max >= 1000) {
            cur_avatar_status.mp_max = 999;
        }
        if (cur_avatar_status.base_physical_power >= 1000) {
            cur_avatar_status.base_physical_power = 999;
        }
        for (i = 4; i != -1; i--) {
            player_learn_element_magic(i);
            if (cur_avatar_status.base_magic[i] >= 1000) {
                cur_avatar_status.base_magic[i] = 999;
            }
        }
        player_recalculate_combat_stats();
    }
}
