/*
 * Part of GAME.EXE object game.view (src/units/game/view.c).
 * The area light records: copied into the working set, their quarter turns
 * rebuilt, blended toward a target with the light colour and fog distances;
 * opened by render_reset_color_overlays, the screen tint reset.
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

/* Turns the screen tint off and empties both colour sums. */
ADDRESS(0x80034180, 0x68)
void render_reset_color_overlays(void)
{
    scene_display_sys.sum[0].mode = 1;
    scene_display_sys.sum[1].mode = 1;
    scene_display_sys.sum[0].count = scene_display_sys.sum[0].r = scene_display_sys.sum[0].g =
        scene_display_sys.sum[0].b = 0;
    scene_display_sys.sum[1].count = scene_display_sys.sum[1].r = scene_display_sys.sum[1].g =
        scene_display_sys.sum[1].b = 0;
    scene_display_sys.tint.mode = 0xff;
}

/* Copies the area's light records into the working set. */
ADDRESS(0x800341e8, 0x118)
void light_reset_records(void)
{
    LightSourceRecord *src;
    LightRecord *dst;
    s32 i;

    src = light_default_records;
    dst = scene_display_sys.lights;
    for (i = 63; i != -1; i--) {
        dst->color_matrix = src->color_matrix;
        dst->light_matrices[0] = src->light_matrix;
        dst->back_color = src->back_color;
        dst->fog_near = src->fog_near;
        dst->fog_far = src->fog_far;
        src++;
        dst++;
    }
    scene_display_sys.light_rotations_dirty = 1;
}

/* Rebuilds the quarter turns of every working light record when asked to. */
ADDRESS(0x80034300, 0x94)
void light_refresh_record_rotations(void)
{
    LightRecord *light;
    s32 i;

    if (scene_display_sys.light_rotations_dirty != 0) {
        light = scene_display_sys.lights;
        for (i = 63; i != -1; i--) {
            matrix_rotate_quarter_turns((MATRIX *)&light->light_matrices[0],
                                        (MATRIX *)&light->light_matrices[1], 1);
            matrix_rotate_quarter_turns((MATRIX *)&light->light_matrices[0],
                                        (MATRIX *)&light->light_matrices[2], 2);
            matrix_rotate_quarter_turns((MATRIX *)&light->light_matrices[0],
                                        (MATRIX *)&light->light_matrices[3], 3);
            light++;
        }
        scene_display_sys.light_rotations_dirty = 0;
    }
}

/* Blends the parts of dst that flags selects toward src by t (4.12). */
ADDRESS(0x80034394, 0x148)
void light_interpolate_record_fields(s32 flags, LightSourceRecord *src, LightRecord *dst, s32 t)
{
    if (flags & 2) {
        fixed_lerp_nine_halfwords_q12((MATRIX *)&dst->color_matrix, (MATRIX *)&src->color_matrix,
                                      (MATRIX *)&dst->color_matrix, t);
    }
    if (flags & 1) {
        fixed_lerp_nine_halfwords_q12((MATRIX *)&dst->light_matrices[0], (MATRIX *)&src->light_matrix,
                                      (MATRIX *)&dst->light_matrices[0], t);
    }
    if (flags & 4) {
        dst->back_color.r = fixed_lerp_q12(dst->back_color.r, src->back_color.r, t);
        dst->back_color.g = fixed_lerp_q12(dst->back_color.g, src->back_color.g, t);
        dst->back_color.b = fixed_lerp_q12(dst->back_color.b, src->back_color.b, t);
    }
    if (flags & 8) {
        dst->fog_near = fixed_lerp_q12(dst->fog_near, src->fog_near, t);
        if (dst->fog_far - 4096 < dst->fog_near) {
            dst->fog_far = dst->fog_near + 4096;
        }
    }
    if (flags & 0x10) {
        dst->fog_far = fixed_lerp_q12(dst->fog_far, src->fog_far, t);
        if (dst->fog_far < dst->fog_near + 4096) {
            dst->fog_near = dst->fog_far - 4096;
        }
    }
}

/* Blends the first 48 working light records toward src. */
ADDRESS(0x800344dc, 0x90)
void light_interpolate_records(s32 flags, LightSourceRecord *src, s32 t)
{
    LightRecord *light;
    s32 i;

    light = scene_display_sys.lights;
    for (i = 0; i < 48; i++) {
        light_interpolate_record_fields(flags, src, light, t);
        light++;
    }
    if (flags & 1) {
        scene_display_sys.light_rotations_dirty = 1;
    }
}

/* Blends the colour (unless any part is 0xff) and the distances (unless 0xffff). */
ADDRESS(0x8003456c, 0x88)
void light_interpolate_color_and_fog(u8 r, u8 g, u8 b, s32 near, s32 far, s16 t)
{
    LightSourceRecord target;
    s32 flags;

    flags = 0;
    if (r != 0xff && g != 0xff && b != 0xff) {
        flags = 4;
        target.back_color.r = r;
        target.back_color.g = g;
        target.back_color.b = b;
    }
    if (near != 0xffff) {
        target.fog_near = near;
        flags |= 8;
    }
    if (far != 0xffff) {
        target.fog_far = far;
        flags |= 0x10;
    }
    light_interpolate_records(flags, &target, t);
}
