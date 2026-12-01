/*
 * GAME.EXE: the weapon swing (view target probe, tip vertex, hit window), the
 * weapon magic requirement, weapon and spell magic dispatch, and the magic
 * selection.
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

ADDRESS(0x8002c040, 0x124)
void player_begin_weapon_attack(s32 hand)
{
    if (cur_avatar_status.weapon_attack_phase != -1) {
        return;
    }
    if (cur_avatar_status.equipped_weapon_id == 0xff) {
        return;
    }
    if (cur_avatar_status.paralysis_timer != 0) {
        return;
    }
    cur_avatar_status.weapon_attack_mode = hand;
    cur_avatar_status.weapon_attack_phase = 0;
    if (hand == 0) {
        cur_avatar_status.weapon_attack_window =
            cur_avatar_status.equipped_weapon_record->normal_attack_end_phase;
        cur_avatar_status.weapon_next_sound_phase =
            cur_avatar_status.equipped_weapon_record->normal_attack_sound_phase;
    } else {
        cur_avatar_status.weapon_attack_window =
            cur_avatar_status.equipped_weapon_record->alternate_attack_window_start;
        cur_avatar_status.weapon_next_sound_phase =
            cur_avatar_status.equipped_weapon_record->alternate_attack_sound_start_phase;
    }
    cur_avatar_status.attack_charge_committed = cur_avatar_status.attack_charge_current;
    if (cur_avatar_status.attack_charge_current == 5000
        && cur_avatar_status.magic_charge == cur_avatar_status.attack_charge_current) {
        cur_avatar_status.weapon_attack_fully_charged = 1;
        cur_avatar_status.weapon_magic_shots_configured =
            cur_avatar_status.equipped_weapon_record->magic_shots;
    } else {
        cur_avatar_status.weapon_attack_fully_charged = 0;
    }
    cur_avatar_status.attack_charge_current = 0;
    cur_avatar_status.unkcc = 0;
}

ADDRESS(0x8002c164, 0x1a8)
Actor *player_probe_view_target_and_vectors(s32 speed, VECTOR *offset, SVECTOR *dir, s32 *dist)
{
    SVECTOR rot;
    Actor *object;
    u8 *found;
    s32 y;

    if (offset != NULL) {
        rot.vx = -cur_avatar_status.camera_rotation.vx;
        rot.vy = cur_avatar_status.camera_rotation.vy;
        rot.vz = cur_avatar_status.camera_rotation.vz;
        vector_rotate_yxz(&rot, &cur_avatar_status.magic_origin_offset, offset);
        offset->vx += cur_avatar_status.pos.vx;
        y = offset->vy - 1600;
        offset->vy = y + cur_avatar_status.pos.vy;
        offset->vz += cur_avatar_status.pos.vz;
    }
    object = actor_find_best_in_cone(&cur_avatar_status.pos, cur_avatar_status.camera_rotation.vy,
                                     cur_avatar_status.camera_rotation.vx, 0x55f0, 0x200, 0x200, dist, 0);
    actor_status.player_view_target = object;
    if (object != NULL && (found = actor_find_target_of_type(&actor_status.groups[object->group_index],
                                                             0x82)) != NULL
        && !(object->flags & 0x100)) {
        actor_set_target(object, found);
    }
    if (dir != NULL) {
        rot.vx = cur_avatar_status.camera_rotation.vx;
        rot.vy = cur_avatar_status.camera_rotation.vy;
        rot.vz = cur_avatar_status.camera_rotation.vz;
        pitch_yaw_to_forward_vector(&rot, dir);
        vector3s_scale_shift12(speed, dir);
    }
    return object;
}

/*
 * Casts spell id (77 kinds, MagicRecord indices): aims along magic_origin_offset with
 * player_probe_view_target_and_vectors and spawns the spell's Effect records with effect_construct_record;
 * spells 68, 69, 72 and 73/74 spawn under the ids 120..124. Declared with an
 * ellipsis: the prologue spills all four argument registers and va_start
 * keeps id in its stack slot (read back as a byte for the spawns).
 */
ADDRESS(0x8002c30c, 0xb9c)
void player_dispatch_magic_effect(s32 id, ...)
{
    VECTOR off;
    SVECTOR dir;
    SVECTOR unused;
    s32 dist;
    s32 range;
    Actor *obj;
    Effect *made;
    SVECTOR *row;
    s32 i;
    s32 k;
    s32 index;
    s32 target;
    s32 n;
    s16 yaw;
    va_list args;

    va_start(args, id);
    switch (id) {
    case 0:
        player_probe_view_target_and_vectors(900, &off, &dir, &dist);
    spawn:
        effect_construct_record(10, 0x42, (u8)id, &off, &dir);
        break;
    case 6:
        player_probe_view_target_and_vectors(500, &off, &dir, &dist);
        goto spawn;
    case 62:
        player_probe_view_target_and_vectors(750, &off, &dir, &dist);
        effect_construct_record(10, 0x42, (u8)id, &off, &dir);
        break;
    case 54:
        for (i = 0; i < 4; i++) {
            k = 3 - i;
            cur_avatar_status.magic_origin_offset.vz = k * 800;
            player_probe_view_target_and_vectors(500, &off, &dir, &dist);
            effect_construct_record(10, 0x42, (u8)id, &off, &dir, k);
        }
        break;
    case 55:
        player_probe_view_target_and_vectors(500, &off, &dir, &dist);
        goto spawn;
    case 70:
        player_probe_view_target_and_vectors(500, &off, &dir, &dist);
        effect_construct_record(10, 0x42, (u8)id, &off, &dir, 0);
        break;
    case 64:
        player_probe_view_target_and_vectors(440, &off, &dir, &dist);
        goto spawn;
    case 76:
        player_probe_view_target_and_vectors(450, &off, &dir, &dist);
        goto spawn;
    case 60:
        player_probe_view_target_and_vectors(320, &off, &dir, &dist);
        goto spawn;
    case 58:
        player_probe_view_target_and_vectors(550, &off, &dir, &dist);
        goto spawn;
    case 75:
        player_probe_view_target_and_vectors(720, &off, &dir, &dist);
        effect_construct_record(10, 0x42, 75, &off, &dir);
        break;
    case 15:
        player_probe_view_target_and_vectors(300, &off, &dir, &dist);
        off.vy += 1344;
        dir.vy = 0;
        effect_construct_record(10, 0x42, (u8)id, &off, &dir, &cur_avatar_status.camera_rotation, 0);
        effect_construct_record(10, 0x42, (u8)id, &off, &dir, &cur_avatar_status.camera_rotation, 1);
        break;
    case 7:
        effect_construct_record(10, 0x43, (u8)id, &cur_avatar_status.pos, 0, 0x1000, 0x100, 0x1000, 1);
        break;
    case 8:
        obj = player_probe_view_target_and_vectors(7000, &off, &dir, &dist);
        if (obj == NULL) {
            off.vx += dir.vx;
            off.vz += dir.vz;
            off.vy = cur_avatar_status.pos.vy;
        } else {
            off.vx = (obj->vel.vx << 14) / 650 + obj->pos.vx;
            off.vy = (obj->vel.vy << 14) / 650 + obj->pos.vy;
            off.vz = (obj->vel.vz << 14) / 650 + obj->pos.vz;
            if (collision_query_shapes_with_layer_sample(off.vx, off.vy, off.vz, 10, 10)) {
                off.vx = obj->pos.vx;
                off.vy = obj->pos.vy;
                off.vz = obj->pos.vz;
            }
        }
        effect_construct_record(10, 0x43, 0x5f, &off, 0);
        break;
    case 12:
        obj = player_probe_view_target_and_vectors(7000, &off, &dir, &dist);
        if (obj == NULL) {
            off.vx += dir.vx;
            off.vz += dir.vz;
            off.vy = cur_avatar_status.pos.vy;
        } else {
            off.vx = obj->pos.vx;
            off.vy = obj->pos.vy;
            off.vz = obj->pos.vz;
        }
        effect_construct_record(10, 0x42, 12, &off, 0);
        break;
    case 56:
    case 57:
        player_probe_view_target_and_vectors(700, &off, &dir, &dist);
        effect_construct_record(10, 0x42, (u8)id, &off, &dir, &cur_avatar_status.camera_rotation);
        break;
    case 13:
        player_probe_view_target_and_vectors(700, &off, &dir, &dist);
    spawn2:
        effect_construct_record(10, 0x42, (u8)id, &off, &dir, &cur_avatar_status.camera_rotation);
        break;
    case 11:
        player_probe_view_target_and_vectors(260, &off, &dir, &dist);
        dir.vx += (rand() >> 10) - 16;
        dir.vy += (rand() >> 10) - 16;
        effect_construct_record(10, 0x42, (u8)id, &off, &dir,
                                14 - cur_avatar_status.queued_magic_casts_remaining);
        break;
    case 21:
        player_probe_view_target_and_vectors(260, &off, &dir, &dist);
        effect_construct_record(10, 0x42, (u8)id, &off, &dir);
        break;
    case 19:
        player_probe_view_target_and_vectors(600, &off, &dir, &range);
        if (range != -1) {
            range = range / 600 - 8;
            if (range < 2) {
                range = 2;
            }
        } else {
            range = 10;
        }
        dir.vy = 0;
        effect_construct_record(10, 0x42, 0x71, &off, &dir, range);
        break;
    case 2:
        obj = player_probe_view_target_and_vectors(500, &off, &dir, &dist);
        if (obj == NULL) {
            target = 0xff;
        } else {
            target = obj - actor_status.objects;
        }
        effect_construct_record(10, 0x42, (u8)id, &off, &dir, target,
                                cur_avatar_status.queued_magic_casts_remaining);
        break;
    case 1:
        player_probe_view_target_and_vectors(570, &off, &dir, &dist);
        effect_construct_record(10, 0x42, 1, &off, &dir, &cur_avatar_status.camera_rotation);
        cur_avatar_status.magic_origin_offset.vx += 1000;
        break;
    case 4:
    case 9:
    case 17:
        player_probe_view_target_and_vectors(250, &off, &dir, &dist);
        goto spawn2;
    case 16:
        player_probe_view_target_and_vectors(250, &off, &dir, &dist);
        goto spawn2;
    case 5:
        player_probe_view_target_and_vectors(250, &off, &dir, &dist);
        goto spawn2;
    case 20:
    case 71: {
        SVECTOR unused2;

        yaw = cur_avatar_status.camera_rotation.vy;
        cur_avatar_status.camera_rotation.vy = yaw - (cur_avatar_status.magic_origin_offset.vx << 1);
        player_probe_view_target_and_vectors(170, &off, &dir, &dist);
        cur_avatar_status.magic_origin_offset.vx += 100;
        cur_avatar_status.camera_rotation.vy = yaw;
        effect_construct_record(10, 0x42, (u8)id, &off, &dir, &cur_avatar_status.camera_rotation, 600, 60,
                                128, 140, 160);
        break;
    }
    case 73:
    case 74:
        id = 0x7a;
        row = player_magic_spawn_offsets;
        cur_avatar_status.magic_origin_offset = *row;
        player_probe_view_target_and_vectors(600, &off, &dir, &dist);
        made = effect_construct_record(10, 0x42, (u8)id, &off, &dir, &cur_avatar_status.camera_rotation);
        if (made != NULL) {
            index = made - effect_status.objects;
            row++;
            for (n = 3; n != -1; n--) {
                cur_avatar_status.magic_origin_offset = *row;
                player_probe_view_target_and_vectors(600, &off, &dir, &dist);
                effect_construct_record(10, 0x42, 0x5d, &off, &dir, index);
                row++;
            }
        }
        break;
    case 72:
        id = 0x78;
        row = player_magic_spawn_offsets;
        cur_avatar_status.magic_origin_offset = *row;
        player_probe_view_target_and_vectors(600, &off, &dir, &dist);
        made = effect_construct_record(10, 0x42, (u8)id, &off, &dir, &cur_avatar_status.camera_rotation);
        if (made != NULL) {
            index = made - effect_status.objects;
            row++;
            for (n = 3; n != -1; n--) {
                cur_avatar_status.magic_origin_offset = *row;
                player_probe_view_target_and_vectors(600, &off, &dir, &dist);
                effect_construct_record(10, 0x42, 0x5c, &off, &dir, index);
                row++;
            }
        }
        break;
    case 68:
        player_probe_view_target_and_vectors(1000, &off, &dir, &dist);
        id = 0x7c;
        goto spawn;
    case 69:
        player_probe_view_target_and_vectors(1000, &off, &dir, &dist);
        id = 0x7b;
        goto spawn2;
    case 66:
        player_probe_view_target_and_vectors(900, &off, &dir, &dist);
        effect_construct_record(10, 0x42, (u8)id, &off, &dir, &cur_avatar_status.camera_rotation);
        break;
    case 26:
        effect_construct_record(10, 0x40, 0x1a, &cur_avatar_status.pos, &dir, 0);
        effect_construct_record(10, 0x40, 0x1a, &cur_avatar_status.pos, &dir, 1);
        cur_avatar_status.fire_defense_boost_timer = 1800;
        player_recalculate_combat_stats();
        break;
    case 28:
        effect_construct_record(10, 0x40, 0x1c, &cur_avatar_status.pos, &dir, 0);
        effect_construct_record(10, 0x40, 0x1c, &cur_avatar_status.pos, &dir, 1);
        cur_avatar_status.physical_defense_boost_timer = 1800;
        player_recalculate_combat_stats();
        break;
    case 27:
        effect_construct_record(10, 0x40, 0x1b, &cur_avatar_status.pos, &dir);
        cur_avatar_status.damage_immunity_timer = 200;
        player_recalculate_combat_stats();
        break;
    case 25:
        effect_construct_record(10, 0x40, 0x19, &cur_avatar_status.pos, &dir);
        break;
    case 23:
        effect_construct_record(10, 0x40, 0x17, &cur_avatar_status.pos, &dir);
        break;
    case 30:
        effect_construct_record(10, 0x40, 0x1e, &cur_avatar_status.pos, &dir);
        break;
    }
}

/* World position of vertex of the weapon model (no callers). */
ADDRESS(0x8002cea8, 0x138)
void player_sample_weapon_world_vertex(s32 vertex, VECTOR *out)
{
    SVECTOR v;
    SVECTOR rot;
    s32 y;

    rot.vx = cur_avatar_status.camera_rotation.vx
        - cur_avatar_status.equipped_weapon_record->rotation_offset_x;
    rot.vy = cur_avatar_status.camera_rotation.vy
        - cur_avatar_status.equipped_weapon_record->rotation_offset_y;
    rot.vz = cur_avatar_status.camera_rotation.vz
        + cur_avatar_status.equipped_weapon_record->rotation_offset_z;
    animation_sample_vertex(0x20, cur_avatar_status.weapon_attack_mode, cur_avatar_status.weapon_attack_phase,
                            vertex, &v);
    v.vx -= cur_avatar_status.equipped_weapon_record->position_offset_x;
    v.vy += cur_avatar_status.equipped_weapon_record->position_offset_y;
    v.vz -= cur_avatar_status.equipped_weapon_record->position_offset_z;
    vector_rotate_yxz(&rot, &v, out);
    out->vx += cur_avatar_status.pos.vx;
    out->vz += cur_avatar_status.pos.vz;
    y = out->vy - 1600;
    out->vy = y + (cur_avatar_status.camera_vertical_offset + cur_avatar_status.pos.vy
                   + cur_avatar_status.landing_vertical_offset);
}

/*
 * Whether the weapon's spell of hand (0: WeaponRecord.unk3, 1: alternate_magic_id) may be cast:
 * the spell must be learned; weapon 2 and 13..17 always may, others need
 * physical_power and every magic[] at 50 or more.
 */
ADDRESS(0x8002cfe0, 0x150)
s32 player_meets_weapon_magic_requirement(s32 hand)
{
    s32 n = 5;
    s32 low;

    if (cur_avatar_status.equipped_weapon_id != 0xff) {
        if (hand == 0 && cur_avatar_status.equipped_weapon_record->unk0[3] != 0xff
            && effect_status.magic_records[cur_avatar_status.equipped_weapon_record->unk0[3]].menu_available == 0) {
            return 0;
        }
        if (hand == 1 && cur_avatar_status.equipped_weapon_record->alternate_magic_id != 0xff
            && effect_status.magic_records[cur_avatar_status.equipped_weapon_record->alternate_magic_id].menu_available == 0) {
            return 0;
        }
    }
    switch (cur_avatar_status.equipped_weapon_id) {
    case 2:
    case 13:
    case 14:
    case 15:
    case 16:
    case 17:
        return 1;
    }
    low = 999;
    while (--n != -1) {
        if (cur_avatar_status.magic[n] < low) {
            low = cur_avatar_status.magic[n];
        }
    }
    return cur_avatar_status.physical_power >= 50 && low >= 50;
}

/* Casts spell id (MagicRecord) along dir when mp covers its cost; pay takes the cost. */
ADDRESS(0x8002d130, 0x170)
void player_dispatch_weapon_magic(s32 id, s32 pay, s32 dir)
{
    VECTOR unused;
    MagicRecord *r = &effect_status.magic_records[id];

    if (cur_avatar_status.mp < r->mp_cost) {
        return;
    }
    cur_avatar_status.selected_magic_record = r;
    if (pay) {
        cur_avatar_status.magic_charge = 0;
        cur_avatar_status.magic_charge_delay = 0;
        cur_avatar_status.mp -= r->mp_cost;
        if (id == 0x36) {
            audio_play_sound(0x63, 0x6e);
        }
    }
    switch (id) {
    case 0x42:
        dir <<= 9;
        cur_avatar_status.magic_origin_offset.vx = rcos(dir) >> 3;
        cur_avatar_status.magic_origin_offset.vy = rsin(dir) >> 3;
        cur_avatar_status.magic_origin_offset.vz = 600;
        player_dispatch_magic_effect(id);
        break;
    case 0x47:
        audio_play_sound(0x61, 0x6e);
        cur_avatar_status.magic_origin_offset.vx = 0;
        cur_avatar_status.magic_origin_offset.vy = dir * 300 - 300;
        cur_avatar_status.magic_origin_offset.vz = 400;
        player_dispatch_magic_effect(id);
        break;
    default:
        cur_avatar_status.magic_origin_offset.vx = 200;
        cur_avatar_status.magic_origin_offset.vy = 200;
        cur_avatar_status.magic_origin_offset.vz = 400;
        player_dispatch_magic_effect(id);
        break;
    }
}

/*
 * Weapon swing and bow update (once per frame): weapon_attack_phase runs the swing of the
 * held weapon (equipped_weapon_record) from 0 to 4096; the bows (27, 28) spend an
 * arrow (event_item_counters_table) and aim it, the other weapons cast the weapon spell,
 * play the swing sound and probe for an Actor along the swing.
 */
ADDRESS(0x8002d2a0, 0xc4c)
void player_update_weapon_attack(void)
{
    SVECTOR v;
    SVECTOR rot;
    VECTOR a;
    VECTOR step;
    VECTOR from;
    VECTOR b;
    VECTOR probe;
    SVECTOR dir;
    s32 dist;
    WeaponRecord *w;
    Effect *arrow;
    Actor *obj;
    ActorGroup *def;
    VECTOR *target;
    s32 speed;
    s32 hit;
    s32 div;
    s32 limit;
    s32 add;
    u8 id;
    s32 item;
    s32 count;
    s32 d;
    s32 weight;
    s32 n;
    s32 found;
    s32 angle;

    w = cur_avatar_status.equipped_weapon_record;
    switch (cur_avatar_status.equipped_weapon_id) {
    case 27:
    case 28:
        if (cur_avatar_status.weapon_attack_phase != -1) {
        switch (cur_avatar_status.weapon_attack_mode) {
        case 0:
            if (cur_avatar_status.weapon_attack_phase == 0) {
                switch (cur_avatar_status.equipped_weapon_id) {
                case 27:
                    id = 0x51;
                    item = 0x93;
                    break;
                case 28:
                    id = 0x52;
                    item = 0x94;
                    break;
                }
                count = event_item_counters_table[0][item];
                if (count != 0) {
                    event_item_counters_table[0][item] = --count;
                    arrow = effect_construct_record(10, 0x42, id, &cur_avatar_status.pos, 0,
                                                    &cur_avatar_status.camera_rotation);
                    cur_avatar_status.weapon_effect = arrow;
                    if (arrow != NULL) {
                        arrow->phase = 99;
                    }
                    if (cur_avatar_status.equipped_weapon_id == 28) {
                        d = (rand() * 5 >> 15) + 3;
                        if (d >= cur_avatar_status.hp) {
                            cur_avatar_status.hp = 0;
                            player_death_begin(NULL);
                        } else {
                            cur_avatar_status.hp -= d;
                        }
                    }
                } else {
                    cur_avatar_status.weapon_effect = NULL;
                }
            }
            cur_avatar_status.weapon_attack_phase += w->attack_phase_step;
            if (cur_avatar_status.weapon_attack_phase >= 4095) {
                cur_avatar_status.weapon_attack_phase = 0xfff;
            }
            if (cur_avatar_status.weapon_attack_phase >= w->normal_attack_end_phase) {
                if (cur_avatar_status.attack_charge_current == 0) {
                    audio_play_sound(0x60, 0x6e);
                }
                cur_avatar_status.attack_charge_current = (cur_avatar_status.weapon_attack_phase - w->normal_attack_end_phase) * 5000 / (0xfff - w->normal_attack_end_phase);
            } else {
                cur_avatar_status.attack_charge_current = 0;
            }
            arrow = cur_avatar_status.weapon_effect;
            if (arrow != NULL) {
                rot.vx = cur_avatar_status.camera_rotation.vx - w->rotation_offset_x;
                rot.vy = cur_avatar_status.camera_rotation.vy - w->rotation_offset_y;
                rot.vz = cur_avatar_status.camera_rotation.vz + w->rotation_offset_z;
                animation_sample_vertex(0x20, cur_avatar_status.weapon_attack_mode,
                                        cur_avatar_status.weapon_attack_phase, w->initial_vertex_index, &v);
                v.vx -= w->position_offset_x;
                v.vy += w->position_offset_y;
                v.vz -= w->position_offset_z;
                vector_rotate_yxz(&rot, &v, &a);
                arrow->pos.vx = cur_avatar_status.pos.vx + a.vx;
                arrow->pos.vz = cur_avatar_status.pos.vz + a.vz;
                arrow->pos.vy = cur_avatar_status.pos.vy + a.vy + cur_avatar_status.camera_vertical_offset
                    + cur_avatar_status.landing_vertical_offset - 1600;
                animation_sample_vertex(0x20, cur_avatar_status.weapon_attack_mode,
                                        cur_avatar_status.weapon_attack_phase, w->final_vertex_index, &v);
                v.vx -= w->position_offset_x;
                v.vy += w->position_offset_y;
                v.vz -= w->position_offset_z;
                vector_rotate_yxz(&rot, &v, &b);
                vector_displacement_to_pitch_yaw(a.vx - b.vx, a.vy - b.vy, a.vz - b.vz, &arrow->angle);
            }
            if (cur_avatar_status.pad_buttons & action_button_masks[4]) {
                break;
            }
            if (arrow != NULL) {
                arrow->phase = 0;
                pitch_yaw_to_forward_vector(&arrow->angle, &arrow->vel);
                vector3s_scale_shift12(cur_avatar_status.attack_charge_current * 900 / 5000, &arrow->vel);
                arrow->updates_remaining = 50;
                arrow->arg.h.unk44 = arrow->pos.vy;
            }
            cur_avatar_status.weapon_attack_mode = 1;
            cur_avatar_status.weapon_attack_phase = 0;
            break;
        case 1:
            cur_avatar_status.weapon_attack_phase += 400;
            if (cur_avatar_status.weapon_attack_phase >= 4095) {
                cur_avatar_status.weapon_attack_phase = -1;
                cur_avatar_status.attack_charge_current = 0;
            }
            break;
        }
        } else {
            cur_avatar_status.attack_charge_current = 0;
            cur_avatar_status.weapon_charge_delay = 0;
        }
        break;
    case 0xff:
        break;
    default:
        if (cur_avatar_status.weapon_attack_phase != -1) {
            s32 scale;

            div = 0;
            if (cur_avatar_status.weapon_attack_mode == 0) {
                speed = w->attack_phase_step;
                hit = w->normal_attack_end_phase;
                limit = w->normal_attack_sound_phase;
                add = 0;
            } else {
                speed = w->alternate_attack_phase_step;
                hit = w->alternate_attack_end_phase;
                div = w->magic_phase_step;
                limit = w->alternate_attack_sound_end_phase;
                add = w->alternate_attack_sound_phase_step;
            }
            cur_avatar_status.weapon_attack_phase += speed;
            if (cur_avatar_status.weapon_attack_mode == 0 && w->unk0[3] != 0xff
                && cur_avatar_status.weapon_attack_fully_charged != 0
                && player_meets_weapon_magic_requirement(0)
                && (cur_avatar_status.pad_buttons & action_button_masks[6])) {
                if (cur_avatar_status.weapon_attack_phase >= w->magic_window_start
                    && cur_avatar_status.weapon_attack_phase <= w->magic_window_end) {
                    if (cur_avatar_status.weapon_magic_shots_configured != 0) {
                        player_dispatch_weapon_magic(w->unk0[3], cur_avatar_status.weapon_magic_shots_configured == w->magic_shots,
                                                     cur_avatar_status.weapon_magic_shots_configured);
                        cur_avatar_status.weapon_magic_shots_configured--;
                    }
                } else {
                    cur_avatar_status.weapon_magic_shots_configured = 0;
                }
            }
            if (cur_avatar_status.weapon_attack_phase >= cur_avatar_status.weapon_next_sound_phase && cur_avatar_status.weapon_attack_phase < cur_avatar_status.weapon_next_sound_phase + speed) {
                if (w->unk0[0] != 0xff) {
                    audio_play_sound(w->unk0[0], 0x50);
                }
                if (cur_avatar_status.weapon_next_sound_phase < limit) {
                    cur_avatar_status.weapon_next_sound_phase += add;
                } else {
                    cur_avatar_status.weapon_next_sound_phase = 5000;
                }
            }
            if (cur_avatar_status.weapon_attack_phase >= cur_avatar_status.weapon_attack_window
                && cur_avatar_status.weapon_attack_phase < cur_avatar_status.weapon_attack_window + speed) {
                if (cur_avatar_status.equipped_weapon_id == 0x21 && cur_avatar_status.magic_charge == 5000) {
                    cur_avatar_status.magic_origin_offset.vx = -200;
                    cur_avatar_status.magic_origin_offset.vy = 200;
                    cur_avatar_status.magic_origin_offset.vz = 400;
                    player_probe_view_target_and_vectors(900, &probe, &dir, &dist);
                    effect_construct_record(10, 0x42, 0, &probe, &dir);
                }
                cur_avatar_status.weapon_guard_active = 0;
                if (cur_avatar_status.weapon_attack_mode == 1) {
                    if (cur_avatar_status.equipped_weapon_id == 13
                        && (cur_avatar_status.pad_buttons & action_button_masks[6])) {
                        cur_avatar_status.weapon_guard_active = 1;
                        cur_avatar_status.weapon_attack_phase -= speed;
                        break;
                    }
                    player_dispatch_weapon_magic(w->alternate_magic_id,
                                                 cur_avatar_status.weapon_attack_phase >= hit,
                                                 (cur_avatar_status.weapon_attack_phase
                                                  - w->alternate_attack_window_start) / div);
                }
                if (cur_avatar_status.weapon_attack_phase >= hit) {
                    target = &from;
                    scale = cur_avatar_status.attack_charge_committed;
                    cur_avatar_status.weapon_attack_window = 5000;
                    cur_avatar_status.weapon_charge_delay = 10;
                    cur_avatar_status.attack_charge_current = 0;
                    from.vx = cur_avatar_status.pos.vx;
                    from.vy = cur_avatar_status.pos.vy - 1000;
                    from.vz = cur_avatar_status.pos.vz;
                } else {
                    target = NULL;
                    scale = cur_avatar_status.attack_charge_committed >> 2;
                    cur_avatar_status.weapon_attack_window += div;
                }
                v.vx = 0;
                v.vy = 0;
                v.vz = w->attack_reach;
                rot.vx = -cur_avatar_status.camera_rotation_target.vx;
                rot.vy = cur_avatar_status.camera_rotation_target.vy;
                rot.vz = 0;
                vector_rotate_yxz(&rot, &v, &step);
                step.vy = (3600 - w->attack_reach) * step.vy / 1800;
                step.vx /= 4;
                step.vy /= 4;
                step.vz /= 4;
                probe.vx = cur_avatar_status.pos.vx;
                probe.vy = cur_avatar_status.pos.vy - 800;
                probe.vz = cur_avatar_status.pos.vz;
                for (n = 3; n != -1; n--) {
                    probe.vx += step.vx;
                    probe.vy += step.vy;
                    probe.vz += step.vz;
                    found = actor_find_overlap_excluding_target_type3(probe.vx, probe.vy, probe.vz, 400, 600);
                    if (found != -1) {
                        obj = &actor_status.objects[found];
                        def = &actor_status.groups[obj->group_index];
                        angle = vector_xz_to_angle(obj->pos.vx - cur_avatar_status.pos.vx,
                                                   obj->pos.vz - cur_avatar_status.pos.vz);
                        if (angle_within_tolerance(cur_avatar_status.camera_rotation.vy, angle,
                                                   def->player_facing_tolerance)
                            && angle_within_tolerance(obj->angle.vy, angle + 2048,
                                                      def->actor_facing_tolerance)) {
                            actor_apply_magic_to_actor(found, cur_avatar_status.physical_power,
                                                       cur_avatar_status.attack_components[0],
                                                       cur_avatar_status.attack_components[1],
                                                       cur_avatar_status.attack_components[2],
                                                       cur_avatar_status.attack_components[3],
                                                       cur_avatar_status.attack_components[4],
                                                       cur_avatar_status.attack_components[5],
                                                       cur_avatar_status.attack_components[6],
                                                       cur_avatar_status.attack_components[7], scale, 80,
                                                       NULL, target);
                            break;
                        }
                    }
                }
            }
            if (cur_avatar_status.weapon_attack_phase >= 4096) {
                cur_avatar_status.weapon_attack_phase = -1;
                cur_avatar_status.weapon_magic_shots_configured = 0;
            }
        } else if (!(cur_avatar_status.pad_buttons & action_button_masks[4])) {
            if (cur_avatar_status.weapon_charge_delay == 0) {
                weight = w->unk0[1];
                if (cur_avatar_status.equipped_arm_id == 0x42) {
                    weight -= weight >> 2;
                }
                if (cur_avatar_status.equipped_arm_id == 0x44) {
                    weight += weight >> 1;
                }
                if (cur_avatar_status.equipped_arm_id == 0x46) {
                    weight >>= 1;
                }
                cur_avatar_status.attack_charge_current +=
                    player_charge_gain_for_rank(cur_avatar_status.physical_power, weight) * 2;
                if (cur_avatar_status.attack_charge_current > 5000) {
                    cur_avatar_status.attack_charge_current = 5000;
                }
            } else {
                cur_avatar_status.weapon_charge_delay--;
            }
        }
        break;
    }
}

/*
 * Starts spell id (MagicRecord): checks and pays its mp cost, then sets the
 * repeat count queued_magic_casts_remaining, the interval queued_magic_repeat_interval
 * and the direction magic_origin_offset that
 * player_update_actions_and_charge casts it with.
 */
ADDRESS(0x8002deec, 0x50c)
void player_select_magic_action(s32 id)
{
    SVECTOR unused;
    MagicRecord *r;
    s32 cost;

    if (cur_avatar_status.queued_magic_id != 0xff) {
        return;
    }
    if (id == 0xff) {
        return;
    }
    r = &effect_status.magic_records[id];
    cost = r->mp_cost;
    if (cur_avatar_status.equipped_head_id == 0x26) {
        cost <<= 1;
    }
    if (cur_avatar_status.equipped_body_id == 0x2e) {
        cost >>= 1;
    }
    if (cur_avatar_status.mp < cost) {
        notify_enqueue(9);
        return;
    }
    if (cur_avatar_status.equipped_weapon_id == 0x1f) {
        return;
    }
    switch (id) {
    case 26:
        if (cur_avatar_status.fire_defense_boost_timer != 0) {
            return;
        }
        cur_avatar_status.queued_magic_casts_remaining = 1;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 27:
        if (cur_avatar_status.damage_immunity_timer != 0) {
            return;
        }
        cur_avatar_status.queued_magic_casts_remaining = 1;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 28:
        if (cur_avatar_status.physical_defense_boost_timer != 0) {
            return;
        }
        cur_avatar_status.queued_magic_casts_remaining = 1;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 25:
        if (cur_avatar_status.poison_timer == 0) {
            return;
        }
        cur_avatar_status.queued_magic_casts_remaining = 1;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 23:
        if (cur_avatar_status.hp == cur_avatar_status.hp_max) {
            return;
        }
        cur_avatar_status.queued_magic_casts_remaining = 1;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 29:
        if (cur_avatar_status.magic_tint_phase_limit != 0) {
            return;
        }
        cur_avatar_status.magic_tint_phase_limit = 900;
        cur_avatar_status.mp -= cost;
        player_increment_magic_training(r);
        return;
    case 30:
        if (cur_avatar_status.hp == cur_avatar_status.hp_max && cur_avatar_status.curse_strength == 0
            && cur_avatar_status.darkness_phase == 0
            && cur_avatar_status.slow_timer == 0 && cur_avatar_status.paralysis_timer == 0) {
            return;
        }
        cur_avatar_status.queued_magic_casts_remaining = 1;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    }
    if (cur_avatar_status.magic_charge < 5000) {
        return;
    }
    switch (id) {
    case 23:
    case 25:
    case 26:
    case 27:
    case 28:
    case 30:
        player_increment_magic_training(r);
        break;
    }
    cur_avatar_status.magic_origin_offset.vx = -200;
    cur_avatar_status.magic_origin_offset.vy = 200;
    cur_avatar_status.magic_origin_offset.vz = 400;
    cur_avatar_status.magic_charge = 0;
    cur_avatar_status.weapon_charge_delay = 0;
    cur_avatar_status.queued_magic_id = id;
    cur_avatar_status.queued_magic_countdown = 1;
    cur_avatar_status.mp -= cost;
    switch (id) {
    case 4:
        cur_avatar_status.magic_origin_offset.vy = -512;
        cur_avatar_status.magic_origin_offset.vx = 0;
        cur_avatar_status.magic_origin_offset.vz = 2000;
        /* fall through */
    case 0:
    case 5:
    case 6:
    case 12:
    case 15:
    case 16:
    case 19:
    case 21:
    case 29:
    case 54:
    case 55:
    case 58:
    case 60:
    case 62:
    case 68:
    case 69:
    case 70:
    case 72:
    case 73:
    case 75:
        cur_avatar_status.queued_magic_casts_remaining = 1;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 76:
        cur_avatar_status.magic_origin_offset.vz = 600;
        cur_avatar_status.magic_origin_offset.vx = 0;
        cur_avatar_status.magic_origin_offset.vy = 0;
        cur_avatar_status.queued_magic_casts_remaining = 1;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 1:
        cur_avatar_status.magic_origin_offset.vx = -2000;
        cur_avatar_status.magic_origin_offset.vy = 1600;
        cur_avatar_status.magic_origin_offset.vz = 1000;
        cur_avatar_status.queued_magic_casts_remaining = 5;
        cur_avatar_status.queued_magic_repeat_interval = 3;
        break;
    case 56:
        cur_avatar_status.magic_origin_offset.vy = 500;
        cur_avatar_status.queued_magic_casts_remaining = 3;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 13:
        cur_avatar_status.magic_origin_offset.vy = 500;
        cur_avatar_status.queued_magic_casts_remaining = 1;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 64:
        cur_avatar_status.queued_magic_casts_remaining = 3;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 66:
        cur_avatar_status.queued_magic_casts_remaining = 1;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 9:
        cur_avatar_status.magic_origin_offset.vy = -400;
        cur_avatar_status.magic_origin_offset.vz = 400;
        cur_avatar_status.magic_origin_offset.vx = 0;
        cur_avatar_status.queued_magic_casts_remaining = 1;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 17:
        cur_avatar_status.magic_origin_offset.vz = 600;
        cur_avatar_status.magic_origin_offset.vy = -600;
        cur_avatar_status.magic_origin_offset.vx = 0;
        cur_avatar_status.queued_magic_casts_remaining = 1;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 20:
    case 71:
        cur_avatar_status.magic_origin_offset.vx = -200;
        cur_avatar_status.queued_magic_casts_remaining = 5;
        cur_avatar_status.queued_magic_repeat_interval = 2;
        break;
    case 2:
        cur_avatar_status.queued_magic_casts_remaining = 3;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 11:
        cur_avatar_status.queued_magic_casts_remaining = 12;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        break;
    case 7:
        cur_avatar_status.queued_magic_casts_remaining = 2;
        cur_avatar_status.queued_magic_repeat_interval = 1;
        cur_avatar_status.magic_origin_offset.vz = 0;
        cur_avatar_status.magic_origin_offset.vy = 0;
        cur_avatar_status.magic_origin_offset.vx = 0;
        break;
    case 8:
        cur_avatar_status.queued_magic_casts_remaining = 4;
        cur_avatar_status.queued_magic_repeat_interval = 2;
        break;
    }
    cur_avatar_status.selected_magic_record = r;
}
