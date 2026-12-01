/*
 * The memory card screens: the load and save slot browsers, saving a slot, the format prompt and
 * the dialog rows for each card state.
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

/* PSX.EXE's mailbox byte two past MAILBOX_BYTE_8 (see src/frontend/title/main.c). */
#define MAILBOX_BYTE_A ((u8 *)0x800102fa)

ADDRESS(0x8001fa60, 0x1fc)
s32 menu_card_browser(void)
{
    s32 result = -1;
    u8 *mailbox = MAILBOX_BYTE_A;
    struct DIRENTRY dir[15];
    MenuGlyphString text[4];
    s32 status;
    s32 i;
    s32 found;

    menu_enter_display_state();
    menu_prepare_card_browser_rows(text);
    menu_show_dialog_panel(9, text, 1, 0x46, 0x57, 0xb2, 0x42, 0);
    cd_request_wait_idle();
    memory_card_start();
    for (i = 9; i != -1; i--) {
        found = memory_card_probe_temporary_file();
        if (found == 0) {
            break;
        }
    }
    if (found != 0 && found != 2) {
        menu_build_card_probe_error_rows(text);
        menu_show_dialog_panel(9, text, 2, 0x3c, 0x57, 0xc6, 0x42, 1);
    } else {
        found = memory_card_scan_save_entries(dir, &status);
        if (found == 1 && status == 0) {
            found = memory_card_scan_save_entries(dir, &status);
        }
        if (status != 0) {
            goto loaded;
        }
        if (found != 1) {
            goto done;
        }
        menu_build_card_full_rows(text);
        menu_show_dialog_panel(9, text, 2, 0x46, 0x57, 0xb2, 0x42, found);
    }
    input_wait_release();
    input_wait_press();
    input_wait_release();
done:
    memory_card_stop();
    menu_exit_display_state(0);
    return -1;
loaded:
    if (*mailbox == 1) {
        menu_play_sound_cue(0xc);
        input_wait_release();
        result = menu_card_load_slot_browser(dir);
    }
    memory_card_stop();
    menu_exit_display_state(0);
    return result;
}

ADDRESS(0x8001fc5c, 0x240)
s32 menu_card_load_slot_browser(struct DIRENTRY *dir)
{
    MenuList list;
    MenuGlyphRow entries[8];
    u32 experience[8];
    u8 levels[8];
    s32 numbers[8];
    MenuGlyphString text[3];
    s32 confirmed;
    s32 result;
    s32 n;
    s32 i;
    s32 error;

    result = MENU_NONE;
    confirmed = 0;
    n = menu_card_build_slot_rows(dir, entries->text, experience, levels, numbers);
    menu_list_init(&list, 3, 6);
    list.rows = 5;
    list.y = 0x73;
    list.count = n;
    list.entries = entries;
    list.counts = levels;
    list.values = experience;
    for (;;) {
        if (confirmed != 0 || result != MENU_NONE) {
            input_wait_release();
        }
        if (confirmed == 1) {
            result = menu_preview_choice(&list, 6, 8, 0xff);
            if (result == -1) {
                result = MENU_NONE;
            } else {
                result = numbers[list.cursor];
            }
        }
        if (result != MENU_NONE) {
            break;
        }
        menu_update_list_input(&list, 0, &confirmed, &result, 0);
        if (confirmed == 1) {
            menu_play_sound_cue(0xc);
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_render_list(&list, 8);
            menu_present_frame();
        }
    }
    if (result != -1) {
        menu_prepare_card_read_row(text);
        menu_show_dialog_panel(9, text, 1, 0x46, 0x57, 0xb2, 0x42, 0);
        error = memory_card_read_slot(result);
        if (error != 0) {
            menu_prepare_card_read_failure_rows(text, error);
            menu_show_dialog_panel(9, text, 2, 0x46, 0x57, 0xb2, 0x42, 1);
            input_wait_release();
            input_wait_press();
            input_wait_release();
        }
    }
    return result;
}

ADDRESS(0x8001fe9c, 0xf8)
void menu_build_card_probe_error_rows(MenuGlyphString *lines)
{
    lines->x = 0x4c;
    lines->y = 0x69;
    memcpy((void *)lines->text, (const void *)&menu_label_rows[25], sizeof(MenuGlyphRow));
    lines++;
    lines->x = 0x4c;
    lines->y = 0x78;
    memcpy((void *)lines->text, (const void *)&menu_label_rows[26], sizeof(MenuGlyphRow));
}

ADDRESS(0x8001ff94, 0xf8)
void menu_build_card_full_rows(MenuGlyphString *lines)
{
    lines->x = 0x4c;
    lines->y = 0x69;
    memcpy((void *)lines->text, (const void *)&menu_label_rows[28], sizeof(MenuGlyphRow));
    lines++;
    lines->x = 0x4c;
    lines->y = 0x78;
    memcpy((void *)lines->text, (const void *)&menu_label_rows[29], sizeof(MenuGlyphRow));
}

ADDRESS(0x8002008c, 0x33c)
void menu_card_save_browser(void)
{
    struct DIRENTRY dir[15];
    MenuList list;
    MenuGlyphRow entries[8];
    u32 experience[8];
    u8 levels[8];
    s32 numbers[8];
    MenuGlyphString text[2];
    s32 status;
    s32 confirmed;
    s32 result;
    s32 n;
    s32 i;
    s32 found;

    confirmed = 0;
    result = MENU_NONE;
    menu_enter_display_state();
    if (cur_avatar_status.bgm_volume != 0 && sound_status.seq_playing == 1) {
        SsSeqPause(sound_status.seq_id);
    }
    cd_request_wait_idle();
    menu_prepare_card_browser_rows(text);
    menu_draw_card_dialog_rows(text, 1, 0x46, 0x57, 0xb2, 0x42, 0);
    memory_card_start();
    for (i = 9; i != -1; i--) {
        if (memory_card_probe_temporary_file() == 0) {
            break;
        }
    }
    found = memory_card_scan_save_entries(dir, &status);
    if (found == 1 && status == 0) {
        found = memory_card_scan_save_entries(dir, &status);
    }
    n = menu_card_build_slot_rows(dir, entries->text, experience, levels, numbers);
    if (found == 0 || status == 0) {
        entries[n].text[0] = 0x0d;
        entries[n].text[1] = 4;
        entries[n].text[2] = 0x16;
        entries[n].text[3] = 0xff;
        experience[n] = -1;
        levels[n] = 0xff;
        numbers[n] = 0xff;
        n++;
    }
    menu_list_init(&list, 3, 5);
    list.rows = 5;
    list.y = 0x73;
    list.entries = entries;
    list.counts = levels;
    list.count = n;
    list.values = experience;
    menu_play_sound_cue(0xc);
    input_wait_release();
    for (;;) {
        if (confirmed != 0 || result != MENU_NONE) {
            input_wait_release();
        }
        if (confirmed == 1) {
            result = menu_preview_choice(&list, 7, 9, 0xff);
            if (result == -1) {
                result = MENU_NONE;
            } else {
                result = list.cursor;
            }
        }
        if (result != MENU_NONE) {
            break;
        }
        menu_update_list_input(&list, 0, &confirmed, &result, 0);
        if (confirmed == 1) {
            menu_play_sound_cue(0xc);
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_render_list(&list, 9);
            menu_present_frame();
        }
    }
    if (result != -1) {
        menu_card_save_slot(numbers[result]);
    }
    memory_card_stop();
    menu_exit_display_state(0);
    if (cur_avatar_status.bgm_volume != 0 && sound_status.seq_playing == 1) {
        SsSeqReplay(sound_status.seq_id);
    }
}

ADDRESS(0x800203c8, 0x198)
void menu_card_save_slot(s32 number)
{
    MenuGlyphString text[4];
    s32 status;

    status = memory_card_probe_temporary_file();
    if (status != 0) {
        if (status != 2) {
            if (status == 1) {
                menu_prepare_card_not_inserted_rows(text);
            } else {
                menu_prepare_card_io_error_rows(text);
            }
            menu_draw_card_dialog_rows(text, 2, 0x46, 0x57, 0xb2, 0x42, 1);
            input_wait_release();
            input_wait_press();
            input_wait_release();
            return;
        }
        if (menu_confirm_card_format() != 0) {
            menu_prepare_card_format_declined_rows(text);
            menu_draw_card_dialog_rows(text, 2, 0x46, 0x57, 0xb2, 0x42, 1);
            input_wait_release();
            input_wait_press();
            input_wait_release();
            return;
        }
        memory_card_format();
    }
    menu_prepare_card_write_rows(text);
    menu_draw_card_dialog_rows(text, 1, 0x46, 0x57, 0xb2, 0x42, 0);
    status = memory_card_write_slot(number);
    if (status == 0) {
        return;
    }
    if (status == 1) {
        menu_prepare_card_io_error_rows(text);
        menu_draw_card_dialog_rows(text, 2, 0x46, 0x57, 0xb2, 0x42, 1);
    } else {
        menu_prepare_card_write_full_rows(text);
        menu_draw_card_dialog_rows(text, 2, 0x3c, 0x57, 0xc6, 0x42, 1);
    }
    input_wait_release();
    input_wait_press();
    input_wait_release();
}

ADDRESS(0x80020560, 0x3ac)
s32 menu_confirm_card_format(void)
{
    s32 selected = 1;
    MenuGlyphString labels[2];
    MenuGlyphString lines[5];
    s32 chosen;
    s32 confirmed;
    s32 result;
    s32 i;

    result = MENU_NONE;
    chosen = -1;
    confirmed = 0;
    labels[0].text[0] = 0x18;
    labels[0].text[1] = 4;
    labels[0].text[2] = 0x12;
    labels[0].text[3] = 0xff;
    labels[1].text[0] = 0x0d;
    labels[1].text[1] = 0x0e;
    labels[1].text[2] = 0xff;
    lines[0].x = 0x4c;
    labels[0].x = menu_window_layouts[10].x;
    labels[0].y = menu_window_layouts[10].y;
    labels[1].x = menu_window_layouts[11].x;
    labels[1].y = menu_window_layouts[11].y;
    lines[0].y = 0x7a;
    memcpy((void *)lines[0].text, (const void *)&menu_label_rows[36], sizeof(MenuGlyphRow));
    lines[1].x = 0x4c;
    lines[1].y = 0x89;
    memcpy((void *)lines[1].text, (const void *)&menu_label_rows[30], sizeof(MenuGlyphRow));
    lines[2].x = 0x4c;
    lines[2].y = 0x98;
    memcpy((void *)lines[2].text, (const void *)&menu_label_rows[31], sizeof(MenuGlyphRow));
    for (;;) {
        if (chosen != -1 || result != MENU_NONE) {
            input_wait_release();
        }
        switch (chosen) {
        case 0:
            result = 0;
            break;
        case 1:
            result = -1;
            break;
        }
        if (result != MENU_NONE) {
            break;
        }
        selected = menu_poll_choice_input(selected, 1, &chosen, &confirmed, &result);
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_draw_two_option(&labels[0], &labels[1], selected);
            menu_blit_panel_sprite(&menu_sprite_defs[MENU_FONT_FRAME], &menu_window_layouts[33]);
            menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &menu_window_layouts[33]);
            menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &lines[0]);
            menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &lines[1]);
            menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &lines[2]);
            menu_draw_nine_slice_panel(0x32, 0x68, 0xdc, 0x51);
            menu_draw_button_icon(0x5f, 0xd6, menu_confirm_button_icon);
            menu_draw_ascii_string(0x69, 0xd6, "select", 0, 0);
            menu_draw_button_icon(0xa0, 0xd6, menu_cancel_button_icon);
            menu_draw_ascii_string(0xaa, 0xd6, "return", 0, 0);
            menu_present_frame();
        }
    }
    return result;
}

ADDRESS(0x8002090c, 0x80)
void menu_prepare_card_browser_rows(MenuGlyphString *line)
{
    line->x = 0x4c;
    line->y = 0x70;
    memcpy((void *)line->text, (const void *)&menu_label_rows[24], sizeof(MenuGlyphRow));
}

ADDRESS(0x8002098c, 0xf8)
void menu_prepare_card_not_inserted_rows(MenuGlyphString *lines)
{
    lines->x = 0x4c;
    lines->y = 0x69;
    memcpy((void *)lines->text, (const void *)&menu_label_rows[36], sizeof(MenuGlyphRow));
    lines++;
    lines->x = 0x4c;
    lines->y = 0x78;
    memcpy((void *)lines->text, (const void *)&menu_label_rows[38], sizeof(MenuGlyphRow));
}

ADDRESS(0x80020a84, 0xf8)
void menu_prepare_card_io_error_rows(MenuGlyphString *lines)
{
    lines->x = 0x4c;
    lines->y = 0x69;
    memcpy((void *)lines->text, (const void *)&menu_label_rows[33], sizeof(MenuGlyphRow));
    lines++;
    lines->x = 0x4c;
    lines->y = 0x78;
    memcpy((void *)lines->text, (const void *)&menu_label_rows[27], sizeof(MenuGlyphRow));
}

ADDRESS(0x80020b7c, 0xf8)
void menu_prepare_card_format_declined_rows(MenuGlyphString *lines)
{
    lines->x = 0x4c;
    lines->y = 0x69;
    memcpy((void *)lines->text, (const void *)&menu_label_rows[32], sizeof(MenuGlyphRow));
    lines++;
    lines->x = 0x4c;
    lines->y = 0x78;
    memcpy((void *)lines->text, (const void *)&menu_label_rows[39], sizeof(MenuGlyphRow));
}

ADDRESS(0x80020c74, 0xf8)
void menu_prepare_card_write_full_rows(MenuGlyphString *lines)
{
    lines->x = 0x4c;
    lines->y = 0x69;
    memcpy((void *)lines->text, (const void *)&menu_label_rows[40], sizeof(MenuGlyphRow));
    lines++;
    lines->x = 0x4c;
    lines->y = 0x78;
    memcpy((void *)lines->text, (const void *)&menu_label_rows[41], sizeof(MenuGlyphRow));
}

ADDRESS(0x80020d6c, 0x80)
void menu_prepare_card_write_rows(MenuGlyphString *line)
{
    line->x = 0x4c;
    line->y = 0x70;
    memcpy((void *)line->text, (const void *)&menu_label_rows[10], sizeof(MenuGlyphRow));
}

ADDRESS(0x80020dec, 0x80)
void menu_prepare_card_read_row(MenuGlyphString *line)
{
    line->x = 0x4c;
    line->y = 0x70;
    memcpy((void *)line->text, (const void *)&menu_label_rows[37], sizeof(MenuGlyphRow));
}

ADDRESS(0x80020e6c, 0x17c)
void menu_prepare_card_read_failure_rows(MenuGlyphString *lines, s32 error)
{
    lines->x = 0x4c;
    lines->y = 0x69;
    if (error == 1) {
        memcpy((void *)lines->text, (const void *)&menu_label_rows[34], sizeof(MenuGlyphRow));
    } else {
        memcpy((void *)lines->text, (const void *)&menu_label_rows[35], sizeof(MenuGlyphRow));
    }
    lines++;
    lines->x = 0x4c;
    lines->y = 0x78;
    memcpy((void *)lines->text, (const void *)&menu_label_rows[27], sizeof(MenuGlyphRow));
}

ADDRESS(0x80020fe8, 0x12c)
void menu_draw_card_dialog_rows(MenuGlyphString *lines, s32 count, s32 x, s32 y, s32 w, s32 h, s32 back)
{
    s32 i;
    s32 j;
    MenuGlyphString *line;

    for (i = 0; i < 2; i++) {
        menu_frame_begin();
        line = lines;
        menu_blit_panel_sprite(&menu_sprite_defs[MENU_FONT_FRAME], &menu_window_layouts[33]);
        menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &menu_window_layouts[33]);
        for (j = 0; j < count; j++) {
            menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], line);
            line++;
        }
        menu_draw_nine_slice_panel(x, y, w, h);
        if (back == 1) {
            menu_draw_button_icon(0x80, 0xd6, menu_cancel_button_icon);
            menu_draw_ascii_string(0x8a, 0xd6, "return", 0, 0);
        }
        menu_present_frame();
    }
}
