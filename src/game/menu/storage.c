/*
 * The storage page: putting items into storage and taking them out.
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

ADDRESS(0x8001dd94, 0x150)
void menu_storage_controller(void)
{
    s32 selected = 0;
    s32 chosen;
    s32 confirmed;
    s32 result;
    s32 i;

    result = MENU_NONE;
    confirmed = 0;
    chosen = -1;
    menu_cd_install_data_ready_handler();
    for (;;) {
        if (chosen != -1 || result != MENU_NONE) {
            input_wait_release();
        }
        switch (chosen) {
        case 0:
            menu_storage_store_controller();
            break;
        case 1:
            menu_storage_take_out_controller();
            break;
        }
        if (chosen != -1 && result == MENU_CANCEL) {
            result = MENU_NONE;
        }
        if (result != MENU_NONE) {
            break;
        }
        selected = menu_poll_choice_input(selected, 1, &chosen, &confirmed, &result);
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_draw_window(2, 2, selected, 0);
            menu_present_frame();
        }
    }
    menu_cd_restore_data_ready_handler();
}

ADDRESS(0x8001dee4, 0x2d0)
void menu_storage_store_controller(void)
{
    MenuList list;
    MenuGlyphRow entries[152];
    u8 counts[152];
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
    menu_list_init(&list, 2, 0);
    list.count = n;
    list.entries = entries;
    list.counts = counts;
    menu_list_set_cursor(&list, menu_store_list_cursor);
    pad = 0;
    if (list.count != 0) {
        menu_request_item_model(ids[list.cursor]);
    }
    for (;;) {
        if (confirmed != 0 || result != MENU_NONE) {
            input_wait_release();
        }
        if (confirmed == 1) {
            result = menu_preview_choice(&list, 1, 7, ids[list.cursor]);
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
        menu_store_list_cursor = list.cursor;
        item = ids[list.cursor];
        if (confirmed == 1) {
            if (counts[list.cursor] < menu_item_quantity || event_item_counters_table[1][item]
                + menu_item_quantity >= 100) {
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
            menu_render_list(&list, 7);
            menu_present_frame();
        }
    }
    if (result != -1) {
        event_item_counters_table[0][result] -= menu_item_quantity;
        event_item_counters_table[1][result] += menu_item_quantity;
    }
}

ADDRESS(0x8001e1b4, 0x2d0)
void menu_storage_take_out_controller(void)
{
    MenuList list;
    MenuGlyphRow entries[76];
    u8 counts[152];
    u8 ids[152];
    s32 confirmed;
    s32 result;
    s32 n;
    s32 i;
    u32 pad;
    u8 item;

    result = MENU_NONE;
    confirmed = 0;
    n = menu_collect_masked_item_rows(event_item_counters_table[1], entries, counts, ids, 0, 0x95);
    menu_list_init(&list, 2, 1);
    list.count = n;
    list.entries = entries;
    list.counts = counts;
    menu_list_set_cursor(&list, menu_take_out_list_cursor);
    pad = 0;
    if (list.count != 0) {
        menu_request_item_model(ids[list.cursor]);
    }
    for (;;) {
        if (confirmed != 0 || result != MENU_NONE) {
            input_wait_release();
        }
        if (confirmed == 1) {
            result = menu_preview_choice(&list, 10, 7, ids[list.cursor]);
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
        menu_take_out_list_cursor = list.cursor;
        item = ids[list.cursor];
        if (confirmed == 1) {
            if (counts[list.cursor] < menu_item_quantity || event_item_counters_table[0][item]
                + menu_item_quantity >= 100) {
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
            menu_render_list(&list, 7);
            menu_present_frame();
        }
    }
    if (result != -1) {
        event_item_counters_table[0][result] += menu_item_quantity;
        event_item_counters_table[1][result] -= menu_item_quantity;
    }
}
