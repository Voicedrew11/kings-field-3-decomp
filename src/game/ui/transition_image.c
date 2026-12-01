/*
 * Part of GAME.EXE object game.display (src/units/game/display.c).
 * Full-screen picture transitions (fade, show a TIM between fades), after
 * map_placed_expand_sources and tim_upload_images.
 */
#include <kf/lib/address.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <psyq/sdk.h>
#include <game/core/data.h>
#include <game/gfx/render.h>
#include <INLINE.H>
#include <psyq/cd.h>
#include <psyq/libc.h>
#include <GTEMAC.H>
#include <kf/lib/null.h>
#include <game/sound/sound.h>
#include <game/actor/actor.h>
#include <game/map_object/map_object.h>
#include <stdarg.h>
#include <MALLOC.H>
#include <RAND.H>
#include <game/cd/cd.h>
#include <game/player/player.h>

ADDRESS(0x80043a08, 0x130)
void map_placed_expand_sources(MapPlacedSource *spawn)
{
    MapPlacedEntry *placed;
    s32 i;

    placed = map_placed_entries;
    for (i = 127; i != -1; i--) {
        if (spawn->model_index != 0xffff) {
            placed->model_index = spawn->model_index;
            placed->layer_mask = spawn->layer_mask;
            placed->frame_count = spawn->frame_count;
            placed->frame_period = spawn->frame_period;
            placed->pos.vx = (spawn->cell_x << 11) + spawn->dx;
            placed->pos.vz = (spawn->cell_z << 11) + spawn->dz;
            placed->pos.vy = collision_sample_map_layer_height(placed->layer_mask, placed->pos.vx,
                                                               placed->pos.vz, 0, 0)
                + spawn->dy;
            placed->frame_index = (rand() * placed->frame_count) >> 15;
        } else {
            placed->model_index = 0xffff;
        }
        placed++;
        spawn++;
    }
}

ADDRESS(0x80043b38, 0x80)
void tim_upload_images(u8 *file)
{
    TIM_IMAGE tim;
    u_long unused[128];

    OpenTIM((u_long *)file);
    while (ReadTIM(&tim) != NULL) {
        if (tim.paddr != NULL) {
            LoadImage(tim.prect, tim.paddr);
            DrawSync(0);
        }
        if (tim.caddr != NULL) {
            LoadImage(tim.crect, tim.caddr);
            DrawSync(0);
        }
    }
}

/* Fades a full-screen picture by step per frame from level (0..120) over the
 * saved screen. Returns the level when a button was pressed after all were
 * released, -1 when one was held throughout, -2 when the fade ended first. */

ADDRESS(0x80043bb8, 0x61c)
s32 menu_fade_transition(s32 level, s32 step)
{
    POLY_FT4 *p;
    s32 result;
    u32 pad;
    s32 dim;

    result = -1;
    for (;;) {
        display_begin_frame();
        p = (POLY_FT4 *)scene_display_sys.pool->next;
        scene_display_sys.pool->next += sizeof(POLY_FT4);
        dim = 128 - (level >> 1);
        if (scene_display_sys.pool->next > scene_display_sys.pool->end) {
            return KF_VALUELESS;
        }
        scene_display_sys.prim_count++;
        setPolyFT4(p);
        setSemiTrans(p, 1);
        setXYWH(p, 32, 32, 256, 208);
        setUVWH(p, 0, 0, 255, 208);
        p->clut = GetClut(96, 480);
        p->tpage = GetTPage(0, 1, 960, 256);
        setRGB0(p, level, level, level);
        addPrim(scene_display_sys.ot, p);
        p = (POLY_FT4 *)scene_display_sys.pool->next;
        scene_display_sys.pool->next += sizeof(POLY_FT4);
        if (scene_display_sys.pool->next > scene_display_sys.pool->end) {
            return KF_VALUELESS;
        }
        scene_display_sys.prim_count++;
        setPolyFT4(p);
        setSemiTrans(p, 1);
        setXYWH(p, 33, 33, 256, 208);
        setUVWH(p, 0, 0, 255, 208);
        p->clut = GetClut(96, 480);
        p->tpage = GetTPage(0, 2, 960, 256);
        setRGB0(p, level, level, level);
        addPrim(scene_display_sys.ot, p);
        p = (POLY_FT4 *)scene_display_sys.pool->next;
        scene_display_sys.pool->next += sizeof(POLY_FT4);
        if (scene_display_sys.pool->next > scene_display_sys.pool->end) {
            return KF_VALUELESS;
        }
        scene_display_sys.prim_count++;
        setPolyFT4(p);
        setXYWH(p, 0, 0, 192, 240);
        setUVWH(p, 0, 0, 192, 240);
        p->clut = 0;
        p->tpage = GetTPage(2, 0, 320, 0);
        setRGB0(p, dim, dim, dim);
        addPrim(scene_display_sys.ot, p);
        p = (POLY_FT4 *)scene_display_sys.pool->next;
        scene_display_sys.pool->next += sizeof(POLY_FT4);
        if (scene_display_sys.pool->next > scene_display_sys.pool->end) {
            return KF_VALUELESS;
        }
        scene_display_sys.prim_count++;
        setPolyFT4(p);
        setXYWH(p, 192, 0, 128, 240);
        setUVWH(p, 0, 0, 128, 240);
        p->clut = 0;
        p->tpage = GetTPage(2, 0, 512, 0);
        setRGB0(p, dim, dim, dim);
        addPrim(scene_display_sys.ot, p);
        level += step;
        DrawSync(0);
        display_present_frame();
        if (level <= 0 || level >= 120) {
            break;
        }
        pad = PadRead(1);
        if (result == -1) {
            if (pad == 0) {
                result = -2;
            }
        } else if (pad != 0) {
            DrawSync(0);
            if (pad & action_button_masks[7]) {
                cur_avatar_status.pad_buttons |= action_button_masks[7];
            } else if (pad != 0) {
                cur_avatar_status.pad_buttons &= ~action_button_masks[7];
            }
            return level;
        }
    }
    DrawSync(0);
    if (pad & action_button_masks[7]) {
        cur_avatar_status.pad_buttons |= action_button_masks[7];
    } else if (pad != 0) {
        cur_avatar_status.pad_buttons &= ~action_button_masks[7];
    }
    return result;
}

/* Shows TIM entry `entry` of file `file` between a fade in and a fade out over
 * the saved screen; a button press cuts the wait short. */

ADDRESS(0x800441d4, 0x1f4)
void menu_show_transition_image(u16 file, u16 entry)
{
    s32 level;
    u32 pad;

    DrawSync(0);
    cd_archive_read(file, entry, scene_display_sys.buffer);
    ClearImage(&menu_transition_image_rect, 0, 0, 0);
    DrawSync(0);
    tim_upload_images(scene_display_sys.buffer);
    DrawSync(0);
    scene_display_sys.pools[0].end = scene_display_sys.pools[0].base + 0x7400;
    scene_display_sys.pools[1].base = scene_display_sys.pools[0].end;
    scene_display_sys.pools[1].end = scene_display_sys.pools[0].end + 0x7400;
    StoreImage(&menu_transition_rect, (u_long *)scene_display_sys.pools[1].end);
    DrawSync(0);
    MoveImage(&scene_display_sys.draw[scene_display_sys.frame].clip, menu_transition_rect.x,
              menu_transition_rect.y);
    DrawSync(0);
    level = menu_fade_transition(0, 12);
    if (level < 0) {
        for (;;) {
            pad = PadRead(1);
            if (level == -1) {
                if (pad == 0) {
                    level = -2;
                }
            } else if (pad != 0) {
                break;
            }
        }
        if (pad & action_button_masks[7]) {
            cur_avatar_status.pad_buttons |= action_button_masks[7];
        } else if (pad != 0) {
            cur_avatar_status.pad_buttons &= ~action_button_masks[7];
        }
        level = 80;
    }
    menu_fade_transition(level, -12);
    LoadImage(&menu_transition_rect, (u_long *)scene_display_sys.pools[1].end);
    scene_display_sys.pools[0].end = scene_display_sys.pools[0].base + 0x1a000;
    scene_display_sys.pools[1].base = scene_display_sys.pools[0].end;
    scene_display_sys.pools[1].end = scene_display_sys.pools[0].end + 0x1a000;
}
