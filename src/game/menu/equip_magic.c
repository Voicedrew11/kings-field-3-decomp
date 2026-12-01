/*
 * The equipment and magic pages: choosing a magic action, the equipment category and list
 * controllers, the equipped-item labels, the magic shortcut choice and the item/magic page
 * controller.
 * Part of GAME.EXE object game.menu_root (src/units/game/menu_root.c).
 */
#include <kf/lib/address.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <psyq/sdk.h>
#include <psyq/audio.h>
#include <psyq/libc.h>
#include <psyq/kernel.h>
#include <game/sound/sound.h>
#include <game/core/data.h>
#include <game/cd/cd.h>
#include <game/core/memory.h>
#include <game/gfx/render.h>
#include <game/save/card.h>
#include <game/player/player.h>
#include <game/menu/menu.h>
#include <game/core/misc.h>
#include <game/core/funcs.h>

ADDRESS(0x8001c48c, 0x234)
s32 menu_choose_magic_action(void)
{
    u32 pad = 0;
    MenuList list;
    MenuGlyphRow entries[20];
    u32 values[20];
    u8 ids[24];
    s32 confirmed;
    s32 result;
    s32 i;
    s32 n;

    result = MENU_NONE;
    confirmed = 0;
    n = menu_collect_available_magic_rows(effect_status.magic_records, entries, values, ids, 0x17, 0x1e);
    menu_list_init(&list, 0, 1);
    list.rows = 4;
    list.count = n;
    list.entries = entries;
    list.values = values;
    list.y = 0x83;
    menu_list_set_cursor(&list, menu_magic_list_cursor);
    menu_cd_install_data_ready_handler();
    for (;;) {
        if (confirmed != 0 || result != MENU_NONE) {
            input_wait_release();
        }
        if (confirmed == 1) {
            result = menu_preview_choice(&list, 0, 2, 0xff);
            if (result == -1) {
                result = MENU_NONE;
            } else {
                result = ids[list.cursor];
            }
        }
        if (result != MENU_NONE) {
            break;
        }
        if (confirmed != 1 && !(pad & PADselect) && !(pad & PADstart) && (pad & PADRup)) {
            menu_show_item_guide(&list, 1, ids[list.cursor]);
        }
        pad = menu_update_list_input(&list, 0, &confirmed, &result, 0);
        menu_magic_list_cursor = list.cursor;
        if (confirmed == 1) {
            menu_play_sound_cue(0xd);
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_render_list(&list, 2);
            menu_present_frame();
        }
    }
    menu_cd_restore_data_ready_handler();
    if (result != -1) {
        result |= 0x1000;
    }
    return result;
}

ADDRESS(0x8001c6c0, 0xe8)
s32 menu_collect_available_magic_rows(MagicRecord *spells, MenuGlyphRow *entries, u32 *values, u8 *ids,
                                      s32 first, s32 last)
{
    MenuGlyphRow *src = &menu_magic_names[first];
    MagicRecord *spell = &spells[first];
    s32 n = 0;
    s32 i;

    last++;
    for (i = first; i < last; spell++, i++, src++) {
        if (spell->menu_available == 1) {
            *entries++ = *src;
            *values++ = spell->mp_cost;
            n++;
            *ids++ = i;
        }
    }
    return n;
}

ADDRESS(0x8001c7a8, 0x218)
void menu_equipment_list_controller(void)
{
    MenuList list;
    MenuGlyphRow labels[10];
    MenuGlyphRow names[10];
    s32 confirmed;
    s32 result;
    s32 i;

    confirmed = 0;
    result = MENU_NONE;
    memcpy((void *)labels, (const void *)menu_label_rows, sizeof(labels));
    menu_build_equipped_label_rows(names);
    menu_list_init(&list, 0, 2);
    list.count = 10;
    list.rows = 10;
    list.entries = labels;
    list.y = 0x23;
    list.second_entries = names;
    list.title_x = 0;
    list.glyphs_per_entry = 0x18;
    for (;;) {
        if (confirmed != 0 || result != MENU_NONE) {
            input_wait_release();
        }
        if (confirmed == 1) {
            if (list.cursor == 1) {
                menu_choose_primary_magic_shortcut();
            } else if (list.cursor == 9) {
                menu_item_magic_controller();
            } else {
                menu_equipment_category_controller(list.cursor);
            }
            menu_build_equipped_label_rows(names);
        }
        if (result != MENU_NONE) {
            break;
        }
        menu_update_list_input(&list, 0, &confirmed, &result, 0);
        if (confirmed == 1) {
            menu_play_sound_cue(0xd);
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_render_list(&list, 3);
            menu_present_frame();
        }
    }
}

ADDRESS(0x8001c9c0, 0x1f8)
void menu_build_equipped_label_rows(MenuGlyphRow *out)
{
    u8 slots[10];
    s32 i;
    u8 *slot;

    slots[0] = cur_avatar_status.equipped_weapon_id;
    slots[1] = cur_avatar_status.primary_magic_shortcut_id;
    slots[2] = cur_avatar_status.equipped_shield_id;
    slots[3] = cur_avatar_status.equipped_head_id;
    slots[4] = cur_avatar_status.equipped_body_id;
    slots[5] = cur_avatar_status.equipped_arm_id;
    slots[6] = cur_avatar_status.equipped_leg_id;
    slots[7] = cur_avatar_status.equipped_accessory_id;
    slots[8] = cur_avatar_status.equipped_extra_id;
    if (cur_avatar_status.secondary_magic_shortcut_id == 0xff) {
        slots[9] = cur_avatar_status.secondary_item_shortcut_id;
    } else {
        slots[9] = cur_avatar_status.secondary_magic_shortcut_id;
    }
    slot = slots;
    for (i = 0; i < 10; i++) {
        if (*slot != 0xff) {
            if (i == 1 || (i == 9 && cur_avatar_status.secondary_magic_shortcut_id != 0xff)) {
                *out = menu_magic_names[*slot];
            } else {
                *out = menu_item_names[*slot];
            }
        } else {
            out->text[0] = 0xff;
        }
        out++;
        slot++;
    }
}

ADDRESS(0x8001cbb8, 0x50c)
void menu_equipment_category_controller(s32 slot)
{
    u32 pad = 0;
    u8 equipped = 0;
    MenuList list;
    MenuGlyphRow entries[40];
    u8 counts[40];
    u8 ids[40];
    s32 confirmed;
    s32 result;
    u8 other;
    u8 cursor = 0;
    s32 first;
    s32 last;
    s32 n;
    s32 i;
    u8 item;

    result = MENU_NONE;
    confirmed = 0;
    switch (slot) {
    case 0:
        first = 0;
        equipped = cur_avatar_status.equipped_weapon_id;
        last = 0x21;
        break;
    case 2:
        first = 0x33;
        equipped = cur_avatar_status.equipped_shield_id;
        last = 0x3e;
        break;
    case 3:
        first = 0x22;
        equipped = cur_avatar_status.equipped_head_id;
        last = 0x29;
        break;
    case 4:
        first = 0x2a;
        equipped = cur_avatar_status.equipped_body_id;
        last = 0x32;
        break;
    case 5:
        first = 0x3f;
        equipped = cur_avatar_status.equipped_arm_id;
        last = 0x47;
        break;
    case 6:
        first = 0x48;
        equipped = cur_avatar_status.equipped_leg_id;
        last = 0x50;
        break;
    case 7:
    case 8:
        if (slot == 7) {
            equipped = cur_avatar_status.equipped_accessory_id;
        } else {
            equipped = cur_avatar_status.equipped_extra_id;
        }
        if (slot == 7) {
            other = cur_avatar_status.equipped_extra_id;
        } else {
            other = cur_avatar_status.equipped_accessory_id;
        }
        first = 0x51;
        if (other != 0xff) {
            event_item_counters_table[0][other]--;
        }
        last = 0x5e;
        break;
    }
    n = menu_collect_masked_item_rows(event_item_counters_table[0], entries, counts, ids, first, last);
    memcpy((void *)&entries[n], (const void *)&menu_label_rows[11], 10);
    counts[n] = 0xff;
    ids[n] = 0xff;
    n++;
    menu_list_init(&list, 0, 2);
    list.count = n;
    list.entries = entries;
    list.counts = counts;
    for (i = 0; i < n - 1; i++) {
        if (ids[i] == equipped) {
            cursor = i;
            i = 40;
        }
    }
    menu_list_set_cursor(&list, cursor);
    menu_cd_install_data_ready_handler();
    if (list.count >= 2) {
        menu_request_item_model(ids[list.cursor]);
    }
    for (;;) {
        if (confirmed != 0 || result != MENU_NONE) {
            input_wait_release();
        }
        if (confirmed == 1) {
            result = menu_preview_choice(&list, 5, 5, item);
            if (result == -1) {
                result = MENU_NONE;
            } else {
                result = item;
            }
        }
        if (result != MENU_NONE) {
            break;
        }
        if (confirmed != 1 && item != 0xff && !(pad & PADselect) && !(pad & PADstart)
            && (pad & PADRup)) {
            menu_show_item_guide(&list, 0, item);
        }
        pad = menu_update_list_input(&list, ids, &confirmed, &result, 0);
        item = ids[list.cursor];
        if (confirmed == 1) {
            menu_play_sound_cue(0xd);
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            if (list.count != 0) {
                menu_update_item_preview(item);
            }
            menu_render_list(&list, 5);
            menu_present_frame();
        }
    }
    menu_cd_restore_data_ready_handler();
    if (result != -1) {
        switch (slot) {
        case 0:
            player_equip_weapon(result);
            break;
        case 2:
            player_set_equipment_slot(result, 4);
            break;
        case 3:
            player_set_equipment_slot(result, 0);
            break;
        case 4:
            player_set_equipment_slot(result, 1);
            break;
        case 5:
            player_set_equipment_slot(result, 2);
            break;
        case 6:
            player_set_equipment_slot(result, 3);
            break;
        case 7:
            player_set_equipment_slot(result, 5);
            break;
        case 8:
            player_set_equipment_slot(result, 6);
            break;
        }
    }
    if ((slot == 7 || slot == 8) && other != 0xff) {
        event_item_counters_table[0][other]++;
    }
}

ADDRESS(0x8001d0c4, 0x2dc)
void menu_choose_primary_magic_shortcut(void)
{
    u32 pad = 0;
    MenuList list;
    MenuGlyphRow entries[32];
    u32 values[32];
    u8 ids[32];
    s32 confirmed;
    s32 result;
    s32 n;
    s32 i;

    result = MENU_NONE;
    confirmed = 0;
    n = menu_collect_available_magic_rows(effect_status.magic_records, entries, values, ids, 0, 0x16);
    memcpy((void *)&entries[n], (const void *)&menu_label_rows[11], 12);
    values[n] = -1;
    ids[n] = 0xff;
    n++;
    menu_list_init(&list, 0, 2);
    list.rows = 4;
    list.count = n;
    list.entries = entries;
    list.values = values;
    list.y = 0x83;
    for (i = 0; i < n - 1; i++) {
        if (ids[i] == cur_avatar_status.primary_magic_shortcut_id) {
            menu_list_set_cursor(&list, i);
            i = 32;
        }
    }
    menu_cd_install_data_ready_handler();
    for (;;) {
        if (confirmed != 0 || result != MENU_NONE) {
            input_wait_release();
        }
        if (confirmed == 1) {
            result = menu_preview_choice(&list, 5, 4, 0xff);
            if (result == -1) {
                result = MENU_NONE;
            } else {
                result = ids[list.cursor];
            }
        }
        if (result != MENU_NONE) {
            break;
        }
        if (confirmed != 1 && ids[list.cursor] != 0xff && !(pad & PADselect) && !(pad & PADstart)
            && (pad & PADRup)) {
            menu_show_item_guide(&list, 1, ids[list.cursor]);
        }
        pad = menu_update_list_input(&list, 0, &confirmed, &result, 0);
        if (confirmed == 1) {
            menu_play_sound_cue(0xd);
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_render_list(&list, 4);
            menu_present_frame();
        }
    }
    menu_cd_restore_data_ready_handler();
    if (result != -1) {
        player_set_primary_magic_shortcut_id(result);
    }
}

ADDRESS(0x8001d3a0, 0x3e4)
void menu_item_magic_controller(void)
{
    u32 pad = 0;
    s32 i = 0;
    MenuList list;
    MenuGlyphRow entries[88];
    u8 counts[88];
    u32 values[88];
    u8 ids[88];
    u8 spells[88];
    s32 confirmed;
    s32 result;
    u8 saved;
    u8 item;
    s32 n;

    confirmed = 0;
    result = MENU_NONE;
    for (; i < 88; i++) {
        counts[i] = 0xff;
        values[i] = -1;
        ids[i] = 0xff;
        spells[i] = 0xff;
    }
    saved = event_item_counters_table[0][0x85];
    event_item_counters_table[0][0x85] = 0;
    n = menu_collect_masked_item_rows(event_item_counters_table[0], entries, counts, ids, 0x65, 0x92);
    event_item_counters_table[0][0x85] = saved;
    n += menu_collect_available_magic_rows(effect_status.magic_records, &entries[n], &values[n], &spells[n],
                                           0, 0x1e);
    memcpy((void *)&entries[n], (const void *)&menu_label_rows[11], 12);
    n++;
    menu_list_init(&list, 0, 2);
    list.count = n;
    list.entries = entries;
    list.counts = counts;
    list.values = values;
    if (cur_avatar_status.secondary_magic_shortcut_id != 0xff
        || cur_avatar_status.secondary_item_shortcut_id != 0xff) {
        for (i = 0; i < 88; i++) {
            if (cur_avatar_status.secondary_magic_shortcut_id == 0xff) {
                if (ids[i] == cur_avatar_status.secondary_item_shortcut_id) {
                    menu_list_set_cursor(&list, i);
                    i = 88;
                }
            } else if (spells[i] == cur_avatar_status.secondary_magic_shortcut_id) {
                menu_list_set_cursor(&list, i);
                i = 88;
            }
        }
    }
    menu_cd_install_data_ready_handler();
    if (list.count >= 2) {
        menu_request_item_model(ids[list.cursor]);
    }
    for (;;) {
        if (confirmed != 0 || result != MENU_NONE) {
            input_wait_release();
        }
        if (confirmed == 1) {
            result = menu_preview_choice(&list, 5, 0x10, item);
            if (result == -1) {
                result = MENU_NONE;
            } else {
                result = list.cursor;
            }
        }
        if (result != MENU_NONE) {
            break;
        }
        if (confirmed != 1 && !(pad & PADselect) && !(pad & PADstart) && (pad & PADRup)) {
            if (item != 0xff) {
                menu_show_item_guide(&list, 0, item);
            } else if (spells[list.cursor] != 0xff) {
                menu_show_item_guide(&list, 1, spells[list.cursor]);
            }
        }
        pad = menu_update_list_input(&list, ids, &confirmed, &result, 0);
        item = ids[list.cursor];
        if (confirmed == 1) {
            menu_play_sound_cue(0xd);
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            if (list.count != 0) {
                menu_update_item_preview(item);
            }
            menu_render_list(&list, 0x10);
            menu_present_frame();
        }
    }
    menu_cd_restore_data_ready_handler();
    if (result != -1) {
        player_set_secondary_magic_shortcut_id(spells[result]);
        player_set_secondary_item_shortcut_id(ids[result]);
    }
}
