/*
 * Part of GAME.EXE object game.display (src/units/game/display.c).
 * Screen quads and sprites added to the ordering table, the three sliding
 * full-screen panels and func_8003d4ac (render_color_overlay's twin).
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

ADDRESS(0x8003ccfc, 0x1c8)
void render_textured_quad(int x0, int y0, int x1, int y1, u8 u, u8 v, s32 w, s32 h, u8 semi,
                          u16 tpage, u16 clut, u8 r, u8 g, u8 b, s32 z)
{
    POLY_FT4 *p;

    p = (POLY_FT4 *)scene_display_sys.pool->next;
    scene_display_sys.pool->next += sizeof(POLY_FT4);
    if (scene_display_sys.pool->next > scene_display_sys.pool->end) {
        return;
    }
    scene_display_sys.prim_count++;
    setRGB0(p, r, g, b);
    p->tpage = tpage;
    p->clut = clut;
    setUVWH(p, u, v, w, h);
    p->x0 = p->x2 = x0;
    p->x1 = p->x3 = x1;
    p->y0 = p->y1 = y0;
    p->y2 = p->y3 = y1;
    setPolyFT4(p);
    if (semi != 0xff) {
        setSemiTrans(p, 1);
    }
    LINK_PRIM(z, p);
}

ADDRESS(0x8003cec4, 0x178)
void render_gouraud_quad(int x0, int y0, int x1, int y1, u8 semi, u32 *rgb0, u32 *rgb1, u32 *rgb2,
                         u32 *rgb3, s32 z)
{
    POLY_G4 *p;

    p = (POLY_G4 *)scene_display_sys.pool->next;
    scene_display_sys.pool->next += sizeof(POLY_G4);
    if (scene_display_sys.pool->next > scene_display_sys.pool->end) {
        return;
    }
    scene_display_sys.prim_count++;
    *(u32 *)&p->r0 = *rgb0;
    *(u32 *)&p->r1 = *rgb1;
    *(u32 *)&p->r2 = *rgb2;
    *(u32 *)&p->r3 = *rgb3;
    p->x0 = p->x2 = x0;
    p->x1 = p->x3 = x1;
    p->y0 = p->y1 = y0;
    p->y2 = p->y3 = y1;
    setPolyG4(p);
    if (semi != 0xff) {
        setSemiTrans(p, semi);
    }
    LINK_PRIM(z, p);
}

ADDRESS(0x8003d03c, 0x244)
void render_sprite(int x, int y, u8 u, u8 v, u8 w, u8 h, u8 semi, u16 tpage, u16 clut, u8 r,
                   u8 g, u8 b, s32 z)
{
    DR_MODE *mode;
    SPRT *p;

    mode = (DR_MODE *)scene_display_sys.pool->next;
    scene_display_sys.pool->next += sizeof(DR_MODE);
    if (scene_display_sys.pool->next > scene_display_sys.pool->end) {
        return;
    }
    scene_display_sys.prim_count++;
    p = (SPRT *)scene_display_sys.pool->next;
    scene_display_sys.pool->next += sizeof(SPRT);
    if (scene_display_sys.pool->next > scene_display_sys.pool->end) {
        return;
    }
    scene_display_sys.prim_count++;
    p->x0 = x;
    p->y0 = y;
    p->u0 = u;
    p->v0 = v;
    p->r0 = r;
    p->g0 = g;
    p->b0 = b;
    p->clut = clut;
    p->w = w;
    p->h = h;
    SetDrawMode(mode, 0, 1, tpage, 0);
    setSprt(p);
    if (semi != 0xff) {
        setSemiTrans(p, 1);
    }
    LINK_PRIM(z, p);
    LINK_PRIM(z, mode);
}

ADDRESS(0x8003d280, 0x10c)
void render_sliding_panel_primary(void)
{
    s32 y;

    if (cur_avatar_status.collision_lower_clearance < 240) {
        y = cur_avatar_status.collision_lower_clearance + 120;
        if (y < 0) {
            y = 0;
        }
        render_textured_quad(0, 0, 320, 240, 0, 0xa0, 15, 15, 0xff, 0x6c, 0x7a8d, 0x3c, 0x3c, 0x80, 0x1fff);
        render_textured_quad(0, y, 320, 240, 0, 0xb0, 15, 15, 1, 0x2c, 0x7a8d, 0x3c, 0x3c, 0x80, 0x40);
    }
}

ADDRESS(0x8003d38c, 0x90)
void render_sliding_panel_secondary(void)
{
    s32 y;

    if (cur_avatar_status.collision_upper_clearance < 240) {
        y = cur_avatar_status.collision_upper_clearance + 120;
        if (y < 0) {
            y = 0;
        }
        render_textured_quad(0, y, 320, 240, 0x10, 0xa0, 15, 15, 1, 0x2c, 0x7a8d, 0x3c, 0x3c, 0x3c, 0x40);
    }
}

ADDRESS(0x8003d41c, 0x90)
void render_sliding_panel_tertiary(void)
{
    s32 y;

    if (cur_avatar_status.collision_second_upper_clearance < 240) {
        y = cur_avatar_status.collision_second_upper_clearance + 120;
        if (y < 0) {
            y = 0;
        }
        render_textured_quad(0, y, 320, 240, 0x10, 0xb0, 15, 15, 1, 0x2c, 0x7a8d, 0x3c, 0x3c, 0x3c, 0x40);
    }
}

/* Same body as render_color_overlay; retail keeps both. */

ADDRESS(0x8003d4ac, 0xbc)
void func_8003d4ac(void)
{
    if (scene_display_sys.tint.mode != 0xff) {
        render_textured_quad(0, 0, 320, 240, 0, 0xa0, 15, 15, 1,
                             ((scene_display_sys.tint.mode & 3) << 5) | 12, 0x7a8d, scene_display_sys.tint.r,
                             scene_display_sys.tint.g, scene_display_sys.tint.b,
                             (scene_display_sys.tint.mode & 0x80) ? 1 : 0x40);
    }
}
