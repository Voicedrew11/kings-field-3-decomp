/*
 * The status and records pages: the combat attributes and the conversation records (characters,
 * pages loaded from CD).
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

ADDRESS(0x8001d784, 0x120)
void menu_status_records_controller(void)
{
    MenuList list;
    s32 chosen;
    s32 confirmed;
    s32 result;
    s32 selected = 0;
    s32 i;

    result = MENU_NONE;
    confirmed = 0;
    chosen = -1;
    for (;;) {
        if (chosen != -1 || result != MENU_NONE) {
            input_wait_release();
        }
        switch (chosen) {
        case 0:
            menu_show_combat_attributes();
            break;
        case 1:
            menu_conversation_records_controller();
            break;
        }
        if (result != MENU_NONE) {
            break;
        }
        selected = menu_poll_choice_input(selected, 1, &chosen, &confirmed, &result);
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_draw_window(1, 2, selected, 0);
            menu_present_frame();
        }
    }
}

ADDRESS(0x8001d8a4, 0xa0)
void menu_show_combat_attributes(void)
{
    s32 result = MENU_NONE;
    s32 i;

    for (;;) {
        if (result != MENU_NONE) {
            input_wait_release();
            break;
        }
        input_wait_brief_release();
        if (input_read_mark_active()) {
            menu_play_sound_cue(0xe);
            result = -1;
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_draw_combat_attributes();
            menu_present_frame();
        }
    }
}

ADDRESS(0x8001d944, 0x280)
void menu_conversation_records_controller(void)
{
    s32 result = MENU_NONE;
    s32 page = 0;
    s32 row = 0;
    u8 books[64];
    u8 pages[256];
    s32 count;
    s32 n;
    s32 i;
    s32 j;
    u32 pad;

    count = conversation_records_count_characters();
    i = count;
    j = 0;
    while (--i != -1) {
        books[j] = conversation_records_nth_character(j);
        j++;
    }
    if (count == 0) {
        for (i = 0; i < 3; i++) {
            menu_frame_begin();
            menu_draw_conversation_page(-1);
            menu_present_frame();
        }
        while (!input_read_mark_active()) {
        }
        menu_play_sound_cue(0xe);
        input_wait_release();
        return;
    }
    j = page;
    n = menu_conversation_load_character(books[page], page, pages);
    menu_conversation_load_page(page, pages[row]);
    for (;;) {
        if (result != MENU_NONE) {
            input_wait_release();
            return;
        }
        input_wait_brief_release();
        pad = input_read_mark_active();
        if (pad & menu_cancel_button) {
            menu_play_sound_cue(0xe);
            result = -1;
        } else if (pad & PADLup) {
            menu_play_sound_cue(0xc);
            if (row > 0) {
                row--;
                menu_conversation_load_page(page, pages[row]);
            }
        } else if (pad & PADLdown) {
            menu_play_sound_cue(0xc);
            if (row < n - 1) {
                row++;
                menu_conversation_load_page(page, pages[row]);
            }
        } else if (pad & PADLleft) {
            menu_play_sound_cue(0xc);
            if (page > 0) {
                page--;
                n = menu_conversation_load_character(books[page], page, pages);
                row = 0;
                menu_conversation_load_page(page, pages[0]);
            }
        } else if (pad & PADLright) {
            menu_play_sound_cue(0xc);
            if (page < count - 1) {
                page++;
                n = menu_conversation_load_character(books[page], page, pages);
                row = 0;
                menu_conversation_load_page(page, pages[0]);
            }
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_draw_conversation_page(books[page]);
            menu_present_frame();
        }
    }
}

ADDRESS(0x8001dbc4, 0x10c)
s32 menu_conversation_load_character(s32 index, s32 book, u8 *out)
{
    u16 entry = index + 840;
    u8 *buffer;
    s32 n;
    s32 i;

    buffer = (u8 *)memory_allocate(cd_archive_entry_extent(8, entry, 0));
    cd_archive_read(8, entry, buffer);
    tim_upload_images(buffer);
    DrawSync(0);
    memory_free((void *)buffer);
    n = 0;
    for (i = 0; i < 256; i++) {
        entry = conversation_record_page_entry(book, i);
        if (entry != 0xffff && entry != 0xfffe && entry != 0xfffd) {
            *out++ = i;
            n++;
        }
        if (entry == 0xffff) {
            i = 256;
        }
    }
    return n;
}

ADDRESS(0x8001dcd0, 0xc4)
void menu_conversation_load_page(s32 book, s32 page)
{
    RECT rect;
    u16 entry;
    u8 *buffer;

    setRECT(&rect, 0x3c0, 0x100, 0x40, 0xc8);
    ClearImage(&rect, 0, 0, 0);
    entry = conversation_record_page_entry(book, page);
    if (entry <= 0xf000) {
        buffer = (u8 *)memory_allocate(cd_archive_entry_extent(8, entry, 0));
        cd_archive_read(8, entry, buffer);
        tim_upload_images(buffer);
        DrawSync(0);
        memory_free((void *)buffer);
    }
}
