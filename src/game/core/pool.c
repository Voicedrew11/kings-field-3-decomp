/*
 * Part of GAME.EXE object game.display (src/units/game/display.c).
 * The 12 animation pose slots: reset, mark in use, release, allocate.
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

ADDRESS(0x80043828, 0x30)
void pool_reset(void)
{
    AnimSlot *slot;
    u16 n;

    slot = scene_display_sys.slots;
    n = 12;
    do {
        slot->state = 0;
        slot->pose = NULL;
        slot++;
    } while (--n != 0);
}

ADDRESS(0x80043858, 0x3c)
void pool_mark_allocated(void)
{
    AnimSlot *slot;
    u16 n;

    slot = scene_display_sys.slots;
    n = 12;
    do {
        if (slot->state != 0) {
            slot->state = 1;
        }
        slot++;
    } while (--n != 0);
}

ADDRESS(0x80043894, 0x4c)
void pool_record_release(AnimSlot *slot)
{
    slot->state = 0;
    *slot->owner = NULL;
    if (slot->pose != NULL) {
        free((void *)slot->pose);
        slot->pose = NULL;
    }
}

ADDRESS(0x800438e0, 0x60)
void pool_release_all(void)
{
    AnimSlot *slot;
    s16 n;

    slot = scene_display_sys.slots;
    n = 12;
    do {
        if (slot->state != 0) {
            pool_record_release(slot);
        }
        slot++;
    } while (--n != 0);
}

ADDRESS(0x80043940, 0x70)
void pool_release_stale(void)
{
    AnimSlot *slot;
    u16 n;

    slot = scene_display_sys.slots;
    n = 12;
    do {
        if (slot->state == 1) {
            pool_record_release(slot);
        }
        slot++;
    } while (--n != 0);
}

ADDRESS(0x800439b0, 0x58)
void pool_allocate(AnimSlot **out)
{
    u16 n;

    *out = scene_display_sys.slots;
    n = 12;
    do {
        if ((*out)->state == 0) {
            (*out)->anim = 0xff;
            return;
        }
        (*out)++;
    } while (--n != 0);
    *out = NULL;
}
