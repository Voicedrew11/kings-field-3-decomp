/*
 * The menu's text and panels: panel sprites, glyph, number and ASCII strings, button icons,
 * nine-slice panels and the backdrop.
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

ADDRESS(0x80025f38, 0xe8)
void menu_blit_panel_sprite(MenuSpriteDef *frame, MenuGlyphString *text)
{
    primitive_buffer_begin_poly_ft4();
    setRGB0(current_poly_ft4, menu_sprite_shade, menu_sprite_shade, menu_sprite_shade);
    current_poly_ft4->tpage = frame->tpage;
    current_poly_ft4->clut = frame->clut;
    primitive_set_poly_ft4_rect(text->x - 6, text->y - 6, frame->width, frame->height, frame->u, frame->v,
                                frame->width, frame->height);
    SetSemiTrans((void *)current_poly_ft4, cur_avatar_status.panel_translucent);
    primitive_buffer_commit_poly_ft4(0x32);
}

ADDRESS(0x80026020, 0x138)
void menu_blit_panel_sprite_pulsing(MenuSpriteDef *frame, MenuGlyphString *text, s32 shade)
{
    s32 bright;
    s32 blue;

    if (shade < 48) {
        bright = shade + menu_sprite_shade;
        blue = shade / 2 + menu_sprite_shade;
    } else {
        bright = 95 - shade + menu_sprite_shade;
        blue = 47 - shade / 2 + menu_sprite_shade;
    }
    primitive_buffer_begin_poly_ft4();
    setRGB0(current_poly_ft4, bright, bright, blue);
    current_poly_ft4->tpage = frame->tpage;
    current_poly_ft4->clut = frame->clut;
    primitive_set_poly_ft4_rect(text->x - 6, text->y - 6, frame->width, frame->height, frame->u, frame->v,
                                frame->width, frame->height);
    SetSemiTrans((void *)current_poly_ft4, cur_avatar_status.panel_translucent);
    primitive_buffer_commit_poly_ft4(0x32);
}

ADDRESS(0x80026158, 0x84)
void menu_draw_string_dimmed(MenuSpriteDef *font, MenuGlyphString *text)
{
    s32 r;
    s32 g;
    s32 b;

    r = menu_text_red;
    g = menu_text_green;
    b = menu_text_blue;
    if (cur_avatar_status.panel_translucent == 0) {
        menu_text_red = 0x47;
        menu_text_green = 0x47;
        menu_text_blue = 0x57;
    } else {
        menu_text_red = 0x57;
        menu_text_green = 0x57;
    }
    menu_draw_string(font, text);
    menu_text_red = r;
    menu_text_green = g;
    menu_text_blue = b;
}

ADDRESS(0x800261dc, 0x190)
void menu_draw_string(MenuSpriteDef *font, MenuGlyphString *text)
{
    u8 *c;
    s32 dx;
    s32 u;
    s32 v;
    s32 ch;

    primitive_buffer_add_draw_mode(3, font->tpage);
    c = text->text;
    if (*c == 0xff) {
        return;
    }
    dx = 0;
    do {
        primitive_buffer_begin_sprt();
        current_sprt->clut = font->clut;
        current_sprt->x0 = text->x + dx - 1;
        current_sprt->y0 = text->y - 1;
        current_sprt->w = font->width;
        current_sprt->h = font->height;
        ch = *c;
        u = (ch & 0xf) * 8;
        v = (ch >> 4) * 15;
        current_sprt->u0 = u;
        current_sprt->v0 = v;
        primitive_buffer_commit_sprt(2);
        c++;
        primitive_buffer_begin_sprt();
        setRGB0(current_sprt, menu_text_shadow_shade, menu_text_shadow_shade, menu_text_shadow_shade);
        current_sprt->clut = font->clut;
        current_sprt->x0 = text->x + dx;
        current_sprt->y0 = text->y;
        current_sprt->w = font->width;
        current_sprt->h = font->height;
        current_sprt->u0 = u;
        current_sprt->v0 = v;
        primitive_buffer_commit_sprt(3);
        dx += 7;
    } while (*c != 0xff);
}

ADDRESS(0x8002636c, 0x204)
void menu_draw_number(MenuSpriteDef *font, MenuGlyphString *text)
{
    u8 *c;
    s32 dx;

    primitive_buffer_add_draw_mode(3, font->tpage);
    c = text->text;
    if (*c == 0xff) {
        return;
    }
    dx = 0;
    do {
        primitive_buffer_begin_sprt();
        current_sprt->clut = font->clut;
        current_sprt->x0 = text->x + dx - 1;
        current_sprt->y0 = text->y - 1;
        current_sprt->w = font->width;
        current_sprt->h = font->height;
        if (*c < 11) {
            current_sprt->u0 = font->u;
            current_sprt->v0 = *c * 15;
        } else {
            current_sprt->u0 = font->u + 7;
            current_sprt->v0 = (*c - 11) * 15;
        }
        primitive_buffer_commit_sprt(2);
        primitive_buffer_begin_sprt();
        setRGB0(current_sprt, menu_text_shadow_shade, menu_text_shadow_shade, menu_text_shadow_shade);
        current_sprt->clut = font->clut;
        current_sprt->x0 = text->x + dx;
        current_sprt->y0 = text->y;
        current_sprt->w = font->width;
        current_sprt->h = font->height;
        if (*c < 11) {
            current_sprt->u0 = font->u;
            current_sprt->v0 = *c * 15;
        } else {
            current_sprt->u0 = font->u + 7;
            current_sprt->v0 = (*c - 11) * 15;
        }
        primitive_buffer_commit_sprt(3);
        c++;
        dx += 7;
    } while (*c != 0xff);
}

/*
 * `level = 0` comes before the font call, so level lives across it and is
 * allocated a saved register (retail's $s0 for level and shade).
 */
ADDRESS(0x80026570, 0x224)
void menu_draw_ascii_string(s32 x, s32 y, char *text, s32 shadow, s32 row)
{
    MenuSpriteDef *font;
    s32 level;
    s32 shade;
    s32 v;

    font = &menu_sprite_defs[2];
    v = row != 0 ? 16 : 0;
    level = 0;
    primitive_buffer_add_draw_mode(6, font->tpage);
    if (cur_avatar_status.brightness > 128) {
        level = (cur_avatar_status.brightness - 128) / 2;
    }
    shade = level + 112;
    for (;;) {
        if (*text == 0) {
            return;
        }
        primitive_buffer_begin_sprt();
        if (shadow == 0) {
            setRGB0(current_sprt, shade, shade, shade);
        }
        current_sprt->clut = font->clut;
        if (shadow == 0) {
            current_sprt->x0 = x;
            current_sprt->y0 = y;
        } else {
            current_sprt->x0 = x - 1;
            current_sprt->y0 = y - 1;
        }
        current_sprt->w = font->width;
        current_sprt->h = font->height;
        current_sprt->u0 = font->u + (*text - 'a') * font->width;
        current_sprt->v0 = font->v + v;
        primitive_buffer_commit_sprt(5);
        if (shadow != 0) {
            primitive_buffer_begin_sprt();
            setRGB0(current_sprt, menu_text_shadow_shade, menu_text_shadow_shade, menu_text_shadow_shade);
            current_sprt->clut = font->clut;
            current_sprt->x0 = x;
            current_sprt->y0 = y;
            current_sprt->w = font->width;
            current_sprt->h = font->height;
            current_sprt->u0 = font->u + (*text - 'a') * font->width;
            current_sprt->v0 = font->v + v;
            primitive_buffer_commit_sprt(6);
        }
        text++;
        x += 8;
    }
}

/* As menu_draw_ascii_string: level is cleared before the font call ($s2, shared with dx). */
ADDRESS(0x80026794, 0x22c)
void menu_draw_small_glyph_string(MenuGlyphString *text, s32 shadow)
{
    MenuSpriteDef *font;
    u8 *c;
    s32 level;
    s32 dx;
    s32 shade;

    font = &menu_sprite_defs[2];
    level = 0;
    primitive_buffer_add_draw_mode(6, font->tpage);
    if (cur_avatar_status.brightness > 128) {
        level = (cur_avatar_status.brightness - 128) / 2;
    }
    c = text->text;
    if (*c == 0xff) {
        return;
    }
    shade = level + 112;
    dx = 0;
    do {
        primitive_buffer_begin_sprt();
        if (shadow == 0) {
            setRGB0(current_sprt, shade, shade, shade);
        }
        current_sprt->clut = font->clut;
        if (shadow == 0) {
            current_sprt->x0 = text->x + dx;
            current_sprt->y0 = text->y;
        } else {
            current_sprt->x0 = text->x + dx - 1;
            current_sprt->y0 = text->y - 1;
        }
        current_sprt->w = font->width;
        current_sprt->h = font->height;
        current_sprt->u0 = font->u + *c * 8;
        current_sprt->v0 = font->v + 8;
        primitive_buffer_commit_sprt(5);
        if (shadow != 0) {
            primitive_buffer_begin_sprt();
            setRGB0(current_sprt, menu_text_shadow_shade, menu_text_shadow_shade, menu_text_shadow_shade);
            current_sprt->clut = font->clut;
            current_sprt->x0 = text->x + dx;
            current_sprt->y0 = text->y;
            current_sprt->w = font->width;
            current_sprt->h = font->height;
            current_sprt->u0 = font->u + *c * 8;
            current_sprt->v0 = font->v + 8;
            primitive_buffer_commit_sprt(6);
        }
        c++;
        dx += 7;
    } while (*c != 0xff);
}

ADDRESS(0x800269c0, 0x10c)
void menu_draw_button_icon(s32 x, s32 y, s32 value)
{
    s32 shade;

    primitive_buffer_add_draw_mode(6, menu_sprite_defs[6].tpage);
    shade = 0;
    primitive_buffer_begin_sprt();
    if (cur_avatar_status.brightness > 128) {
        shade = (cur_avatar_status.brightness - 128) / 2;
    }
    setRGB0(current_sprt, shade + 112, shade + 112, shade + 112);
    current_sprt->clut = menu_sprite_defs[6].clut;
    current_sprt->x0 = x;
    current_sprt->y0 = y;
    current_sprt->w = menu_sprite_defs[6].width;
    current_sprt->h = menu_sprite_defs[6].height;
    current_sprt->u0 = menu_sprite_defs[6].u + value * 16;
    current_sprt->v0 = menu_sprite_defs[6].v;
    primitive_buffer_commit_sprt(6);
}

ADDRESS(0x80026acc, 0x380)
void menu_draw_nine_slice_panel(s32 x0, s32 y0, s32 w, s32 h)
{
    MenuSpriteDef *f;
    s32 x;
    s32 y;
    s32 i;
    s32 k;
    s32 ww;
    s32 hh;
    s16 v;
    s32 wrem;
    s32 hrem;
    s32 done;
    s32 end;

    x = x0;
    y = y0;
    done = 0;
    wrem = w - 66;
    hrem = h - 66;
    for (i = 0, k = 9; i < 6; i++, k++) {
        if (i == 3) {
            k += 3;
            x = x0;
            if (hrem < 0) {
                y += 33;
            } else {
                y += hrem + 33;
            }
            wrem = w - 66;
        }
        f = &menu_sprite_defs[k + 3];
        if (i >= 3 && hrem < 0) {
            hh = h - 33;
            v = f->v + (66 - h);
        } else {
            hh = f->height;
            v = f->v;
        }
        ww = f->width;
        for (;;) {
            primitive_buffer_begin_poly_ft4();
            setRGB0(current_poly_ft4, menu_sprite_shade, menu_sprite_shade, menu_sprite_shade);
            SetSemiTrans((void *)current_poly_ft4, cur_avatar_status.panel_translucent);
            current_poly_ft4->tpage = f->tpage;
            current_poly_ft4->clut = f->clut;
            primitive_set_poly_ft4_rect(x, y, ww, hh, f->u, v, ww, hh);
            x += ww;
            primitive_buffer_commit_poly_ft4(0x32);
            if (i == 1 || i == 4) {
                wrem -= ww;
                if (wrem == 0) {
                    break;
                }
                if (wrem < ww) {
                    ww = wrem;
                }
            } else {
                break;
            }
        }
    }
    y = y0 + 33;
    x = x0;
    k = 11;
    while (!done) {
        k++;
        f = &menu_sprite_defs[k + 3];
        hh = f->height;
        ww = f->width;
        if (hrem < hh) {
            hh = hrem;
        }
        wrem = w - 66;
        end = 0;
        do {
            primitive_buffer_begin_poly_ft4();
            setRGB0(current_poly_ft4, menu_sprite_shade, menu_sprite_shade, menu_sprite_shade);
            SetSemiTrans((void *)current_poly_ft4, cur_avatar_status.panel_translucent);
            current_poly_ft4->tpage = f->tpage;
            current_poly_ft4->clut = f->clut;
            primitive_set_poly_ft4_rect(x, y, ww, hh, f->u, f->v, ww, hh);
            x += ww;
            primitive_buffer_commit_poly_ft4(0x32);
            if (k != 13) {
                break;
            }
            wrem -= ww;
            if (wrem == 0) {
                end = 1;
            } else if (wrem < ww) {
                ww = wrem;
            }
        } while (!end);
        if (k == 14) {
            k = 11;
            y += 28;
            x = x0;
            hrem -= hh;
            if (hrem == 0) {
                done = 1;
            }
        }
    }
}

ADDRESS(0x80026e4c, 0x198)
void menu_draw_backdrop(s32 x, s32 y, s32 w, s32 h)
{
    primitive_buffer_begin_poly_ft4();
    setRGB0(current_poly_ft4, 0x40, 0x40, 0x40);
    SetSemiTrans((void *)current_poly_ft4, cur_avatar_status.panel_translucent);
    current_poly_ft4->tpage = 0x1c;
    current_poly_ft4->clut = 0x7b05;
    primitive_set_poly_ft4_rect(x, y, w, h, 0, 0x30, 0x80, 0xc8);
    primitive_buffer_commit_poly_ft4(0x32);
    primitive_buffer_begin_poly_ft4();
    setRGB0(current_poly_ft4, 0x40, 0x40, 0x40);
    SetSemiTrans((void *)current_poly_ft4, 1);
    current_poly_ft4->tpage = GetTPage(0, 1, 0x300, 0x100);
    current_poly_ft4->clut = 0x7b05;
    primitive_set_poly_ft4_rect(x, y, w, h, 0, 0x30, 0x80, 0xc8);
    primitive_buffer_commit_poly_ft4(0x31);
}
