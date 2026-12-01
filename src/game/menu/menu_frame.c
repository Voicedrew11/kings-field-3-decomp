/*
 * The menu's frames: begin and present a frame, enter and leave the menu's display state.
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

ADDRESS(0x80026fe4, 0x114)
void menu_frame_begin(void)
{
    scene_display_sys.frame = scene_display_sys.frame == 0;
    scene_display_sys.pool = &scene_display_sys.pools[scene_display_sys.frame];
    scene_display_sys.ot = scene_display_sys.ot_buffer[scene_display_sys.frame];
    ClearOTagR(scene_display_sys.ot, OT_LENGTH);
    scene_display_sys.pool->next = scene_display_sys.pool->base;
    if (scene_display_sys.frame == 1) {
        menu_frame_upload_rect.x = 0;
        menu_frame_upload_rect.y = 0xf0;
    } else {
        menu_frame_upload_rect.x = 0;
        menu_frame_upload_rect.y = 0;
    }
    if (++menu_cursor_animation_frame == 0x60) {
        menu_cursor_animation_frame = 0;
    }
    if (menu_cursor_animation_state == 0) {
        menu_cursor_animation_frame = 0x30;
        menu_cursor_animation_state = -1;
    }
    if (++menu_option_pulse_frame == 0x60) {
        menu_option_pulse_frame = 0;
    }
}

ADDRESS(0x800270f8, 0xa0)
void menu_present_frame(void)
{
    DrawSync(0);
    VSync(0);
    PutDispEnv(&scene_display_sys.disp[scene_display_sys.frame]);
    PutDrawEnv(&scene_display_sys.draw[scene_display_sys.frame]);
    LoadImage(&menu_frame_upload_rect, (u_long *)menu_frame_upload_pixels);
    DrawOTag(scene_display_sys.ot + OT_LENGTH - 1);
}

ADDRESS(0x80027198, 0x178)
void menu_enter_display_state(void)
{
    RECT rect;

    pool_release_all();
    scene_display_sys.draw[0].isbg = 0;
    scene_display_sys.draw[0].dfe = 0;
    scene_display_sys.draw[1].isbg = 0;
    scene_display_sys.draw[1].dfe = 0;
    menu_saved_primitive_buffer_0 = scene_display_sys.pools[0];
    menu_saved_primitive_buffer_1 = scene_display_sys.pools[1];
    scene_display_sys.pools[1].base = scene_display_sys.pools[0].end = scene_display_sys.pools[0].base
        + 0x7400;
    menu_frame_upload_pixels = scene_display_sys.pools[1].end = scene_display_sys.pools[1].base + 0x7400;
    if (scene_display_sys.frame == 1) {
        menu_frame_upload_rect.x = 0;
        menu_frame_upload_rect.y = 0xf0;
    } else {
        menu_frame_upload_rect.x = 0;
        menu_frame_upload_rect.y = 0;
    }
    menu_frame_upload_rect.w = 0x140;
    menu_frame_upload_rect.h = 0xf0;
    StoreImage(&menu_frame_upload_rect, (u_long *)menu_frame_upload_pixels);
    DrawSync(0);
    menu_saved_bgm_volume = cur_avatar_status.bgm_volume;
    menu_apply_display_colors();
    if (cur_avatar_status.button_style < 2) {
        menu_confirm_button = 0x20;
        menu_cancel_button = 0x40;
        menu_confirm_button_icon = 1;
        menu_cancel_button_icon = 3;
    } else {
        menu_confirm_button = 0x40;
        menu_cancel_button = 0x20;
        menu_confirm_button_icon = 3;
        menu_cancel_button_icon = 1;
    }
}

ADDRESS(0x80027310, 0x104)
void menu_exit_display_state(s32 mode)
{
    scene_display_sys.pools[0] = menu_saved_primitive_buffer_0;
    scene_display_sys.pools[1] = menu_saved_primitive_buffer_1;
    scene_display_sys.draw[0].isbg = 1;
    scene_display_sys.draw[0].dfe = 1;
    scene_display_sys.draw[1].isbg = 1;
    scene_display_sys.draw[1].dfe = 1;
    if (mode == 1) {
        audio_stop_sequence();
    } else if ((cur_avatar_status.bgm_volume != 0 && menu_saved_bgm_volume == 0) ||
               (cur_avatar_status.bgm_volume == 0 && menu_saved_bgm_volume != 0)) {
        if (cur_avatar_status.bgm_volume == 0) {
            audio_stop_sequence();
        } else {
            audio_start_sequence();
        }
    }
}
