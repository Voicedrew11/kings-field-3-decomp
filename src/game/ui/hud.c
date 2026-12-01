/*
 * Part of GAME.EXE object game.display (src/units/game/display.c).
 * The 2D overlay: sprite records, the HUD sprites and the eight-entry message
 * queue.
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

ADDRESS(0x80041ad4, 0x2c8)
void render_sprite_record(SpriteRec *sprite, u16 mode, u8 *rgb)
{
    DR_MODE *dr;
    SPRT *p;

    dr = (DR_MODE *)scene_display_sys.pool->next;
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
    if (asset_status.active_resource_ids[0] == 10 && mode == 2) {
        p->x0 = sprite->x + 1;
        p->y0 = sprite->y + 1;
    } else {
        p->x0 = sprite->x;
        p->y0 = sprite->y;
    }
    p->clut = sprite->clut;
    p->u0 = sprite->u;
    p->v0 = sprite->v;
    p->w = sprite->w;
    p->h = sprite->h;
    setRGB0(p, rgb[0], rgb[1], rgb[2]);
    setSprt(p);
    if (mode != 0xff) {
        SetDrawMode(dr, 0, 1, sprite->tpage | ((mode & 3) << 5), NULL);
        setSemiTrans(p, 1);
    }
    LINK_PRIM(sprite->z, p);
    LINK_PRIM(sprite->z, dr);
}

ADDRESS(0x80041d9c, 0xcc)
void notification_draw(void)
{
    SpriteRec *sprite;
    u8 bright[4];
    u8 dim[4];

    sprite = notification_quads;
    bright[0] = bright[1] = bright[2] = scene_display_sys.message_level;
    dim[0] = dim[2] = dim[1] = scene_display_sys.message_level >> 2;
    for (; sprite->visible != 0xff; sprite++) {
        if (sprite->visible & 1) {
            render_sprite_record(sprite, 1, bright);
        }
        if (sprite->visible & 2) {
            render_sprite_record(sprite, 2, bright);
        }
        if (sprite->visible & 4) {
            render_sprite_record(sprite, 2, dim);
        }
    }
}

ADDRESS(0x80041e68, 0x84)
void render_hud_sprites(void)
{
    SpriteRec *sprite;
    u8 rgb[4];

    sprite = hud_sprites;
    rgb[0] = rgb[1] = rgb[2] = cur_avatar_status.brightness;
    for (; sprite->visible != 0xff; sprite++) {
        if (sprite->visible != 0) {
            render_sprite_record(sprite, sprite->mode, rgb);
        }
    }
}

ADDRESS(0x80041eec, 0xa0)
void notify_enqueue(s32 message, ...)
{
    va_list args;

    va_start(args, message);
    if (message < 240) {
        if (scene_display_sys.message_queue[scene_display_sys.message_head] == 0xff) {
            scene_display_sys.message_queue[scene_display_sys.message_head] = message;
            if (message == 25) {
                scene_display_sys.message_arg[scene_display_sys.message_head] = va_arg(args, s32);
            }
            scene_display_sys.message_head = (scene_display_sys.message_head + 1) & 7;
        }
    }
    va_end(args);
}

ADDRESS(0x80041f8c, 0x10)
void notification_digit_set_u(SpriteRec *sprite, u8 digit)
{
    sprite->u = digit * 8;
}

ADDRESS(0x80041f9c, 0x31c)
void notification_update(void)
{
    u32 message;
    u8 digits[20];

    switch (scene_display_sys.message_state) {
    case 0:
        message = scene_display_sys.message_queue[scene_display_sys.message_tail];
        if (message == 0xff) {
            break;
        }
        scene_display_sys.message_state = 1;
        scene_display_sys.message_timer = 15;
        scene_display_sys.message_level = 0;
        if (message == 25) {
            notification_quads[0].visible = 0;
            notification_quads[1].visible = 3;
            notification_quads[1].u = 0x80;
            notification_quads[1].v = 0x62;
            menu_format_number(scene_display_sys.message_arg[scene_display_sys.message_tail], 4, 0, 0,
                               digits);
            notification_quads[2].visible = 3;
            notification_digit_set_u(&notification_quads[2], digits[3]);
            notification_quads[3].visible = 3;
            notification_digit_set_u(&notification_quads[3], digits[2]);
            notification_quads[4].visible = 3;
            notification_digit_set_u(&notification_quads[4], digits[1]);
            notification_quads[5].visible = 3;
            notification_digit_set_u(&notification_quads[5], digits[0]);
        } else {
            notification_quads[0].visible = 3;
            notification_quads[1].visible = notification_quads[2].visible = notification_quads[3].visible =
                notification_quads[4].visible = notification_quads[5].visible = 0;
            notification_quads[0].u = message / 18 * 128;
            notification_quads[0].v = (u8)(message % 18) * 14;
        }
        break;
    case 1:
        scene_display_sys.message_level += 20;
        if (scene_display_sys.message_level >= 100) {
            scene_display_sys.message_state = 2;
        }
        break;
    case 2:
        if (--scene_display_sys.message_timer == 0) {
            scene_display_sys.message_state = 3;
        }
        break;
    case 3:
        scene_display_sys.message_level -= 20;
        if (scene_display_sys.message_level == 0) {
            message = notification_quads[0].visible = notification_quads[1].visible =
                notification_quads[2].visible = notification_quads[3].visible =
                    notification_quads[4].visible =
                    notification_quads[5].visible =
                        scene_display_sys.message_queue[scene_display_sys.message_tail];
            do {
                scene_display_sys.message_queue[scene_display_sys.message_tail] = 0xff;
                scene_display_sys.message_tail = (scene_display_sys.message_tail + 1) & 7;
            } while (message == scene_display_sys.message_queue[scene_display_sys.message_tail]
                     && message != 25);
            scene_display_sys.message_state = 0;
        }
        break;
    }
}
