/*
 * The shop pages: buying and selling, the item counts and prices, the item-choice and blacksmith
 * services, and the inn's stay prompt (menu_prompt_stay).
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

ADDRESS(0x80021114, 0x184)
void menu_item_buy_sell_controller(s32 shop)
{
    s32 selected = 0;
    s32 chosen;
    s32 confirmed;
    s32 result;
    s32 i;

    result = MENU_NONE;
    confirmed = 0;
    chosen = -1;
    menu_enter_display_state();
    for (i = 0; i < 2; i++) {
        menu_frame_begin();
        menu_draw_window(6, 2, selected, 0);
        menu_present_frame();
    }
    menu_play_sound_cue(0xc);
    input_wait_release();
    menu_cd_install_data_ready_handler();
    for (;;) {
        if (chosen != -1 || result != MENU_NONE) {
            input_wait_release();
        }
        switch (chosen) {
        case 0:
            menu_item_buy_controller(shop);
            break;
        case 1:
            menu_item_sell_controller(shop);
            break;
        }
        if (result != MENU_NONE) {
            break;
        }
        selected = menu_poll_choice_input(selected, 1, &chosen, &confirmed, &result);
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_draw_window(6, 2, selected, 0);
            menu_present_frame();
        }
    }
    menu_cd_restore_data_ready_handler();
    menu_exit_display_state(0);
}

ADDRESS(0x80021298, 0x40c)
void menu_item_buy_controller(s32 shop)
{
    u32 pad = 0;
    MenuList list;
    MenuGlyphRow entries[152];
    u8 counts[152];
    u32 prices[152];
    u8 ids[152];
    s32 confirmed = 0;
    s32 result = MENU_NONE;
    s32 mode;
    u8 cursors[5] = {0, 0xb, 7, 2, 0};
    s32 kind;
    u8 *bag = event_item_counters_table[0];
    s32 n;
    s32 i;
    u8 item;

    kind = 0xa;
    if (shop == 0) {
        kind = 0xd;
    }
    mode = shop != 0;
    n = menu_collect_masked_item_rows(menu_shop_stock_pages[shop], entries, counts, ids, 0, 0x95);
    menu_fill_item_counts_and_prices(bag, counts, prices, ids, 0, n, shop);
    menu_list_init(&list, 6, 0);
    list.count = n;
    list.entries = entries;
    list.counts = counts;
    list.values = prices;
    menu_list_set_cursor(&list, cursors[shop]);
    menu_request_item_model(ids[list.cursor]);
    for (;;) {
        if (confirmed != 0 || result != MENU_NONE) {
            input_wait_release();
        }
        if (confirmed == 1) {
            result = menu_preview_choice(&list, 3, kind, item);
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
            menu_show_item_guide(&list, 2, item);
        }
        pad = menu_update_list_input(&list, ids, &confirmed, &result, mode);
        item = ids[list.cursor];
        if (confirmed == 1) {
            if (shop == 0) {
                if ((u32)cur_avatar_status.gold < list.values[list.cursor] || bag[item] + 1 >= 100) {
                    goto refuse;
                }
            } else if ((u32)cur_avatar_status.gold < list.values[list.cursor] * menu_item_quantity
                       || bag[item] + menu_item_quantity >= 100) {
            refuse:
                menu_play_sound_cue(0xe);
                confirmed = 0;
                goto draw;
            }
            menu_play_sound_cue(0xd);
        }
    draw:
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            if (list.count != 0) {
                menu_update_item_preview(item);
            }
            menu_render_list(&list, kind);
            menu_present_frame();
        }
    }
    if (result != -1) {
        if (shop == 0) {
            menu_item_quantity = 1;
        }
        cur_avatar_status.gold -= list.values[list.cursor] * menu_item_quantity;
        bag[result] += menu_item_quantity;
        if (shop == 0 && result != 0x6b) {
            menu_shop_stock_pages[0][result] -= 1;
        }
    }
}

ADDRESS(0x800216a4, 0x80)
void menu_fill_item_counts_and_prices(u8 *bag, u8 *counts, u32 *prices, u8 *ids, s32 first, s32 end, s32 shop)
{
    for (; first < end; first++) {
        *counts++ = bag[*ids];
        *prices++ = menu_shop_buy_prices[shop][*ids];
        ids++;
    }
}

ADDRESS(0x80021724, 0x328)
void menu_item_sell_controller(s32 shop)
{
    static u8 cursor = 0;
    MenuList list;
    MenuGlyphRow entries[152];
    u8 counts[152];
    u32 prices[152];
    u8 ids[152];
    s32 confirmed;
    s32 result;
    s32 n;
    s32 i;
    u32 pad;
    u8 item;

    result = MENU_NONE;
    confirmed = 0;
    n = menu_collect_available_item_rows(event_item_counters_table[0], entries, counts, ids, 0, 0x95);
    menu_fill_item_prices(prices, ids, 0, n, shop);
    menu_list_init(&list, 6, 1);
    list.count = n;
    list.entries = entries;
    list.counts = counts;
    list.values = prices;
    menu_list_set_cursor(&list, cursor);
    pad = 0;
    if (list.count != 0) {
        menu_request_item_model(ids[list.cursor]);
    }
    for (;;) {
        if (confirmed != 0 || result != MENU_NONE) {
            input_wait_release();
        }
        if (confirmed == 1) {
            result = menu_preview_choice(&list, 4, 0xb, item);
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
        pad = menu_update_list_input(&list, ids, &confirmed, &result, 2);
        cursor = list.cursor;
        item = ids[list.cursor];
        if (confirmed == 1) {
            if (counts[list.cursor] < menu_item_quantity) {
                menu_play_sound_cue(0xe);
                confirmed = 0;
            } else {
                menu_play_sound_cue(0xd);
            }
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            if (list.count != 0) {
                menu_update_item_preview(item);
            }
            menu_render_list(&list, 0xb);
            menu_present_frame();
        }
    }
    if (result != -1) {
        cur_avatar_status.gold += list.values[list.cursor] * menu_item_quantity;
        event_item_counters_table[0][result] -= menu_item_quantity;
        menu_shop_stock_pages[0][result] += menu_item_quantity;
        if (menu_shop_stock_pages[0][result] >= 100) {
            menu_shop_stock_pages[0][result] = 99;
        }
    }
}

ADDRESS(0x80021a4c, 0x60)
void menu_fill_item_prices(u32 *prices, u8 *ids, s32 first, s32 end, s32 shop)
{
    for (; first < end; first++) {
        *prices++ = menu_shop_sell_prices[shop][*ids];
        ids++;
    }
}

ADDRESS(0x80021aac, 0x2e8)
s32 menu_intellectual_choose_item(void)
{
    MenuList list;
    MenuGlyphRow entries[60];
    u8 counts[64];
    u8 ids[64];
    s32 confirmed;
    s32 result;
    s32 n;
    s32 i;
    u8 item;

    confirmed = 0;
    result = MENU_NONE;
    menu_enter_display_state();
    n = menu_collect_guide_locked_item_rows(event_item_counters_table[0], entries, counts, ids, 0, 0x95);
    menu_list_init(&list, 8, 0);
    list.count = n;
    list.entries = entries;
    list.counts = counts;
    menu_cd_install_data_ready_handler();
    item = ids[list.cursor];
    if (list.count != 0) {
        menu_request_item_model(item);
    }
    for (i = 0; i < 2; i++) {
        menu_frame_begin();
        if (list.count != 0) {
            menu_update_item_preview(item);
        }
        menu_render_list(&list, 0xc);
        menu_present_frame();
    }
    menu_play_sound_cue(0xc);
    input_wait_release();
    for (;;) {
        if (confirmed != 0 || result != MENU_NONE) {
            input_wait_release();
        }
        if (confirmed == 1) {
            result = item;
        }
        if (result != MENU_NONE) {
            break;
        }
        menu_update_list_input(&list, ids, &confirmed, &result, 0);
        item = ids[list.cursor];
        if (confirmed == 1) {
            menu_play_sound_cue(0xd);
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            if (list.count != 0) {
                menu_update_item_preview(item);
            }
            menu_render_list(&list, 0xc);
            menu_present_frame();
        }
    }
    menu_cd_restore_data_ready_handler();
    if (result != -1) {
        item_guide_level[result] = 4;
    }
    switch (result) {
    case 2:
        result = 300;
        break;
    case 8:
        result = 301;
        break;
    case 10:
        result = 302;
        break;
    case 32:
        result = 303;
        break;
    case 33:
        result = 304;
        break;
    case 38:
        result = 305;
        break;
    case 39:
        result = 306;
        break;
    case 41:
        result = 307;
        break;
    case 56:
        result = 308;
        break;
    case 58:
        result = 309;
        break;
    case 82:
        result = 310;
        break;
    case 89:
        result = 311;
        break;
    case 90:
        result = 312;
        break;
    case 91:
        result = 313;
        break;
    case 92:
        result = 314;
        break;
    case 126:
        result = 315;
        break;
    case 134:
        result = 316;
        break;
    case 140:
        result = 317;
        break;
    case 143:
        result = 318;
        break;
    }
    menu_exit_display_state(0);
    return result;
}

ADDRESS(0x80021d94, 0x278)
s32 menu_blacksmith_make_item(void)
{
    MenuList list;
    MenuGlyphRow entries[20];
    u8 counts[24];
    u8 ids[24];
    s32 confirmed;
    s32 result;
    u8 saved;
    u8 item;
    s32 n;
    s32 i;

    confirmed = 0;
    result = MENU_NONE;
    menu_enter_display_state();
    saved = cur_avatar_status.item_preview_enabled;
    cur_avatar_status.item_preview_enabled = 0;
    n = menu_collect_masked_item_rows(menu_shop_stock_pages[5], entries, counts, ids, 0, 0x95);
    for (i = 0; i < 5; i++) {
        counts[i] = event_item_counters_table[0][ids[i]] + event_item_counters_table[1][ids[i]];
    }
    menu_list_init(&list, 8, 1);
    list.count = n;
    list.entries = entries;
    list.counts = counts;
    for (i = 0; i < 2; i++) {
        menu_frame_begin();
        menu_render_list(&list, 0xc);
        menu_present_frame();
    }
    menu_play_sound_cue(0xc);
    input_wait_release();
    for (;;) {
        if (confirmed != 0 || result != MENU_NONE) {
            input_wait_release();
        }
        if (confirmed == 1) {
            menu_play_sound_cue(0xd);
            result = menu_preview_choice(&list, 9, 0xc, 0xff);
            if (result == -1) {
                result = MENU_NONE;
            } else {
                result = item;
            }
        }
        if (result != MENU_NONE) {
            break;
        }
        menu_update_list_input(&list, 0, &confirmed, &result, 0);
        item = ids[list.cursor];
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_render_list(&list, 0xc);
            menu_present_frame();
        }
    }
    if (result != -1) {
        if (event_item_counters_table[0][0x7c] != 0) {
            event_item_counters_table[0][0x7c]--;
        } else if (event_item_counters_table[1][0x7c] != 0) {
            event_item_counters_table[1][0x7c]--;
        }
    }
    cur_avatar_status.item_preview_enabled = saved;
    menu_exit_display_state(0);
    return result;
}

ADDRESS(0x8002200c, 0x1dc)
s32 menu_prompt_stay(s32 mode)
{
    s32 selected = 0;
    s32 paid;
    s32 chosen;
    s32 confirmed;
    s32 result;
    s32 i;

    result = MENU_NONE;
    confirmed = 0;
    chosen = -1;
    paid = -1;
    menu_enter_display_state();
    mode &= 0xf;
    for (i = 0; i < 2; i++) {
        menu_frame_begin();
        menu_draw_window(7, 2, selected, 0);
        if (mode == 0) {
            menu_draw_gold();
        }
        menu_present_frame();
    }
    menu_play_sound_cue(0xc);
    input_wait_release();
    for (;;) {
        if (chosen != -1 || result != MENU_NONE) {
            input_wait_release();
        }
        if (chosen == 0) {
            if (mode == 0) {
                if ((u32)cur_avatar_status.gold >= 150) {
                    cur_avatar_status.gold -= 150;
                    paid = 0;
                    break;
                }
                menu_play_sound_cue(0xe);
                chosen = -1;
                result = MENU_NONE;
            } else {
                paid = 0;
                break;
            }
        }
        if (chosen == 1 || result != MENU_NONE) {
            break;
        }
        selected = menu_poll_choice_input(selected, 1, &chosen, &confirmed, &result);
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_draw_window(7, 2, selected, 0);
            if (mode == 0) {
                menu_draw_gold();
            }
            menu_present_frame();
        }
    }
    menu_exit_display_state(0);
    return paid;
}
