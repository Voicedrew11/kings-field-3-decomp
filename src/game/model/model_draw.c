/*
 * Part of GAME.EXE object game.display (src/units/game/display.c).
 * The 3D model drawing front ends: the player's weapon, world models (near and
 * distant) and animated object models.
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
 * Draws the weapon model (resident model 32) while the player attacks
 * (weapon_attack_phase is the attack time, -1 for none): lit by the light record of the map
 * layer under the player, posed by animation_prepare_asset_vertices and placed by the weapon
 * record's offset and angle; drawn at depth offset 24.
 */

ADDRESS(0x8003df50, 0x3fc)
void render_player_weapon(void)
{
    MATRIX m;
    ScratchPad *scratch;
    LightRecord *light;
    u8 *file;
    u8 *model;
    u8 *vertex;
    ScreenVertex *screen;
    s32 i;

    if (cur_avatar_status.weapon_attack_phase == -1) {
        return;
    }
    scratch = SCRATCH;
    light = &scene_display_sys.lights[((MapLayer *)((u8 *)&map_world.cells[cur_avatar_status.pos.vz >> 11]
                                                         [cur_avatar_status.pos.vx >> 11] +
                                                cur_avatar_status.map_layer_offset))->lighting_index & 0x3f];
    gte_SetColorMatrix(&light->color_matrix);
    gte_SetLightMatrix(&light->light_matrices[0]);
    fog_set_range(light->fog_near, light->fog_far);
    gte_SetBackColor(light->back_color.r, light->back_color.g, light->back_color.b);
    m.t[0] = (s16)cur_avatar_status.equipped_weapon_record->position_offset_x;
    m.t[1] = (s16)cur_avatar_status.equipped_weapon_record->position_offset_y;
    m.t[2] = (s16)cur_avatar_status.equipped_weapon_record->position_offset_z;
    RotMatrix((SVECTOR *)&cur_avatar_status.equipped_weapon_record->rotation_offset_x, &m);
    gte_SetRotMatrix(&m);
    gte_SetTransMatrix(&m);
    file = scene_display_sys.models[32];
    model = file + ((ModelFile *)file)->tmd;
    SCRATCH->model = model;
    if (animation_prepare_asset_vertices(&cur_avatar_status.weapon_animation_cache, 32,
                                         cur_avatar_status.weapon_attack_mode,
                                         cur_avatar_status.weapon_attack_phase,
                                         ((ModelData *)model)->parts[0].vertex_count) == 0) {
        return;
    }
    SCRATCH->ot = scene_display_sys.ot;
    SCRATCH->draw.count.tmd_prim_count = scene_display_sys.tmd_prim_count;
    SCRATCH->draw.count.ot_count = scene_display_sys.ot_count;
    SCRATCH->draw.count.prim_count = scene_display_sys.prim_count;
    SCRATCH->next = scene_display_sys.pool->next;
    SCRATCH->end = scene_display_sys.pool->end;
    SCRATCH->screen = scene_display_sys.screen;
    SCRATCH->draw.count.clut = 0;
    *(u32 *)&SCRATCH->w.model.rgb = *(u32 *)&map_textured_primitive_color;
    vertex = SCRATCH->vertices;
    screen = scene_display_sys.screen;
    i = ((ModelData *)model)->parts[0].vertex_count;
    while (--i != -1) {
        gte_ldv0(vertex);
        gte_rtps();
        gte_stsxy(&screen->sxy);
        gte_stszotz(&screen->z);
        if (scene_display_sys.fog_near != scene_display_sys.fog_far) {
            screen->fog = ((screen->z - (scene_display_sys.fog_near >> 2)) << 14) /
                          (scene_display_sys.fog_far - scene_display_sys.fog_near);
        } else {
            screen->fog = 0;
        }
        if (screen->fog >= 7952) {
            screen->z = screen->fog = 0x1f0f;
        }
        if (screen->fog < 0) {
            screen->fog = 0;
        }
        screen++;
        vertex += 8;
    }
    render_enqueue_textured_tmd(0, 24);
    scene_display_sys.pool->next = scratch->next;
    scene_display_sys.tmd_prim_count = scratch->draw.count.tmd_prim_count;
    scene_display_sys.ot_count = scratch->draw.count.ot_count;
}

/*
 * Draws model file id (a monster or object model) at pos turned by rotation:
 * lit by the light record of the map layer under it (layer_mask 1 or 2), blended
 * by lighting_blend (Q12) toward light record lighting_override_index (0xff for
 * none), scaled by scale and turned by view when given, posed by
 * animation_prepare_asset_vertices from animation_cache at animation_phase (Q12)
 * for animation_id < 128 (part animation_id & 0x7f otherwise). render_mode: 0x40
 * render_enqueue_tmd_subdivided / flat, 4 render_enqueue_blended_tmd (render_mode & 3),
 * else render_enqueue_textured_tmd; 0x80 keeps render_depth_offset for models below
 * the eye. With view == NULL the vertices are transformed flat (x/y kept, z =
 * render_depth_offset).
 */

ADDRESS(0x8003e34c, 0xfb8)
void render_world_model(u8 layer_mask, u16 id, VECTOR *pos, SVECTOR *rotation, SVECTOR *scale,
                        AnimSlot **animation_cache, MATRIX *view, u16 animation_id, u16 animation_phase,
                        u8 lighting_override_index, s16 lighting_blend,
                        s32 render_mode, s32 render_depth_offset)
{
    SVECTOR rel;
    VECTOR delta;
    VECTOR size;
    MATRIX m;
    MATRIX unused;
    MATRIX lm;
    MATRIX blend;
    long flag;
    MATRIX *mat;
    ScratchPad *scratch;
    LightRecord *light;
    LightRecord *other;
    MapLayer *layer;
    ModelPart *part;
    u8 *file;
    u8 *model;
    s32 n;
    u8 mode;

    mat = &m;
    scratch = SCRATCH;
    SCRATCH->draw.count.clip = 100;
    SCRATCH->screen = scene_display_sys.screen;
    SCRATCH->screen_cursor = scene_display_sys.screen;
    SCRATCH->draw.count.tmd_prim_count = scene_display_sys.tmd_prim_count;
    SCRATCH->draw.count.ot_count = scene_display_sys.ot_count;
    SCRATCH->draw.count.prim_count = scene_display_sys.prim_count;
    SCRATCH->next = scene_display_sys.pool->next;
    *(u32 *)&SCRATCH->w.model.rgb = *(u32 *)&map_textured_primitive_color;
    SCRATCH->end = scene_display_sys.pool->end;
    mode = render_mode;
    if (SCRATCH->end - 30720 < SCRATCH->next) {
        mode &= 0xbf;
    }
    gte_SetRotMatrix(&scene_display_sys.view_matrix);
    gte_SetTransMatrix(&scene_display_sys.view_matrix);
    if (view != NULL) {
        delta.vx = pos->vx - scene_display_sys.view_position.vx;
        delta.vy = pos->vy - scene_display_sys.view_position.vy;
        delta.vz = pos->vz - scene_display_sys.view_position.vz;
        rel.vx = pos->vx - scene_display_sys.view_position.vx;
        rel.vy = pos->vy - scene_display_sys.view_position.vy;
        rel.vz = pos->vz - scene_display_sys.view_position.vz;
        gte_ldv0(&rel);
        gte_rt();
        gte_stlvnl(mat->t);
        gte_stflg(&flag);
        {
            MapCell *row = map_world.cells[pos->vz >> 11];

            layer = row[pos->vx >> 11].layer;
        }
        if (layer_mask != 1) {
            layer++;
        }
        light = &scene_display_sys.lights[layer->lighting_index & 0x3f];
    } else {
        mat->t[0] = pos->vx;
        mat->t[1] = pos->vy;
        mat->t[2] = pos->vz;
        light = &scene_display_sys.lights
            [((MapLayer *)((u8 *)&map_world.cells[scene_display_sys.view_position.vz >> 11]
                                                      [scene_display_sys.view_position.vx >> 11] +
                           cur_avatar_status.map_layer_offset))->lighting_index & 0x3f];
    }
    if (mode & 0x80) {
        mode &= 0x7f;
    } else if (rel.vy <= 0) {
        render_depth_offset += 240;
    }
    matrix_set_rotation_yxz(rotation, mat);
    if (lighting_override_index != 0xff) {
        other = &scene_display_sys.lights[lighting_override_index];
        if (other->color_matrix.m[0][0] != -1) {
            fixed_lerp_nine_halfwords_q12((MATRIX *)&light->color_matrix, (MATRIX *)&other->color_matrix,
                                          &blend, lighting_blend);
            gte_SetColorMatrix(&blend);
        } else {
            gte_SetColorMatrix(&light->color_matrix);
        }
        if (other->light_matrices[0].m[0][0] != -1) {
            gte_MulMatrix0(&other->light_matrices[0], mat, &lm);
        } else {
            gte_MulMatrix0(&light->light_matrices[0], mat, &lm);
        }
        if (other->fog_near != 0xffff && other->fog_far != 0xffff) {
            fog_set_range(fixed_lerp_q12(light->fog_near, other->fog_near, lighting_blend),
                          fixed_lerp_q12(light->fog_far, other->fog_far, lighting_blend));
        } else {
            fog_set_range(light->fog_near, light->fog_far);
        }
        if (other->back_color.r != 0xff) {
            gte_SetBackColor(fixed_lerp_q12(light->back_color.r, other->back_color.r, lighting_blend),
                             fixed_lerp_q12(light->back_color.g, other->back_color.g, lighting_blend),
                             fixed_lerp_q12(light->back_color.b, other->back_color.b, lighting_blend));
        } else {
            gte_SetBackColor(light->back_color.r, light->back_color.g, light->back_color.b);
        }
    } else {
        gte_SetColorMatrix(&light->color_matrix);
        fog_set_range(light->fog_near, light->fog_far);
        gte_SetBackColor(light->back_color.r, light->back_color.g, light->back_color.b);
        gte_MulMatrix0(&light->light_matrices[0], mat, &lm);
    }
    gte_SetLightMatrix(&lm);
    if (scale != NULL) {
        size.vx = scale->vx;
        size.vy = scale->vy;
        size.vz = scale->vz;
        ScaleMatrix(mat, &size);
    }
    if (view != NULL) {
        gte_MulMatrix0(view, mat, mat);
    }
    gte_SetRotMatrix(mat);
    gte_SetTransMatrix(mat);
    file = scene_display_sys.models[id];
    model = file + ((ModelFile *)file)->tmd;
    scratch->model = model;
    if (animation_id < 128) {
        n = 0;
        part = ((ModelData *)model)->parts;
        if (animation_prepare_asset_vertices(animation_cache, id, animation_id, animation_phase,
                                             ((ModelData *)model)->parts[0].vertex_count) != 0) {
            goto draw;
        }
        scratch->part = ((ModelData *)scratch->model)->parts;
        scratch->vertices = scratch->part->vertices + 12 + scratch->model;
    } else {
        n = animation_id & 0x7f;
        scratch->part = &((ModelData *)scratch->model)->parts[n];
        scratch->vertices = scratch->part->vertices + 12 + scratch->model;
        part = &((ModelData *)scratch->model)->parts[n];
    }
draw:
    if (mode & 0x40) {
        if (view != NULL) {
            render_enqueue_tmd_subdivided(n);
            goto done;
        }
        {
            s32 i = part->vertex_count;
            ScreenVertex *screen = scratch->screen;
            u8 *vertex = scratch->vertices;

            while (--i != -1) {
                gte_ldv0(vertex);
                gte_rt();
                gte_stlvnl(&scratch->w.model.transformed);
                screen->sxy.vx = scratch->w.model.transformed.vx;
                screen->sxy.vy = scratch->w.model.transformed.vy;
                screen->fog = scratch->w.model.transformed.vz;
                screen->z = render_depth_offset;
                screen++;
                vertex += 8;
            }
        }
        render_enqueue_textured_tmd(n, render_depth_offset);
    } else if (mode & 4) {
        if (view != NULL) {
            s32 i = part->vertex_count;
            ScreenVertex *screen = scratch->screen;
            u8 *vertex = scratch->vertices;

            while (--i != -1) {
                gte_ldv0(vertex);
                gte_rtps();
                gte_stsxy(&screen->sxy);
                gte_stszotz(&screen->z);
                if (scene_display_sys.fog_near != scene_display_sys.fog_far) {
                    screen->fog = ((screen->z - (scene_display_sys.fog_near >> 2)) << 14) /
                                  (scene_display_sys.fog_far - scene_display_sys.fog_near);
                } else {
                    screen->fog = 0;
                }
                if (screen->fog >= 7952) {
                    screen->z = screen->fog = 0x1f0f;
                }
                if (screen->fog < 0) {
                    screen->fog = 0;
                }
                screen++;
                vertex += 8;
            }
        } else {
            s32 i = part->vertex_count;
            ScreenVertex *screen = scratch->screen;
            u8 *vertex = scratch->vertices;

            while (--i != -1) {
                gte_ldv0(vertex);
                gte_rt();
                gte_stlvnl(&scratch->w.model.transformed);
                screen->sxy.vx = scratch->w.model.transformed.vx;
                screen->sxy.vy = scratch->w.model.transformed.vy;
                screen->fog = scratch->w.model.transformed.vz;
                screen->z = render_depth_offset;
                screen++;
                vertex += 8;
            }
        }
        render_enqueue_blended_tmd(n, render_depth_offset, mode & 3);
    } else {
        if (view != NULL) {
            s32 i = part->vertex_count;
            ScreenVertex *screen = scratch->screen;
            u8 *vertex = scratch->vertices;

            while (--i != -1) {
                gte_ldv0(vertex);
                gte_rtps();
                gte_stsxy(&screen->sxy);
                gte_stszotz(&screen->z);
                if (scene_display_sys.fog_near != scene_display_sys.fog_far) {
                    screen->fog = ((screen->z - (scene_display_sys.fog_near >> 2)) << 14) /
                                  (scene_display_sys.fog_far - scene_display_sys.fog_near);
                } else {
                    screen->fog = 0;
                }
                if (screen->fog >= 7952) {
                    screen->z = screen->fog = 0x1f0f;
                }
                if (screen->fog < 0) {
                    screen->fog = 0;
                }
                screen++;
                vertex += 8;
            }
        } else {
            s32 i = part->vertex_count;
            ScreenVertex *screen = scratch->screen;
            u8 *vertex = scratch->vertices;

            while (--i != -1) {
                gte_ldv0(vertex);
                gte_rt();
                gte_stlvnl(&scratch->w.model.transformed);
                screen->sxy.vx = scratch->w.model.transformed.vx;
                screen->sxy.vy = scratch->w.model.transformed.vy;
                screen->fog = scratch->w.model.transformed.vz;
                screen->z = render_depth_offset;
                screen++;
                vertex += 8;
            }
        }
        render_enqueue_textured_tmd(n, render_depth_offset);
    }
done:
    scene_display_sys.pool->next = scratch->next;
    scene_display_sys.tmd_prim_count = scratch->draw.count.tmd_prim_count;
    scene_display_sys.ot_count = scratch->draw.count.ot_count;
}

/*
 * render_world_model's variant for large models (render_enqueue_distant_tmd): lit by light
 * record 0 (blended by lighting_blend toward lighting_override_index). With a view matrix the model is
 * skipped outside a 1536-unit wide angle around the player's heading, and the
 * translation is kept below 0x8000 by halving it shift times (the view matrix
 * rows are scaled down to match); render_enqueue_distant_tmd gets shift and the distance.
 * layer_mask is unused.
 */

ADDRESS(0x8003f304, 0xda8)
void render_distant_world_model(u8 layer_mask, u16 id, VECTOR *pos, SVECTOR *rotation, SVECTOR *scale,
                                AnimSlot **animation_cache, MATRIX *view, u16 animation_id,
                                u16 animation_phase, u8 lighting_override_index, s16 lighting_blend,
                                u8 render_mode, s32 render_depth_offset)
{
    SVECTOR rel;
    VECTOR delta;
    VECTOR size;
    MATRIX m;
    MATRIX vm;
    MATRIX lm;
    MATRIX blend;
    long flag;
    MATRIX *mat;
    ScratchPad *scratch;
    LightRecord *light;
    LightRecord *other;
    ModelPart *part;
    u8 *file;
    u8 *model;
    s32 n;
    s32 shift;
    s32 turn;
    s32 angle;
    s32 dist;

    mat = &m;
    scratch = SCRATCH;
    SCRATCH->draw.count.clip = 100;
    SCRATCH->screen = scene_display_sys.screen;
    SCRATCH->screen_cursor = scene_display_sys.screen;
    SCRATCH->draw.count.tmd_prim_count = scene_display_sys.tmd_prim_count;
    SCRATCH->draw.count.ot_count = scene_display_sys.ot_count;
    SCRATCH->draw.count.prim_count = scene_display_sys.prim_count;
    SCRATCH->next = scene_display_sys.pool->next;
    *(u32 *)&SCRATCH->w.model.rgb = *(u32 *)&map_textured_primitive_color;
    SCRATCH->end = scene_display_sys.pool->end;
    gte_SetRotMatrix(&scene_display_sys.view_matrix);
    gte_SetTransMatrix(&scene_display_sys.view_matrix);
    light = scene_display_sys.lights;
    if (view != NULL) {
        delta.vx = pos->vx - scene_display_sys.view_position.vx;
        delta.vy = pos->vy - scene_display_sys.view_position.vy;
        delta.vz = pos->vz - scene_display_sys.view_position.vz;
        turn = ratan2(delta.vz, delta.vx) - 1024;
        angle = (cur_avatar_status.camera_rotation.vy - turn) & 0xfff;
        if ((u32)(angle - 2048) < 1536 || (u32)(angle - 513) < 1536) {
            return;
        }
        shift = 0;
        delta.vx >>= 4;
        delta.vy >>= 4;
        delta.vz >>= 4;
        rel.vx = delta.vx;
        rel.vy = delta.vy;
        rel.vz = delta.vz;
        gte_ldv0(&rel);
        gte_rt();
        gte_stlvnl(m.t);
        gte_stflg(&flag);
        m.t[0] <<= 4;
        m.t[1] <<= 4;
        m.t[2] <<= 4;
        while (mat->t[0] > 0x7fff || mat->t[1] > 0x7fff || mat->t[2] > 0x7fff) {
            shift++;
            mat->t[0] >>= 1;
            mat->t[1] >>= 1;
            mat->t[2] >>= 1;
        }
        light = scene_display_sys.lights;
    } else {
        m.t[0] = pos->vx;
        m.t[1] = pos->vy;
        m.t[2] = pos->vz;
    }
    if (!(render_mode & 0x80) && rel.vy <= 0) {
        render_depth_offset += 240;
    }
    matrix_set_rotation_yxz(rotation, mat);
    if (lighting_override_index != 0xff) {
        other = &scene_display_sys.lights[lighting_override_index];
        if (other->color_matrix.m[0][0] != -1) {
            fixed_lerp_nine_halfwords_q12((MATRIX *)&light->color_matrix, (MATRIX *)&other->color_matrix,
                                          &blend, lighting_blend);
            gte_SetColorMatrix(&blend);
        } else {
            gte_SetColorMatrix(&light->color_matrix);
        }
        if (other->light_matrices[0].m[0][0] != -1) {
            gte_MulMatrix0(&other->light_matrices[0], mat, &lm);
        } else {
            gte_MulMatrix0(&light->light_matrices[0], mat, &lm);
        }
        if (other->fog_near != 0xffff && other->fog_far != 0xffff) {
            fog_set_range(fixed_lerp_q12(light->fog_near, other->fog_near, lighting_blend),
                          fixed_lerp_q12(light->fog_far, other->fog_far, lighting_blend));
        } else {
            fog_set_range(light->fog_near, light->fog_far);
        }
        if (other->back_color.r != 0xff) {
            gte_SetBackColor(fixed_lerp_q12(light->back_color.r, other->back_color.r, lighting_blend),
                             fixed_lerp_q12(light->back_color.g, other->back_color.g, lighting_blend),
                             fixed_lerp_q12(light->back_color.b, other->back_color.b, lighting_blend));
        } else {
            gte_SetBackColor(light->back_color.r, light->back_color.g, light->back_color.b);
        }
    } else {
        gte_SetColorMatrix(&light->color_matrix);
        fog_set_range(light->fog_near, light->fog_far);
        gte_SetBackColor(light->back_color.r, light->back_color.g, light->back_color.b);
        gte_MulMatrix0(&light->light_matrices[0], mat, &lm);
    }
    gte_SetLightMatrix(&lm);
    if (scale != NULL) {
        size.vx = scale->vx;
        size.vy = scale->vy;
        size.vz = scale->vz;
        ScaleMatrix(mat, &size);
    }
    vm = *view;
    vm.m[0][0] >>= shift;
    vm.m[0][1] >>= shift;
    vm.m[0][2] >>= shift;
    vm.m[1][0] >>= shift;
    vm.m[1][1] >>= shift;
    vm.m[1][2] >>= shift;
    vm.m[2][0] >>= shift;
    vm.m[2][1] >>= shift;
    vm.m[2][2] >>= shift;
    if (view != NULL) {
        gte_MulMatrix0(&vm, mat, mat);
    }
    gte_SetRotMatrix(mat);
    gte_SetTransMatrix(mat);
    file = scene_display_sys.models[id];
    model = file + ((ModelFile *)file)->tmd;
    scratch->model = model;
    if (animation_id < 128) {
        n = 0;
        part = ((ModelData *)model)->parts;
        if (animation_prepare_asset_vertices(animation_cache, id, animation_id, animation_phase,
                                             ((ModelData *)model)->parts[0].vertex_count) != 0) {
            goto draw;
        }
        scratch->part = ((ModelData *)scratch->model)->parts;
        scratch->vertices = scratch->part->vertices + 12 + scratch->model;
    } else {
        n = animation_id & 0x7f;
        scratch->part = &((ModelData *)scratch->model)->parts[n];
        scratch->vertices = scratch->part->vertices + 12 + scratch->model;
        part = &((ModelData *)scratch->model)->parts[n];
    }
draw:
    dist = SquareRoot0(mat->t[0] * mat->t[0] + mat->t[1] * mat->t[1] + mat->t[2] * mat->t[2]);
    if (view != NULL) {
        s32 i = part->vertex_count;
        ScreenVertex *screen = scratch->screen;
        u8 *vertex = scratch->vertices;

        while (--i != -1) {
            gte_ldv0(vertex);
            gte_rtps();
            gte_stsxy(&screen->sxy);
            gte_stszotz(&screen->z);
            screen->fog = 0;
            screen++;
            vertex += 8;
        }
    } else {
        s32 i = part->vertex_count;
        ScreenVertex *screen = scratch->screen;
        u8 *vertex = scratch->vertices;

        while (--i != -1) {
            gte_ldv0(vertex);
            gte_rt();
            gte_stlvnl(&scratch->w.model.transformed);
            screen->sxy.vx = scratch->w.model.transformed.vx;
            screen->sxy.vy = scratch->w.model.transformed.vy;
            screen->fog = scratch->w.model.transformed.vz;
            screen->z = render_depth_offset;
            screen++;
            vertex += 8;
        }
    }
    render_enqueue_distant_tmd(n, render_depth_offset, shift, dist);
    scene_display_sys.pool->next = scratch->next;
    scene_display_sys.tmd_prim_count = scratch->draw.count.tmd_prim_count;
    scene_display_sys.ot_count = scratch->draw.count.ot_count;
}

/*
 * Draws model file id (an object's model) turned by rotation and placed 100
 * units down in view space: lit by light record light_id, posed by
 * animation_prepare_asset_vertices (the base pose when no slot is free) and drawn by
 * render_enqueue_tmd_fixed_depth at depth offset depth.
 * depth arrives as int (the calls in render_scene_and_update_resources) and is narrowed to u16.
 */

ADDRESS(0x800400ac, 0x4bc)
void render_animated_object(u16 id, SVECTOR *rotation, AnimSlot **owner, u16 anim, u16 time, s32 shade,
                            s32 light_id, int depth_in)
{
    u16 depth = depth_in;
    MATRIX m;
    ScratchPad *scratch;
    LightRecord *light;
    u8 *file;
    u8 *model;
    s32 i;
    s32 offset;

    m.t[0] = 0;
    m.t[1] = 100;
    m.t[2] = 0;
    matrix_set_rotation_yxz(rotation, &m);
    scratch = SCRATCH;
    gte_MulMatrix0(&scene_display_sys.view_matrix, &m, &m);
    gte_SetRotMatrix(&m);
    gte_SetTransMatrix(&m);
    light = &scene_display_sys.lights[light_id & 0x7f];
    gte_SetColorMatrix(&light->color_matrix);
    gte_SetBackColor(light->back_color.r, light->back_color.g, light->back_color.b);
    gte_SetLightMatrix(&light->light_matrices[0]);
    file = scene_display_sys.models[id];
    model = file + ((ModelFile *)file)->tmd;
    SCRATCH->ot = scene_display_sys.ot;
    SCRATCH->draw.count.tmd_prim_count = scene_display_sys.tmd_prim_count;
    SCRATCH->draw.count.ot_count = scene_display_sys.ot_count;
    SCRATCH->draw.count.prim_count = scene_display_sys.prim_count;
    SCRATCH->model = model;
    SCRATCH->next = scene_display_sys.pool->next;
    SCRATCH->end = scene_display_sys.pool->end;
    SCRATCH->screen = scene_display_sys.screen;
    SCRATCH->draw.count.clut = 0;
    *(u32 *)&SCRATCH->w.model.rgb = *(u32 *)&map_textured_primitive_color;
    if (animation_prepare_asset_vertices(owner, id, anim, time,
                                         ((ModelData *)model)->parts[0].vertex_count) == 0) {
        u8 *vertex;
        ScreenVertex *screen;

        SCRATCH->part = ((ModelData *)SCRATCH->model)->parts;
        offset = SCRATCH->part->vertices + 12;
        vertex = SCRATCH->vertices = (u8 *)(offset + (u32)SCRATCH->model);
        screen = SCRATCH->screen;
        i = ((ModelData *)model)->parts[0].vertex_count;
        while (--i != -1) {
            gte_ldv0(vertex);
            gte_rtps();
            gte_stsxy(&screen->sxy);
            gte_stszotz(&screen->z);
            screen->fog = 0;
            screen++;
            vertex += 8;
        }
    } else {
        u8 *vertex;
        ScreenVertex *screen;

        i = ((ModelData *)model)->parts[0].vertex_count;
        screen = SCRATCH->screen;
        vertex = SCRATCH->vertices;
        while (--i != -1) {
            gte_ldv0(vertex);
            gte_rtps();
            gte_stsxy(&screen->sxy);
            gte_stszotz(&screen->z);
            screen->fog = 0;
            screen++;
            vertex += 8;
        }
    }
    render_enqueue_tmd_fixed_depth(0, depth, shade);
    scene_display_sys.pool->next = scratch->next;
    scene_display_sys.tmd_prim_count = scratch->draw.count.tmd_prim_count;
    scene_display_sys.ot_count = scratch->draw.count.ot_count;
}
