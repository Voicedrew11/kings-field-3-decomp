/*
 * Part of GAME.EXE object game.display (src/units/game/display.c).
 * The loading screen: LOAD.MSG drawn with quads straight from the frame's work
 * area (render_textured_quad_immediate), and its fade.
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

ADDRESS(0x8003c868, 0x100)
void render_textured_quad_immediate(int x0, int y0, int x1, int y1, u8 u, u8 v, s32 w, s32 h, u8 semi,
                                    u16 tpage, u16 clut, u8 r, u8 g, u8 b)
{
    POLY_FT4 *p;

    p = (POLY_FT4 *)(scene_display_sys.buffer + scene_display_sys.frame * 160);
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
    DrawPrim((void *)p);
}

ADDRESS(0x8003c968, 0x74)
void loading_screen_draw_quad(u8 level, u8 inset)
{
    render_textured_quad_immediate(inset + 60, inset + 20, 260 - inset, 220 - inset, 0, 0, 200, 200, 0xff,
                                   0x1f, 0x723c, level, level, level);
}

ADDRESS(0x8003c9dc, 0x1ec)
void loading_screen_show(void)
{
    char name[64];
    CdlFILE file;
    u_char result[8];
    s32 i;
    s32 sync;

    strcpy(name, "\\LOAD.MSG;1");
    if (CdSearchFile(&file, name) == 0) {
        PutDispEnv(&scene_display_sys.disp[1]);
        PutDrawEnv(&scene_display_sys.draw[1]);
        SetDispMask(1);
        return;
    }
    file.size = (file.size + 2047) & ~2047;
    for (i = 0; i < 50; i++) {
        CdControl(CdlSetloc, (u_char *)&file.pos, 0);
        CdRead(file.size >> 11, (u_long *)scene_display_sys.buffer, CdlModeSpeed);
        while ((sync = CdReadSync(1, result)) > 0) {
        }
        if (sync == 0) {
            i = 100;
        }
    }
    tim_upload_images(scene_display_sys.buffer);
    render_textured_quad_immediate(100, 30, 220, 150, 0, 0, 120, 120, 0xff, 0x1f, 0x723c, 0x58, 0x58, 0x58);
    render_textured_quad_immediate(96, 160, 224, 184, 0, 120, 128, 24, 0xff, 0x1f, 0x727c, 0x58, 0x58, 0x58);
    DrawSync(0);
    VSync(0);
    PutDispEnv(&scene_display_sys.disp[1]);
    PutDrawEnv(&scene_display_sys.draw[1]);
    SetDispMask(1);
    scene_display_sys.fade_level = 0;
    scene_display_sys.fade_hold = 0;
}

ADDRESS(0x8003cbc8, 0x134)
void loading_screen_update_fade(void)
{
    u8 level;

    if (scene_display_sys.fade_hold != 0) {
        if (scene_display_sys.fade_level == 0) {
            scene_display_sys.fade_level = 0xff;
            scene_display_sys.fade_hold--;
        } else {
            scene_display_sys.fade_level--;
        }
    } else if (scene_display_sys.fade_level != 0) {
        level = scene_display_sys.fade_level >> 1;
        scene_display_sys.frame = scene_display_sys.frame == 0;
        PutDispEnv(&scene_display_sys.disp[scene_display_sys.frame]);
        PutDrawEnv(&scene_display_sys.draw[scene_display_sys.frame]);
        loading_screen_draw_quad(level, level >> 1);
        loading_screen_draw_quad(level >> 1, level >> 2);
        DrawSync(0);
        VSync(0);
        scene_display_sys.fade_level--;
    }
}
