/*
 * Part of GAME.EXE object game.display (src/units/game/display.c).
 * The model file registry: select a model file, register one from a TMD
 * archive or as it is.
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

ADDRESS(0x80042b70, 0x38)
void asset_registry_select(u16 id)
{
    u8 *file;

    file = scene_display_sys.models[id];
    scene_display_sys.current_tmd = file + ((ModelFile *)file)->tmd;
}

ADDRESS(0x80042ba8, 0xbc)
void asset_registry_load_tmd_archive(u16 id, u8 *file)
{
    u16 count;
    u32 size;

    count = *(u16 *)file;
    file += 4;
    while (count--) {
        size = *(u32 *)file;
        if (size >= 5) {
            scene_display_sys.models[id] = file;
            asset_registry_select(id);
            tmd_prepare_primitive_indices(scene_display_sys.current_tmd);
        }
        file += size;
        id++;
    }
}

ADDRESS(0x80042c64, 0x48)
void asset_registry_set(u16 id, u8 *file)
{
    scene_display_sys.models[id] = file;
    asset_registry_select(id);
    tmd_prepare_primitive_indices(scene_display_sys.current_tmd);
}
