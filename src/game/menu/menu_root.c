/*
 * The pause screen, the root controller (the button page that opens every other page) and the
 * location number it shows.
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

ADDRESS(0x8001a634, 0x140)
void menu_run_pause_screen(void)
{
    MenuGlyphString text;
    s32 i;

    menu_enter_display_state();
    if (cur_avatar_status.bgm_volume != 0 && sound_status.seq_playing == 1) {
        SsSeqPause(sound_status.seq_id);
    }
    menu_play_sound_cue(0xc);
    input_wait_release();
    text.x = 0x6a;
    text.y = 0x71;
    text.text[0] = 0xff;
    do {
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_blit_panel_sprite(&menu_sprite_defs[MENU_FONT_FRAME], &text);
            menu_draw_ascii_string(0x8c, 0x74, "pause", 1, 0);
            menu_present_frame();
        }
    } while (!(input_read_mark_active() & action_button_masks[13]));
    menu_play_sound_cue(0xc);
    input_wait_release();
    if (cur_avatar_status.bgm_volume != 0 && sound_status.seq_playing == 1) {
        SsSeqReplay(sound_status.seq_id);
    }
    menu_exit_display_state(0);
}

ADDRESS(0x8001a774, 0x268)
s32 menu_run_root_controller(void)
{
    s32 selected;
    s32 chosen;
    s32 confirmed;
    s32 result;
    s32 i;
    u32 pad;

    selected = 0;
    result = MENU_NONE;
    confirmed = 0;
    chosen = -1;
    menu_enter_display_state();
    for (i = 0; i < 2; i++) {
        menu_frame_begin();
        menu_draw_player_status();
        menu_draw_window(0, 6, selected, 0);
        menu_present_frame();
    }
    menu_play_sound_cue(0xc);
    input_wait_release();
    for (;;) {
        if (chosen != -1 || result != MENU_NONE) {
            input_wait_release();
        }
        switch (chosen) {
        case 0:
            result = menu_item_selection_controller();
            if (result == MENU_CANCEL) {
                result = MENU_NONE;
            }
            break;
        case 1:
            result = menu_choose_magic_action();
            if (result == MENU_CANCEL) {
                result = MENU_NONE;
            }
            break;
        case 2:
            menu_equipment_list_controller();
            break;
        case 3:
            menu_status_records_controller();
            break;
        case 4:
            menu_storage_controller();
            break;
        case 5:
            result = menu_run_system_choice();
            if (result == MENU_CANCEL) {
                result = MENU_NONE;
            }
            break;
        }
        if (result != MENU_NONE) {
            break;
        }
        selected = menu_poll_choice_input(selected, 5, &chosen, &confirmed, &result);
        pad = PadRead(1);
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            if ((pad & PADR1) && (pad & PADL1)) {
                menu_draw_location_number();
            }
            menu_draw_player_status();
            menu_draw_window(0, 6, selected, 0);
            menu_present_frame();
        }
    }
    if (result == -2 || result == -3) {
        menu_exit_display_state(1);
    } else {
        menu_exit_display_state(0);
    }
    if (result != -1 && result != -2 && result != -3 && (result & 0x1000)) {
        player_select_magic_action(result & 0xfff);
        result = -1;
    }
    return result;
}
ADDRESS(0x8001a9dc, 0xa8)
void menu_draw_location_number(void)
{
    MenuGlyphString text;
    s32 x = cur_avatar_status.pos.vx >> 11;
    s32 z = cur_avatar_status.pos.vz >> 11;

    text.x = 0xf7;
    text.y = 0xd2;
    menu_format_number(asset_status.current_area * 10000 + x * 100 + z,
                       6, 1, 0, text.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &text);
}
