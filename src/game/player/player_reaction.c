/*
 * GAME.EXE: the reaction modes: reset, movie approach, playback and return, the
 * rotation and damage reactions, death and the actor overlap bob.
 * Part of GAME.EXE object game.player_runtime (src/units/game/player_runtime.c).
 */
#include <kf/lib/address.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <psyq/sdk.h>
#include <stdarg.h>
#include <psyq/libc.h>
#include <game/math/math.h>
#include <game/sound/sound.h>
#include <game/gfx/render.h>
#include <game/core/data.h>
#include <game/menu/menu.h>
#include <game/effect/effect.h>
#include <game/core/misc.h>
#include <game/map_object/map_object.h>
#include <game/core/funcs.h>
#include <game/player/player.h>
#include <game/actor/actor.h>
#include <game/map/scene.h>
#include <kf/lib/null.h>
#include <game/collision/collision.h>
#include <psyq/audio.h>
#include <game/core/memory.h>

ADDRESS(0x8003078c, 0x68)
void player_reset_reaction_state(void)
{
    cur_avatar_status.reaction_mode = 0;
    cur_avatar_status.forward_velocity = 0;
    cur_avatar_status.strafe_velocity = 0;
    cur_avatar_status.reaction_rotation_offset_z = 0;
    cur_avatar_status.reaction_rotation_offset_y = 0;
    cur_avatar_status.reaction_rotation_offset_x = 0;
    cur_avatar_status.view_rotation_offset_z = 0;
    cur_avatar_status.view_rotation_offset_y = 0;
    cur_avatar_status.view_rotation_offset_x = 0;
    cur_avatar_status.camera_roll_offset = 0;
    cur_avatar_status.camera_yaw_offset = 0;
    cur_avatar_status.vertical_motion_pitch_offset = 0;
}

ADDRESS(0x800307f4, 0x1c)
void player_begin_movie_playback(u8 movie_id)
{
    cur_avatar_status.reaction_mode = 8;
    cur_avatar_status.reaction.movie.movie_id = movie_id;
}

ADDRESS(0x80030810, 0x54)
void player_begin_movie_approach(u8 movie_id)
{
    cur_avatar_status.reaction_mode = 7;
    cur_avatar_status.reaction.movie.movie_id = movie_id;
    cur_avatar_status.reaction.movie.step = 0;
    cur_avatar_status.reaction.movie.start_rotation = cur_avatar_status.camera_rotation_target;
}

ADDRESS(0x80030864, 0x54)
void player_begin_movie_return(u8 movie_id)
{
    cur_avatar_status.reaction_mode = 9;
    cur_avatar_status.reaction.movie.movie_id = movie_id;
    cur_avatar_status.reaction.movie.step = 0;
    cur_avatar_status.reaction.movie.start_rotation = cur_avatar_status.camera_rotation_target;
}

ADDRESS(0x800308b8, 0x3c)
void player_begin_rotation_reaction(SVECTOR *dir)
{
    cur_avatar_status.reaction_mode = 3;
    cur_avatar_status.reaction.damage.vel = *dir;
}

ADDRESS(0x800308f4, 0x14)
void func_800308f4(void)
{
    cur_avatar_status.reaction_mode = 4;
}

ADDRESS(0x80030908, 0xc0)
void player_begin_moving_damage_reaction(SVECTOR *dir, SVECTOR *push, s16 lift)
{
    if (cur_avatar_status.reaction_mode == 7 || cur_avatar_status.reaction_mode == 8
        || cur_avatar_status.reaction_mode == 9) {
        return;
    }
    cur_avatar_status.reaction_mode = 0x10;
    cur_avatar_status.reaction.damage.vel = *dir;
    cur_avatar_status.reaction.damage.angular_vel = *push;
    cur_avatar_status.damage_red_overlay_scale = 3500;
    cur_avatar_status.damage_red_overlay_decay = lift;
    cur_avatar_status.vertical_motion_state = 0x40;
    cur_avatar_status.vertical_velocity = cur_avatar_status.reaction.damage.vel.vy;
}

ADDRESS(0x800309c8, 0xa4)
void player_begin_rotation_only_damage_reaction(SVECTOR *dir, SVECTOR *push, s16 lift)
{
    if (cur_avatar_status.reaction_mode == 7 || cur_avatar_status.reaction_mode == 8
        || cur_avatar_status.reaction_mode == 9) {
        return;
    }
    cur_avatar_status.reaction_mode = 0x12;
    cur_avatar_status.reaction.damage.vel = *dir;
    cur_avatar_status.reaction.damage.angular_vel = *push;
    cur_avatar_status.damage_red_overlay_scale = 3500;
    cur_avatar_status.damage_red_overlay_decay = lift;
}

/* Death: mode 0x11, knocked along dir (NULL: in place). */
ADDRESS(0x80030a6c, 0x8c)
void player_death_begin(SVECTOR *dir)
{
    if (cur_avatar_status.reaction_mode == 0x11) {
        return;
    }
    cur_avatar_status.reaction_mode = 0x11;
    audio_play_sound(6, 0x6e);
    if (dir != NULL) {
        cur_avatar_status.reaction.damage.vel = *dir;
    }
    cur_avatar_status.reaction.damage.angular_vel.vx = 0;
    cur_avatar_status.death_transition_frame = 0;
}

ADDRESS(0x80030af8, 0x2c)
void player_begin_actor_overlap_bob(void)
{
    if (cur_avatar_status.reaction_mode == 0) {
        cur_avatar_status.reaction_mode = 5;
        cur_avatar_status.reaction.bob_phase = 0;
    }
}
