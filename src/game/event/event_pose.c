/*
 * GAME.EXE: a point relative to the player's eye, MapObject pose, position and
 * angle interpolation, and the Actor animation seek actor_animation_seek_phase.
 * Part of GAME.EXE object game.event_pose_interpolate (src/units/game/event_pose_interpolate.c).
 */
#include <kf/lib/address.h>
#include <kf/lib/null.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <psyq/sdk.h>
#include <game/math/math.h>
#include <game/core/data.h>
#include <game/core/misc.h>
#include <game/gfx/render.h>
#include <game/core/funcs.h>
#include <game/cd/cd.h>
#include <game/actor/actor.h>
#include <game/player/player.h>
#include <game/menu/menu.h>
#include <game/map_object/map_object.h>
#include <game/map/scene.h>
#include <game/cd/cd_stream.h>
#include <game/sound/sound.h>
#include <game/core/memory.h>
#include <psyq/libc.h>
#include <stdarg.h>

/* (x, y + dy, z + dz) turned by (-pitch, yaw, 0), relative to the player's eye. */
ADDRESS(0x8005be28, 0xb8)
void scene_position_from_camera_offset(s32 x, s32 y, s32 z, s32 pitch, s32 yaw, s32 dy, s32 dz, VECTOR *out)
{
    SVECTOR v;
    SVECTOR rotation;

    v.vx = x;
    rotation.vx = -pitch;
    rotation.vz = 0;
    v.vy = y + dy;
    v.vz = z + dz;
    rotation.vy = yaw;
    vector_rotate_yxz(&rotation, &v, out);
    out->vx += cur_avatar_status.pos.vx;
    out->vy += cur_avatar_status.pos.vy + dy - 1600;
    out->vz += cur_avatar_status.pos.vz;
}

/* Moves obj between two positions and two angles by t (either pair may be NULL). */
ADDRESS(0x8005bee0, 0xe4)
void scene_pose_interpolate(MapObject *obj, VECTOR *from, VECTOR *to, SVECTOR *afrom, SVECTOR *ato, s32 t)
{
    if (from != NULL) {
        obj->pos.vx = fixed_lerp_q12(from->vx, to->vx, t);
        obj->pos.vy = fixed_lerp_q12(from->vy, to->vy, t);
        obj->pos.vz = fixed_lerp_q12(from->vz, to->vz, t);
    }
    if (afrom != NULL) {
        obj->angle.vx = angle_lerp_shortest_q12(afrom->vx, ato->vx, t);
        obj->angle.vz = angle_lerp_shortest_q12(afrom->vz, ato->vz, t);
        obj->angle.vy = angle_lerp_shortest_q12(afrom->vy, ato->vy, t);
    }
}

ADDRESS(0x8005bfc4, 0x88)
void scene_position_interpolate(MapObject *obj, VECTOR *from, VECTOR *to, s32 t)
{
    if (from != NULL) {
        obj->pos.vx = fixed_lerp_q12(from->vx, to->vx, t);
        obj->pos.vy = fixed_lerp_q12(from->vy, to->vy, t);
        obj->pos.vz = fixed_lerp_q12(from->vz, to->vz, t);
    }
}

ADDRESS(0x8005c04c, 0x88)
void scene_angles_interpolate(MapObject *obj, SVECTOR *afrom, SVECTOR *ato, s32 t)
{
    if (afrom != NULL) {
        obj->angle.vx = angle_lerp_shortest_q12(afrom->vx, ato->vx, t);
        obj->angle.vz = angle_lerp_shortest_q12(afrom->vz, ato->vz, t);
        obj->angle.vy = angle_lerp_shortest_q12(afrom->vy, ato->vy, t);
    }
}

/* Sets obj's animation and time, then steps the time by step until it is within step / 2 of target. */
ADDRESS(0x8005c0d4, 0xb8)
void actor_animation_seek_phase(Actor *obj, u8 anim, u16 time, s32 target, u16 step)
{
    u32 s;
    s16 half;
    s16 low;

    if (step != 0) {
        s = step & 0xfffe;
        half = s >> 1;
        low = target - half;
        obj->animation_id = anim;
        obj->animation_phase = time;
        while (!angle_within_tolerance(obj->animation_phase, low, half)) {
            obj->animation_phase = (s + obj->animation_phase) & 0xfff;
            render_game_frame(NULL, NULL);
        }
        obj->animation_phase = low & 0xfff;
        render_game_frame(NULL, NULL);
    }
}
