/*
 * GAME.EXE: the player's collision bounds check with its fall and ceiling
 * deaths (KF2's player_collision_bounds.c), a reach test, the view reset,
 * re-applying the equipment effects after a load, and the area reload with its
 * arena block marking.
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

ADDRESS(0x80028d54, 0xf4)
void player_update_collision_bounds(void)
{
    s32 height0 = map_world.collision_bounds[0] + 1600;
    s32 height1;
    s32 height2;

    if ((cur_avatar_status.collision_lower_clearance = height0 - (cur_avatar_status.camera_vertical_offset + cur_avatar_status.pos.vy + cur_avatar_status.landing_vertical_offset))
        < -1000) {
        player_death_begin(0);
    }
    height1 = map_world.collision_bounds[1] + 1600;
    if ((cur_avatar_status.collision_upper_clearance = height1 - (cur_avatar_status.camera_vertical_offset + cur_avatar_status.pos.vy + cur_avatar_status.landing_vertical_offset))
        <= 0) {
        player_death_begin(0);
    }
    height2 = map_world.collision_bounds[2] + 1600;
    if ((cur_avatar_status.collision_second_upper_clearance = height2 - (cur_avatar_status.camera_vertical_offset + cur_avatar_status.pos.vy + cur_avatar_status.landing_vertical_offset))
        <= 0) {
        player_death_begin(0);
    }
}

ADDRESS(0x80028e48, 0x54)
s32 player_distance_to_point_with_margin(s32 x, s32 y, s32 z, s32 radius, s32 reach_up)
{
    return vector_distance_to_point(&cur_avatar_status.pos, x, y, z, radius + 800, 1700, reach_up);
}

ADDRESS(0x80028e9c, 0xf4)
void player_reset_view(void)
{
    cur_avatar_status.camera_vertical_offset = 0;
    cur_avatar_status.walking_bob_phase = 0;
    cur_avatar_status.landing_vertical_offset = 0;
    cur_avatar_status.vertical_motion_state = 0;
    cur_avatar_status.vertical_velocity = 0;
    cur_avatar_status.reaction_mode = 0;
    cur_avatar_status.camera_roll_offset = 0;
    cur_avatar_status.camera_yaw_offset = 0;
    cur_avatar_status.vertical_motion_pitch_offset = 0;
    cur_avatar_status.view_rotation_offset_z = 0;
    cur_avatar_status.view_rotation_offset_y = 0;
    cur_avatar_status.view_rotation_offset_x = 0;
    cur_avatar_status.reaction_rotation_offset_z = 0;
    cur_avatar_status.reaction_rotation_offset_y = 0;
    cur_avatar_status.reaction_rotation_offset_x = 0;
    cur_avatar_status.camera_rotation = cur_avatar_status.camera_rotation_target;
    cur_avatar_status.damage_scale = 0x1000;
    cur_avatar_status.queued_magic_id = 0xff;
    cur_avatar_status.movement_speed_adjustment_q12 = 0;
    cur_avatar_status.movement_speed_adjustment_decay_latch = 0;
    cur_avatar_status.collision_lower_clearance = 10000;
    cur_avatar_status.collision_upper_clearance = 10000;
    cur_avatar_status.collision_second_upper_clearance = 10000;
}

ADDRESS(0x80028f90, 0x148)
void player_restore_equipment_effects(void)
{
    player_set_equipment_slot(0xff, 0xff);
    player_equip_weapon(cur_avatar_status.equipped_weapon_id);
    player_set_primary_magic_shortcut_id(cur_avatar_status.primary_magic_shortcut_id);
    player_set_secondary_magic_shortcut_id(cur_avatar_status.secondary_magic_shortcut_id);
    player_reset_view();
    if (cur_avatar_status.fire_defense_boost_timer != 0) {
        effect_construct_record(10, 64, 26, &cur_avatar_status.pos, 0, 0);
        effect_construct_record(10, 64, 26, &cur_avatar_status.pos, 0, 1);
    }
    if (cur_avatar_status.damage_immunity_timer != 0) {
        effect_construct_record(10, 64, 27, &cur_avatar_status.pos, 0);
    }
    if (cur_avatar_status.physical_defense_boost_timer != 0) {
        effect_construct_record(10, 64, 28, &cur_avatar_status.pos, 0, 0);
        effect_construct_record(10, 64, 28, &cur_avatar_status.pos, 0, 1);
    }
    player_recalculate_combat_stats();
    menu_apply_button_config();
}

/*
 * Marks the 32 arena blocks of part as cached unless they are still loading.
 * int with no return value: a void return changes the loop's delay slot.
 */
ADDRESS(0x800290d8, 0xb0)
int resource_mark_area_models_reclaimable(int part_in)
{
    u8 part = part_in;
    u16 i;
    u8 *block;

    for (i = part * 32 + 556; i < part * 32 + 588; i++) {
        block = scene_display_sys.models[i];
        if (block != NULL && memory_block_kind(block) != 3) {
            memory_block_set_kind(block, 1);
        }
    }
}

ADDRESS(0x80029188, 0x208)
void player_reload_map_resources(s32 area0, s32 area1, s32 area2, s32 area3, s32 area4, s32 part)
{
    cd_request_wait_idle();
    do {
        cd_request_yield();
        resource_advance_transition();
    } while ((s16)asset_status.loading != 0);
    resource_mark_area_models_reclaimable(asset_status.active_resource_ids[0]);
    asset_status.active_resource_ids[0] = 99;
    asset_status.active_resource_ids[1] = 99;
    asset_status.active_resource_ids[2] = 99;
    asset_status.active_resource_ids[3] = 99;
    asset_status.active_resource_ids[4] = 99;
    resource_request_transition(area0, area1, area2, 0xff, 0xff, 0x7f, 0x7f, 0x7f);
    do {
        cd_request_yield();
        resource_advance_transition();
    } while ((s16)asset_status.loading != 0);
    cd_request_wait_idle();
    VSync(2);
    if (part != 0xff) {
        resource_request_transition(0xff, 0xff, part, 0xff, 0xff, 0x7f, 0x7f, 0x7f);
        do {
            cd_request_yield();
            resource_advance_transition();
        } while ((s16)asset_status.loading != 0);
        cd_request_wait_idle();
        VSync(2);
    }
    player_sync_position_to_map();
    light_reset_records();
    render_reset_color_overlays();
    light_refresh_record_rotations();
    player_update_status_visuals();
    render_frames_with_color_overlay(0x82, 0x1000, 0x1000, 0);
    cd_request_wait_idle();
    render_frames_with_color_overlay(0x82, 0x1000, 0, -128);
    resource_request_transition(0xff, 0xff, 0xff, area3, area4, 0x7f, 0x7f, 0x7f);
}
