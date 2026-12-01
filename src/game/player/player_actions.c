/*
 * GAME.EXE: consumable item ids, the per-frame action and magic charge update,
 * the reaction rotation offsets, the frame render with its pool release, and
 * the interaction and menu buttons.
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

ADDRESS(0x8002fddc, 0x40)
s32 item_id_is_consumable(s32 id)
{
    switch (id) {
    case 104:
    case 105:
    case 106:
    case 107:
    case 108:
    case 109:
    case 111:
    case 112:
    case 119:
    case 120:
        return 1;
    }
    return 0;
}

ADDRESS(0x8002fe1c, 0x660)
void player_update_actions_and_charge(void)
{
    s32 id;
    s32 sum;
    s32 i;
    s32 weight;
    u16 mask;
    u16 *next;
    s32 flag;

    player_magic_attack_masks[3] = 0xffff;
    player_magic_attack_masks[0] = action_button_masks[7];
    player_magic_attack_masks[1] = action_button_masks[4];
    player_magic_attack_masks[2] = action_button_masks[6];
    if (cur_avatar_status.weapon_magic_shots_configured == 0
        && (cur_avatar_status.pad_buttons & action_button_masks[6])
        && !(cur_avatar_status.pad_buttons_previous & action_button_masks[6])
        && cur_avatar_status.weapon_magic_shots_remaining == 0) {
        player_select_magic_action(cur_avatar_status.primary_magic_shortcut_id);
    }
    if ((cur_avatar_status.pad_buttons & action_button_masks[12])
        && !(cur_avatar_status.pad_buttons_previous & action_button_masks[12])) {
        if (cur_avatar_status.secondary_magic_shortcut_id != 0xff) {
            player_select_magic_action(cur_avatar_status.secondary_magic_shortcut_id);
        }
        if (cur_avatar_status.secondary_item_shortcut_id != 0xff) {
            if (event_item_counters_table[0][cur_avatar_status.secondary_item_shortcut_id] != 0) {
                if (item_id_is_consumable(cur_avatar_status.secondary_item_shortcut_id)) {
                    menu_apply_item_effect(cur_avatar_status.secondary_item_shortcut_id);
                }
                event_scene_command_dispatch(&cur_avatar_status.pos,
                                             &cur_avatar_status.camera_rotation_target,
                                             cur_avatar_status.secondary_item_shortcut_id);
            } else {
                notify_enqueue(10);
            }
        }
    }
    if (cur_avatar_status.queued_magic_id != 0xff && --cur_avatar_status.queued_magic_countdown == 0) {
        player_dispatch_magic_effect(cur_avatar_status.queued_magic_id);
        if (--cur_avatar_status.queued_magic_casts_remaining == 0) {
            cur_avatar_status.queued_magic_id = 0xff;
        } else {
            cur_avatar_status.queued_magic_countdown = cur_avatar_status.queued_magic_repeat_interval;
        }
    }
    if ((cur_avatar_status.pad_buttons & action_button_masks[7])
        && (cur_avatar_status.pad_buttons_previous & action_button_masks[7])) {
        id = cur_avatar_status.equipped_leg_id;
        if (id != 0x4c) {
            if (cur_avatar_status.movement_speed_adjustment_decay_latch != 0) {
                cur_avatar_status.movement_speed_adjustment_decay_latch--;
            }
            cur_avatar_status.weapon_charge_delay = 1;
            cur_avatar_status.attack_charge_current -= 500;
            if ((s16)cur_avatar_status.attack_charge_current <= 0) {
                cur_avatar_status.attack_charge_current = 0;
                if (id == 0x4d || id == 0x4f) {
                    flag = 1;
                } else {
                    flag = 0x3c;
                }
                cur_avatar_status.weapon_charge_delay = flag;
            }
            cur_avatar_status.magic_charge -= 500;
            cur_avatar_status.magic_charge_delay = 1;
            if ((s16)cur_avatar_status.magic_charge <= 0) {
                cur_avatar_status.magic_charge = 0;
                if (cur_avatar_status.equipped_leg_id != 0x4d && cur_avatar_status.equipped_leg_id != 0x4f) {
                    cur_avatar_status.magic_charge_delay = 0x3c;
                } else {
                    cur_avatar_status.magic_charge_delay = 0;
                }
            }
            cur_avatar_status.damage_scale -= 128;
            if (cur_avatar_status.damage_scale < 1024) {
                cur_avatar_status.damage_scale = 0x400;
            }
            return;
        }
    }
    sum = 0;
    for (i = 4; i != -1; i--) {
        sum += cur_avatar_status.magic[i];
    }
    sum /= 5;
    if (cur_avatar_status.magic_charge_delay == 0) {
        if (cur_avatar_status.selected_magic_record == NULL) {
            cur_avatar_status.magic_charge += player_charge_gain_for_rank(sum, 0);
        } else {
            weight = cur_avatar_status.selected_magic_record->charge_rate;
            if (cur_avatar_status.equipped_head_id == 0x25) {
                weight -= weight >> 2;
            }
            if (cur_avatar_status.equipped_body_id == 0x30) {
                weight <<= 1;
            }
            cur_avatar_status.magic_charge += player_charge_gain_for_rank(sum, weight);
        }
    } else {
        cur_avatar_status.magic_charge_delay--;
    }
    if (cur_avatar_status.magic_charge > 5000) {
        cur_avatar_status.magic_charge = 5000;
    }
    cur_avatar_status.damage_scale += 128;
    if (cur_avatar_status.damage_scale > 4096) {
        cur_avatar_status.damage_scale = 0x1000;
    }
    cur_avatar_status.movement_speed_adjustment_decay_latch = 1;
    if (cur_avatar_status.weapon_magic_shots_remaining != 0) {
        cur_avatar_status.weapon_magic_shots_remaining--;
    } else {
        cur_avatar_status.magic_attack_mask_cursor = player_magic_attack_masks;
    }
    mask = action_button_masks[7] | action_button_masks[4] | action_button_masks[6];
    if ((cur_avatar_status.pad_buttons & mask) && !(cur_avatar_status.pad_buttons_previous & mask)
        && cur_avatar_status.equipped_weapon_record->alternate_attack_phase_step != 0) {
        if (player_meets_weapon_magic_requirement(1)
            && cur_avatar_status.equipped_weapon_record->alternate_magic_id != 0xff
            && (cur_avatar_status.pad_buttons & *cur_avatar_status.magic_attack_mask_cursor)
            && (cur_avatar_status.magic_attack_mask_cursor != player_magic_attack_masks
                || (cur_avatar_status.attack_charge_current == 5000
                    && cur_avatar_status.magic_charge == cur_avatar_status.attack_charge_current))) {
            next = cur_avatar_status.magic_attack_mask_cursor;
            cur_avatar_status.magic_attack_mask_cursor = next + 1;
            if (next[1] == 0xffff) {
                player_begin_weapon_attack(1);
                return;
            }
            cur_avatar_status.weapon_magic_shots_remaining = 20;
        } else {
            cur_avatar_status.weapon_magic_shots_remaining = 0;
        }
    }
    if (cur_avatar_status.weapon_charge_delay == 0 && cur_avatar_status.weapon_magic_shots_remaining == 0
        && (cur_avatar_status.pad_buttons & action_button_masks[4])
        && !(cur_avatar_status.pad_buttons_previous & action_button_masks[4])) {
        player_begin_weapon_attack(0);
    }
}

ADDRESS(0x8003047c, 0xec)
void player_update_reaction_rotation_offsets(void)
{
    cur_avatar_status.reaction.damage.angular_vel.vx =
        angle_velocity_step(0, cur_avatar_status.reaction_rotation_offset_x,
                            cur_avatar_status.reaction.damage.angular_vel.vx, 8, 4);
    cur_avatar_status.reaction.damage.angular_vel.vy =
        angle_velocity_step(0, cur_avatar_status.reaction_rotation_offset_y,
                            cur_avatar_status.reaction.damage.angular_vel.vy, 8, 4);
    cur_avatar_status.reaction.damage.angular_vel.vz =
        angle_velocity_step(0, cur_avatar_status.reaction_rotation_offset_z,
                            cur_avatar_status.reaction.damage.angular_vel.vz, 8, 4);
    cur_avatar_status.reaction_rotation_offset_x += cur_avatar_status.reaction.damage.angular_vel.vx;
    cur_avatar_status.reaction_rotation_offset_y += cur_avatar_status.reaction.damage.angular_vel.vy;
    cur_avatar_status.reaction_rotation_offset_z += cur_avatar_status.reaction.damage.angular_vel.vz;
}

ADDRESS(0x80030568, 0x70)
void player_render_frame_and_release_pool(void)
{
    u8 f9 = cur_avatar_status.vitals_display;
    u8 fa = cur_avatar_status.compass_display;

    cur_avatar_status.vitals_display = 0;
    cur_avatar_status.compass_display = 0;
    render_game_frame(NULL, NULL);
    cur_avatar_status.vitals_display = f9;
    cur_avatar_status.compass_display = fa;
    pool_release_all();
}

ADDRESS(0x800305d8, 0x1b4)
void player_handle_interaction_and_menu(void)
{
    s32 result;

    if (cur_avatar_status.reaction_mode == 0x11) {
        return;
    }
    if ((cur_avatar_status.pad_buttons & action_button_masks[7])
        && !(cur_avatar_status.pad_buttons_previous & action_button_masks[7])) {
        event_world_dispatch_interaction(&cur_avatar_status.pos, &cur_avatar_status.camera_rotation_target);
    }
    if ((cur_avatar_status.pad_buttons & action_button_masks[5])
        && !(cur_avatar_status.pad_buttons_previous & action_button_masks[5])
        && cur_avatar_status.weapon_attack_phase == -1) {
        player_render_frame_and_release_pool();
        do {
            cd_request_yield();
            resource_advance_transition();
        } while ((s16)asset_status.loading == 1 && asset_status.area_records_loaded == 0);
        map_reveal_visited_rects();
        resource_mark_area_models_reclaimable(asset_status.active_resource_ids[0]);
        result = menu_run_root_controller();
        if (result >= 0) {
            render_game_frame(NULL, NULL);
            event_scene_command_dispatch(&cur_avatar_status.pos, &cur_avatar_status.camera_rotation_target,
                                         result);
        } else if (result == -2) {
            main_end_flag = 2;
        } else if (result == -3) {
            player_restore_equipment_effects();
            player_reload_map_resources(asset_status.active_resource_ids[0],
                                        asset_status.active_resource_ids[0],
                                        asset_status.active_resource_ids[0],
                                        asset_status.active_resource_ids[3],
                                        asset_status.active_resource_ids[4], 0xff);
        }
        player_clear_motion();
    }
}
