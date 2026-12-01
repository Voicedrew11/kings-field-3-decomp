/*
 * The items page: the item list and its row builders, using an item (menu_apply_item_effect,
 * followed by the three player status caps it calls: player_clear_and_cap_status_effects,
 * player_cap_darkness_phase, player_cap_curse_strength) and the item picture.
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

ADDRESS(0x8001aa84, 0x420)
s32 menu_item_selection_controller(void)
{
    MenuList list;
    MenuGlyphRow entries[60];
    u8 counts[64];
    u8 ids[64];
    s32 confirmed;
    s32 result;
    s32 i;
    u32 pad;
    u8 item;
    s32 picked;
    s32 n;

    result = MENU_NONE;
    confirmed = 0;
    n = menu_collect_masked_item_rows(event_item_counters_table[0], entries, counts, ids, 0x5f, 0x95);
    menu_list_init(&list, 0, 0);
    list.count = n;
    list.entries = entries;
    list.counts = counts;
    menu_list_set_cursor(&list, menu_item_list_cursor);
    menu_cd_install_data_ready_handler();
    pad = 0;
    if (list.count != 0) {
        menu_request_item_model(ids[list.cursor]);
    }
    for (;;) {
        if (confirmed != 0 || result != MENU_NONE) {
            input_wait_release();
        }
        if (confirmed == 1) {
            result = menu_preview_choice(&list, 0, 1, item);
            if (result == -1) {
                result = MENU_NONE;
            } else {
                result = item;
            }
        }
        if (result != MENU_NONE) {
            break;
        }
        if (confirmed != 1 && !(pad & PADselect) && !(pad & PADstart) && (pad & PADRup)) {
            menu_show_item_guide(&list, 0, item);
        }
        pad = menu_update_list_input(&list, ids, &confirmed, &result, 0);
        menu_item_list_cursor = list.cursor;
        item = ids[list.cursor];
        if (confirmed == 1) {
            menu_play_sound_cue(0xd);
            if (item == 95 || item == 96 || item == 97 || item == 98 || item == 99 || item == 100) {
                menu_wait_async_read();
                menu_release_item_model();
                if (item == 0x60) {
                    menu_show_area_map();
                } else {
                    menu_show_item_picture(item);
                }
                menu_play_sound_cue(0xe);
                menu_request_item_model(item);
                confirmed = 0;
            } else if (item == 0x85) {
                if (asset_status.current_area != 0x19 && asset_status.current_area != 0x1b
                    && (asset_status.current_area != 7
                        || !(cur_avatar_status.pos.vx / 2048 >= 62 && cur_avatar_status.pos.vx / 2048 <= 70
                             && cur_avatar_status.pos.vz / 2048 < 12))) {
                    menu_wait_async_read();
                    menu_release_item_model();
                    picked = menu_choose_warp_destination();
                    if (picked == -1) {
                        menu_request_item_model(item);
                        confirmed = 0;
                    } else {
                        result = picked + 150;
                        break;
                    }
                }
            }
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            if (list.count != 0) {
                menu_update_item_preview(item);
            }
            menu_render_list(&list, 1);
            menu_present_frame();
        }
    }
    menu_cd_restore_data_ready_handler();
    if (result >= 104 && result <= 120) {
        if (asset_status.current_area == 2
            && cur_avatar_status.pos.vx / 2048 >= 10 && cur_avatar_status.pos.vx / 2048 <= 13
            && cur_avatar_status.pos.vz / 2048 >= 38 && cur_avatar_status.pos.vz / 2048 <= 42) {
            if (!(result == 104 || result == 107 || result == 108 || result == 109)) {
                menu_apply_item_effect(result);
            }
        } else {
            menu_apply_item_effect(result);
        }
    }
    return result;
}

ADDRESS(0x8001aea4, 0xe4)
s32 menu_collect_masked_item_rows(u8 *bag, MenuGlyphRow *entries, u8 *counts, u8 *ids, s32 first, s32 last)
{
    s32 n = 0;
    MenuGlyphRow *src = &menu_item_names[first];
    u8 *count = &bag[first];
    s32 i;

    last++;
    for (i = first; i < last; count++, i++, src++) {
        if (*count != 0) {
            *entries++ = *src;
            *counts++ = *count;
            n++;
            *ids++ = i;
        }
    }
    return n;
}

ADDRESS(0x8001af88, 0x1c8)
s32 menu_collect_available_item_rows(u8 *bag, MenuGlyphRow *entries, u8 *counts, u8 *ids, s32 first, s32 last)
{
    s32 n = 0;
    MenuGlyphRow *src = &menu_item_names[first];
    u8 *count = &bag[first];
    s32 i;

    last++;
    for (i = first; i < last; count++, i++, src++) {
        if (*count != 0) {
            *counts = *count;
            if (i == cur_avatar_status.equipped_weapon_id || i == cur_avatar_status.equipped_head_id
                || i == cur_avatar_status.equipped_body_id
                || i == cur_avatar_status.equipped_shield_id || i == cur_avatar_status.equipped_arm_id
                || i == cur_avatar_status.equipped_leg_id || i == cur_avatar_status.equipped_accessory_id
                || i == cur_avatar_status.equipped_extra_id
                || i == cur_avatar_status.secondary_item_shortcut_id) {
                (*counts)--;
                if (i == cur_avatar_status.equipped_accessory_id
                    && i == cur_avatar_status.equipped_extra_id) {
                    (*counts)--;
                }
            }
            if (*counts != 0) {
                *entries = *src;
                *ids = i;
                entries++;
                counts++;
                ids++;
                n++;
            }
        }
    }
    return n;
}

ADDRESS(0x8001b150, 0x104)
s32 menu_collect_guide_locked_item_rows(u8 *bag, MenuGlyphRow *entries, u8 *counts, u8 *ids, s32 first,
                                        s32 last)
{
    s32 n = 0;
    MenuGlyphRow *src = &menu_item_names[first];
    u8 *count = &bag[first];
    s32 i;

    last++;
    for (i = first; i < last; count++, i++, src++) {
        if (*count != 0 && item_guide_level[i] == 5) {
            *entries++ = *src;
            *counts++ = *count;
            n++;
            *ids++ = i;
        }
    }
    return n;
}

ADDRESS(0x8001b254, 0x2a4)
void menu_apply_item_effect(s32 item)
{
    if (item == 110 || item == 113 || item == 114 || item == 115 || item == 116 || item == 117
        || item == 118) {
        return;
    }
    if (event_item_counters_table[0][item] == 0) {
        return;
    }
    if (item == 104) {
        cur_avatar_status.hp += 50;
    } else if (item == 105) {
        cur_avatar_status.hp += 15;
        cur_avatar_status.poison_timer = 0;
    } else if (item == 106) {
        cur_avatar_status.hp = cur_avatar_status.hp_max;
    } else if (item == 107) {
        cur_avatar_status.hp = cur_avatar_status.hp_max;
        cur_avatar_status.mp = cur_avatar_status.mp_max;
        player_clear_and_cap_status_effects();
    } else if (item == 108) {
        if (cur_avatar_status.paralysis_timer > 0) {
            cur_avatar_status.paralysis_timer = 0;
        }
        if (cur_avatar_status.slow_timer > 64) {
            cur_avatar_status.slow_timer = 64;
        }
        player_cap_curse_strength();
        player_cap_darkness_phase();
    } else if (item == 109) {
        cur_avatar_status.mp += 40;
    } else if (item == 111) {
    } else if (item == 112) {
    } else if (item == 119) {
        cur_avatar_status.hp += 100;
    } else if (item == 120) {
        cur_avatar_status.hp += 200;
        cur_avatar_status.mp += 100;
        player_clear_and_cap_status_effects();
    }
    if (cur_avatar_status.hp > cur_avatar_status.hp_max) {
        cur_avatar_status.hp = cur_avatar_status.hp_max;
    }
    if (cur_avatar_status.mp > cur_avatar_status.mp_max) {
        cur_avatar_status.mp = cur_avatar_status.mp_max;
    }
    event_item_counters_table[0][item]--;
    if (item == 119 || item == 120) {
        event_item_counters_table[0][118]++;
    }
    menu_play_sound_cue(9);
}

ADDRESS(0x8001b4f8, 0x6c)
void player_clear_and_cap_status_effects(void)
{
    if (cur_avatar_status.paralysis_timer > 0) {
        cur_avatar_status.paralysis_timer = 0;
    }
    if (cur_avatar_status.slow_timer > 64) {
        cur_avatar_status.slow_timer = 64;
    }
    cur_avatar_status.poison_timer = 0;
    player_cap_curse_strength();
    player_cap_darkness_phase();
}

ADDRESS(0x8001b564, 0x30)
void player_cap_darkness_phase(void)
{
    if (cur_avatar_status.darkness_phase > 64) {
        cur_avatar_status.darkness_phase = 64;
        cur_avatar_status.darkness_phase_limit = 0;
    }
}

ADDRESS(0x8001b594, 0x30)
void player_cap_curse_strength(void)
{
    if (cur_avatar_status.curse_strength > 64) {
        cur_avatar_status.curse_strength = 64;
        cur_avatar_status.curse_phase_limit = 0;
    }
}

ADDRESS(0x8001b5c4, 0x2c8)
void menu_show_item_picture(u8 item)
{
    s32 n;
    s32 i;
    s32 bytes;
    u8 area;
    s32 left;
    s32 x;
    s32 y;

    if (item == 0x5f) {
        n = 0x2f1;
    } else if (item == 0x63) {
        n = 0x2f2;
    } else {
        n = 0x2f3;
    }
    bytes = cd_archive_entry_extent(6, n, 0);
    menu_cd_sectors_left = (bytes + 2047) >> 11;
    menu_cd_read_cursor = menu_cd_read_buffer = (u8 *)memory_allocate(bytes);
    cd_archive_start_async_read(6, n);
    menu_cd_read_state = 1;
    do {
        VSync(2);
    } while (menu_cd_read_state == 1);
    i = 0;
    tim_upload_images(menu_cd_read_buffer);
    DrawSync(0);
    memory_free((void *)menu_cd_read_buffer);
    menu_cd_read_state = 0;
    input_wait_release();
    do {
        menu_frame_begin();
        menu_draw_item_picture(item);
        if (asset_status.current_area < 12 && item == 0x5f) {
            primitive_buffer_begin_poly_ft4();
            if (menu_cursor_animation_frame < 48) {
                n = menu_cursor_animation_frame;
            } else {
                n = 0x60 - menu_cursor_animation_frame;
            }
            setRGB0(current_poly_ft4, n - 128, n - 128, n - 128);
            current_poly_ft4->tpage = 0x1e;
            current_poly_ft4->clut = 0x7e45;
            n = ((cur_avatar_status.camera_rotation.vy & 0xfff) + 256) >> 9;
            if (n == 8) {
                n = 0;
            }
            area = asset_status.current_area;
            left = (area & 3) * 56;
            x = cur_avatar_status.pos.vx / 2560 + 40;
            y = 0xbc - cur_avatar_status.pos.vz / 2560;
            primitive_set_poly_ft4_rect(left + x, y - (area >> 2) * 56,
                                        15, 15, n * 16 + 128, 0x90, 15, 15);
            primitive_buffer_commit_poly_ft4(0x1c);
        }
        menu_draw_button_icon(0x80, 0xd6, menu_cancel_button_icon);
        menu_draw_ascii_string(0x8a, 0xd6, "return", 0, 0);
        menu_present_frame();
        i++;
    } while (i < 2 || !input_read_mark_active());
    input_wait_press();
    input_wait_release();
}

ADDRESS(0x8001b88c, 0x230)
void menu_draw_item_picture(s32 item)
{
    s32 shade = 0;

    primitive_buffer_begin_poly_ft4();
    if (cur_avatar_status.brightness > 128) {
        shade = (cur_avatar_status.brightness - 128) / 4;
    }
    setRGB0(current_poly_ft4, shade + 64, shade + 64, shade + 64);
    SetSemiTrans((void *)current_poly_ft4, cur_avatar_status.panel_translucent);
    current_poly_ft4->tpage = GetTPage(0, 0, 0x3c0, 0x100);
    current_poly_ft4->clut = 0x7806;
    if (item == 0x5f) {
        primitive_set_poly_ft4_rect(0x2b, 0x17, 0xea, 0xb2, 0, 0, 0xea, 0xb2);
    } else if (item == 0x63) {
        primitive_set_poly_ft4_rect(0x50, 0x16, 0xa0, 0xb4, 0, 0, 0xa0, 0xb4);
    } else {
        primitive_set_poly_ft4_rect(0x46, 0x16, 0xb4, 0xb4, 0, 0, 0xb4, 0xb4);
    }
    primitive_buffer_commit_poly_ft4(0x1e);
    primitive_buffer_begin_poly_ft4();
    SetSemiTrans((void *)current_poly_ft4, 1);
    setRGB0(current_poly_ft4, shade + 64, shade + 64, shade + 64);
    current_poly_ft4->tpage = GetTPage(0, 1, 0x3c0, 0x100);
    current_poly_ft4->clut = 0x7806;
    if (item == 0x5f) {
        primitive_set_poly_ft4_rect(0x2b, 0x17, 0xea, 0xb2, 0, 0, 0xea, 0xb2);
    } else if (item == 0x63) {
        primitive_set_poly_ft4_rect(0x50, 0x16, 0xa0, 0xb4, 0, 0, 0xa0, 0xb4);
    } else {
        primitive_set_poly_ft4_rect(0x46, 0x16, 0xb4, 0xb4, 0, 0, 0xb4, 0xb4);
    }
    primitive_buffer_commit_poly_ft4(0x1d);
}
