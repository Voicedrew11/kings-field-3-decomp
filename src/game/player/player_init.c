/*
 * GAME.EXE: the camera pose the renderer takes, the status reset, player and
 * session set-up, the motion clear, the map position sync, and the distance and
 * cone tests to a point.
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

/* The eye position and view angles the renderer takes. */
ADDRESS(0x8002b330, 0x78)
void player_get_camera_pose(VECTOR *pos, SVECTOR *angle)
{
    pos->vx = cur_avatar_status.pos.vx;
    pos->vz = cur_avatar_status.pos.vz;
    pos->vy = cur_avatar_status.camera_vertical_offset + cur_avatar_status.pos.vy
        + cur_avatar_status.landing_vertical_offset - 1600;
    angle->vx = cur_avatar_status.camera_rotation.vx;
    angle->vy = cur_avatar_status.camera_rotation.vy;
    angle->vz = cur_avatar_status.camera_rotation.vz;
}

ADDRESS(0x8002b3a8, 0xc0)
void player_reset_status(void)
{
    cur_avatar_status.magic_boost_timer = 0;
    cur_avatar_status.full_mp_timer = 0;
    cur_avatar_status.map_marker_visual_effect_timer = 0;
    cur_avatar_status.magic_tint_phase_limit = 0;
    cur_avatar_status.magic_tint_phase = 0;
    cur_avatar_status.physical_defense_boost_timer = 0;
    cur_avatar_status.damage_immunity_timer = 0;
    cur_avatar_status.fire_defense_boost_timer = 0;
    cur_avatar_status.paralysis_timer = 0;
    cur_avatar_status.slow_timer = 0;
    cur_avatar_status.darkness_phase_limit = 0;
    cur_avatar_status.darkness_phase = 0;
    cur_avatar_status.curse_phase_limit = 0;
    cur_avatar_status.curse_strength = 0;
    cur_avatar_status.poison_timer = 0;
    cur_avatar_status.fatal_fall_latch = 0;
    cur_avatar_status.hp = cur_avatar_status.hp_max;
    cur_avatar_status.mp = cur_avatar_status.mp_max;
    player_reset_view();
}

ADDRESS(0x8002b468, 0x1e4)
void player_initialize_state(void)
{
    MagicRecord *r;
    s32 i;

    cur_avatar_status.experience = 0;
    cur_avatar_status.weapon_growth_experience = -1;
    cur_avatar_status.level = 1;
    cur_avatar_status.hp_max = player_lv_grow_list[0].hp_max;
    cur_avatar_status.mp_max = player_lv_grow_list[0].mp_max;
    cur_avatar_status.base_physical_power = player_lv_grow_list[0].physical_power_step;
    for (i = 4; i != -1; i--) {
        cur_avatar_status.base_magic[i] = player_lv_grow_list[0].magic_step;
    }
    cur_avatar_status.wisdom = 0;
    cur_avatar_status.unk3e = 0;
    cur_avatar_status.gold = 0;
    cur_avatar_status.damage_red_overlay_scale = 0;
    cur_avatar_status.damage_red_overlay_decay = 0;
    cur_avatar_status.play_minutes = 0;
    cur_avatar_status.equipped_head_id = 0xff;
    cur_avatar_status.equipped_body_id = 0xff;
    cur_avatar_status.equipped_arm_id = 0xff;
    cur_avatar_status.equipped_leg_id = 0xff;
    cur_avatar_status.equipped_shield_id = 0xff;
    cur_avatar_status.equipped_accessory_id = 0xff;
    cur_avatar_status.equipped_extra_id = 0xff;
    cur_avatar_status.next_level_experience = player_lv_grow_list[0].experience_threshold;
    cur_avatar_status.base_magic[4] += 10;
    player_set_equipment_slot(0xff, 0xff);
    cur_avatar_status.selected_magic_record = 0;
    player_set_primary_magic_shortcut_id(0xff);
    player_equip_weapon(0);
    player_set_equipment_slot(0x2a, 1);
    player_set_secondary_magic_shortcut_id(0xff);
    player_set_secondary_item_shortcut_id(0xff);
    cur_avatar_status.pos.vy = -15360;
    cur_avatar_status.pos.vz = 0x4000;
    cur_avatar_status.camera_rotation_target.vx = 0;
    cur_avatar_status.camera_rotation_target.vy = 0;
    cur_avatar_status.camera_rotation_target.vz = 0;
    cur_avatar_status.pos.vx = 0x1f000;
    cur_avatar_status.map_layer_offset = 5;
    r = effect_status.magic_records;
    for (i = 95; i != -1; i--) {
        r->menu_available = 0;
        r++;
    }
    effect_status.magic_records[29].menu_available = 1;
    player_reset_status();
}

ADDRESS(0x8002b64c, 0xa4)
void game_initialize_session(void)
{
    cur_avatar_status.weapon_asset_buffer = player_weapon_asset_bufs;
    player_initialize_state();
    cur_avatar_status.se_volume = 0x80;
    cur_avatar_status.bgm_volume = 0x50;
    cur_avatar_status.vitals_display = 2;
    cur_avatar_status.compass_display = 2;
    cur_avatar_status.item_preview_enabled = 1;
    cur_avatar_status.walking_bob_enabled = 1;
    cur_avatar_status.brightness = 0x80;
    cur_avatar_status.button_style = 3;
    cur_avatar_status.button_layout = 0;
    cur_avatar_status.panel_translucent = 1;
    menu_apply_button_config();
    cur_avatar_status.force_actor_lifecycle_refresh = 0;
}

ADDRESS(0x8002b6f0, 0x70)
void player_clear_motion(void)
{
    cur_avatar_status.yaw_step = 0;
    cur_avatar_status.pitch_step = 0;
    cur_avatar_status.movement_speed = 0;
    cur_avatar_status.forward_velocity = 0;
    cur_avatar_status.strafe_velocity = 0;
    cur_avatar_status.pad_buttons &= action_button_masks[7] | action_button_masks[4] | action_button_masks[6]
        | action_button_masks[12];
}

ADDRESS(0x8002b760, 0xac)
void player_sync_position_to_map(void)
{
    cur_avatar_status.equipment_effect_ticks = 0;
    cur_avatar_status.pos.vy = collision_sample_map_layer_height(cur_avatar_status.map_layer_offset == 0
                                                                 ? 1 : 2,
                                                                 cur_avatar_status.pos.vx,
                                                                 cur_avatar_status.pos.vz, 800, 1700);
    player_update_collision_bounds();
    cur_avatar_status.force_actor_lifecycle_refresh = 1;
    cur_avatar_status.vertical_motion_state = 0;
    cur_avatar_status.vertical_velocity = 0;
    cur_avatar_status.reaction_mode = 0;
    player_clear_motion();
    map_cell_add_layer_occupancy(cur_avatar_status.pos.vx, cur_avatar_status.pos.vz, 800, 1);
}

ADDRESS(0x8002b80c, 0xcc)
s32 player_distance_to_point_in_cone(VECTOR *pos, s32 angle, s32 radius, s32 range)
{
    s32 hit = player_distance_to_point(pos->vx, 0xffff, pos->vz, radius, 0);
    s16 d;

    if (hit != -1) {
        d = (vector_xz_to_angle(cur_avatar_status.pos.vx - pos->vx,
                                cur_avatar_status.pos.vz - pos->vz) - angle) & 0xfff;
        if (d > 2048) {
            d = 0x1000 - d;
        }
        if (d > range) {
            hit = -1;
        }
    }
    return hit;
}

ADDRESS(0x8002b8d8, 0x50)
s32 player_distance_to_point(s32 x, s32 y, s32 z, s32 radius, s32 reach_up)
{
    return vector_distance_to_point(&cur_avatar_status.pos, x, y, z, radius, 1700, reach_up);
}
