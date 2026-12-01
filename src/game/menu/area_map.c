/*
 * The area map page (the area's map picture read from CD, the visited rectangles revealed on it)
 * and, kept with it because it shows the same map pictures, menu_choose_warp_destination (the warp
 * item's destination map).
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

ADDRESS(0x8001babc, 0x28c)
void menu_show_area_map(void)
{
    s32 n;
    s32 i;
    s32 bytes;
    s32 size = 15;

    n = asset_status.current_area + 721;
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
    map_reveal_visited_rects();
    input_wait_release();
    do {
        do {
            menu_frame_begin();
            menu_draw_revealed_map_rects();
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
            if (asset_status.current_area == 0x19 || asset_status.current_area == 0x1b) {
                primitive_set_poly_ft4_rect(0x98, 0x70, 15, 15, n * 16 + 128, 0x90, size, size);
            } else {
                primitive_set_poly_ft4_rect(cur_avatar_status.pos.vx / 1024 + 72,
                                            0xbc - cur_avatar_status.pos.vz / 1024, 15, 15, n * 16 + 128,
                                            0x90, size, size);
            }
            primitive_buffer_commit_poly_ft4(0x1d);
            menu_draw_backdrop(0x32, 0x1a, 0xdc, 0xb4);
            menu_draw_button_icon(0x80, 0xd6, menu_cancel_button_icon);
            menu_draw_ascii_string(0x8a, 0xd6, "return", 0, 0);
            menu_present_frame();
            i++;
        } while (i < 2);
    } while (!input_read_mark_active());
    input_wait_press();
    input_wait_release();
}

ADDRESS(0x8001bd48, 0x160)
void menu_draw_revealed_map_rects(void)
{
    s32 i;
    MapRect *rect;
    s32 bit;

    for (i = 159; i != -1; i--) {
        rect = map_rects + i;
        if (map_revealed_rects[asset_status.current_area][i / 8] & (bit = 1 << (7 - i % 8))) {
            primitive_buffer_begin_poly_ft4();
            setRGB0(current_poly_ft4, 0x7f, 0x7f, 0x7f);
            current_poly_ft4->tpage = GetTPage(0, 0, 0x3c0, 0x100);
            current_poly_ft4->clut = 0x7806;
            primitive_set_poly_ft4_rect(rect->x + 80, 0xc4 - rect->y - rect->h, rect->w, rect->h,
                                        rect->x, 0xa0 - rect->y - rect->h, rect->w, rect->h);
            primitive_buffer_commit_poly_ft4(0x1e);
        }
    }
}

ADDRESS(0x8001bea8, 0x188)
void map_reveal_visited_rects(void)
{
    s32 i;
    s32 x;
    s32 y;
    s32 x0;
    s32 y0;
    s32 x1;
    s32 y1;
    MapRect *rect;
    s32 bit;

    for (i = 159; i != -1; i--) {
        rect = map_rects + i;
        if (!(map_revealed_rects[asset_status.current_area][i / 8] & (bit = 1 << (7 - i % 8)))) {
            x0 = rect->x / 2;
            y0 = rect->y / 2;
            x1 = x0 + rect->w / 2;
            y1 = y0 + rect->h / 2;
            for (x = x0; x < x1; x++) {
                for (y = y0; y < y1; y++) {
                    if (map_visited_cells[x][y / 8] & (bit = 1 << (7 - y % 8))) {
                        map_revealed_rects[asset_status.current_area][i / 8] |= 1 << (7 - i % 8);
                        x = x1;
                        y = y1;
                    }
                }
            }
        }
    }
}

ADDRESS(0x8001c030, 0x45c)
s32 menu_choose_warp_destination(void)
{
    s32 selected = 0;
    s32 xs[12] = {10, 32, 56, 7, 56, 29, 34, 19, 0, 39, 37, 58};
    s32 ys[12] = {56, 14, 35, 31, 13, 31, 67, 29, 0, 56, 51, 34};
    s32 i;
    s32 bytes;
    s32 n;
    u32 pad;

    if (asset_status.current_area < 12 && asset_status.current_area != 8) {
        selected = asset_status.current_area;
    }
    bytes = cd_archive_entry_extent(6, 0x2f1, 0);
    menu_cd_sectors_left = (bytes + 2047) >> 11;
    menu_cd_read_cursor = menu_cd_read_buffer = (u8 *)memory_allocate(bytes);
    cd_archive_start_async_read(6, 0x2f1);
    menu_cd_read_state = 1;
    do {
        VSync(2);
    } while (menu_cd_read_state == 1);
    tim_upload_images(menu_cd_read_buffer);
    DrawSync(0);
    memory_free((void *)menu_cd_read_buffer);
    menu_cd_read_state = 0;
    input_wait_release();
    for (;;) {
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_draw_item_picture(0x5f);
            primitive_buffer_begin_poly_ft4();
            if (menu_cursor_animation_frame < 48) {
                n = menu_cursor_animation_frame;
            } else {
                n = 0x60 - menu_cursor_animation_frame;
            }
            setRGB0(current_poly_ft4, n - 96, n - 96, n / 2 - 96);
            current_poly_ft4->tpage = 0x1e;
            current_poly_ft4->clut = 0x7d85;
            primitive_set_poly_ft4_rect(selected % 4 * 56 + 40 + xs[selected] * 4 / 5,
                                        0xbc - selected / 4 * 56 - ys[selected] * 4 / 5, 16, 16, 0xa0, 0x80,
                                        16, 16);
            primitive_buffer_commit_poly_ft4(0x1c);
            menu_draw_button_icon(0x5f, 0xd6, menu_confirm_button_icon);
            menu_draw_ascii_string(0x69, 0xd6, "select", 0, 0);
            menu_draw_button_icon(0xa0, 0xd6, menu_cancel_button_icon);
            menu_draw_ascii_string(0xaa, 0xd6, "return", 0, 0);
            menu_present_frame();
        }
        input_wait_brief_release();
        pad = input_read_mark_active();
        if (pad == PADLup) {
            menu_play_sound_cue(0xc);
            selected += 4;
            if (selected == 8) {
                selected = 0;
            } else if (selected >= 12) {
                selected -= 12;
            }
        } else if (pad == PADLdown) {
            menu_play_sound_cue(0xc);
            selected -= 4;
            if (selected == -4) {
                selected = 4;
            } else if (selected < 0) {
                selected += 12;
            }
        } else if (pad == PADLright) {
            menu_play_sound_cue(0xc);
            if (selected == 3 || selected == 7) {
                selected -= 3;
            } else if (selected == 11) {
                selected = 9;
            } else {
                selected++;
            }
        } else if (pad == PADLleft) {
            menu_play_sound_cue(0xc);
            if (selected == 0 || selected == 4) {
                selected += 3;
            } else if (selected == 9) {
                selected = 11;
            } else {
                selected--;
            }
        } else if (pad == menu_confirm_button) {
            menu_play_sound_cue(0xd);
            break;
        } else if (pad == menu_cancel_button) {
            selected = -1;
            menu_play_sound_cue(0xe);
            break;
        }
    }
    input_wait_press();
    input_wait_release();
    return selected;
}
