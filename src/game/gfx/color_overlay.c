/*
 * Part of GAME.EXE object game.display (src/units/game/display.c).
 * Full-screen colour effects: the screen tint, the additive and subtractive
 * colour sums and the zoom screen transition.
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

ADDRESS(0x8003d568, 0xbc)
void render_color_overlay(void)
{
    if (scene_display_sys.tint.mode != 0xff) {
        render_textured_quad(0, 0, 320, 240, 0, 0xa0, 15, 15, 1,
                             ((scene_display_sys.tint.mode & 3) << 5) | 12, 0x7a8d, scene_display_sys.tint.r,
                             scene_display_sys.tint.g, scene_display_sys.tint.b,
                             (scene_display_sys.tint.mode & 0x80) ? 1 : 0x40);
    }
}

ADDRESS(0x8003d624, 0x28)
void render_set_color_overlay(u8 mode, u8 r, u8 g, u8 b)
{
    scene_display_sys.tint.mode = mode;
    scene_display_sys.tint.r = r;
    scene_display_sys.tint.g = g;
    scene_display_sys.tint.b = b;
}

ADDRESS(0x8003d64c, 0x150)
void render_accumulated_color_overlay_additive(void)
{
    if (scene_display_sys.sum[0].count != 0) {
        render_textured_quad(0, 0, 320, 240, 0, 0xa0, 15, 15, 1,
                             ((scene_display_sys.sum[0].mode & 3) << 5) | 12, 0x7a8d,
                             scene_display_sys.sum[0].r / scene_display_sys.sum[0].count,
                             scene_display_sys.sum[0].g / scene_display_sys.sum[0].count,
                             scene_display_sys.sum[0].b / scene_display_sys.sum[0].count, 0x30);
    }
}

ADDRESS(0x8003d79c, 0x150)
void render_accumulated_color_overlay_subtractive(void)
{
    if (scene_display_sys.sum[1].count != 0) {
        render_textured_quad(0, 0, 320, 240, 0, 0xa0, 15, 15, 1,
                             ((scene_display_sys.sum[1].mode & 3) << 5) | 12, 0x7a8d,
                             scene_display_sys.sum[1].r / scene_display_sys.sum[1].count,
                             scene_display_sys.sum[1].g / scene_display_sys.sum[1].count,
                             scene_display_sys.sum[1].b / scene_display_sys.sum[1].count, 0x30);
    }
}

ADDRESS(0x8003d8ec, 0x124)
void accumulate_color_overlay(s32 r, s32 g, s32 b, s32 scale, s32 which)
{
    switch (which) {
    case 1:
        scene_display_sys.sum[0].count++;
        scene_display_sys.sum[0].mode = which;
        scene_display_sys.sum[0].r += (r * scale) >> 12;
        scene_display_sys.sum[0].g += (g * scale) >> 12;
        scene_display_sys.sum[0].b += (b * scale) >> 12;
        break;
    case 2:
        scene_display_sys.sum[1].count++;
        scene_display_sys.sum[1].mode = which;
        scene_display_sys.sum[1].r += (r * scale) >> 12;
        scene_display_sys.sum[1].g += (g * scale) >> 12;
        scene_display_sys.sum[1].b += (b * scale) >> 12;
        break;
    }
}

ADDRESS(0x8003da10, 0xdc)
void set_accumulated_color_overlay(s32 r, s32 g, s32 b, s32 scale, s32 which)
{
    switch (which) {
    case 1:
        scene_display_sys.sum[0].count++;
        scene_display_sys.sum[0].mode = which;
        scene_display_sys.sum[0].r = (r * scale) >> 12;
        scene_display_sys.sum[0].g = (g * scale) >> 12;
        scene_display_sys.sum[0].b = (b * scale) >> 12;
        break;
    case 2:
        scene_display_sys.sum[1].count++;
        scene_display_sys.sum[1].mode = which;
        scene_display_sys.sum[1].r = (r * scale) >> 12;
        scene_display_sys.sum[1].g = (g * scale) >> 12;
        scene_display_sys.sum[1].b = (b * scale) >> 12;
        break;
    }
}

/*
 * The second quad reads the low half of the spilled x straight from its
 * stack slot (`lhu s1,16(sp)`): GAME's compiler revision (docs/toolchain.md).
 */
ADDRESS(0x8003daec, 0x464)
void render_zoom_screen_transition(u8 *rgb, s32 x, s32 y, s32 step)
{
    s32 count;
    u8 r;
    u8 g;
    u8 b;

    count = 32;
    r = rgb[0];
    g = rgb[1];
    b = rgb[2];
    DrawSync(0);
    scene_display_sys.pools[0].end = scene_display_sys.pools[0].base + 0x7400;
    scene_display_sys.pools[1].base = scene_display_sys.pools[0].end;
    scene_display_sys.pools[1].end = scene_display_sys.pools[0].end + 0x7400;
    StoreImage(&menu_transition_rect, (u_long *)scene_display_sys.pools[1].end);
    DrawSync(0);
    MoveImage(&scene_display_sys.draw[scene_display_sys.frame].clip, menu_transition_rect.x,
              menu_transition_rect.y);
    DrawSync(0);
    scene_display_sys.draw[0].isbg = 0;
    scene_display_sys.draw[1].isbg = 0;
    for (;;) {
        POLY_FT4 *p;

        if (count <= 0) {
            break;
        }
        if (step < 0) {
            r -= 4;
            g -= 4;
            b -= 4;
        } else {
            r += 3;
            g += 3;
            b += 3;
        }
        display_begin_frame();
        p = (POLY_FT4 *)scene_display_sys.pool->next;
        scene_display_sys.pool->next += sizeof(POLY_FT4);
        if (scene_display_sys.pool->next > scene_display_sys.pool->end) {
            return;
        }
        scene_display_sys.prim_count++;
        setPolyFT4(p);
        setXYWH(p, 320 - x, 240 - y, x - 128, y * 2 - 240);
        setUVWH(p, 0, 0, 192, 240);
        p->clut = 0;
        p->tpage = GetTPage(2, 0, 320, 0);
        setRGB0(p, r, g, b);
        addPrim(scene_display_sys.ot, p);
        p = (POLY_FT4 *)scene_display_sys.pool->next;
        scene_display_sys.pool->next += sizeof(POLY_FT4);
        if (scene_display_sys.pool->next > scene_display_sys.pool->end) {
            return;
        }
        scene_display_sys.prim_count++;
        setPolyFT4(p);
        setXYWH(p, 192, 240 - y, x - 192, y * 2 - 240);
        setUVWH(p, 0, 0, 128, 240);
        p->clut = 0;
        p->tpage = GetTPage(2, 0, 512, 0);
        setRGB0(p, r, g, b);
        addPrim(scene_display_sys.ot, p);
        count--;
        DrawSync(0);
        display_present_frame();
        x += step * 4;
        y += step * 3;
    }
    scene_display_sys.draw[0].isbg = 1;
    scene_display_sys.draw[1].isbg = 1;
    LoadImage(&menu_transition_rect, (u_long *)scene_display_sys.pools[1].end);
    scene_display_sys.pools[0].end = scene_display_sys.pools[0].base + 0x1a000;
    scene_display_sys.pools[1].base = scene_display_sys.pools[0].end;
    scene_display_sys.pools[1].end = scene_display_sys.pools[0].end + 0x1a000;
    DrawSync(0);
}
