/*
 * GAME.EXE object game.display: KF2's display.c from
 * tmd_prepare_primitive_indices (0x8003591c) to menu_show_transition_image
 * (0x800441d4), 75 functions: models, map layers, screen effects, the
 * loading screen, object models and their files, the per-frame object
 * drawer, the 2D overlay, animated poses and the picture fade. One TU: GCC
 * 2.6 emits a TU's literals ahead of its jump tables, and
 * loading_screen_show's "\LOAD.MSG;1" (0x80011bd0) precedes
 * tmd_prepare_primitive_indices' jump table (0x80011be0), both in the
 * RODATA claim below. render_map_cell_window, render_active_model_rows,
 * render_player_weapon and render_animated_object read
 * map_textured_primitive_color and menu_show_transition_image reads
 * menu_transition_rect $gp-relative, which ASPSX emits only for .sdata
 * defined in the same file.
 *
 * Fragments in link order:
 *   game/model/tmd.c: tmd_prepare_primitive_indices .. tmd_set_slot (3)
 *   game/model/tmd_render.c: render_enqueue_textured_tmd ..
 *     render_enqueue_tmd_fixed_depth (5)
 *   game/world/map_render.c: render_enqueue_map .. render_active_model_rows (6)
 *   game/ui/loading_screen.c: render_textured_quad_immediate ..
 *     loading_screen_update_fade (4)
 *   game/gfx/quad.c: render_textured_quad .. func_8003d4ac (7)
 *   game/gfx/color_overlay.c: render_color_overlay ..
 *     render_zoom_screen_transition (7)
 *   game/model/model_draw.c: render_player_weapon .. render_animated_object (4)
 *   game/model/model_load.c: map_object_asset_index ..
 *     resource_tmd_update_range (9)
 *   game/world/world_objects.c: render_scene_and_update_resources (1)
 *   game/ui/hud.c: render_sprite_record .. notification_update (6)
 *   game/world/world_frame.c: render_game_frame .. menu_render_item_model (2)
 *   game/model/asset_registry.c: asset_registry_select ..
 *     asset_registry_set (3)
 *   game/anim/vertex_anim.c: animation_select_keyframe ..
 *     asset_vertex_count (8)
 *   game/core/pool.c: pool_reset .. pool_allocate (6)
 *   game/ui/transition_image.c: map_placed_expand_sources ..
 *     menu_show_transition_image (4)
 * Strays kept with a neighbour (too small to split):
 * render_textured_quad_immediate opens loading_screen.c; func_8003d4ac ends
 * quad.c; map_object_asset_index, map_cell_layer_mask,
 * map_cell_layer_mask_radius and map_cell_visible sit in model_load.c;
 * menu_render_item_model ends world_frame.c; map_placed_expand_sources and
 * tim_upload_images open transition_image.c.
 *
 * Shared between fragments: the five .sdata globals menu_transition_rect,
 * menu_transition_image_rect, map_textured_primitive_color, DAT_8009c2e4
 * and render_model_yaw_smoothing_accumulator stay at their retail place in
 * world/map_render.c (before render_map_cell_window; definition order is
 * .sdata order); color_overlay.c, model_draw.c, world_frame.c and
 * transition_image.c read four of them, and nothing reads DAT_8009c2e4.
 * DELTA_RUN, defined between them before, lives in anim/vertex_anim.c, its
 * only user.
 */
/* render_scene_and_update_resources reads ResourceState.step as volatile (see game/core/data.h). */
#define GAME_RENDER_MODULE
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

RODATA(0x80011bd0, 0x84)

#include "../../game/model/tmd.c"
#include "../../game/model/tmd_render.c"
#include "../../game/world/map_render.c"
#include "../../game/ui/loading_screen.c"
#include "../../game/gfx/quad.c"
#include "../../game/gfx/color_overlay.c"
#include "../../game/model/model_draw.c"
#include "../../game/model/model_load.c"
#include "../../game/world/world_objects.c"
#include "../../game/ui/hud.c"
#include "../../game/world/world_frame.c"
#include "../../game/model/asset_registry.c"
#include "../../game/anim/vertex_anim.c"
#include "../../game/core/pool.c"
#include "../../game/ui/transition_image.c"
