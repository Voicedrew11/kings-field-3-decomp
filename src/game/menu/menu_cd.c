/*
 * The menu's CD reads: the item preview model (request, read, release), installing and restoring
 * the menu's data-ready handler, the asynchronous archive read (cd_archive_start_async_read) and
 * its wait.
 * Part of GAME.EXE object game.menu_root (src/units/game/menu_root.c).
 */
#include <kf/lib/address.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <psyq/sdk.h>
#include <psyq/audio.h>
#include <psyq/libc.h>
#include <psyq/kernel.h>
#include <game/sound/sound.h>
#include <game/core/data.h>
#include <game/cd/cd.h>
#include <game/core/memory.h>
#include <game/gfx/render.h>
#include <game/save/card.h>
#include <game/player/player.h>
#include <game/menu/menu.h>
#include <game/core/misc.h>
#include <game/core/funcs.h>

ADDRESS(0x80027a9c, 0x24)
void menu_request_item_model(u8 item)
{
    menu_item_quantity = 1;
    if (cur_avatar_status.item_preview_enabled != 0) {
        menu_item_model_request = item;
    }
}

ADDRESS(0x80027ac0, 0x9c)
void menu_start_item_model_read(void)
{
    u32 size;

    menu_release_item_model();
    size = cd_archive_entry_extent(6, menu_item_model_request, 0);
    menu_cd_sectors_left = (size + 2047) >> 11;
    menu_cd_read_cursor = menu_cd_read_buffer = (u8 *)memory_allocate(size);
    menu_item_model_read_sectors = cd_archive_start_async_read(6, menu_item_model_request);
    menu_cd_read_state = 1;
    menu_item_model_read_id = menu_item_model_request;
    menu_item_model_request = -1;
    menu_item_preview_translation.vz = 1000;
    menu_item_preview_translation.vx = 0;
    menu_item_preview_translation.vy = 0;
    menu_item_preview_rotation.vx = 0;
    menu_item_preview_rotation.vy = 0;
    menu_item_preview_rotation.vz = 0;
    menu_item_preview_rotation_step = 4;
}

ADDRESS(0x80027b5c, 0x58)
void menu_release_item_model(void)
{
    if (menu_item_model_registered == 1) {
        memory_free((void *)scene_display_sys.tmd_slots[3]);
    } else if (menu_cd_read_state != 0) {
        memory_free((void *)menu_cd_read_buffer);
    }
    menu_cd_read_state = 0;
    menu_item_model_registered = 0;
}

ADDRESS(0x80027bb4, 0xd8)
void menu_cd_install_data_ready_handler(void)
{
    cd_request_wait_idle();
    EnterCriticalSection();
    DisableEvent(cdrom_ctl.error_event);
    DisableEvent(cdrom_ctl.complete_event);
    DisableEvent(cdrom_ctl.ready_event);
    CloseEvent(cdrom_ctl.ready_event);
    cdrom_ctl.ready_event = OpenEvent(HwCdRom, EvSpDR, EvMdINTR,
                                      (void (*)(void))menu_cd_data_ready_handler);
    EnableEvent(cdrom_ctl.ready_event);
    EnableEvent(cdrom_ctl.error_event);
    CdReadyCallback((void (*)(void))menu_cd_data_ready_handler);
    ExitCriticalSection();
    VSync(4);
    VSync(4);
}

ADDRESS(0x80027c8c, 0xfc)
void menu_cd_restore_data_ready_handler(void)
{
    menu_wait_async_read();
    menu_release_item_model();
    menu_item_model_request = -1;
    EnterCriticalSection();
    DisableEvent(cdrom_ctl.error_event);
    DisableEvent(cdrom_ctl.ready_event);
    CloseEvent(cdrom_ctl.ready_event);
    cdrom_ctl.ready_event = OpenEvent(HwCdRom, EvSpDR, EvMdINTR, cd_data_ready_handler);
    EnableEvent(cdrom_ctl.error_event);
    EnableEvent(cdrom_ctl.complete_event);
    EnableEvent(cdrom_ctl.ready_event);
    CdReadyCallback(cd_data_ready_handler);
    ExitCriticalSection();
    CdControl(CdlPause, 0, 0);
    VSync(4);
    VSync(4);
}

ADDRESS(0x80027d88, 0xd8)
s32 cd_archive_start_async_read(u16 file, u16 entry)
{
    CdlLOC pos;
    u8 result[8];
    u8 param[8];
    CdArchive *f;
    s32 size;

    f = &cdrom_ctl.archives[file];
    size = f->sectors[entry + 1] - f->sectors[entry];
    cd_location_add(&f->extent.pos, f->sectors[entry], &pos);
    CdControl(CdlPause, 0, 0);
    param[0] = CdlModeSpeed;
    do {
        CdControl(CdlSetmode, param, 0);
    } while (CdSync(0, result) != CdlComplete);
    do {
        CdControl(CdlReadN, (u8 *)&pos, 0);
    } while (CdSync(0, result) != CdlComplete);
    return size;
}

ADDRESS(0x80027e60, 0x48)
void menu_wait_async_read(void)
{
    if (menu_cd_read_state == 1) {
        do {
            VSync(2);
        } while (menu_cd_read_state == 1);
    }
}

ADDRESS(0x80027ea8, 0x84)
void menu_cd_data_ready_handler(u8 status, u8 *data)
{
    u8 result[8];

    if (menu_cd_read_state == 1 && menu_cd_sectors_left > 0) {
        if (CdReady(1, result) == CdlDiskError) {
            menu_cd_sectors_left = 0;
            menu_cd_read_state = 3;
        } else {
            CdGetSector((void *)menu_cd_read_cursor, 0x200);
            menu_cd_read_cursor += 2048;
            if (--menu_cd_sectors_left == 0) {
                menu_cd_read_state = 2;
            }
        }
    }
}
