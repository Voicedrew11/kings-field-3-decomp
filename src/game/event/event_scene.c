/*
 * GAME.EXE: the item use dispatcher event_scene_command_dispatch, the item
 * counts, a timed screen tint fade and the brighten-and-leave fade
 * func_8005da94.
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

/* Uses item id at pos/angle (stat raises, objects near the player, start-position moves),
 * then passes it to the loaded FDAT module's handler 2; message 10 when nothing took it. */
ADDRESS(0x8005cbe0, 0xbdc)
void event_scene_command_dispatch(VECTOR *pos, SVECTOR *angle, s32 id)
{
    VECTOR unused[2]; /* the frame keeps 32 unused bytes here */
    Actor *o88;
    MapObject *obj;
    MapObject *obj2;
    Actor *o88b;
    MapObject *obj2b;
    Actor *target;
    MapObject *made;
    s32 dist;
    s32 i;
    s32 element;
    s32 flag;
    s32 n;
    s32 k;
    s32 j;

    cur_evt_state.interaction_handled = 0;
    switch (id) {
    case 113:
        element = 0;
        goto raise;
    case 114:
        element = 1;
        goto raise;
    case 115:
        element = 2;
        goto raise;
    case 116:
        element = 3;
        goto raise;
    case 117:
        element = 4;
    raise:
        game_counter_decrement(id);
        for (j = 2; j != -1; j--) {
            cur_avatar_status.base_magic[element]++;
            if (cur_avatar_status.base_magic[element] >= 1000) {
                cur_avatar_status.base_magic[element] = 999;
            } else {
                player_learn_element_magic(element);
                player_recalculate_combat_stats();
                if (cur_evt_state.interaction_handled == 0) {
                    cur_evt_state.interaction_handled = 1;
                    notify_enqueue(element + 18);
                }
            }
        }
        break;
    case 110:
        game_counter_decrement(id);
        for (i = 4; i != -1; i--) {
            cur_avatar_status.base_magic[i]++;
            if (cur_avatar_status.base_magic[i] >= 1000) {
                cur_avatar_status.base_magic[i] = 999;
            } else {
                player_learn_element_magic(i);
                player_recalculate_combat_stats();
                if (cur_evt_state.interaction_handled == 0) {
                    cur_evt_state.interaction_handled = 1;
                    notify_enqueue(13);
                }
            }
        }
        break;
    case 111:
        for (j = 2; j != -1; j--) {
            cur_avatar_status.base_physical_power++;
            if (cur_avatar_status.base_physical_power >= 1000) {
                cur_avatar_status.base_physical_power = 999;
            } else {
                player_recalculate_combat_stats();
                if (cur_evt_state.interaction_handled == 0) {
                    cur_evt_state.interaction_handled = 1;
                    notify_enqueue(1);
                }
            }
        }
        break;
    case 112:
        cur_avatar_status.wisdom++;
        if (cur_avatar_status.wisdom >= 5) {
            cur_avatar_status.wisdom = 4;
            break;
        }
        player_recalculate_combat_stats();
        if (cur_evt_state.interaction_handled == 0) {
            cur_evt_state.interaction_handled = 1;
            notify_enqueue(2);
        }
        break;
    case 128:
        if (asset_status.active_resource_ids[0] == 6) {
            k = 0;
            for (;;) {
                k = map_object_find_interaction_target(k, pos, 800, 1700, angle->vy, 512);
                if (k == -1) {
                    break;
                }
                if (k == 0x5b) {
                    cur_evt_state.interaction_handled = 1;
                    game_counter_decrement(0x80);
                    obj2 = &map_objects_slots.objects[0x5b];
                    i = 16;
                    o88 = &actor_status.objects[3];
                    o88->lifecycle = 0;
                    o88->slot_state = 2;
                    while (o88->lifecycle == 0) {
                        actor_update_frame();
                        cd_request_service_vab();
                        cd_request_service_stream();
                        render_game_frame(NULL, NULL);
                    }
                    cd_request_wait_idle();
                    o88->render_depth_offset = -1;
                    obj2->lighting_blend = 0x400;
                    obj2->render_mode = 5;
                    o88->lighting_blend = 0x1000;
                    o88->render_mode = 5;
                    while (--i != -1) {
                        if (o88->render_depth_offset > 100) {
                            o88->render_depth_offset -= 8;
                            obj2->scale.vx += 8;
                            obj2->scale.vz += 8;
                            obj2->lighting_blend += 256;
                            o88->lighting_blend -= 256;
                        } else {
                            o88->render_depth_offset = 100;
                        }
                        cd_request_service_vab();
                        cd_request_service_stream();
                        render_game_frame(NULL, NULL);
                    }
                    o88->lighting_blend = 0x800;
                    o88->render_mode = 0;
                    o88->slot_state = 1;
                    obj2->object_id = 0xff;
                    cur_evt_state.unke[0x19] = 1;
                    break;
                }
                if (k == 0x53) {
                    cur_evt_state.interaction_handled = 1;
                    game_counter_decrement(0x80);
                    o88b = &actor_status.objects[58];
                    o88b->lifecycle = 0;
                    o88b->slot_state = 2;
                    actor_select_target_type_in_own_group(o88b, 0x15);
                    obj2b = &map_objects_slots.objects[0x53];
                    i = 16;
                    while (o88b->lifecycle == 0) {
                        actor_update_frame();
                        o88b->animation_phase = 0;
                        cd_request_service_vab();
                        cd_request_service_stream();
                        render_game_frame(NULL, NULL);
                    }
                    cd_request_wait_idle();
                    o88b->render_depth_offset = -1;
                    obj2b->lighting_blend = 0x400;
                    obj2b->render_mode = 5;
                    o88b->lighting_blend = 0x1000;
                    o88b->render_mode = 5;
                    while (--i != -1) {
                        if (o88b->render_depth_offset > 0) {
                            o88b->render_depth_offset -= 8;
                            obj2b->scale.vx += 8;
                            obj2b->scale.vz += 8;
                            obj2b->lighting_blend += 256;
                            o88b->lighting_blend -= 256;
                        } else {
                            o88b->render_depth_offset = 0;
                        }
                        cd_request_service_vab();
                        cd_request_service_stream();
                        render_game_frame(NULL, NULL);
                    }
                    o88b->lighting_blend = 0x800;
                    o88b->render_mode = 0;
                    o88b->slot_state = 1;
                    obj2b->object_id = 0xff;
                    cur_evt_state.unk2c[0] = 1;
                    break;
                }
                k++;
            }
        }
        if (cur_evt_state.interaction_handled == 0) {
            game_counter_decrement(id);
            cur_avatar_status.magic_boost_timer = 900;
            cur_evt_state.interaction_handled = 1;
            player_recalculate_combat_stats();
        }
        break;
    case 135:
    case 137:
    case 138:
    case 139:
    case 140:
    case 142:
    case 144:
        i = 0;
        for (;;) {
            i = map_object_find_interaction_target(i, pos, 800, 1700, angle->vy, 512);
            if (i == -1) {
                goto done;
            }
            switch (map_object_check_and_consume_marker(&map_objects_slots.objects[i], id)) {
            case 0:
                break;
            case 1:
                audio_play_sound_16();
                cur_evt_state.interaction_handled = 1;
                goto done;
            case 3:
                notify_enqueue(7);
                cur_evt_state.interaction_handled = 1;
                goto done;
            case 4:
                notify_enqueue(7);
                cur_evt_state.interaction_handled = 1;
                goto done;
            }
            i++;
        }
    case 141:
        i = map_object_find_interaction_target(0, pos, 800, 1700, angle->vy, 512);
        if (i == -1) {
            break;
        }
        made = &map_objects_slots.objects[i];
        if (made->object_id == 0x101) {
            if (made->arg.b.unk38 == 0xff) {
                made->arg.b.unk38 = id;
                made->action_state = 0;
                cur_evt_state.interaction_handled = 1;
                game_counter_decrement(id);
                event_spawn_effect_object(made, id);
            }
        } else if (map_object_check_and_consume_marker(made, id) == 3) {
            notify_enqueue(7);
            cur_evt_state.interaction_handled = 1;
        }
        break;
    case 136:
        i = 0;
        for (;;) {
            i = map_object_find_interaction_target(i, pos, 800, 1700, angle->vy, 512);
            if (i == -1) {
                break;
            }
            obj = &map_objects_slots.objects[i];
            if (obj->object_id == 0xa2) {
                if (obj->arg.b.unk38 == 0x88) {
                    obj->arg.b.unk38 = 0xfe;
                    cur_evt_state.interaction_handled = 1;
                    game_counter_decrement(id);
                }
            } else if (obj->object_id == 0x102) {
                if (obj->arg.b.unk38 == 0xff) {
                    MapObject *made;

                    obj->arg.b.unk38 = id;
                    obj->action_state = 0;
                    cur_evt_state.interaction_handled = 1;
                    game_counter_decrement(id);
                    made = map_object_effect_pool_acquire(350, 10, map_objects_slots.scatter_pool_sequence);
                    map_object_reset(made);
                    made->arg.h.unk3c = map_objects_slots.scatter_pool_sequence++;
                    made->object_id = id;
                    made->arg.b.unk38 = 0;
                    obj->arg.b.unk39 = made - map_objects_slots.objects - 94;
                }
            } else if (map_object_check_and_consume_marker(obj, id) == 3) {
                notify_enqueue(7);
                cur_evt_state.interaction_handled = 1;
            }
            i++;
        }
        break;
    case 118:
        i = map_object_find_interaction_target(0, pos, 800, 1700, angle->vy, 512);
        if (i == -1) {
            break;
        }
        if (map_objects_slots.objects[i].object_id == 0xfe) {
            if (game_counter_increment(0x77) == 0) {
                notify_enqueue(12);
                game_counter_decrement(id);
            }
            cur_evt_state.interaction_handled = 1;
        } else if (map_objects_slots.objects[i].object_id == 0xfb) {
            if (game_counter_increment(0x78) == 0) {
                notify_enqueue(12);
                game_counter_decrement(id);
            }
            cur_evt_state.interaction_handled = 1;
        }
        break;
    case 130:
        k = 1;
        goto start;
    case 131:
        k = 6;
        goto start;
    case 132:
        k = 9;
        goto start;
    case 150:
    case 151:
    case 152:
    case 153:
    case 154:
    case 155:
    case 156:
    case 157:
    case 158:
    case 159:
    case 160:
    case 161:
        k = id - 150;
        if ((u32)k >= 12) {
            break;
        }
    start:
        if (asset_status.active_resource_ids[0] == 25 || asset_status.active_resource_ids[0] == 27) {
            k = 0;
            break;
        }
        if ((s16)asset_status.loading == 1
            && (asset_status.requested_resource_ids[0] == 25
                || asset_status.requested_resource_ids[0] == 27)) {
            break;
        }
        player_warp_to_destination(k);
        break;
    case 104:
    case 105:
    case 106:
    case 107:
    case 108:
    case 109:
    case 119:
    case 120:
        cur_evt_state.interaction_handled = 1;
        break;
    case 101:
        flag = 2;
        if (cur_avatar_status.map_layer_offset == 0) {
            flag = 1;
        }
        target = actor_find_best_in_cone(pos, angle->vy, angle->vx, 8000, 500, 500, &dist, -1);
        if (target != NULL && target->layer_mask == flag) {
            menu_show_transition_image(6, target->definition_id + 270);
            cur_evt_state.interaction_handled = 1;
        } else {
            n = map_object_find_interaction_target(0, pos, 800, 1700, angle->vy, 512);
            if (n != -1 && map_objects_slots.objects[n].layer_mask != 0 && n == 11
                && asset_status.active_resource_ids[0] == 17) {
                menu_show_transition_image(6, 305);
                cur_evt_state.interaction_handled = 1;
            }
        }
        if (cur_evt_state.interaction_handled == 0) {
            obj = map_objects_slots.objects;
            for (i = 395; i != -1; i--, obj++) {
                if (map_objects_slots.defs[obj->object_id].action == 0xe2 && obj->arg.b.unk40 == flag
                    && player_camera_within_map_region(obj->pos.vx >> 11, obj->pos.vz >> 11, obj->arg.b.unk38,
                                                       obj->arg.b.unk39,
                                                       0x8000) != 0) {
                    menu_show_transition_image(6, obj->arg.h.unk3a + 810);
                    cur_evt_state.interaction_handled = 1;
                    break;
                }
            }
        }
        break;
    }
done:
    asset_status.handlers->use_item(pos, angle, id);
    if (cur_evt_state.interaction_handled == 0) {
        notify_enqueue(10);
    }
    player_clear_motion();
}

/* Non-zero when either count of id is. */
ADDRESS(0x8005d7bc, 0x3c)
s32 game_counter_is_nonzero(s32 id)
{
    if (event_item_counters_table[0][id] == 0) {
        return event_item_counters_table[1][id] != 0;
    }
    return 1;
}

/* Takes one of id (first count first); 1 when there is none. */
ADDRESS(0x8005d7f8, 0xa0)
s32 game_counter_decrement(s32 id)
{
    if (event_item_counters_table[0][id] != 0) {
        event_item_counters_table[0][id]--;
    } else if (event_item_counters_table[1][id] != 0) {
        event_item_counters_table[1][id]--;
    } else {
        return 1;
    }
    asset_status.handlers->on_item_removed();
    return 0;
}

/* Adds one of id (each count holds 99); 1 and message 11 when both are full. */
ADDRESS(0x8005d898, 0xb0)
s32 game_counter_increment(s32 id)
{
    if (event_item_counters_table[0][id] < 99) {
        event_item_counters_table[0][id]++;
    } else if (event_item_counters_table[1][id] < 99) {
        event_item_counters_table[1][id]++;
    } else {
        notify_enqueue(11);
        return 1;
    }
    asset_status.handlers->on_item_added();
    return 0;
}

/* Fades the screen tint from (r0, g0, b0) to (r1, g1, b1), step per frame out of 4096. */
ADDRESS(0x8005d948, 0x14c)
void color_overlay_transition(s32 step, s32 r0, s32 g0, s32 b0, s32 r1, s32 g1, s32 b1)
{
    s32 t;
    s32 r;
    s32 g;

    t = 0;
    do {
        light_reset_records();
        render_reset_color_overlays();
        light_refresh_record_rotations();
        r = fixed_lerp_q12(r0, r1, t);
        g = fixed_lerp_q12(g0, g1, t);
        accumulate_color_overlay(r, g, fixed_lerp_q12(b0, b1, t), 0x800, 1);
        t += step;
        player_update_status_visuals();
        render_game_frame(NULL, NULL);
    } while (t < 4096);
    light_reset_records();
    render_reset_color_overlays();
    light_refresh_record_rotations();
    accumulate_color_overlay(r1, g1, b1, 0x800, 1);
    player_update_status_visuals();
    render_game_frame(NULL, NULL);
}

/* Brightens the screen over 33 frames, then sets main_end_flag to 1. */
ADDRESS(0x8005da94, 0x9c)
void func_8005da94(void)
{
    VECTOR pos;
    SVECTOR angle;
    s32 i;
    s32 v;

    i = 0;
    for (;;) {
        v = i * i >> 16;
        if (v >= 256) {
            v = 255;
        }
        render_set_color_overlay(0x82, v, v, v);
        cd_request_service_vab();
        cd_request_service_stream();
        player_get_camera_pose(&pos, &angle);
        render_game_frame(&pos, &angle);
        if (i >= 4096) {
            break;
        }
        i += 128;
    }
    main_end_flag = 1;
}
