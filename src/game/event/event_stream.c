/*
 * GAME.EXE: an Actor's talk script (marker search, entry point, the interpreter
 * event_target_stream_execute), a MapObject spawn helper and the player's move
 * to one of the start positions.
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

/* Offset after the 0xf2 marker for id, or script[16] at the 0xff end. */
ADDRESS(0x8005c18c, 0x5c)
u8 event_target_stream_find_marker(u8 *script, u8 id)
{
    u8 *p;

    p = script + 20;
    for (;;) {
        switch (*p++) {
        case 0xff:
            return script[16];
        case 0xf2:
            if (*p == id) {
                return p - 19 - script;
            }
            p++;
            break;
        }
    }
}

/* Entry point of obj's first script record: the first 0xf1 entry whose flag matches, else the saved one. */
ADDRESS(0x8005c1e8, 0x120)
u8 *event_target_stream_resolve_cursor(Actor *obj)
{
    u8 *script;
    u8 *p;
    u8 n;

    script = actor_status.groups[obj->group_index].targets[0];
    p = script + 20;
    for (;;) {
        switch (*p) {
        case 0xfe:
            p++;
            if (script[16] == 0) {
                script[16] = p - (script + 20);
                return p;
            }
        found:
            return script + (script[16] + 20);
        case 0xf1:
            if (cur_evt_state.flags[p[1]] == p[2]) {
                n = event_target_stream_find_marker(script, p[3]);
                if (script[16] < n) {
                    script[16] = n;
                }
                cur_evt_state.stream_actor_definition_id = obj->definition_id;
                script[19] = 0;
                goto found;
            }
            p += 4;
            break;
        }
    }
}

/*
 * Runs obj's talk script record (id 0x70) from its entry point up to the
 * 0xff end, then its end action.
 *
 * Not exact (one instruction out of place): in the first
 * actor_animation_seek_phase(obj, script[1], ...) call retail sets `li
 * a3,0xfff` before the argument loads and leaves the `lhu` next to the
 * `jal`; here sched2 moves `li a3` into that load-use gap. Retail's sched2
 * still had the copy of script[1] into a1 at that point, which needs the
 * byte in a pseudo that combine could not merge into its extension. Only a
 * volatile read of that one byte reproduces it, and the same byte is read
 * non-volatile three lines earlier, so the plain read stays. gcc 2.6.3
 * gives the same code as 2.6.0 here.
 */
ADDRESS(0x8005c308, 0x4e0)
void event_target_stream_execute(Actor *obj)
{
    ActorGroup *def;
    u8 *script;
    u8 *p;
    s32 repeat;
    s32 posed;
    u8 anim;
    s32 n;
    u8 back;

    def = &actor_status.groups[obj->group_index];
    script = def->targets[0];
    if (script == NULL || script[0] != 0x70) {
        return;
    }
    posed = 0;
    repeat = 0;
    if (script[16] == 0) {
        cur_evt_state.stream_actor_definition_id = obj->definition_id;
    }
    p = event_target_stream_resolve_cursor(obj);
    if (cur_evt_state.stream_actor_definition_id != obj->definition_id && script[19] == 1) {
        while (*p++ != 0xf0)
            ;
        p++;
        script[16] = p - (script + 20);
        script[19] = 0;
    }
    for (;;) {
        switch (*p) {
        case 0xf0:
            script[19] = 1;
        case 0xf8:
            back = p[1];
            script[16] -= back;
            p -= back;
            continue;
        case 0xf9:
            if (cur_evt_state.flags[p[1]] == p[2]) {
                script[16] = event_target_stream_find_marker(script, p[3]);
                p = script + (script[16] + 20);
            } else {
                script[16] += 4;
                p += 4;
            }
            continue;
        case 0xf2:
            script[16] += 2;
            p += 2;
            continue;
        case 0xf4:
            script[16]++;
            p++;
            asset_status.handlers->talk_event(obj, *p);
            break;
        case 0xf5:
            script[16]++;
            p++;
            repeat = *p;
            break;
        case 0xf6:
            cur_evt_state.stream_actor_definition_id = obj->definition_id;
            p++;
            script[19] = 0;
            script[16]++;
            continue;
        case 0xf7:
            cur_evt_state.flags[p[1]] = p[2];
            p += 2;
            script[16] += 2;
            break;
        case 0xf3:
            break;
        case 0xff:
            goto end;
        default:
            if (!posed && script[1] != 0xff) {
                anim = obj->animation_id;
                posed = 1;
                if (obj->animation_phase != 0) {
                    actor_animation_seek_phase(obj, obj->animation_id, obj->animation_phase, 0,
                                               obj->animation_step);
                }
                actor_animation_seek_phase(obj, script[1], 0, 0xfff, *(u16 *)(script + 8));
            }
            if (def->definition_id != 0x2b) {
                conversation_record_mark_page(def->definition_id, *p);
            }
            render_game_frame(NULL, NULL);
            menu_show_transition_image(7, *(u16 *)(script + 12) + *p);
            if ((cur_avatar_status.pad_buttons & action_button_masks[7]) && script[18] == 0xff) {
                repeat++;
            }
            break;
        }
        script[16]++;
        p++;
        if (repeat == 0) {
            break;
        }
        repeat--;
    }
end:
    switch (script[18] & 0xf0) {
    case 0x00:
        player_render_frame_and_release_pool();
        menu_item_buy_sell_controller(script[18] & 0xf);
        break;
    case 0x10:
    case 0x20:
        player_render_frame_and_release_pool();
        break;
    case 0x30:
        if (cur_avatar_status.wisdom == 4) {
            player_render_frame_and_release_pool();
            n = menu_intellectual_choose_item();
            if (n != -1) {
                render_game_frame(NULL, NULL);
                menu_show_transition_image(6, n + 488);
            }
        }
        break;
    case 0x40:
        player_render_frame_and_release_pool();
        if (menu_prompt_stay(script[18] & 0xf) != -1) {
            movie_state.state = 1;
            movie_state.movie_id = script[18] & 3;
        }
        break;
    }
    cur_evt_state.stream_actor_definition_id = obj->definition_id;
    if (posed && script[17] != 0xff) {
        actor_animation_seek_phase(obj, script[17], 0, 0xfff, *(u16 *)(script + 14));
        obj->animation_id = anim;
    }
    player_clear_motion();
    cur_evt_state.interaction_handled = 1;
}

/* Spawns MapObject 0x17c, links obj to it (its index - 124) and returns it. */
ADDRESS(0x8005c7e8, 0x7c)
MapObject *event_spawn_effect_object(MapObject *obj, s32 id)
{
    MapObject *made;

    made = map_object_effect_pool_acquire(0x17c, 0x10, -1);
    obj->arg.b.unk39 = made - map_objects_slots.objects - 124;
    made->object_id = id;
    made->arg.b.unk38 = 0;
    return made;
}

/* Loads start position n's areas and puts the player there (12: none). */
ADDRESS(0x8005c864, 0x37c)
void player_warp_to_destination(s32 n)
{
    WarpDestination table[14] = {
        {0, 0, 0, 10, 56, 100, 2048},
        {1, 4, 5, 32, 14, 100, 0},
        {2, 2, 2, 57, 36, 100, 0},
        {3, 16, 18, 7, 31, 100, 0},
        {4, 13, 15, 56, 13, 100, 2048},
        {5, 4, 5, 29, 31, 100, 0},
        {6, 17, 19, 34, 67, 100, 2048},
        {7, 7, 9, 19, 29, 104, 0},
        {255, 255, 255, 10, 56, 100, 0},
        {9, 5, 7, 39, 56, 100, 2048},
        {10, 6, 8, 37, 51, 204, 2048},
        {11, 6, 8, 58, 34, 100, 0},
        {27, 9, 11, 40, 35, 100, 0},
        {24, 9, 11, 7, 70, 200, 0},
    };
    WarpDestination *rec;
    s32 yaw;
    s32 z;

    rec = &table[n];
    if (n < 12 || n == 13) {
        if (rec->area == 0xff) {
            return;
        }
        render_frames_with_color_overlay(1, 0, 0x1000, 0x100);
        actor_disable_type3_transition_actors();
    }
    do {
        cd_request_yield();
        resource_advance_transition();
    } while ((s16)asset_status.loading != 0);
    if (rec->area != asset_status.active_resource_ids[0]) {
        resource_request_transition(rec->area, rec->area, rec->area, 0xff, 0xff, 0x7f, 0x7f, 0x7f);
    } else {
        resource_request_transition(0xff, 0xff, rec->area, 0xff, 0xff, 0x7f, 0x7f, 0x7f);
        cur_avatar_status.force_actor_lifecycle_refresh = 1;
    }
    do {
        cd_request_yield();
        resource_advance_transition();
    } while ((s16)asset_status.loading != 0);
    cur_avatar_status.reaction_mode = 0;
    cur_avatar_status.view_rotation_offset_x = cur_avatar_status.view_rotation_offset_y =
        cur_avatar_status.view_rotation_offset_z = 0;
    cur_avatar_status.camera_rotation = cur_avatar_status.camera_rotation_target;
    cur_avatar_status.pos.vx = (rec->x << 11) + 1024;
    z = rec->z << 11;
    cur_avatar_status.pos.vz = z + 1024;
    cur_avatar_status.pos.vy = -(rec->y << 7);
    yaw = -rec->yaw;
    cur_avatar_status.camera_rotation.vy = cur_avatar_status.camera_rotation_target.vy = yaw;
    if (n == 13) {
        cur_avatar_status.camera_rotation.vx = cur_avatar_status.camera_rotation_target.vx =
            cur_avatar_status.camera_rotation.vz =
            cur_avatar_status.camera_rotation_target.vz = 0;
        cur_avatar_status.pos.vz = z + 2000;
    } else {
        render_frames_with_color_overlay(1, 0x1000, 0x1000, 0);
        cd_request_wait_idle();
        render_frames_with_color_overlay(1, 0x1000, 0, -256);
        render_set_color_overlay(0xff, 0, 0, 0);
    }
    if (n != 13) {
        resource_request_transition(0xff, 0xff, 0xff, rec->vab_id, rec->sequence_id, 0x7f, 0x7f, 0x7f);
    }
    if (n < 12) {
        cur_avatar_status.warp_arrived = 1;
        cur_evt_state.interaction_handled = 1;
        player_recalculate_combat_stats();
    }
    cur_avatar_status.reaction_rotation_offset_x = cur_avatar_status.reaction_rotation_offset_y =
        cur_avatar_status.reaction_rotation_offset_z = 0;
}
