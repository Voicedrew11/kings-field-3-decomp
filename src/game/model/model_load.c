/*
 * Part of GAME.EXE object game.display (src/units/game/display.c).
 * Model file and sound bank residency: lookup, streamed model reads and the
 * per-frame load-and-release passes; with map_object_asset_index and the map
 * cell visibility tests (map_cell_layer_mask*, map_cell_visible).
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

ADDRESS(0x80040568, 0x80)
u16 map_object_asset_index(u16 id)
{
    if (id < 300) {
        return id + 256;
    }
    if ((s16)asset_status.loading == 1 && asset_status.area_records_loaded == 1
        && asset_status.requested_resource_ids[0] != 0xff) {
        return id + (asset_status.requested_resource_ids[0] * 32 + 256);
    }
    return id + (asset_status.active_resource_ids[0] * 32 + 256);
}

ADDRESS(0x800405e8, 0x70)
void resource_registry_get(u16 id, u8 **out)
{
    u8 *model;
    u8 state;

    model = scene_display_sys.models[id];
    *out = model;
    if (id < 104) {
        return;
    }
    if (model != NULL) {
        state = memory_block_kind(model);
        if (state == 1 || state == 2) {
            return;
        }
    }
    *out = NULL;
}

/* Load-complete callback for a streamed model file. */

ADDRESS(0x80040658, 0x3c)
void resource_tmd_read_complete(u8 *file)
{
    tmd_prepare_primitive_indices(file + *(s32 *)(file + 8));
    memory_block_set_kind(file, 2);
}

ADDRESS(0x80040694, 0x74)
u32 map_cell_layer_mask(VECTOR *pos)
{
    s32 row;
    s32 col;

    row = (pos->vz >> 11) + scene_display_sys.grid_z;
    if (row >= 0 && row < 25) {
        col = (pos->vx >> 11) + scene_display_sys.grid_x;
        if (col >= 0 && col < 25) {
            return scene_display_sys.grid[row][col];
        }
        return 0;
    }
    return 0;
}

ADDRESS(0x80040708, 0xc4)
u32 map_cell_layer_mask_radius(VECTOR *pos, s32 radius)
{
    u8 cells = 0;
    s32 row = (pos->vz >> 11) + scene_display_sys.grid_z - radius;
    s32 col0 = (pos->vx >> 11) + scene_display_sys.grid_x - radius;
    s32 col;
    s32 i;
    s32 j;

    radius *= 2;
    i = radius;
    do {
        if (row >= 0 && (u32)row < 25) {
            col = col0;
            j = radius;
            do {
                if (col >= 0 && (u32)col < 25) {
                    cells |= scene_display_sys.grid[row][col];
                }
                col++;
                j--;
            } while (j != -1);
        }
        row++;
        i--;
    } while (i != -1);
    return cells;
}

ADDRESS(0x800407cc, 0x64)
s32 map_cell_visible(VECTOR *pos, s32 range_x, s32 range_z)
{
    s32 z = pos->vz >> 11;
    s32 x;

    if (z - range_z <= scene_display_sys.view_cell_z && scene_display_sys.view_cell_z <= z + range_z) {
        x = pos->vx >> 11;
        if (x - range_x <= scene_display_sys.view_cell_x && scene_display_sys.view_cell_x <= x + range_x) {
            return 1;
        }
    }
    return 0;
}

ADDRESS(0x80040830, 0xa0)
void resource_tmd_queue_read(s32 file, s32 entry, s32 id)
{
    u8 *model;

    model = memory_arena_allocate_block((HeapBlock *)resource_space, cd_archive_entry_size(file, entry),
                                        &scene_display_sys.models[id]);
    if (model != NULL) {
        memory_block_set_kind(model, 3);
        memory_block_set_tag(model, id);
        cd_archive_queue_read(file, entry, model, (CdCallback)resource_tmd_read_complete);
    }
}

ADDRESS(0x800408d0, 0xf8)
void resource_vab_update_range(s32 file, s32 entry, s32 bank, s32 count)
{
    u8 *wanted;
    s32 end;
    s32 i;

    wanted = SCRATCH->u.load.sound_wanted;
    for (i = entry, end = count + entry; i < end; i++, bank++) {
        SoundBank *record = &sound_status.banks[bank];
        SoundSlot *slot = record->slot;

        if (*wanted++ != 0) {
            if (slot == NULL) {
                audio_queue_vab_stream(file, i, bank);
            } else if (slot->state == 2) {
                slot->state = 1;
            }
        } else if (slot != NULL && slot->state == 1) {
            slot->state = 2;
        }
    }
}

ADDRESS(0x800409c8, 0x11c)
void resource_tmd_update_range(s32 file, s32 entry, s32 id, s32 count)
{
    u8 *wanted;
    s32 end;
    u8 *model;
    s32 i;

    wanted = SCRATCH->u.load.model_wanted;
    for (i = entry, end = count + entry; i < end; i++, id++) {
        if (*wanted++ != 0) {
            model = scene_display_sys.models[id];
            if (model == NULL) {
                resource_tmd_queue_read(file, i, id);
                continue;
            }
            if (memory_block_kind(model) == 1) {
                memory_block_set_kind(model, 2);
            }
        } else {
            model = scene_display_sys.models[id];
            if (model != NULL && memory_block_kind(model) != 3) {
                memory_block_set_kind(model, 1);
            }
        }
    }
}
