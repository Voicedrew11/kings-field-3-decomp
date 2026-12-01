/*
 * Menu input: polling a choice and moving a list cursor.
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

ADDRESS(0x800221e8, 0x114)
s32 menu_poll_choice_input(s32 selected, s32 last, s32 *chosen, s32 *confirmed, s32 *result)
{
    u32 pad;

    *chosen = -1;
    *confirmed = 0;
    input_wait_brief_release();
    pad = input_read_mark_active();
    if (pad & PADLup) {
        menu_cursor_animation_state = 0;
        menu_play_sound_cue(0xc);
        if (selected == 0) {
            selected = last;
        } else {
            selected--;
        }
    } else if (pad & PADLdown) {
        menu_cursor_animation_state = 0;
        menu_play_sound_cue(0xc);
        if (selected == last) {
            selected = 0;
        } else {
            selected++;
        }
    } else if (pad & menu_confirm_button) {
        menu_play_sound_cue(0xd);
        *confirmed = 1;
        *chosen = selected;
    } else if (pad & menu_cancel_button) {
        menu_play_sound_cue(0xe);
        *result = -1;
    }
    return selected;
}

ADDRESS(0x800222fc, 0x4f0)
u32 menu_update_list_input(MenuList *list, u8 *ids, s32 *confirmed, s32 *result, s32 mode)
{
    u32 price;
    u8 count;
    u32 pad;
    s32 next;

    if (mode == 1) {
        price = list->values[list->cursor];
    }
    if (mode != 0) {
        count = list->counts[list->cursor];
    }
    *confirmed = 0;
    input_wait_brief_release();
    pad = input_read_mark_active();
    if (list->count == 0) {
        if (pad != 0) {
            menu_play_sound_cue(0xe);
            *result = -1;
        }
    } else if (pad & PADLup) {
        menu_play_sound_cue(0xc);
        if (list->cursor != 0) {
            list->cursor--;
            if (list->row == 0) {
                list->first--;
            } else {
                list->row--;
            }
        } else {
            list->cursor = list->count - 1;
            if (list->count < list->rows) {
                list->first = 0;
                list->row = list->count - 1;
            } else {
                list->first = list->count - list->rows;
                list->row = list->rows - 1;
            }
        }
        if (ids != 0) {
            menu_request_item_model(ids[list->cursor]);
        }
    } else if (pad & PADLdown) {
        menu_play_sound_cue(0xc);
        if (list->cursor < list->count - 1) {
            list->cursor++;
            if (list->row == list->rows - 1) {
                list->first++;
            } else {
                list->row++;
            }
        } else {
            list->cursor = 0;
            list->first = 0;
            list->row = 0;
        }
        if (ids != 0) {
            menu_request_item_model(ids[list->cursor]);
        }
    } else if (pad & PADLright) {
        if (mode == 1) {
            if ((u32)cur_avatar_status.gold < (menu_item_quantity + 1) * price
                || (next = count + 1) + menu_item_quantity >= 100) {
                goto refuse;
            }
        } else if (mode == 2) {
            if (count < menu_item_quantity + 1) {
                goto refuse;
            }
        } else {
            goto debug;
        }
        menu_play_sound_cue(0xc);
        menu_item_quantity++;
        goto debug;
    refuse:
        menu_play_sound_cue(0xe);
    } else if (pad & PADLleft) {
        if (mode != 0 && menu_item_quantity >= 2) {
            menu_play_sound_cue(0xc);
            menu_item_quantity--;
        }
    } else if (pad & menu_confirm_button) {
        *confirmed = 1;
    } else if (pad & menu_cancel_button) {
        menu_play_sound_cue(0xe);
        *result = -1;
    }
debug:
    if (pad & PADselect) {
        if (pad & PADR1) {
            menu_item_preview_rotation.vx += 32;
        }
        if (pad & PADR2) {
            menu_item_preview_rotation.vx -= 32;
        }
        if (pad & PADL1) {
            menu_item_preview_rotation.vz += 32;
        }
        if (pad & PADL2) {
            menu_item_preview_rotation.vz -= 32;
        }
        if (pad & PADRup) {
            menu_item_preview_rotation_step++;
        }
        if (pad & PADRleft) {
            menu_item_preview_rotation_step--;
        }
    }
    if (pad & PADstart) {
        if (pad & PADR1) {
            menu_item_preview_translation.vx += 32;
        }
        if (pad & PADR2) {
            menu_item_preview_translation.vx -= 32;
        }
        if (pad & PADL1) {
            menu_item_preview_translation.vy += 32;
        }
        if (pad & PADL2) {
            menu_item_preview_translation.vy -= 32;
        }
        if (pad & PADRup) {
            menu_item_preview_translation.vz += 32;
        }
        if ((pad & PADRleft) && menu_item_preview_translation.vz > 640) {
            menu_item_preview_translation.vz -= 32;
        }
    }
    if ((pad & PADselect) || (pad & PADstart)) {
        input_press_pending = 0;
        VSync(2);
    }
    return pad;
}
