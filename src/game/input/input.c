/*
 * Pad helpers: read a press and wait for a release or a press.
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

ADDRESS(0x800279a4, 0x34)
s32 input_read_mark_active(void)
{
    u16 pad;

    pad = PadRead(1);
    if (pad != 0) {
        input_press_pending = 1;
    }
    return pad;
}

ADDRESS(0x800279d8, 0x68)
void input_wait_brief_release(void)
{
    s32 i;

    i = 0;
    if (input_press_pending == 1) {
        input_press_pending = 0;
        while ((u16)PadRead(1) != 0) {
            if (i++ < 8) {
                VSync(0);
            } else {
                menu_cursor_animation_frame = 0;
                break;
            }
        }
    }
}

ADDRESS(0x80027a40, 0x30)
void input_wait_release(void)
{
    input_press_pending = 0;
    while ((u16)PadRead(1) != 0) {
    }
}

ADDRESS(0x80027a70, 0x2c)
void input_wait_press(void)
{
    while ((u16)PadRead(1) == 0) {
    }
}
