/*
 * Part of GAME.EXE object game.view (src/units/game/view.c).
 * The two VRAM scroll records: find a free one, start one, step them each
 * frame.
 */
#include <kf/lib/address.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <psyq/sdk.h>
#include <game/math/math.h>
#include <game/core/memory.h>
#include <game/core/data.h>
#include <game/gfx/render.h>
#include <INLINE.H>
#include <kf/lib/null.h>

/* A free VRAM scroll record, or NULL. */
ADDRESS(0x800350c0, 0x3c)
VramScroll *vram_scroll_find_free(void)
{
    VramScroll *scroll;
    s32 i;

    scroll = scene_display_sys.scroll;
    i = 2;
    do {
        if (scroll->mode == 0xff) {
            return scroll;
        }
        scroll++;
    } while (--i != 0);
    return NULL;
}

/* Starts a VRAM scroll of rect: copied to its place, the source 32 pixels left. */
ADDRESS(0x800350fc, 0x100)
void vram_scroll_start(RECT *rect, s32 delay, s32 step, s32 mode)
{
    VramScroll *scroll;

    scroll = vram_scroll_find_free();
    if (scroll != NULL) {
        scroll->mode = mode;
        scroll->row_offset = 0;
        scroll->update_interval = delay;
        scroll->row_step = step;
        scroll->frames_until_update = 0;
        scroll->copy_rect = *rect;
        scroll->rect = scroll->copy_rect;
        scroll->copy_rect.x -= 32;
        if (mode == 1) {
            scroll->rect.w >>= 2;
            scroll->copy_rect.w >>= 2;
        }
        MoveImage(&scroll->rect, scroll->copy_rect.x, scroll->copy_rect.y);
        DrawSync(0);
    }
}

/*
 * Steps the VRAM scrolls.
 * Not exact: only the rows scrolled and the source height trade $v0/$v1
 * before the first MoveImage (unattributed allocation residue).
 */
ADDRESS(0x800351fc, 0x15c)
void vram_scroll_update(void)
{
    VramScroll *scroll;
    RECT rect;
    RECT unused;
    s32 i;
    s32 x;
    s32 step;
    s32 y;

    scroll = scene_display_sys.scroll;
    for (i = 1; i != -1; i--) {
        if (scroll->frames_until_update == 0) {
            rect = scroll->copy_rect;
            scroll->frames_until_update = scroll->update_interval;
            if (scroll->mode == 1) {
                scroll->row_offset += scroll->row_step;
                if (scroll->row_offset >= scroll->copy_rect.h) {
                    scroll->row_offset -= scroll->copy_rect.h;
                }
                x = scroll->rect.x;
                y = scroll->rect.y + (step = scroll->row_offset);
                rect.h = scroll->copy_rect.h - step;
                MoveImage(&rect, x, y);
                if (scroll->row_offset != 0) {
                    y = scroll->rect.y;
                    rect.y = scroll->copy_rect.y + rect.h;
                    rect.h = scroll->row_offset;
                    MoveImage(&rect, x, y);
                }
            }
        } else {
            scroll->frames_until_update--;
        }
        scroll++;
    }
}
