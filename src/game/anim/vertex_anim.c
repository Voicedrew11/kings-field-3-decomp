/*
 * Part of GAME.EXE object game.display (src/units/game/display.c).
 * Animated model poses: keyframe choice, the sparse vertex deltas (DELTA_RUN)
 * and the posed vertices of a model in a pose slot.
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

/* A delta run marker: the next word is a count instead of a vertex. */
#define DELTA_RUN (-32768)

ADDRESS(0x80042cac, 0xc4)
AnimKey *animation_select_keyframe(ModelFile *model, s32 anim, s32 time, s32 *index, s32 *frac)
{
    s32 key;
    s32 end;
    s32 start;
    s32 i;
    s32 *keys;
    AnimKey *frame;
    u32 length;
    s32 t;
    u16 *list;

    key = 0;
    end = 0;
    list = (u16 *)((u8 *)model + ((s32 *)((u8 *)model + model->anims))[anim]);
    keys = (s32 *)(list + 2);
    start = 0;
    i = *list;
    while (--i != -1) {
        frame = (AnimKey *)((u8 *)model + *keys++);
        length = frame->length;
        end += length;
        if (time < end) {
            t = ((time - start) << 12) / length;
            if (frame->reverse != 0) {
                t = 0x1000 - t;
            }
            goto done;
        }
        start = end;
        key++;
    }
    key--;
    t = 0x1000;
done:
    *index = key;
    *frac = t;
    return frame;
}

ADDRESS(0x80042d70, 0xc4)
void animation_expand_sparse_vertices(SVECTOR *pose, SVECTOR *base, s16 *deltas)
{
    s32 i;
    s32 j;
    s16 v;

    i = *deltas++;
    while (--i != -1) {
        v = *deltas++;
        if (v == DELTA_RUN) {
            j = *deltas++;
            while (--j != -1) {
                pose->vx = base->vx;
                pose->vy = base->vy;
                pose->vz = base->vz;
                pose++;
                base++;
            }
        } else {
            pose->vx = v;
            pose->vy = *deltas++;
            base++;
            pose->vz = *deltas++;
            pose++;
        }
    }
}

ADDRESS(0x80042e34, 0x7c)
void animation_decode_sparse_vertices(SVECTOR *pose, s16 *deltas)
{
    s32 i;
    s16 v;

    i = *deltas++;
    while (--i != -1) {
        v = *deltas++;
        if (v == DELTA_RUN) {
            pose += *deltas++;
        } else {
            pose->vx = v;
            pose->vy = *deltas++;
            pose->vz = *deltas++;
            pose++;
        }
    }
}

ADDRESS(0x80042eb0, 0x2bc)
void animation_apply_sparse_morph(SVECTOR *pose, s16 *deltas, s32 t)
{
    MATRIX m;
    VECTOR scale;
    s32 i;
    s32 j;
    s32 n;
    s16 v;
    s16 *d;
    SVECTOR *out;

    scale.vx = scale.vy = scale.vz = t;
    i = *deltas++;
    n = 0;
    out = pose;
    d = m.m[0];
    while (--i != -1) {
        v = *deltas++;
        if (v == DELTA_RUN) {
            pose += *deltas++;
            if (n != 0) {
                ScaleMatrix(&m, &scale);
                d = m.m[0];
                while (--n != -1) {
                    out->vx += *d++;
                    out->vy += *d++;
                    out->vz += *d++;
                    out++;
                }
                n = 0;
                d = m.m[0];
            }
            out = pose;
        } else {
            *d++ = v - pose->vx;
            *d++ = *deltas++ - pose->vy;
            *d++ = *deltas++ - pose->vz;
            pose++;
            if (n == 2) {
                ScaleMatrix(&m, &scale);
                out[0].vx += m.m[0][0];
                out[0].vy += m.m[0][1];
                out[0].vz += m.m[0][2];
                out[1].vx += m.m[1][0];
                out[1].vy += m.m[1][1];
                out[1].vz += m.m[1][2];
                out[2].vx += m.m[2][0];
                out[2].vy += m.m[2][1];
                out[2].vz += m.m[2][2];
                n = 0;
                d = m.m[0];
                out = pose;
            } else {
                n++;
            }
        }
    }
    if (n != 0) {
        ScaleMatrix(&m, &scale);
        d = m.m[0];
        while (--n != -1) {
            out->vx += *d++;
            out->vy += *d++;
            out->vz += *d++;
            out++;
        }
    }
}

ADDRESS(0x8004316c, 0x7c)
s16 *animation_find_sparse_vertex(s16 *deltas, s32 index)
{
    s32 k;
    s32 i;

    k = 0;
    i = *deltas++;
    while (--i != -1) {
        if (*deltas == DELTA_RUN) {
            deltas++;
            k += *deltas++;
            if (index < k) {
                return NULL;
            }
        } else {
            if (k == index) {
                return deltas;
            }
            k++;
            deltas += 3;
        }
    }
    return NULL;
}

/*
 * Returns 1 for an unanimated model, 0 when no slot is free, else the slot.
 * The allocation retry is a goto loop: as a while loop, `count * 8` would be
 * weighted by loop depth and `count` would outrank `scratch` ($s7/$s8).
 */
ADDRESS(0x800431e8, 0x344)
s32 animation_prepare_asset_vertices(AnimSlot **owner, s32 id, s32 anim, s32 time, s32 count)
{
    ModelFile *model = (ModelFile *)scene_display_sys.models[id];
    AnimSlot *slot = *owner;
    ScratchPad *scratch = SCRATCH;
    AnimKey *key;
    s32 *deltas;
    u16 *ids;
    u16 n;
    s32 index;
    s32 frac;

    if (model->animated == 0) {
        u8 *data;

        if (slot != NULL) {
            pool_record_release(slot);
        }
        data = scene_display_sys.models[id];
        data += ((ModelFile *)data)->tmd;
        scratch->model = data;
        scratch->part = ((ModelData *)scratch->model)->parts;
        scratch->vertices = scratch->part->vertices + 12 + scratch->model;
        return 1;
    }

    if (slot == NULL) {
        pool_allocate(&slot);
        if (slot == NULL) {
            return 0;
        }
    init:
        slot->model = id;
        slot->owner = owner;
    retry:
        if ((slot->pose = (SVECTOR *)memory_malloc_checked(count * 8)) == NULL) {
            pool_release_all();
            goto retry;
        }
        *owner = slot;
    } else if (slot->model != id) {
        pool_record_release(slot);
        slot->anim = 0xff;
        goto init;
    }

    key = animation_select_keyframe(model, anim, time, &index, &frac);
    if (slot->anim != anim || slot->key != index) {
        scratch->part = ((ModelData *)scratch->model)->parts;
        scratch->vertices = scratch->part->vertices + 12 + scratch->model;
        deltas = (s32 *)((u8 *)model + model->deltas);
        n = key->count;
        if (n != 0) {
            ids = key->ids;
            animation_expand_sparse_vertices(slot->pose, (SVECTOR *)scratch->vertices,
                                             (s16 *)((u8 *)model + deltas[key->first]));
            for (--n; n != 0; --n) {
                animation_decode_sparse_vertices(slot->pose, (s16 *)((u8 *)model + deltas[*ids++]));
            }
        } else {
            u16 c = count;
            u32 *src = (u32 *)scratch->vertices;
            u32 *dst = (u32 *)slot->pose;

            do {
                *dst++ = *src++;
                *dst++ = *src++;
            } while (--c != 0);
        }
        slot->base = deltas[key->base];
    }
    slot->anim = anim;
    slot->key = index;

    {
        u16 c = count;
        u32 *src = (u32 *)slot->pose;
        u32 *dst = (u32 *)scene_display_sys.pose;

        do {
            *dst++ = *src++;
            *dst++ = *src++;
        } while (--c != 0);
    }
    animation_apply_sparse_morph(scene_display_sys.pose, (s16 *)((u8 *)model + slot->base), frac);
    scratch->vertices = (u8 *)scene_display_sys.pose;
    slot->state = 2;
    return (s32)slot;
}

/*
 * id is a full int (narrowed only for resource_registry_get): a narrow first
 * parameter would emit an entry conversion, and GCC then drops the stack
 * equivalence of `out`, which changes its allocation priority ($s6/$s7).
 */
ADDRESS(0x8004352c, 0x29c)
s32 animation_sample_vertex(s32 id, s32 anim, s32 time, s32 vertex, SVECTOR *out)
{
    u8 *loaded;
    ModelFile *file;
    u8 *data;
    SVECTOR *vertices;

    resource_registry_get(id, &loaded);
    file = (ModelFile *)loaded;
    if (file == NULL) {
        out->vx = out->vy = out->vz = 0;
        return 1;
    }
    data = (u8 *)file + file->tmd;
    if (anim >= 128) {
    single:
        vertices = (SVECTOR *)(data + ((((ModelData *)data)->parts + (anim & 0x7f))->vertices + 12));
        *out = vertices[vertex];
    } else if (file->animated == 0) {
        anim = 0;
        goto single;
    } else {
        SVECTOR v;
        s32 index;
        s32 frac;
        AnimKey *key;
        s32 *deltas;
        u16 *ids;
        s32 n;
        s16 *d;

        vertices = (SVECTOR *)(data + (((ModelData *)data)->parts[0].vertices + 12));
        key = animation_select_keyframe(file, anim, time, &index, &frac);
        v = vertices[vertex];
        deltas = (s32 *)((u8 *)file + file->deltas);
        ids = &key->first;
        n = key->count;
        while (--n != -1) {
            d = animation_find_sparse_vertex((s16 *)((u8 *)file + deltas[*ids++]), vertex);
            if (d != NULL) {
                v.vx = *d++;
                v.vy = *d++;
                v.vz = *d;
            }
        }
        d = animation_find_sparse_vertex((s16 *)((u8 *)file + deltas[key->base]), vertex);
        if (d != NULL) {
            v.vx = (((*d++ - v.vx) * frac) >> 12) + v.vx;
            v.vy = (((*d++ - v.vy) * frac) >> 12) + v.vy;
            v.vz = (((*d - v.vz) * frac) >> 12) + v.vz;
        }
        *out = v;
    }
    return 0;
}

ADDRESS(0x800437c8, 0x60)
s32 asset_vertex_count(s32 id, s32 part)
{
    u8 *file;
    ModelData *data;

    file = scene_display_sys.models[id];
    if (file == NULL) {
        return 0;
    }
    data = (ModelData *)(file + ((ModelFile *)file)->tmd);
    return part < 128 ? data->parts[0].vertex_count : (data->parts + (part & 0x7f))->vertex_count;
}
