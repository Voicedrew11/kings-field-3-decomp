/*
 * Menu lists (set-up, cursor), number formatting and the menu's sound cues.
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

ADDRESS(0x80027688, 0xa0)
void menu_list_init(MenuList *list, s32 page, s32 button)
{
    u8 *src;
    u8 *dst;
    s32 i;

    dst = list->title;
    src = (&menu_window_layouts[page * 9])[button + 1].text;
    list->title_x = 0x1f;
    list->title_y = 0x20;
    for (i = 0; i < 16; i++) {
        *dst++ = *src++;
    }
    list->x = 0x1b;
    list->y = 0x93;
    list->count = 0;
    list->rows = 3;
    list->first = 0;
    list->cursor = 0;
    list->row = 0;
    list->glyphs_per_entry = 0x18;
    menu_item_quantity = 1;
}

ADDRESS(0x80027728, 0x98)
void menu_list_set_cursor(MenuList *list, u8 cursor)
{
    if (list->count != 0) {
        if (cursor > list->count - 1) {
            cursor = list->count - 1;
        }
        list->cursor = cursor;
        if (list->count - list->cursor < list->rows) {
            if (list->count < list->rows) {
                list->first = 0;
                list->row = list->cursor;
            } else {
                list->first = list->count - list->rows;
                list->row = list->cursor - list->first;
            }
        } else {
            list->first = cursor;
            list->row = 0;
        }
    }
}

ADDRESS(0x800277c0, 0x16c)
void menu_format_number(s32 value, s32 digits, s32 arg2, s32 arg3, u8 *out)
{
    s32 i;
    u8 fill;
    u8 *cursor;
    s16 frame_reserve[4]; /* unreferenced; reproduces retail's 8-byte frame slot */

    if (arg3 == 1 || arg3 == 2) {
        digits++;
    } else if (arg3 == 3 || arg3 == 5) {
        digits += 2;
    } else if (arg3 == 4) {
        digits += 3;
    }

    i = 0;
    fill = arg2 == 0 ? 10 : 0;
    if (digits > 0) {
        cursor = out;
        do {
            *cursor++ = fill;
            i++;
        } while (i < digits);
    }
    out[digits] = 0xff;

    if (arg3 == 1) {
        out[0] = 0x13;
    } else if (arg3 == 2) {
        out[digits - 1] = 0xd;
        digits--;
    } else if (arg3 == 3) {
        out[0] = 0xf;
        out[1] = 0x10;
    } else if (arg3 == 4) {
        out[0] = 0xc;
        out[1] = 0x12;
        out[2] = 0x10;
    } else if (arg3 == 5) {
        out[0] = 0xe;
        out[1] = 0x11;
    }

    for (i = digits - 1; i > -1; i--) {
        out[i] = value % 10;
        value /= 10;
        if (value == 0) {
            i = -1;
        }
    }
}

ADDRESS(0x8002792c, 0x78)
void menu_play_sound_cue(s32 se)
{
    if (se == 12 || se == 13 || se == 14) {
        audio_key_on(se, 0x38, 0x38, 0);
    } else if (se == 9) {
        audio_key_on(9, 0, 0x48, 0);
        VSync(0);
        VSync(0);
        audio_key_on(9, 0x48, 0, 0);
    }
}
