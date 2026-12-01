/*
 * Part of GAME.EXE object game.display (src/units/game/display.c).
 * The game frame (view, visibility grid, weapon, overlays, HUD, map, objects,
 * screen effects, present), then menu_render_item_model, the menu's item
 * model.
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

ADDRESS(0x800422b8, 0x654)
void render_game_frame(VECTOR *pos, SVECTOR *angle)
{
    s32 i;

    map_textured_primitive_color.b = map_textured_primitive_color.g = map_textured_primitive_color.r =
        cur_avatar_status.brightness;
    display_set_view_transform(pos, angle);
    vram_scroll_update();
    notification_update();
    view_build_visibility_grid();
    display_begin_frame();
    pool_mark_allocated();
    render_player_weapon();
    hud_sprites[13].visible = hud_sprites[14].visible = 0;
    render_model_rows[0].visible = cur_avatar_status.compass_display & 1;
    render_model_rows[1].visible = (cur_avatar_status.compass_display & 2) >> 1;
    hud_sprites[0].visible = hud_sprites[1].visible = hud_sprites[2].visible =
        hud_sprites[3].visible = hud_sprites[4].visible = hud_sprites[5].visible =
            hud_sprites[6].visible = hud_sprites[7].visible = hud_sprites[8].visible =
                hud_sprites[9].visible = hud_sprites[10].visible = hud_sprites[11].visible =
                    hud_sprites[12].visible = cur_avatar_status.vitals_display & 1;
    hud_sprites[15].visible = hud_sprites[16].visible = hud_sprites[17].visible =
        hud_sprites[18].visible = hud_sprites[19].visible = hud_sprites[20].visible =
            hud_sprites[21].visible = hud_sprites[22].visible = hud_sprites[23].visible =
                hud_sprites[24].visible = hud_sprites[25].visible = hud_sprites[26].visible =
                    hud_sprites[27].visible = hud_sprites[28].visible =
                        hud_sprites[29].visible = (cur_avatar_status.vitals_display & 2) >> 1;
    i = cur_avatar_status.compass_display - 1;
    if (i >= 0) {
        render_model_yaw_smoothing_accumulator +=
            angle_shortest_delta(render_model_rows[i].angle.vy, scene_display_sys.view_rotation.vy);
        if (render_model_yaw_smoothing_accumulator > 0) {
            render_model_yaw_smoothing_accumulator -= (render_model_yaw_smoothing_accumulator + 7) >> 3;
        } else if (render_model_yaw_smoothing_accumulator < 0) {
            render_model_yaw_smoothing_accumulator -= (render_model_yaw_smoothing_accumulator - 7) >> 3;
        }
        render_model_rows[i == 0].angle.vy = render_model_rows[i].angle.vy =
            render_model_rows[i].angle.vy + (render_model_yaw_smoothing_accumulator >> 6);
        render_model_rows[i == 0].angle.vx = render_model_rows[i].angle.vx =
            scene_display_sys.view_rotation.vx;
    }
    if (cur_avatar_status.vitals_display == 1) {
        hud_sprites[4].width = hud_sprites[4].w = cur_avatar_status.hp * 48 / cur_avatar_status.hp_max;
        hud_sprites[5].width = hud_sprites[5].w = cur_avatar_status.attack_charge_current * 48 / 5000;
        hud_sprites[6].width = hud_sprites[6].w = cur_avatar_status.mp * 48 / cur_avatar_status.mp_max;
        hud_sprites[7].width = hud_sprites[7].w = cur_avatar_status.magic_charge * 48 / 5000;
    } else if (cur_avatar_status.vitals_display == 2) {
        u16 hp;
        u16 mp;
        s32 n;

        hp = cur_avatar_status.hp % 1000;
        n = hp;
        hud_sprites[17].u = n / 100 * 12 + 0x80;
        hud_sprites[18].u = n % 100 / 10 * 12 + 0x80;
        hud_sprites[19].u = n % 10 * 12 + 0x80;
        mp = cur_avatar_status.mp % 1000;
        n = mp;
        hud_sprites[22].u = n / 100 * 12 + 0x80;
        hud_sprites[23].u = n % 100 / 10 * 12 + 0x80;
        hud_sprites[24].u = n % 10 * 12 + 0x80;
        hud_sprites[25].width = hud_sprites[25].w = cur_avatar_status.attack_charge_current * 64 / 5000;
        hud_sprites[26].width = hud_sprites[26].w = cur_avatar_status.magic_charge * 64 / 5000;
    }
    render_active_model_rows();
    render_hud_sprites();
    notification_draw();
    render_map_cell_window();
    render_scene_and_update_resources();
    render_sliding_panel_primary();
    render_sliding_panel_secondary();
    render_sliding_panel_tertiary();
    render_color_overlay();
    render_accumulated_color_overlay_additive();
    render_accumulated_color_overlay_subtractive();
    display_present_frame();
    cd_wait_four_vsyncs();
    pool_release_stale();
}

/*
 * Draws model 3 (the menu's item model) with the matrices the caller set:
 * projects its vertices into GraphicsRuntime.screen with a depth-cue value from
 * the fog range, then draws part 0 at depth offset 100.
 */

ADDRESS(0x8004290c, 0x264)
void menu_render_item_model(void)
{
    ScratchPad *scratch;
    u8 *model;
    ModelPart *part;
    u8 *vertex;
    ScreenVertex *screen;
    s32 i;
    s32 offset;

    scratch = SCRATCH;
    gte_SetBackColor(60, 60, 60);
    SetGeomScreen(200);
    model = scene_display_sys.tmd_slots[3];
    SCRATCH->model = model;
    SCRATCH->part = ((ModelData *)model)->parts;
    offset = SCRATCH->part->vertices + 12;
    SCRATCH->vertices = (u8 *)(offset + (s32)model);
    fog_set_range(20000, 24000);
    part = ((ModelData *)SCRATCH->model)->parts;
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
    i = part->vertex_count;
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
    render_enqueue_textured_tmd(0, 100);
    scene_display_sys.pool->next = scratch->next;
    scene_display_sys.tmd_prim_count = scratch->draw.count.tmd_prim_count;
    scene_display_sys.ot_count = scratch->draw.count.ot_count;
}
