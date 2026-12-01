/*
 * Part of GAME.EXE object game.display (src/units/game/display.c).
 * The per-frame object drawer: actors, map objects, effects and placed models,
 * flagging the model files and sound banks in use.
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

/*
 * Draws the objects in view once a frame and keeps their files loaded: the
 * Actor records (models from 128, sound banks from 51), the MapObject
 * records (models from 256 and the area bank, sound banks from 147; kind
 * 0x1f plays its sound by the player's distance), the Effect records and
 * the placed models. The passes flag the model ids and sound banks in use
 * and resource_tmd_update_range/resource_vab_update_range load the missing
 * ones and release the rest. The gotos and the scale variable follow King's
 * Field II's function.
 *
 * Not exact, three differences. Retail tests case 0xe5 with a `beq` to the
 * next object and a `j` to the default case; here reorg inverts that pair
 * because the branch is predicted not taken (retail's was not, as if it
 * left an inner loop). Retail loads the constant 1 of the mark stores in
 * each case; here loop.c hoists it, since the object loop has 467 insns at
 * loop time against a limit of 468, so retail's loop was larger at that
 * point. Retail updates map_placed_frame_counter through an address
 * register, the code of a struct member (King's Field II has
 * scene_display_sys.map_placed_frame_counter++); here it is a plain s32.
 */
ADDRESS(0x80040ae4, 0xff0)
void render_scene_and_update_resources(void)
{
    VECTOR pos;
    u8 *model;
    ScratchPad *scratch;
    Actor *obj;
    ActorGroup *def;
    MapObject *rec;
    MapObject *animated;
    MapObjectDef *rec_def;
    Effect *effect;
    MapPlacedEntry *placed;
    VECTOR *at;
    SVECTOR *scale;
    s32 i;
    s32 now;
    s32 near;
    s32 dist;
    s32 volume;
    SoundEffect *sound;
    u16 id;
    u32 mask;
    u32 cells;
    u8 flags;

    scratch = SCRATCH;
    SCRATCH->u.load.model_wanted = SCRATCH->u.load.models;
    SCRATCH->u.load.sound_wanted = SCRATCH->u.load.sounds;
    SCRATCH->ot = scene_display_sys.ot;
    SCRATCH->ot2 = scene_display_sys.ot2;
    repeat_store_word((u32 *)SCRATCH->u.load.models, 0, 0x20);
    repeat_store_word((u32 *)SCRATCH->u.load.sounds, 0, 0x18);
    SCRATCH->draw.count.clut = 0;
    obj = actor_status.objects;
    for (i = 199; i != -1; obj++, i--) {
        if (obj->lifecycle != 1) {
            continue;
        }
        if (obj->flags & 0x2000) {
            mask = obj->layer_mask | 0x10;
        } else {
            mask = obj->layer_mask;
        }
        if (obj->flags & 0x80000) {
            goto wide;
        }
        if (!(map_cell_layer_mask(&obj->pos) & mask)) {
            continue;
        }
    draw:
        resource_registry_get(obj->definition_id + 128, &model);
        if (model != NULL) {
            at = actor_resolve_group_position(obj, &pos);
            if (obj->flags & 0x20) {
                scratch->u.load.angle.vx = scratch->u.load.angle.vy = scratch->u.load.angle.vz = 0;
                render_world_model(obj->layer_mask, obj->definition_id + 128, &obj->pos,
                                   &scratch->u.load.angle, &obj->scale, &obj->animation_cache,
                                   &render_world_identity_matrix, obj->animation_id, obj->animation_phase,
                                   obj->lighting_override_index, obj->lighting_blend, obj->render_mode,
                                   obj->render_depth_offset);
            } else {
                scratch->u.load.angle.vx = obj->angle.vx;
                scratch->u.load.angle.vy = obj->angle.vy + 2048;
                scratch->u.load.angle.vz = obj->angle.vz;
                render_world_model(obj->layer_mask, obj->definition_id + 128, at, &scratch->u.load.angle,
                                   &obj->scale, &obj->animation_cache, &scene_display_sys.view_matrix,
                                   obj->animation_id, obj->animation_phase, obj->lighting_override_index,
                                   obj->lighting_blend, obj->render_mode, obj->render_depth_offset);
            }
        }
        def = &actor_status.groups[obj->group_index];
        scratch->u.load.sounds[def->vab_resource_indices[0]] = 1;
        scratch->u.load.sounds[def->vab_resource_indices[1]] = 1;
        scratch->u.load.models[obj->definition_id] = 1;
        continue;
    wide:
        if (map_cell_layer_mask_radius(&obj->pos, 3) & obj->layer_mask) {
            goto draw;
        }
    }
    resource_tmd_update_range(0, 0, 0x80, 0x80);
    resource_vab_update_range(2, 0x91, 0x33, 0x60);
    now = cdrom_ctl.frames;
    repeat_store_word((u32 *)scratch->u.load.models, 0, 0x53);
    repeat_store_word((u32 *)scratch->u.load.sounds, 0, 8);
    if (scene_display_sys.unk15996 == 0) {
        asset_status.animated_object = NULL;
    }
    rec = map_objects_slots.objects;
    scratch->draw.count.clut = 0;
    for (i = 395; i != -1; rec++, i--) {
        /* The frame keeps 16 unused bytes here, after model: King's Field II
         * builds the rotation in an SVECTOR beside one unreferenced SVECTOR,
         * and this version builds it in the scratchpad. */
        SVECTOR rotation;
        SVECTOR unused;

        if (rec->object_id == 0xff) {
            continue;
        }
        rec->flags &= 0x7f;
        switch (rec->action) {
        case 0xf2:
            if (map_cell_visible(&rec->pos, rec->arg.m.radius_x, rec->arg.m.radius_z) == 0) {
                break;
            }
            scratch->u.load.models[rec->object_id] = 1;
            scale = &rec->scale;
            id = map_object_asset_index(rec->object_id);
            resource_registry_get(id, &model);
            if (model == NULL) {
                break;
            }
            scratch->u.load.angle.vx = rec->angle.vx;
            scratch->u.load.angle.vy = rec->angle.vy + 2048;
            scratch->u.load.angle.vz = rec->angle.vz;
            flags = rec->render_mode;
            pos.vx = ((rec->arg.m.cell_offset_x << 11) + rec->pos.vx) >> 1;
            pos.vz = ((rec->arg.m.cell_offset_z << 11) + rec->pos.vz) >> 1;
            pos.vy = (rec->pos.vy - (rec->arg.m.cell_height << 11)) >> 1;
            render_distant_world_model(rec->layer_mask, id, &pos, &scratch->u.load.angle, scale,
                                       &rec->arg.m.animation_cache, &scene_display_sys.view_matrix,
                                       rec->animation_id, rec->animation_phase, rec->lighting_override_index,
                                       rec->lighting_blend, flags, rec->render_depth_offset);
            rec->flags |= 0x80;
            break;
        case 0xf0:
            if (scene_display_sys.unk15996 == 0) {
                break;
            }
            if (map_cell_visible(&rec->pos, rec->arg.v.radius_x, rec->arg.v.radius_z) == 0) {
                break;
            }
            id = rec->object_id - 221;
            resource_registry_get(id, &model);
            if (model != NULL) {
                render_animated_object(id, &rec->angle, &rec->arg.v.animation_cache, rec->animation_id,
                                       rec->animation_phase, rec->arg.v.blend_mode, rec->arg.v.lighting_index,
                                       0x1fff - rec->arg.v.depth_code);
                rec->flags |= 0x80;
            }
            asset_status.animated_object_copy = *rec;
            asset_status.animated_object = &asset_status.animated_object_copy;
            break;
        case 0x1f:
            if (player_camera_within_map_region(rec->pos.vx >> 11, rec->pos.vz >> 11, rec->arg.s.region_width,
                                                rec->arg.s.region_depth, 0x8000) != 0) {
                sound = &sound_status.effects[rec->arg.s.sound_id + 496];
                if (sound->bank >= 147 && sound->bank < 179) {
                    scratch->u.load.sounds[sound->bank - 147] = 1;
                }
                if (rec->arg.s.next_sound_frame - now < 0) {
                    rec->arg.s.next_sound_frame = now + rec->arg.s.repeat_delay_units * 6;
                    /* One local carries each half extent, the fade distance
                     * and finally the volume (King's Field II's shape). */
                    volume = rec->arg.s.region_width << 10;
                    near = cur_avatar_status.pos.vx - (volume + rec->pos.vx);
                    if (near < 0) {
                        near = -near;
                    }
                    near = volume - near;
                    volume = rec->arg.s.region_depth << 10;
                    dist = cur_avatar_status.pos.vz - (volume + rec->pos.vz);
                    if (dist < 0) {
                        dist = -dist;
                    }
                    dist = volume - dist;
                    if (dist < near) {
                        near = dist;
                    }
                    volume = rec->arg.s.fade_distance << 11;
                    if (near >= volume) {
                        volume = rec->arg.s.maximum_volume;
                    } else {
                        if (volume == 0) {
                            break;
                        }
                        volume = rec->arg.s.maximum_volume * near / volume;
                    }
                    if (rec->arg.s.vertical_attenuation_flags & 1) {
                        dist = cur_avatar_status.pos.vy - rec->pos.vy;
                        if (dist < 0) {
                            dist = -dist;
                        }
                        dist = (rec->arg.s.maximum_volume * dist) >> 13;
                        volume -= dist;
                    }
                    if (volume >= 20) {
                        audio_play_sound(rec->arg.s.sound_id + 496, volume);
                    }
                }
            } else {
                rec->arg.s.next_sound_frame = now + rec->arg.s.repeat_delay_units * 6;
            }
            break;
        default:
            if ((rec->flags & 2) && !(rec->flags & 8)) {
                goto reach;
            }
            cells = map_cell_layer_mask(&rec->pos);
            if (!(cells & rec->layer_mask) && !(rec->flags & 8)) {
                break;
            }
            rec_def = &map_objects_slots.defs[rec->object_id];
        shown:
            scratch->u.load.models[rec->object_id] = 1;
            scratch->u.load.sounds[rec_def->vab_resource_index] = 1;
            scale = &rec->scale;
            id = map_object_asset_index(rec->object_id);
            resource_registry_get(id, &model);
            if (model == NULL) {
                break;
            }
            scratch->u.load.angle.vx = rec->angle.vx;
            scratch->u.load.angle.vy = rec->angle.vy + 2048;
            scratch->u.load.angle.vz = rec->angle.vz;
            flags = rec->render_mode;
            if (rec->flags & 1) {
                if (cells & 4) {
                    flags |= 0x40;
                } else {
                    flags &= 0xbf;
                }
            }
            if (rec->flags & 0x40) {
                scratch->u.load.angle.vx = scratch->u.load.angle.vy = scratch->u.load.angle.vz = 0;
                render_world_model(rec->layer_mask, id, &rec->pos, &scratch->u.load.angle, scale,
                                   &rec->arg.m.animation_cache, &scene_display_sys.pitch_matrix,
                                   rec->animation_id, rec->animation_phase, rec->lighting_override_index,
                                   rec->lighting_blend, flags, rec->render_depth_offset);
            } else if (rec->flags & 8) {
                render_distant_world_model(rec->layer_mask, id, &rec->pos, &scratch->u.load.angle,
                                           scale, &rec->arg.m.animation_cache,
                                           &scene_display_sys.view_matrix, rec->animation_id,
                                           rec->animation_phase, rec->lighting_override_index,
                                           rec->lighting_blend, flags, rec->render_depth_offset);
            } else {
                render_world_model(rec->layer_mask, id, &rec->pos, &scratch->u.load.angle, scale,
                                   &rec->arg.m.animation_cache, &scene_display_sys.view_matrix,
                                   rec->animation_id, rec->animation_phase, rec->lighting_override_index,
                                   rec->lighting_blend, flags, rec->render_depth_offset);
            }
            rec->flags |= 0x80;
            break;
        reach:
            rec_def = &map_objects_slots.defs[rec->object_id];
            cells = map_cell_layer_mask_radius(&rec->pos, rec_def->arg.b.unkc);
            if ((cells & rec->layer_mask) || (rec->flags & 8)) {
                goto shown;
            }
            /* fall through */
        case 0xe5:
        case 0xe9:
            break;
        }
    }
    scratch->u.load.models[265] = 0;
    scratch->u.load.models[264] = 0;
    resource_tmd_update_range(0, 0x80, 0x100, 0x118);
    scratch->u.load.model_wanted = &scratch->u.load.models[300];
    if ((s16)asset_status.loading == 1 && asset_status.area_records_loaded == 1
        && asset_status.requested_resource_ids[0] != 0xff) {
        resource_tmd_update_range(1, asset_status.requested_resource_ids[0] * 32,
                                  asset_status.requested_resource_ids[0] * 32 + 556, 32);
    } else {
        resource_tmd_update_range(1, asset_status.active_resource_ids[0] * 32,
                                  asset_status.active_resource_ids[0] * 32 + 556, 32);
    }
    resource_vab_update_range(2, 0xf1, 0x93, 0x20);
    if ((s16)asset_status.loading == 1 && asset_status.step > 0
        && (animated = asset_status.animated_object) != NULL) {
        id = animated->object_id - 221;
        render_animated_object(id, &animated->angle, &animated->arg.v.animation_cache, animated->animation_id,
                               animated->animation_phase, animated->arg.v.blend_mode, animated->arg.v.lighting_index,
                               0x1fff - animated->arg.v.depth_code);
        animated->flags |= 0x80;
    }
    effect = effect_status.objects;
    for (i = 127; i != -1; effect++, i--) {
        if (effect->type == 0xff) {
            continue;
        }
        if ((effect->render_flags & 3) == 0) {
            continue;
        }
        if ((effect->render_flags & 3) != 2 && !(map_cell_layer_mask(&effect->pos) & effect->layer_mask)) {
            continue;
        }
        scratch->draw.count.clut = effect->clut_offset;
        switch (effect->render_flags & 0xc) {
        case 0:
            scratch->u.load.angle.vx = effect->angle.vx;
            scratch->u.load.angle.vy = effect->angle.vy + 2048;
            scratch->u.load.angle.vz = effect->angle.vz;
            render_world_model(effect->layer_mask, effect->render_id + 40, &effect->pos,
                               &scratch->u.load.angle, &effect->scale, &effect->animation_cache,
                               &scene_display_sys.view_matrix, effect->animation_id, effect->animation_phase,
                               effect->lighting_override_index, effect->lighting_blend, effect->render_mode,
                               -60);
            break;
        case 4:
            render_world_model(effect->layer_mask, effect->render_id + 40, &effect->pos, &effect->angle,
                               &effect->scale, &effect->animation_cache, &render_world_identity_matrix,
                               effect->animation_id, effect->animation_phase, effect->lighting_override_index,
                               effect->lighting_blend, effect->render_mode, -60);
            break;
        case 8:
            render_world_model(effect->layer_mask, effect->render_id + 40, &effect->pos, &effect->angle,
                               &effect->scale, &effect->animation_cache, &scene_display_sys.pitch_matrix,
                               effect->animation_id, effect->animation_phase, effect->lighting_override_index,
                               effect->lighting_blend, effect->render_mode, -60);
            break;
        case 0xc:
            render_world_model(effect->layer_mask, effect->render_id + 40, &effect->pos, &effect->angle,
                               &effect->scale, &effect->animation_cache, NULL, effect->animation_id,
                               effect->animation_phase, effect->lighting_override_index,
                               effect->lighting_blend, effect->render_mode, 20);
            break;
        }
    }
    placed = map_placed_entries;
    scratch->u.load.angle.vx = scratch->u.load.angle.vy = scratch->u.load.angle.vz = 0;
    scratch->draw.count.clut = 0;
    for (i = 127; i != -1; placed++, i--) {
        if (placed->model_index == 0xffff) {
            continue;
        }
        if (placed->model_index & 0x8000) {
            render_distant_world_model(placed->layer_mask, (placed->model_index & 0x7fff) + 40, &placed->pos,
                                       &scratch->u.load.angle, NULL, NULL, &render_world_identity_matrix,
                                       placed->frame_index + 128, 0, 0x3c, 0x1000, 7, 0);
        } else if (map_cell_layer_mask(&placed->pos) & placed->layer_mask) {
            render_world_model(placed->layer_mask, placed->model_index + 40, &placed->pos,
                               &scratch->u.load.angle, NULL, NULL, &scene_display_sys.pitch_matrix,
                               placed->frame_index + 128, 0, 0x36, 0x1000, 5, 0);
        }
        if (placed->frame_period != 0 && map_placed_frame_counter % placed->frame_period == 0) {
            placed->frame_index++;
            if (placed->frame_index >= placed->frame_count) {
                placed->frame_index = 0;
            }
        }
    }
    map_placed_frame_counter++;
}
