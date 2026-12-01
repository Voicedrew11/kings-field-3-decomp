/*
 * GAME.EXE object game.view: view and frame state,
 * render_reset_color_overlays (0x80034180) to display_set_view_transform
 * (0x800357e8), 17 functions: the end of KF2's collision_shape_mask_runtime.c
 * (with this game's visibility grid where KF2 builds its layer masks), then
 * the head of KF2's display.c. WIP module boundary: the object has no data
 * of its own, so neither its edge with game.collision nor the one with
 * game.display is proven, and the two KF2 pieces stay one unit.
 *
 * Fragments in link order:
 *   game/world/lighting.c: render_reset_color_overlays ..
 *     light_interpolate_color_and_fog (6)
 *   game/world/view_grid.c: view_grid_occlude_walls_ascending ..
 *     view_build_visibility_grid (3)
 *   game/gfx/vram_scroll.c: vram_scroll_find_free .. vram_scroll_update (3)
 *   game/gfx/display.c: fog_set_range .. display_set_view_transform (5)
 * Strays kept with a neighbour (too small to split):
 * render_reset_color_overlays (the screen tint reset) opens lighting.c,
 * fog_set_range opens display.c.
 * No item is shared between the fragments.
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

#include "../../game/world/lighting.c"
#include "../../game/world/view_grid.c"
#include "../../game/gfx/vram_scroll.c"
#include "../../game/gfx/display.c"
