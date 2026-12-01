/*
 * GAME.EXE: the in-game menu (KF2's menu_root.c in its order with KF3's own
 * pages spliced in, 0x8001a634..0x80027f2c): the pause screen, the button page
 * and the pages it opens (items, equipment, magic, status, books, map, options,
 * saves, shops), their list and yes/no input, the item preview read from
 * ITEM.T, and the menu's own drawing helpers (frame begin/present, glyph text,
 * windows) and CD read callback. Its unit is -G8: the menu state words are
 * $gp-relative .sdata globals and .sbss statics the unit defines, short labels
 * are .sdata literals, and the name tables and jump tables are its .rdata.
 * One object: one .rdata and one .sdata range (the claims below), and the
 * .sbss statics below are file-local yet read across the band
 * (current_poly_ft4 by six fragments from menu/items.c to
 * gfx/primitive_buffer.c, the CD read buffer and cursor by menu/items.c,
 * area_map.c, menu_window.c and menu_cd.c, the item preview by menu_input.c,
 * menu_window.c and menu_cd.c), so the band cannot be several objects.
 *
 * Fragments in link order (118 functions, all under game/): menu/menu_root.c
 * (3), menu/items.c (10), menu/area_map.c (4), menu/equip_magic.c (7),
 * menu/records.c (5), menu/storage.c (3), menu/system.c (10),
 * save/card_screen.c (16), menu/shop.c (8), menu/menu_input.c (2),
 * menu/menu_draw.c (7), menu/menu_window.c (7), ui/text.c (10),
 * menu/menu_frame.c (4), gfx/primitive_buffer.c (6), menu/menu_list.c (4),
 * input/input.c (4), menu/menu_cd.c (8).
 * Kept with a neighbour, too small for a fragment of their own: the player
 * status caps player_clear_and_cap_status_effects, player_cap_darkness_phase
 * and player_cap_curse_strength (items.c, after the item use that calls
 * them); menu_choose_warp_destination (area_map.c, same map pictures);
 * menu_card_load_browser, menu_card_build_slot_rows and menu_show_dialog_panel
 * (system.c); menu_prompt_stay, the inn (shop.c); menu_show_item_guide
 * (opens menu_window.c); cd_archive_start_async_read (menu_cd.c).
 * The head data below stays here, in retail .sdata/.sbss order, because the
 * fragments share it. PSX.EXE's mailbox bytes are defined in their only
 * users: MAILBOX_BYTE_8 in menu/system.c, MAILBOX_BYTE_A in
 * save/card_screen.c.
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

RODATA(0x800110b0, 0x68c)
SDATA(0x8009c280, 0x3e)

/* Saved list cursors of four menu lists. */
DATA(0x8009c22c, 0x1, ".sdata")
u8 menu_item_list_cursor = 0;
DATA(0x8009c22d, 0x1, ".sdata")
u8 menu_magic_list_cursor = 0;
DATA(0x8009c22e, 0x1, ".sdata")
u8 menu_store_list_cursor = 0;
DATA(0x8009c22f, 0x1, ".sdata")
u8 menu_take_out_list_cursor = 0;

/* Menu state words (WIP). */
DATA(0x8009c230, 0x4, ".sdata")
s32 menu_cd_read_state = 0;
DATA(0x8009c234, 0x4, ".sdata")
s32 menu_cd_sectors_left = 0;
DATA(0x8009c238, 0x4, ".sdata")
s32 menu_item_model_registered = 0;
DATA(0x8009c23c, 0x4, ".sdata")
s32 menu_item_model_request = -1;
DATA(0x8009c240, 0x4, ".sdata")
s32 menu_item_model_read_sectors = 0;
DATA(0x8009c244, 0x4, ".sdata")
s32 menu_item_model_read_id = 0;
DATA(0x8009c248, 0x4, ".sdata")
s32 input_press_pending = 0;
DATA(0x8009c24c, 0x4, ".sdata")
s32 menu_confirm_button = 0x20;
DATA(0x8009c250, 0x4, ".sdata")
s32 menu_cancel_button = 0x40;
DATA(0x8009c254, 0x4, ".sdata")
s32 menu_confirm_button_icon = 1;
DATA(0x8009c258, 0x4, ".sdata")
s32 menu_cancel_button_icon = 3;
DATA(0x8009c25c, 0x4, ".sdata")
s32 menu_item_quantity = 1;
DATA(0x8009c260, 0x4, ".sdata")
s32 menu_cursor_animation_frame = 0;
DATA(0x8009c264, 0x4, ".sdata")
s32 menu_option_pulse_frame = 0;
DATA(0x8009c268, 0x4, ".sdata")
s32 menu_cursor_animation_state = 0;
DATA(0x8009c26c, 0x4, ".sdata")
s32 menu_sprite_shade = 0x57;
DATA(0x8009c270, 0x4, ".sdata")
s32 menu_text_red = 0x30;
DATA(0x8009c274, 0x4, ".sdata")
s32 menu_text_green = 0x30;
DATA(0x8009c278, 0x4, ".sdata")
s32 menu_text_blue = 0x30;
DATA(0x8009c27c, 0x4, ".sdata")
s32 menu_text_shadow_shade = 0x80;

/* Menu primitives, the loaded picture and the screen copy (WIP). */
DATA(0x8009c374, 0x4, ".sbss")
static POLY_FT4 *current_poly_ft4;
DATA(0x8009c378, 0x4, ".sbss")
static SPRT *current_sprt;
DATA(0x8009c37c, 0x4, ".sbss")
static u8 *menu_cd_read_buffer;
DATA(0x8009c380, 0x4, ".sbss")
static u8 *menu_cd_read_cursor;
DATA(0x8009c384, 0x1, ".sbss")
static u8 menu_saved_bgm_volume;
/* The screen copy the menu draws over (menu_enter_display_state stores it, the
 * present loads it back each frame) and where it lies in VRAM. */
DATA(0x8009c388, 0x4, ".sbss")
static u8 *menu_frame_upload_pixels;
DATA(0x8009c38c, 0x8, ".sbss")
static RECT menu_frame_upload_rect;
/* The rotating item preview: its translation (vz the distance), its rotation
 * and the spin added to rotation.vy each frame (debug pad edits them). */
DATA(0x8009c394, 0x8, ".sbss")
static SVECTOR menu_item_preview_translation;
DATA(0x8009c39c, 0x8, ".sbss")
static SVECTOR menu_item_preview_rotation;
DATA(0x8009c3a4, 0x4, ".sbss")
static s32 menu_item_preview_rotation_step;

#include "../../game/menu/menu_root.c"
#include "../../game/menu/items.c"
#include "../../game/menu/area_map.c"
#include "../../game/menu/equip_magic.c"
#include "../../game/menu/records.c"
#include "../../game/menu/storage.c"
#include "../../game/menu/system.c"
#include "../../game/save/card_screen.c"
#include "../../game/menu/shop.c"
#include "../../game/menu/menu_input.c"
#include "../../game/menu/menu_draw.c"
#include "../../game/menu/menu_window.c"
#include "../../game/ui/text.c"
#include "../../game/menu/menu_frame.c"
#include "../../game/gfx/primitive_buffer.c"
#include "../../game/menu/menu_list.c"
#include "../../game/input/input.c"
#include "../../game/menu/menu_cd.c"
