/*
 * Menu windows: the item guide (menu_show_item_guide), windows and lists, the two-option box, the
 * rotating item preview, quantity and gold.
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

ADDRESS(0x80024f88, 0x36c)
void menu_show_item_guide(MenuList *list, s32 mode, u8 item)
{
    RECT rect;
    s32 result;
    s32 entry;
    s32 size;
    s32 saved;
    u8 *buffer;
    s32 i;

    result = MENU_NONE;
    menu_play_sound_cue(0xd);
    if (mode != 1) {
        menu_wait_async_read();
    }
    rect.x = 0x3c0;
    rect.y = 0x100;
    rect.w = 0x40;
    rect.h = 0xfe;
    ClearImage(&rect, 0, 0, 0);
    if (mode == 0) {
        entry = item + 390;
        if (item_guide_level[item] > cur_avatar_status.wisdom) {
            entry = item + 540;
        }
    } else if (mode == 1) {
        entry = item + 690;
    } else if (mode == 2) {
        entry = item + 390;
    } else {
        entry = item + 390;
        item_guide_level[item] = 4;
    }
    saved = menu_cd_read_state;
    size = cd_archive_entry_extent(6, entry, 0);
    menu_cd_sectors_left = (size + 2047) >> 11;
    buffer = (u8 *)memory_allocate(size);
    menu_cd_read_cursor = buffer;
    cd_archive_start_async_read(6, entry);
    menu_cd_read_state = 1;
    do {
        VSync(2);
    } while (menu_cd_read_state == 1);
    tim_upload_images(buffer);
    DrawSync(0);
    memory_free((void *)buffer);
    menu_cd_read_state = saved;
    input_wait_release();
    for (;;) {
        if (result != MENU_NONE) {
            input_wait_release();
            break;
        }
        input_wait_brief_release();
        if (input_read_mark_active() & menu_cancel_button) {
            menu_play_sound_cue(0xe);
            result = MENU_CANCEL;
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            if (list->title_x != 0) {
                menu_blit_panel_sprite(&menu_sprite_defs[MENU_FONT_FRAME], (MenuGlyphString *)list);
                menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], (MenuGlyphString *)list);
            }
            if (mode != 1) {
                menu_update_item_preview(item);
            }
            menu_draw_nine_slice_panel(0x1b, 0x70, 0x10a, 0x5f);
            primitive_buffer_begin_poly_ft4();
            current_poly_ft4->tpage = 0x1f;
            current_poly_ft4->clut = 0x7806;
            primitive_set_poly_ft4_rect(0x20, 0x76, 0xfe, 0x50, 0, 0, 0xfe, 0x50);
            primitive_buffer_commit_poly_ft4(0x1d);
            primitive_buffer_begin_poly_ft4();
            setRGB0(current_poly_ft4, menu_text_shadow_shade, menu_text_shadow_shade, menu_text_shadow_shade);
            current_poly_ft4->tpage = 0x1f;
            current_poly_ft4->clut = 0x7806;
            primitive_set_poly_ft4_rect(0x21, 0x77, 0xfe, 0x50, 0, 0, 0xfe, 0x50);
            primitive_buffer_commit_poly_ft4(0x1e);
            menu_draw_button_icon(0x80, 0xd6, menu_cancel_button_icon);
            menu_draw_ascii_string(0x8a, 0xd6, "return", 0, 0);
            menu_present_frame();
        }
    }
}

ADDRESS(0x800252f4, 0x174)
void menu_draw_window(s32 page, s32 count, s32 selected, s32 flags)
{
    MenuGlyphString *title;
    MenuGlyphString *line;
    s32 i;

    title = &menu_window_layouts[page * 9];
    line = title + 1;
    if (title->x != 0) {
        menu_blit_panel_sprite(&menu_sprite_defs[MENU_FONT_FRAME], title);
        menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], title);
    }
    for (i = 0; i < count; i++) {
        if (i == selected) {
            menu_blit_panel_sprite_pulsing(&menu_sprite_defs[MENU_FONT_FRAME], line,
                                           menu_cursor_animation_frame);
            menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], line);
        } else {
            menu_blit_panel_sprite(&menu_sprite_defs[MENU_FONT_FRAME], line);
            menu_draw_string_dimmed(&menu_sprite_defs[MENU_FONT_TEXT], line);
        }
        line++;
    }
    if (flags == 0) {
        menu_draw_button_icon(0x5f, 0xd6, menu_confirm_button_icon);
    } else if (flags == 1) {
        menu_draw_button_icon(0x5b, 0xd6, 9);
    }
    menu_draw_ascii_string(0x69, 0xd6, "select", 0, 0);
    menu_draw_button_icon(0xa0, 0xd6, menu_cancel_button_icon);
    menu_draw_ascii_string(0xaa, 0xd6, "return", 0, 0);
}

ADDRESS(0x80025468, 0x6bc)
void menu_render_list(MenuList *list, s32 flags)
{
    MenuGlyphString text;
    u8 *names;
    u8 *second;
    u32 *values;
    u8 *counts;
    u8 *out;
    MenuSpriteDef *sprite;
    s32 value;
    s32 hide;
    s32 i;
    s32 n; /* glyph counter, then the cursor brightness */
    s32 blue;

    hide = flags & 0x8000;
    names = (u8 *)list->entries;
    second = (u8 *)list->second_entries;
    values = list->values;
    counts = list->counts;
    flags &= 0xfff;
    if (list->title_x != 0) {
        menu_blit_panel_sprite(&menu_sprite_defs[MENU_FONT_FRAME], (MenuGlyphString *)list);
        menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], (MenuGlyphString *)list);
    }
    names += list->first * list->glyphs_per_entry;
    second += list->first * 24;
    values += list->first;
    counts += list->first;
    for (i = 0; i < list->rows && i < list->count; i++) {
        text.x = list->x + 13;
        text.y = list->y + 8 + i * 16;
        out = text.text;
        for (n = 0; n < list->glyphs_per_entry; n++) {
            *out++ = *names++;
        }
        menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &text);
        if (flags == 3) {
            text.x += 84;
            out = text.text;
            for (n = 0; n < 24; n++) {
                *out++ = *second++;
            }
            *out = 0xff;
            menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &text);
        }
        if (flags >= 10 && flags < 16 && flags != 12) {
            value = *values;
            text.x += 161;
            menu_format_number(value, 6, 0, 2, text.text);
            menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &text);
            values++;
        }
        if (flags == 2 || flags == 4) {
            value = *values++;
            if (value != -1) {
                text.x += 206;
                menu_format_number(value, 3, 0, 3, text.text);
                menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &text);
            }
        }
        if (flags == 8 || flags == 9) {
            value = *values++;
            if (value != -1) {
                text.x += 115;
                menu_format_number(value, 7, 0, 4, text.text);
                menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &text);
            }
            value = *counts++;
            if (value != 0xff) {
                text.x += 91;
                menu_format_number(value, 3, 0, 5, text.text);
                menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &text);
            }
        }
        if (flags != 2 && flags != 3 && flags != 4 && flags != 8 && flags != 9 && flags != 16) {
            value = *counts++;
            if (value != 0xff) {
                text.x = list->x + 233;
                menu_format_number(value, 2, 0, 1, text.text);
                menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &text);
            }
        }
        if (flags == 16) {
            value = *counts++;
            if (value != 0xff) {
                text.x += 220;
                menu_format_number(value, 2, 0, 1, text.text);
                menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &text);
            }
            value = *values++;
            if (value != -1) {
                text.x += 206;
                menu_format_number(value, 3, 0, 3, text.text);
                menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &text);
            }
        }
    }
    menu_draw_nine_slice_panel(list->x, list->y, 0x10a, list->rows * 16 + 12);
    for (i = 0; i < list->rows; i++) {
        if (i == list->row) {
            if (menu_cursor_animation_frame < 48) {
                n = menu_cursor_animation_frame + menu_sprite_shade;
                blue = menu_cursor_animation_frame / 2 + menu_sprite_shade;
            } else {
                n = menu_sprite_shade + (95 - menu_cursor_animation_frame);
                blue = menu_sprite_shade + (47 - menu_cursor_animation_frame / 2);
            }
            sprite = &menu_sprite_defs[11];
            primitive_buffer_begin_poly_ft4();
            setRGB0(current_poly_ft4, n, n, blue);
            current_poly_ft4->tpage = sprite->tpage;
            current_poly_ft4->clut = sprite->clut;
            primitive_set_poly_ft4_rect(list->x + 6, list->y + i * 16 + 5, sprite->width, sprite->height,
                                        sprite->u, sprite->v, sprite->width, sprite->height);
            SetSemiTrans((void *)current_poly_ft4, 1);
            primitive_buffer_commit_poly_ft4(0x31);
        }
    }
    if (flags == 7) {
        menu_draw_quantity(0);
    }
    if (flags == 10 || flags == 11 || flags == 14) {
        menu_draw_quantity(1);
    }
    if (flags == 13) {
        menu_draw_gold();
    }
    if (flags == 3 || flags == 8 || flags == 9 || flags == 12 || hide != 0) {
        menu_draw_button_icon(0x5f, 0xd6, menu_confirm_button_icon);
        menu_draw_ascii_string(0x69, 0xd6, "select", 0, 0);
        menu_draw_button_icon(0xa0, 0xd6, menu_cancel_button_icon);
        menu_draw_ascii_string(0xaa, 0xd6, "return", 0, 0);
    } else {
        menu_draw_button_icon(0x42, 0xd6, menu_confirm_button_icon);
        menu_draw_ascii_string(0x4c, 0xd6, "select", 0, 0);
        menu_draw_button_icon(0x83, 0xd6, 0);
        menu_draw_ascii_string(0x8d, 0xd6, "guide", 0, 0);
        menu_draw_button_icon(0xbc, 0xd6, menu_cancel_button_icon);
        menu_draw_ascii_string(0xc6, 0xd6, "return", 0, 0);
    }
}

ADDRESS(0x80025b24, 0xc4)
void menu_draw_two_option(MenuGlyphString *yes, MenuGlyphString *no, s32 choice)
{
    if (choice == 0) {
        menu_blit_panel_sprite_pulsing(&menu_sprite_defs[4], yes, menu_cursor_animation_frame);
        menu_blit_panel_sprite(&menu_sprite_defs[4], no);
        menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], yes);
        menu_draw_string_dimmed(&menu_sprite_defs[MENU_FONT_TEXT], no);
    } else {
        menu_blit_panel_sprite(&menu_sprite_defs[4], yes);
        menu_blit_panel_sprite_pulsing(&menu_sprite_defs[4], no, menu_cursor_animation_frame);
        menu_draw_string_dimmed(&menu_sprite_defs[MENU_FONT_TEXT], yes);
        menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], no);
    }
}

ADDRESS(0x80025be8, 0x1d0)
void menu_update_item_preview(u8 item)
{
    MATRIX m;
    MATRIX unused[2];
    MATRIX light;
    MATRIX lights;
    MATRIX color;

    if (cur_avatar_status.item_preview_enabled != 0 && item != 0xff && menu_cd_read_state != 1) {
        if (menu_item_model_request != -1 && menu_item_model_request != 0xff) {
            menu_start_item_model_read();
            return;
        }
        if (menu_item_model_read_sectors != 0) {
            CdControl(CdlPause, 0, 0);
            if (cd_sectors_corrupt(menu_cd_read_buffer, menu_item_model_read_sectors) == 0) {
                menu_item_model_read_id = -1;
            }
            menu_item_model_read_sectors = 0;
        }
        if (menu_item_model_read_id == -1) {
            if (menu_item_model_registered == 0) {
                tmd_register(3, menu_cd_read_buffer);
                menu_item_model_registered = 1;
            }
            m.t[0] = menu_item_preview_translation.vx;
            m.t[1] = menu_item_preview_translation.vy;
            m.t[2] = menu_item_preview_translation.vz;
            menu_item_preview_rotation.vy += menu_item_preview_rotation_step;
            menu_item_preview_rotation.vx &= 0xfff;
            menu_item_preview_rotation.vy &= 0xfff;
            menu_item_preview_rotation.vz &= 0xfff;
            RotMatrix(&menu_item_preview_rotation, &m);
            light.m[0][0] = 0x800;
            light.m[0][1] = 0x800;
            light.m[0][2] = -0x800;
            light.m[1][0] = 0;
            light.m[1][1] = 0;
            light.m[1][2] = -0x800;
            light.m[2][0] = 0x1000;
            light.m[2][1] = 0;
            light.m[2][2] = -0x800;
            MulMatrix0(&light, &m, &lights);
            SetLightMatrix(&lights);
            color.m[0][0] = 0xc00;
            color.m[0][1] = 0xc00;
            color.m[0][2] = 0xc00;
            color.m[1][0] = 0xc00;
            color.m[1][1] = 0xc00;
            color.m[1][2] = 0xc00;
            color.m[2][0] = 0xc00;
            color.m[2][1] = 0xc00;
            color.m[2][2] = 0xc00;
            SetColorMatrix(&color);
            SetRotMatrix(&m);
            SetTransMatrix(&m);
            menu_render_item_model();
        }
    }
}

ADDRESS(0x80025db8, 0xc8)
void menu_draw_quantity(s32 big)
{
    MenuGlyphString label;
    MenuGlyphString number;

    if (big) {
        menu_draw_gold();
    }
    label.x = 0xb7;
    if (big == 0) {
        label.y = 0x2e;
    } else {
        label.y = 0x4a;
    }
    label.text[0] = 0x10;
    label.text[1] = 0x13;
    label.text[2] = 0x18;
    label.text[3] = 0xff;
    menu_blit_panel_sprite(&menu_sprite_defs[MENU_FONT_FRAME], &label);
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.x = label.x + 84;
    number.y = label.y;
    menu_format_number(menu_item_quantity, 2, 0, 1, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
}

ADDRESS(0x80025e80, 0xb8)
void menu_draw_gold(void)
{
    MenuGlyphString label;
    MenuGlyphString number;

    label.x = 0xb7;
    label.y = 0x2e;
    label.text[0] = 6;
    label.text[1] = 0xe;
    label.text[2] = 0xb;
    label.text[3] = 3;
    label.text[4] = 0xff;
    menu_blit_panel_sprite(&menu_sprite_defs[MENU_FONT_FRAME], &label);
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.x = label.x + 49;
    number.y = label.y;
    menu_format_number(cur_avatar_status.gold, 7, 0, 2, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
}
