/*
 * GAME.EXE: the magic and item shortcuts (with their sound banks) and equipping
 * the armour slots and the weapon.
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

ADDRESS(0x8002b928, 0x110)
void player_set_primary_magic_shortcut_id(u8 id)
{
    SoundBank *bank = NULL;
    MagicRecord *r;
    s16 n;
    u16 se;
    SoundEffect *effect;

    sound_status.bank_select = 0;
    cur_avatar_status.primary_magic_shortcut_id = id;
    if (cur_avatar_status.primary_magic_shortcut_id != 0xff) {
        r = &effect_status.magic_records[cur_avatar_status.primary_magic_shortcut_id];
        if (r->sound_id != 0xff) {
            se = r->sound_id + 144;
            effect = &sound_status.effects[se];
            if ((n = effect->bank) != -1) {
                bank = &sound_status.banks[n];
            }
        }
    }
    if (id != 0xff) {
        r = &effect_status.magic_records[id];
        if (r->sound_id != 0xff) {
            se = r->sound_id + 144;
            if (bank != NULL && bank->slot == NULL) {
                n = sound_status.effects[se].bank;
                audio_queue_vab_stream(2, n + 94, n);
            }
        }
    }
}

ADDRESS(0x8002ba38, 0x124)
void player_set_secondary_magic_shortcut_id(u8 id)
{
    SoundBank *bank = NULL;
    MagicRecord *r;
    s16 n;
    u16 se;
    SoundEffect *effect;

    sound_status.bank_select = 1;
    cur_avatar_status.secondary_magic_shortcut_id = id;
    if (cur_avatar_status.secondary_magic_shortcut_id != 0xff) {
        r = &effect_status.magic_records[cur_avatar_status.secondary_magic_shortcut_id];
        if (r->sound_id != 0xff) {
            se = r->sound_id + 144;
            effect = &sound_status.effects[se];
            if ((n = effect->bank) != -1) {
                bank = &sound_status.banks[n];
            }
        }
    }
    if (id != 0xff) {
        r = &effect_status.magic_records[id];
        if (r->sound_id != 0xff) {
            se = r->sound_id + 144;
            if (bank != NULL && bank->slot == NULL) {
                n = sound_status.effects[se].bank;
                audio_queue_vab_stream(2, n + 94, n);
            }
        }
        cur_avatar_status.secondary_item_shortcut_id = 0xff;
    }
}

ADDRESS(0x8002bb5c, 0x28)
void player_set_secondary_item_shortcut_id(u8 id)
{
    cur_avatar_status.secondary_item_shortcut_id = id;
    if (id != 0xff) {
        cur_avatar_status.secondary_magic_shortcut_id = 0xff;
    }
}

ADDRESS(0x8002bb84, 0x23c)
void player_set_equipment_slot(u8 id, u8 slot)
{
    switch (slot) {
    case 0:
        cur_avatar_status.equipped_head_id = id;
        break;
    case 1:
        cur_avatar_status.equipped_body_id = id;
        break;
    case 2:
        cur_avatar_status.equipped_arm_id = id;
        break;
    case 3:
        cur_avatar_status.equipped_leg_id = id;
        break;
    case 4:
        cur_avatar_status.equipped_shield_id = id;
        break;
    case 5:
        cur_avatar_status.equipped_accessory_id = id;
        break;
    case 6:
        cur_avatar_status.equipped_extra_id = id;
        break;
    }
    if (cur_avatar_status.equipped_head_id != 0xff) {
        cur_avatar_status.equipped_head_record =
            &item_gear_recs[cur_avatar_status.equipped_head_id - EQUIPMENT_RECORD_FIRST_ID];
    } else {
        cur_avatar_status.equipped_head_record = NULL;
    }
    if (cur_avatar_status.equipped_body_id != 0xff) {
        cur_avatar_status.equipped_body_record =
            &item_gear_recs[cur_avatar_status.equipped_body_id - EQUIPMENT_RECORD_FIRST_ID];
    } else {
        cur_avatar_status.equipped_body_record = NULL;
    }
    if (cur_avatar_status.equipped_arm_id != 0xff) {
        cur_avatar_status.equipped_arm_record =
            &item_gear_recs[cur_avatar_status.equipped_arm_id - EQUIPMENT_RECORD_FIRST_ID];
    } else {
        cur_avatar_status.equipped_arm_record = NULL;
    }
    if (cur_avatar_status.equipped_leg_id != 0xff) {
        cur_avatar_status.equipped_leg_record =
            &item_gear_recs[cur_avatar_status.equipped_leg_id - EQUIPMENT_RECORD_FIRST_ID];
    } else {
        cur_avatar_status.equipped_leg_record = NULL;
    }
    if (cur_avatar_status.equipped_shield_id != 0xff) {
        cur_avatar_status.equipped_shield_record =
            &item_gear_recs[cur_avatar_status.equipped_shield_id - EQUIPMENT_RECORD_FIRST_ID];
    } else {
        cur_avatar_status.equipped_shield_record = NULL;
    }
    if (cur_avatar_status.equipped_accessory_id != 0xff) {
        cur_avatar_status.equipped_accessory_record =
            &item_gear_recs[cur_avatar_status.equipped_accessory_id - EQUIPMENT_RECORD_FIRST_ID];
    } else {
        cur_avatar_status.equipped_accessory_record = NULL;
    }
    if (cur_avatar_status.equipped_extra_id != 0xff) {
        cur_avatar_status.equipped_extra_record =
            &item_gear_recs[cur_avatar_status.equipped_extra_id - EQUIPMENT_RECORD_FIRST_ID];
    } else {
        cur_avatar_status.equipped_extra_record = NULL;
    }
    player_recalculate_combat_stats();
}

ADDRESS(0x8002bdc0, 0x280)
void player_equip_weapon(u8 id)
{
    u8 weapon = id;
    u8 effect[34] = {
        0xff, 0xff, 0x03, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x04, 0xff, 0xff,
        0x07, 0x02, 0x05, 0x01, 0x06, 0x06, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
        0xff, 0xff, 0xff, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0xff,
    };
    u16 entry;

    cur_avatar_status.weapon_charge_delay = 10;
    cur_avatar_status.attack_charge_current = 0;
    cur_avatar_status.attack_charge_committed = 0;
    cur_avatar_status.equipped_weapon_id = id;
    if (id != 0xff) {
        cur_avatar_status.equipped_weapon_record = &weapon_table[weapon];
        entry = weapon + 98;
        cd_archive_read(4, entry, cur_avatar_status.weapon_asset_buffer);
        asset_registry_set(0x20, cur_avatar_status.weapon_asset_buffer);
        if (effect[cur_avatar_status.equipped_weapon_id] != 0xff) {
            audio_queue_vab_stream(2, sound_status.effects[effect[cur_avatar_status.equipped_weapon_id]
                                   + 96].bank + 47,
                                   2);
        }
    }
    cur_avatar_status.weapon_attack_phase = -1;
    cur_avatar_status.weapon_animation_cache = 0;
    cur_avatar_status.weapon_magic_shots_remaining = 0;
    cur_avatar_status.weapon_guard_active = 0;
    if (cur_evt_state.unk2b != 0) {
        effect_status.magic_records[56].menu_available = 1;
        effect_status.magic_records[58].menu_available = 1;
        effect_status.magic_records[60].menu_available = 1;
        effect_status.magic_records[62].menu_available = 1;
        effect_status.magic_records[64].menu_available = 1;
        effect_status.magic_records[76].menu_available = 1;
    }
    if (cur_evt_state.unk31 != 0) {
        effect_status.magic_records[54].menu_available = 1;
        effect_status.magic_records[55].menu_available = 1;
        effect_status.magic_records[66].menu_available = 1;
        effect_status.magic_records[67].menu_available = 1;
        effect_status.magic_records[68].menu_available = 1;
        effect_status.magic_records[69].menu_available = 1;
        effect_status.magic_records[70].menu_available = 1;
        effect_status.magic_records[71].menu_available = 1;
        effect_status.magic_records[72].menu_available = 1;
        effect_status.magic_records[73].menu_available = 1;
        effect_status.magic_records[74].menu_available = 1;
        effect_status.magic_records[75].menu_available = 1;
    }
    player_recalculate_combat_stats();
}
