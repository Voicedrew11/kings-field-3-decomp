/*
 * The menu's primitive buffer: POLY_FT4 and SPRT primitives and draw-mode packets built in the
 * frame's pool.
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

ADDRESS(0x80027414, 0x80)
void primitive_buffer_begin_poly_ft4(void)
{
    current_poly_ft4 = (POLY_FT4 *)scene_display_sys.pool->next;
    SetPolyFT4(current_poly_ft4);
    setRGB0(current_poly_ft4, menu_text_red, menu_text_green, menu_text_blue);
    scene_display_sys.pool->next += sizeof(POLY_FT4);
}

ADDRESS(0x80027494, 0x9c)
void primitive_set_poly_ft4_rect(s16 x, s16 y, s16 w, s16 h, s16 u, s16 v, s16 uw, s16 vh)
{
    setXY4(current_poly_ft4, x, y, x + w, y, x, y + h, x + w, y + h);
    setUV4(current_poly_ft4, u, v, u + uw, v, u, v + vh, u + uw, v + vh);
}

ADDRESS(0x80027530, 0x30)
void primitive_buffer_commit_poly_ft4(s32 depth)
{
    AddPrim((void *)(scene_display_sys.ot + depth), (void *)current_poly_ft4);
}

ADDRESS(0x80027560, 0x80)
void primitive_buffer_begin_sprt(void)
{
    current_sprt = (SPRT *)scene_display_sys.pool->next;
    SetSprt(current_sprt);
    setRGB0(current_sprt, menu_text_red, menu_text_green, menu_text_blue);
    scene_display_sys.pool->next += sizeof(SPRT);
}

ADDRESS(0x800275e0, 0x30)
void primitive_buffer_commit_sprt(s32 depth)
{
    AddPrim((void *)(scene_display_sys.ot + depth), (void *)current_sprt);
}

ADDRESS(0x80027610, 0x78)
void primitive_buffer_add_draw_mode(s32 depth, s16 tpage)
{
    DR_MODE *mode;

    mode = (DR_MODE *)scene_display_sys.pool->next;
    scene_display_sys.pool->next += sizeof(DR_MODE);
    SetDrawMode(mode, 0, 0, tpage, 0);
    AddPrim((void *)(scene_display_sys.ot + depth + 1), (void *)mode);
}
