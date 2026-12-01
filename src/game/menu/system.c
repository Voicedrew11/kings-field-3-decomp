/*
 * The system page: volume and brightness, display colours, button configuration and the quit
 * prompt, with the memory card load browser, its slot rows and the dialog panel kept among them
 * (menu_card_load_browser, menu_card_build_slot_rows, menu_show_dialog_panel).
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

/* PSX.EXE's mailbox byte beside its next-program byte (see src/game/core/main.c). */
#define MAILBOX_BYTE_8 ((u8 *)0x800102f8)

ADDRESS(0x8001e484, 0x28c)
s32 menu_run_system_choice(void)
{
    MenuGlyphString text;
    s32 chosen;
    s32 confirmed;
    s32 result;
    s32 selected = 0;
    s32 i;
    s32 volume;

    result = MENU_NONE;
    confirmed = 0;
    chosen = -1;
    for (;;) {
        if (chosen != -1 || result != MENU_NONE) {
            input_wait_release();
        }
        switch (chosen) {
        case 0:
            result = menu_card_load_browser();
            if (result == 0) {
                result = -3;
            }
            break;
        case 1:
            menu_volume_brightness_controller();
            break;
        case 2:
            menu_display_options_controller();
            break;
        case 3:
            menu_button_config_controller();
            break;
        case 4:
            result = menu_prompt_quit_game();
            if (result == 0) {
                result = -2;
            }
            break;
        }
        if (chosen != -1 && result == MENU_CANCEL) {
            result = MENU_NONE;
        }
        if (result != MENU_NONE) {
            break;
        }
        selected = menu_poll_choice_input(selected, 4, &chosen, &confirmed, &result);
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_draw_window(3, 5, selected, 0);
            menu_present_frame();
        }
    }
    if (result == -2) {
        u32 status;

        CdControl(CdlStop, 0, (u8 *)&status);
        text.x = 0x78;
        text.y = 0x70;
        text.text[0] = 0x0f;
        text.text[1] = 0x0b;
        text.text[2] = 4;
        text.text[3] = 0;
        text.text[4] = 0x12;
        text.text[5] = 4;
        text.text[6] = 0x7f;
        text.text[7] = 0x16;
        text.text[8] = 0;
        text.text[9] = 8;
        text.text[10] = 0x13;
        text.text[11] = 0xff;
        volume = cur_avatar_status.bgm_volume;
        for (i = 0x59; i != -1; i--) {
            if (volume > 0) {
                volume--;
            }
            menu_show_dialog_panel(7, &text, 1, 0x46, 0x57, 0xb2, 0x42, 0);
            SsSeqSetVol(sound_status.seq_id, volume, volume);
        }
    }
    return result;
}

ADDRESS(0x8001e710, 0x324)
s32 menu_card_load_browser(void)
{
    struct DIRENTRY dir[15];
    MenuList list;
    MenuGlyphRow entries[8];
    u32 experience[8];
    u8 levels[8];
    s32 numbers[8];
    MenuGlyphString text[3];
    s32 status;
    s32 confirmed;
    s32 result;
    s32 n;
    s32 i;
    s32 error;

    confirmed = 0;
    result = MENU_NONE;
    if (menu_saved_bgm_volume != 0 && sound_status.seq_playing == 1) {
        SsSeqPause(sound_status.seq_id);
    }
    cd_request_wait_idle();
    menu_prepare_card_browser_rows(text);
    menu_show_dialog_panel(6, text, 1, 0x46, 0x57, 0xb2, 0x42, 0);
    memory_card_start();
    for (i = 4; i != -1; i--) {
        memory_card_scan_save_entries(dir, &status);
        if (status != 0) {
            break;
        }
    }
    n = menu_card_build_slot_rows(dir, entries->text, experience, levels, numbers);
    menu_list_init(&list, 3, 0);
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
        menu_show_dialog_panel(6, text, 1, 0x46, 0x57, 0xb2, 0x42, 0);
        error = memory_card_read_slot(result);
        if (error != 0) {
            menu_prepare_card_read_failure_rows(text, error);
            menu_show_dialog_panel(6, text, 2, 0x46, 0x57, 0xb2, 0x42, 1);
            input_wait_release();
            input_wait_press();
            input_wait_release();
            result = -1;
        } else {
            result = 0;
        }
    }
    memory_card_stop();
    if (menu_saved_bgm_volume != 0 && sound_status.seq_playing == 1) {
        SsSeqReplay(sound_status.seq_id);
    }
    return result;
}

ADDRESS(0x8001ea34, 0x108)
s32 menu_card_build_slot_rows(struct DIRENTRY *dir, u8 *p, u32 *experience, u8 *levels, s32 *numbers)
{
    s32 n = 0;
    s32 i = 0;
    s32 points;
    s32 level;
    s32 number;

    for (; i < 15; i++) {
        if (memory_card_read_slot_summary(dir->name, &points, &level, &number) == 0) {
            *p++ = 3;
            *p++ = 0;
            *p++ = 0x13;
            *p++ = 0;
            *p++ = number + 32;
            *p = 0xff;
            p += 19;
            n++;
            *experience++ = points;
            *levels++ = level;
            *numbers++ = number;
        }
        dir++;
    }
    return n;
}

ADDRESS(0x8001eb3c, 0x148)
void menu_show_dialog_panel(s32 message, MenuGlyphString *lines, s32 count, s32 x, s32 y, s32 w, s32 h,
                            s32 back)
{
    s32 i;
    s32 j;
    MenuGlyphString *line;

    for (i = 0; i < 2; i++) {
        menu_frame_begin();
        if (message < 8) {
            menu_blit_panel_sprite(&menu_sprite_defs[MENU_FONT_FRAME], &menu_window_layouts[message + 28]);
            menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &menu_window_layouts[message + 28]);
        }
        line = lines;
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

ADDRESS(0x8001ec84, 0x380)
void menu_volume_brightness_controller(void)
{
    u8 levels[3];
    s32 row = 0;
    s32 result = MENU_NONE;
    s32 last = 2;
    u32 pad;
    s32 i;

    levels[0] = cur_avatar_status.se_volume;
    if (cur_avatar_status.bgm_volume == 0) {
        levels[1] = 0;
    } else {
        levels[1] = cur_avatar_status.bgm_volume + 1;
    }
    levels[2] = cur_avatar_status.brightness + 192;
    for (;;) {
        if (result != MENU_NONE) {
            input_wait_release();
            break;
        }
        input_wait_brief_release();
        pad = input_read_mark_active();
        if (pad & PADLup) {
            menu_cursor_animation_state = 0;
            menu_play_sound_cue(0xc);
            if (row == 0) {
                row = last;
            } else {
                row--;
            }
        } else if (pad & PADLdown) {
            menu_cursor_animation_state = 0;
            menu_play_sound_cue(0xc);
            if (row == last) {
                row = 0;
            } else {
                row++;
            }
        } else if (pad & PADLright) {
            levels[row] += 3;
            if (levels[row] > 128) {
                levels[row] = 128;
            }
        } else if (pad & PADLleft) {
            if (levels[row] >= 3) {
                levels[row] -= 3;
            } else if (levels[row] != 0) {
                levels[row] = 0;
            }
        } else if (pad & menu_cancel_button) {
            menu_play_sound_cue(0xe);
            result = -1;
        }
        if ((pad & PADselect) || (pad & PADstart)) {
            input_press_pending = 0;
            VSync(0);
        }
        if ((pad & PADLright) || (pad & PADLleft)) {
            if (row == 0) {
                cur_avatar_status.se_volume = levels[0];
                audio_key_on(0xc, 0x80, 0x80, 0);
                cur_avatar_status.se_volume = levels[0];
            } else if (row == 1) {
                if (menu_saved_bgm_volume == 0) {
                    cur_avatar_status.se_volume = levels[1];
                    audio_key_on(0xc, 0x80, 0x80, 0);
                    cur_avatar_status.se_volume = levels[0];
                } else {
                    if (levels[1] == 0) {
                        i = 0;
                    } else if (levels[1] >= 128) {
                        i = 0x7f;
                    } else {
                        i = levels[1] - 1;
                    }
                    SsSeqSetVol(sound_status.seq_id, i, i);
                }
            } else {
                menu_play_sound_cue(0xc);
            }
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_draw_window(4, 3, row, 1);
            menu_draw_volume_brightness_sliders(levels);
            menu_present_frame();
        }
    }
    cur_avatar_status.se_volume = levels[0];
    if (levels[1] == 0) {
        cur_avatar_status.bgm_volume = levels[1];
    } else {
        cur_avatar_status.bgm_volume = levels[1] - 1;
    }
    cur_avatar_status.brightness = levels[2] + 64;
    if (cur_avatar_status.panel_translucent == 1) {
        menu_text_red = (cur_avatar_status.brightness - 128) / 2 + 128;
        menu_text_green = (cur_avatar_status.brightness - 128) / 2 + 128;
        menu_text_blue = (cur_avatar_status.brightness - 128) / 2 + 128;
    }
}

ADDRESS(0x8001f004, 0x270)
void menu_display_options_controller(void)
{
    u8 options[5];
    s32 row = 0;
    s32 result = MENU_NONE;
    s32 last = 4;
    u32 pad;
    s32 i;

    options[0] = cur_avatar_status.vitals_display;
    options[1] = cur_avatar_status.compass_display;
    options[2] = cur_avatar_status.item_preview_enabled;
    options[3] = cur_avatar_status.walking_bob_enabled;
    options[4] = cur_avatar_status.panel_translucent;
    for (;;) {
        if (result != MENU_NONE) {
            input_wait_release();
            break;
        }
        input_wait_brief_release();
        pad = input_read_mark_active();
        if (pad & PADLup) {
            menu_cursor_animation_state = 0;
            menu_play_sound_cue(0xc);
            if (row == 0) {
                row = last;
            } else {
                row--;
            }
        } else if (pad & PADLdown) {
            menu_cursor_animation_state = 0;
            menu_play_sound_cue(0xc);
            if (row == last) {
                row = 0;
            } else {
                row++;
            }
        } else if ((pad & menu_confirm_button) || (pad & PADLright) || (pad & PADLleft)) {
            menu_play_sound_cue(0xd);
            if (row >= 2) {
                options[row] = !options[row];
            } else if ((pad & menu_confirm_button) || (pad & PADLright)) {
                if (options[row] == 0) {
                    options[row] = 2;
                } else {
                    options[row]--;
                }
            } else {
                if (options[row] == 2) {
                    options[row] = 0;
                } else {
                    options[row]++;
                }
            }
        } else if (pad & menu_cancel_button) {
            menu_play_sound_cue(0xe);
            result = -1;
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_draw_window(5, 5, row, 1);
            menu_draw_options_rows(options);
            menu_present_frame();
        }
    }
    cur_avatar_status.vitals_display = options[0];
    cur_avatar_status.compass_display = options[1];
    cur_avatar_status.item_preview_enabled = options[2];
    cur_avatar_status.walking_bob_enabled = options[3];
    cur_avatar_status.panel_translucent = options[4];
    menu_apply_display_colors();
}

ADDRESS(0x8001f274, 0xa8)
void menu_apply_display_colors(void)
{
    s32 shade;

    if (cur_avatar_status.panel_translucent == 0) {
        if (cur_avatar_status.brightness > 128) {
            shade = 0x30 - (cur_avatar_status.brightness - 128) / 2;
        } else {
            shade = 0x30;
        }
        menu_sprite_shade = 0x57;
        menu_text_red = shade;
        menu_text_green = shade;
        menu_text_blue = shade;
        menu_text_shadow_shade = 0x80;
    } else {
        menu_sprite_shade = 0x78;
        menu_text_shadow_shade = 0x30;
        menu_text_red = (cur_avatar_status.brightness - 128) / 2 + 128;
        menu_text_green = (cur_avatar_status.brightness - 128) / 2 + 128;
        menu_text_blue = (cur_avatar_status.brightness - 128) / 2 + 128;
    }
}

ADDRESS(0x8001f31c, 0x1a4)
void menu_button_config_controller(void)
{
    u8 style = cur_avatar_status.button_style;
    u8 layout = cur_avatar_status.button_layout;
    s32 row = 0;
    s32 result = MENU_NONE;
    u32 pad;
    s32 i;

    for (;;) {
        if (result != MENU_NONE) {
            input_wait_release();
            break;
        }
        input_wait_brief_release();
        pad = input_read_mark_active();
        if (pad & menu_cancel_button) {
            menu_play_sound_cue(0xe);
            result = -1;
        } else if ((pad & PADLup) || (pad & PADLdown)) {
            menu_play_sound_cue(0xc);
            row = row == 0;
        } else if (pad & PADLleft) {
            menu_play_sound_cue(0xc);
            if (row == 0) {
                if (style != 0) {
                    style--;
                }
            } else if (layout != 0) {
                layout--;
            }
        } else if (pad & PADLright) {
            menu_play_sound_cue(0xc);
            if (row == 0) {
                style++;
                if (style >= 4) {
                    style = 3;
                }
            } else {
                layout++;
                if (layout >= 7) {
                    layout = 6;
                }
            }
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_draw_button_config(style, layout, row);
            menu_present_frame();
        }
    }
    cur_avatar_status.button_style = style;
    cur_avatar_status.button_layout = layout;
    menu_apply_button_config();
}

ADDRESS(0x8001f4c0, 0x3f4)
void menu_apply_button_config(void)
{
    switch (cur_avatar_status.button_style) {
    case 0:
        action_button_masks[4] = PADRup;
        action_button_masks[6] = PADRleft;
        action_button_masks[7] = PADRright;
        action_button_masks[5] = PADRdown;
        break;
    case 1:
        action_button_masks[4] = PADRleft;
        action_button_masks[6] = PADRup;
        action_button_masks[7] = PADRright;
        action_button_masks[5] = PADRdown;
        break;
    case 2:
        action_button_masks[4] = PADRup;
        action_button_masks[6] = PADRleft;
        action_button_masks[7] = PADRdown;
        action_button_masks[5] = PADRright;
        break;
    case 3:
        action_button_masks[4] = PADRleft;
        action_button_masks[6] = PADRup;
        action_button_masks[7] = PADRdown;
        action_button_masks[5] = PADRright;
        break;
    }
    switch (cur_avatar_status.button_layout) {
    case 0:
        action_button_masks[0] = PADLup;
        action_button_masks[1] = PADLdown;
        action_button_masks[2] = PADLleft;
        action_button_masks[3] = PADLright;
        action_button_masks[8] = PADL1;
        action_button_masks[9] = PADL2;
        action_button_masks[10] = PADR1;
        action_button_masks[11] = PADR2;
        break;
    case 1:
        action_button_masks[0] = PADLup;
        action_button_masks[1] = PADLdown;
        action_button_masks[2] = PADLleft;
        action_button_masks[3] = PADLright;
        action_button_masks[8] = PADR1;
        action_button_masks[9] = PADL1;
        action_button_masks[10] = PADR2;
        action_button_masks[11] = PADL2;
        break;
    case 2:
        action_button_masks[0] = PADLup;
        action_button_masks[1] = PADLdown;
        action_button_masks[2] = PADLleft;
        action_button_masks[3] = PADLright;
        action_button_masks[8] = PADL1;
        action_button_masks[9] = PADR1;
        action_button_masks[10] = PADL2;
        action_button_masks[11] = PADR2;
        break;
    case 3:
        action_button_masks[0] = PADLup;
        action_button_masks[1] = PADLdown;
        action_button_masks[2] = PADL1;
        action_button_masks[3] = PADR1;
        action_button_masks[8] = PADLleft;
        action_button_masks[9] = PADL2;
        action_button_masks[10] = PADLright;
        action_button_masks[11] = PADR2;
        break;
    case 4:
        action_button_masks[0] = PADLup;
        action_button_masks[1] = PADLdown;
        action_button_masks[2] = PADR1;
        action_button_masks[3] = PADR2;
        action_button_masks[8] = PADLleft;
        action_button_masks[9] = PADL1;
        action_button_masks[10] = PADLright;
        action_button_masks[11] = PADL2;
        break;
    case 5:
        action_button_masks[0] = PADLup;
        action_button_masks[1] = PADLdown;
        action_button_masks[2] = PADL1;
        action_button_masks[3] = PADL2;
        action_button_masks[8] = PADLleft;
        action_button_masks[9] = PADR1;
        action_button_masks[10] = PADLright;
        action_button_masks[11] = PADR2;
        break;
    case 6:
        action_button_masks[0] = PADLup;
        action_button_masks[1] = PADLdown;
        action_button_masks[2] = PADLleft;
        action_button_masks[3] = PADLright;
        action_button_masks[8] = PADL2;
        action_button_masks[9] = PADR1;
        action_button_masks[10] = PADR2;
        action_button_masks[11] = PADL1;
        break;
    }
    if (cur_avatar_status.button_style < 2) {
        menu_confirm_button = PADRright;
        menu_cancel_button = PADRdown;
        menu_confirm_button_icon = 1;
        menu_cancel_button_icon = 3;
    } else {
        menu_confirm_button = PADRdown;
        menu_cancel_button = PADRright;
        menu_confirm_button_icon = 3;
        menu_cancel_button_icon = 1;
    }
}

ADDRESS(0x8001f8b4, 0x1ac)
s32 menu_prompt_quit_game(void)
{
    s32 choice = 1;
    s32 result = MENU_NONE;
    u8 *mailbox = MAILBOX_BYTE_8;
    MenuGlyphString labels[2];
    u32 pad;
    s32 i;

    labels[0].x = 0xab;
    labels[0].y = 0xa2;
    labels[0].text[0] = 0x18;
    labels[0].text[1] = 4;
    labels[0].text[2] = 0x12;
    labels[0].text[3] = 0xff;
    labels[1].x = 0xe5;
    labels[1].y = 0xa2;
    labels[1].text[0] = 0x0d;
    labels[1].text[1] = 0x0e;
    labels[1].text[2] = 0xff;
    for (;;) {
        if (result != MENU_NONE) {
            input_wait_release();
            return result;
        }
        input_wait_brief_release();
        pad = input_read_mark_active();
        if ((pad & PADLright) || (pad & PADLleft) || (pad & PADLup) || (pad & PADLdown)) {
            menu_cursor_animation_state = 0;
            menu_play_sound_cue(0xc);
            choice = choice == 0;
        } else if (pad & menu_confirm_button) {
            menu_cursor_animation_state = 0;
            menu_play_sound_cue(0xd);
            if (choice == 0) {
                *mailbox = 1;
                result = 0;
            } else {
                result = -1;
            }
        } else if (pad & menu_cancel_button) {
            menu_cursor_animation_state = 0;
            menu_play_sound_cue(0xe);
            result = -1;
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_draw_window(3, 5, 4, 0);
            menu_draw_two_option(&labels[0], &labels[1], choice);
            menu_present_frame();
        }
    }
}
