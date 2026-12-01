/*
 * Page drawing: the player status, combat attributes, conversation page, button configuration,
 * option rows and volume/brightness sliders, and the confirm-with-preview choice
 * (menu_preview_choice).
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

ADDRESS(0x800227ec, 0xb14)
void menu_draw_player_status(void)
{
    MenuGlyphString label;
    MenuGlyphString number;
    s32 dy;

    label.x = 0xa3;
    label.y = 0x24;
    memcpy((void *)label.text, (const void *)&menu_label_rows[12], 20);
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.x = label.x + 77;
    number.y = label.y;
    menu_format_number(cur_avatar_status.experience, 7, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.y += 17;
    memcpy((void *)label.text, (const void *)&menu_label_rows[13], 20);
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y += 17;
    menu_format_number(cur_avatar_status.level, 7, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[0] = 7;
    label.text[1] = 0xf;
    label.text[2] = 0xff;
    label.y += 17;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.x = label.x + 63;
    number.y += 17;
    menu_format_number(cur_avatar_status.hp, 4, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    number.text[0] = 0x14;
    number.text[1] = 0xff;
    number.x += 28;
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    number.x += 7;
    menu_format_number(cur_avatar_status.hp_max, 4, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[0] = 0xc;
    label.y += 17;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.x = label.x + 63;
    number.y += 17;
    menu_format_number(cur_avatar_status.mp, 4, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    number.text[0] = 0x14;
    number.text[1] = 0xff;
    number.x += 28;
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    number.x += 7;
    menu_format_number(cur_avatar_status.mp_max, 4, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[0] = 0xf;
    label.text[1] = 0x16;
    label.text[2] = 0x11;
    label.text[3] = 0x3b;
    label.text[4] = 0x16;
    label.text[5] = 8;
    label.text[6] = 0x12;
    label.text[7] = 0xff;
    label.y += 17;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.x = label.x + 70;
    number.y = label.y;
    menu_format_number(cur_avatar_status.physical_power, 5, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    number.x = label.x + 98;
    number.y = label.y;
    menu_format_number(cur_avatar_status.wisdom + 1, 4, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[0] = 0x3b;
    label.text[1] = 0xff;
    label.x += 105;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    label.x = 0xa3;
    label.text[0] = 0xc;
    label.text[1] = 0;
    label.text[2] = 6;
    label.text[3] = 0xff;
    label.y += 17;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    label.x += 35;
    primitive_buffer_begin_poly_ft4();
    setRGB0(current_poly_ft4, 0x80, 0x80, 0x80);
    current_poly_ft4->tpage = 0x1d;
    current_poly_ft4->clut = 0x7d04;
    primitive_set_poly_ft4_rect(label.x, label.y - 1, 14, 14, 0, 0xc0, 14, 14);
    primitive_buffer_commit_poly_ft4(0x1e);
    number.x = label.x;
    number.y = label.y;
    menu_format_number(cur_avatar_status.magic[4], 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.x += 49;
    primitive_buffer_begin_poly_ft4();
    setRGB0(current_poly_ft4, 0x80, 0x80, 0x80);
    current_poly_ft4->tpage = 0x1d;
    current_poly_ft4->clut = 0x7d44;
    primitive_set_poly_ft4_rect(label.x, label.y - 1, 14, 14, 0x10, 0xc0, 14, 14);
    primitive_buffer_commit_poly_ft4(0x1e);
    number.x = label.x;
    number.y = label.y;
    menu_format_number(cur_avatar_status.magic[0], 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.x = 0xa3;
    label.y += 15;
    label.x += 35;
    primitive_buffer_begin_poly_ft4();
    setRGB0(current_poly_ft4, 0x80, 0x80, 0x80);
    current_poly_ft4->tpage = 0x1d;
    current_poly_ft4->clut = 0x7d84;
    primitive_set_poly_ft4_rect(label.x, label.y - 1, 14, 14, 0x20, 0xc0, 14, 14);
    primitive_buffer_commit_poly_ft4(0x1e);
    number.x = label.x;
    number.y = label.y;
    menu_format_number(cur_avatar_status.magic[1], 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.x += 49;
    primitive_buffer_begin_poly_ft4();
    setRGB0(current_poly_ft4, 0x80, 0x80, 0x80);
    current_poly_ft4->tpage = 0x1d;
    current_poly_ft4->clut = 0x7dc4;
    primitive_set_poly_ft4_rect(label.x, label.y - 1, 14, 14, 0x30, 0xc0, 14, 14);
    primitive_buffer_commit_poly_ft4(0x1e);
    number.x = label.x;
    number.y = label.y;
    menu_format_number(cur_avatar_status.magic[3], 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.x = 0xa3;
    label.y += 15;
    label.x += 35;
    primitive_buffer_begin_poly_ft4();
    setRGB0(current_poly_ft4, 0x80, 0x80, 0x80);
    current_poly_ft4->tpage = 0x1d;
    current_poly_ft4->clut = 0x7e04;
    primitive_set_poly_ft4_rect(label.x, label.y - 1, 14, 14, 0x40, 0xc0, 14, 14);
    primitive_buffer_commit_poly_ft4(0x1e);
    number.x = label.x;
    number.y = label.y;
    menu_format_number(cur_avatar_status.magic[2], 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.x = 0xa3;
    label.y += 17;
    memcpy((void *)label.text, (const void *)&menu_label_rows[16], 12);
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    dy = 17;
    number.x = label.x + 56;
    number.y += 17;
    if (cur_avatar_status.paralysis_timer != 0) {
        memcpy((void *)number.text, (const void *)&menu_label_rows[17], 12);
    } else if (cur_avatar_status.curse_strength != 0) {
        memcpy((void *)number.text, (const void *)&menu_label_rows[18], 12);
    } else if (cur_avatar_status.slow_timer != 0) {
        memcpy((void *)number.text, (const void *)&menu_label_rows[19], 12);
    } else if (cur_avatar_status.poison_timer != 0) {
        memcpy((void *)number.text, (const void *)&menu_label_rows[20], 12);
    } else if (cur_avatar_status.darkness_phase != 0) {
        memcpy((void *)number.text, (const void *)&menu_label_rows[21], 12);
    } else {
        memcpy((void *)number.text, (const void *)&menu_label_rows[22], 12);
    }
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &number);
    label.y += dy;
    memcpy((void *)label.text, (const void *)&menu_label_rows[23], 10);
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.x = label.x + 77;
    number.y += dy;
    menu_format_number(cur_avatar_status.gold, 7, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    menu_draw_nine_slice_panel(0x9b, 0x1a, 0x8d, 0xb4);
}

ADDRESS(0x80023300, 0x9e8)
void menu_draw_combat_attributes(void)
{
    MenuGlyphString label;
    MenuGlyphString number;

    label.x = 0x1e;
    label.y = 0x22;
    memcpy((void *)label.text, (const void *)&menu_label_rows[14], 10);
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    label.text[0] = 0x7f;
    label.text[1] = 0x7f;
    label.text[2] = 0x12;
    label.text[3] = 0xb;
    label.text[4] = 0;
    label.text[5] = 0x12;
    label.text[6] = 0x7;
    label.text[7] = 0xff;
    label.y += 16;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.x = label.x + 77;
    number.y = label.y;
    menu_format_number(cur_avatar_status.attack_components[0], 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0x1;
    label.text[3] = 0xb;
    label.text[4] = 0xe;
    label.text[5] = 0x16;
    label.text[6] = 0xff;
    label.y += 16;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.attack_components[1], 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0x12;
    label.text[3] = 0x13;
    label.text[4] = 0;
    label.text[5] = 0x1;
    label.text[6] = 0xff;
    label.y += 16;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.attack_components[2], 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0x7;
    label.text[3] = 0xe;
    label.text[4] = 0xb;
    label.text[5] = 0x18;
    label.text[6] = 0x7f;
    label.text[7] = 0xc;
    label.text[8] = 0;
    label.text[9] = 0x6;
    label.text[10] = 0x8;
    label.text[11] = 0x2;
    label.text[12] = 0xff;
    label.y += 16;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.attack_components[3], 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0x5;
    label.text[3] = 0x8;
    label.text[4] = 0x11;
    label.text[5] = 0x4;
    label.text[6] = 0x7f;
    label.text[7] = 0xc;
    label.text[8] = 0;
    label.text[9] = 0x6;
    label.text[10] = 0x8;
    label.text[11] = 0x2;
    label.text[12] = 0xff;
    label.y += 16;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.attack_components[4], 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0x4;
    label.text[3] = 0;
    label.text[4] = 0x11;
    label.text[5] = 0x13;
    label.text[6] = 0x7;
    label.text[7] = 0x7f;
    label.text[8] = 0xc;
    label.text[9] = 0;
    label.text[10] = 0x6;
    label.text[11] = 0x8;
    label.text[12] = 0x2;
    label.text[13] = 0xff;
    label.y += 16;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.attack_components[5], 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0x16;
    label.text[3] = 0x8;
    label.text[4] = 0xd;
    label.text[5] = 0x3;
    label.text[6] = 0x7f;
    label.text[7] = 0xc;
    label.text[8] = 0;
    label.text[9] = 0x6;
    label.text[10] = 0x8;
    label.text[11] = 0x2;
    label.text[12] = 0xff;
    label.y += 16;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.attack_components[6], 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0x16;
    label.text[3] = 0;
    label.text[4] = 0x13;
    label.text[5] = 0x4;
    label.text[6] = 0x11;
    label.text[7] = 0x7f;
    label.text[8] = 0xc;
    label.text[9] = 0;
    label.text[10] = 0x6;
    label.text[11] = 0x8;
    label.text[12] = 0x2;
    label.text[13] = 0xff;
    label.y += 16;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.attack_components[7], 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.x = 0xa4;
    label.y = 0x22;
    memcpy((void *)label.text, (const void *)&menu_label_rows[15], 12);
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    label.text[0] = 0x7f;
    label.text[1] = 0x7f;
    label.text[2] = 0x12;
    label.text[3] = 0xb;
    label.text[4] = 0;
    label.text[5] = 0x12;
    label.text[6] = 0x7;
    label.text[7] = 0xff;
    label.y += 17;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.x = label.x + 77;
    number.y = label.y;
    menu_format_number(cur_avatar_status.defense_slash, 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0x1;
    label.text[3] = 0xb;
    label.text[4] = 0xe;
    label.text[5] = 0x16;
    label.text[6] = 0xff;
    label.y += 17;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.defense_blow, 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0x12;
    label.text[3] = 0x13;
    label.text[4] = 0;
    label.text[5] = 0x1;
    label.text[6] = 0xff;
    label.y += 17;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.defense_stab, 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0xf;
    label.text[3] = 0xe;
    label.text[4] = 0x8;
    label.text[5] = 0x12;
    label.text[6] = 0xe;
    label.text[7] = 0xd;
    label.text[8] = 0xff;
    label.y += 17;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.poison_resistance, 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0x3;
    label.text[3] = 0;
    label.text[4] = 0x11;
    label.text[5] = 0xa;
    label.text[6] = 0x7f;
    label.text[7] = 0xc;
    label.text[8] = 0;
    label.text[9] = 0x6;
    label.text[10] = 0x8;
    label.text[11] = 0x2;
    label.text[12] = 0xff;
    label.y += 17;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.defense_holy, 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0x5;
    label.text[3] = 0x8;
    label.text[4] = 0x11;
    label.text[5] = 0x4;
    label.text[6] = 0x7f;
    label.text[7] = 0xc;
    label.text[8] = 0;
    label.text[9] = 0x6;
    label.text[10] = 0x8;
    label.text[11] = 0x2;
    label.text[12] = 0xff;
    label.y += 17;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.defense_fire, 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0x4;
    label.text[3] = 0;
    label.text[4] = 0x11;
    label.text[5] = 0x13;
    label.text[6] = 0x7;
    label.text[7] = 0x7f;
    label.text[8] = 0xc;
    label.text[9] = 0;
    label.text[10] = 0x6;
    label.text[11] = 0x8;
    label.text[12] = 0x2;
    label.text[13] = 0xff;
    label.y += 17;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.defense_earth, 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0x16;
    label.text[3] = 0x8;
    label.text[4] = 0xd;
    label.text[5] = 0x3;
    label.text[6] = 0x7f;
    label.text[7] = 0xc;
    label.text[8] = 0;
    label.text[9] = 0x6;
    label.text[10] = 0x8;
    label.text[11] = 0x2;
    label.text[12] = 0xff;
    label.y += 17;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.defense_wind, 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    label.text[2] = 0x16;
    label.text[3] = 0;
    label.text[4] = 0x13;
    label.text[5] = 0x4;
    label.text[6] = 0x11;
    label.text[7] = 0x7f;
    label.text[8] = 0xc;
    label.text[9] = 0;
    label.text[10] = 0x6;
    label.text[11] = 0x8;
    label.text[12] = 0x2;
    label.text[13] = 0xff;
    label.y += 17;
    menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &label);
    number.y = label.y;
    menu_format_number(cur_avatar_status.defense_water, 6, 0, 0, number.text);
    menu_draw_number(&menu_sprite_defs[MENU_FONT_NUMBER], &number);
    menu_draw_nine_slice_panel(0x14, 0x1a, 0x114, 0xb4);
    menu_draw_button_icon(0x80, 0xd6, menu_cancel_button_icon);
    menu_draw_ascii_string(0x8a, 0xd6, "return", 0, 0);
}

ADDRESS(0x80023ce8, 0x2ec)
void menu_draw_conversation_page(s32 page)
{
    char names[48][12] = {
        "christy", "lyn", "", "gullick", "jens", "rene", "michael", "janan", "mark", "calmathar",
        "garnabus", "ungrund", "zul", "varde", "jack", "airon", "marcus", "jamie", "yvette", "toni",
        "priscilla", "marilyn", "ed", "robert", "krone", "jane", "john", "olivier", "sal", "giant",
        "light", "vallad", "leon", "", "", "orladin", "", "", "joe", "franz", "tim", "james",
        "alexander", "jean", "seath", "", "", "",
    };

    menu_draw_nine_slice_panel(0x1f, 0x20, 0x102, 0xb0);
    menu_draw_button_icon(0x7d, 0xbe, 8);
    menu_draw_ascii_string(0x8c, 0xbf, "talk", 1, 0);
    menu_draw_button_icon(0xb2, 0xbe, 9);
    menu_draw_ascii_string(0xc1, 0xbf, "character", 1, 0);
    menu_draw_button_icon(0x80, 0xd6, menu_cancel_button_icon);
    menu_draw_ascii_string(0x8a, 0xd6, "return", 0, 0);
    if (page != -1) {
        primitive_buffer_begin_poly_ft4();
        current_poly_ft4->tpage = 0x1f;
        current_poly_ft4->clut = 0x7806;
        primitive_set_poly_ft4_rect(0x2c, 0x24, 0xf8, 0xc8, 0, 0, 0xf8, 0xc8);
        primitive_buffer_commit_poly_ft4(0x1e);
        if (cur_avatar_status.panel_translucent == 1) {
            primitive_buffer_begin_poly_ft4();
            setRGB0(current_poly_ft4, 0x10, 0x10, 0x10);
            current_poly_ft4->tpage = 0x1f;
            current_poly_ft4->clut = 0x7806;
            primitive_set_poly_ft4_rect(0x2d, 0x25, 0xf8, 0xc8, 0, 0, 0xf8, 0xc8);
            primitive_buffer_commit_poly_ft4(0x1f);
        }
        primitive_buffer_begin_poly_ft4();
        setRGB0(current_poly_ft4, 0x60, 0x60, 0x60);
        current_poly_ft4->tpage = GetTPage(1, 1, 0x3c0, 0x100);
        current_poly_ft4->clut = 0x7f80;
        primitive_set_poly_ft4_rect(0x28, 0x98, 0x40, 0x2f, 0, 0xd0, 0x40, 0x2f);
        primitive_buffer_commit_poly_ft4(0x1e);
        menu_draw_ascii_string(0x6b, 0x9a, names[page], 1, 0);
    }
}

ADDRESS(0x80023fd4, 0x6e8)
void menu_draw_button_config(u8 style, u8 layout, s32 row)
{
    s32 order[6];
    char actions[4][8] = {"attack", "event", "magic", "status"};
    char moves[9][16] = {"move{left", "view{up", "move{right", "view{down", "forward{back", "turn", "move",
                         "turn{left", "turn{right"};
    char types[7][8] = {"type{a", "type{b", "type{c", "type{d", "type{e", "type{f", "type{g"};
    s32 i;
    s32 bright;
    s32 blue;

    switch (style) {
    case 0:
        order[0] = 0;
        order[1] = 1;
        order[2] = 2;
        order[3] = 3;
        break;
    case 1:
        order[0] = 2;
        order[1] = 1;
        order[2] = 0;
        order[3] = 3;
        break;
    case 2:
        order[0] = 0;
        order[1] = 3;
        order[2] = 2;
        order[3] = 1;
        break;
    case 3:
        order[0] = 2;
        order[1] = 3;
        order[2] = 0;
        order[3] = 1;
        break;
    }
    for (i = 0; i < 4; i++) {
        menu_draw_button_icon(0x89, i * 14 + 0x31, i);
        menu_draw_ascii_string(0x9b, i * 14 + 0x32, actions[order[i]], 1, 0);
    }
    switch (layout) {
    case 0:
        order[0] = 0;
        order[1] = 1;
        order[2] = 2;
        order[3] = 3;
        order[4] = 4;
        order[5] = 5;
        break;
    case 1:
        order[0] = 1;
        order[1] = 3;
        order[2] = 0;
        order[3] = 2;
        order[4] = 4;
        order[5] = 5;
        break;
    case 2:
        order[0] = 0;
        order[1] = 2;
        order[2] = 1;
        order[3] = 3;
        order[4] = 4;
        order[5] = 5;
        break;
    case 3:
        order[0] = 7;
        order[1] = 1;
        order[2] = 8;
        order[3] = 3;
        order[4] = 4;
        order[5] = 6;
        break;
    case 4:
        order[0] = 1;
        order[1] = 3;
        order[2] = 7;
        order[3] = 8;
        order[4] = 4;
        order[5] = 6;
        break;
    case 5:
        order[0] = 7;
        order[1] = 8;
        order[2] = 1;
        order[3] = 3;
        order[4] = 4;
        order[5] = 6;
        break;
    case 6:
        order[0] = 3;
        order[1] = 0;
        order[2] = 1;
        order[3] = 2;
        order[4] = 4;
        order[5] = 5;
        break;
    }
    for (i = 4; i < 10; i++) {
        menu_draw_button_icon(0x89, (i - 4) * 14 + 0x6f, i);
        menu_draw_ascii_string(0x9b, (i - 4) * 14 + 0x70, moves[order[i - 4]], 1, 0);
    }
    menu_draw_ascii_string(0x32, 0x32, "action", 1, 0);
    menu_draw_ascii_string(0x3a, 0x40, types[style], 1, 0);
    menu_draw_ascii_string(0x32, 0x70, "move", 1, 0);
    menu_draw_ascii_string(0x3a, 0x7e, types[layout], 1, 0);
    if (menu_cursor_animation_frame < 48) {
        bright = menu_cursor_animation_frame + menu_sprite_shade;
        blue = menu_cursor_animation_frame / 2 + menu_sprite_shade;
    } else {
        bright = 95 - menu_cursor_animation_frame + menu_sprite_shade;
        blue = 47 - menu_cursor_animation_frame / 2 + menu_sprite_shade;
    }
    primitive_buffer_begin_poly_ft4();
    setRGB0(current_poly_ft4, bright, bright, blue);
    current_poly_ft4->tpage = menu_sprite_defs[11].tpage;
    current_poly_ft4->clut = menu_sprite_defs[11].clut;
    if (row == 0) {
        primitive_set_poly_ft4_rect(0x37, 0x3c, 0x35, 0xf, menu_sprite_defs[11].u,
                                    menu_sprite_defs[11].v, menu_sprite_defs[11].width,
                                    menu_sprite_defs[11].height);
    } else {
        primitive_set_poly_ft4_rect(0x37, 0x7a, 0x35, 0xf, menu_sprite_defs[11].u,
                                    menu_sprite_defs[11].v, menu_sprite_defs[11].width,
                                    menu_sprite_defs[11].height);
    }
    SetSemiTrans((void *)current_poly_ft4, 1);
    primitive_buffer_commit_poly_ft4(0x31);
    menu_draw_nine_slice_panel(0x1f, 0x20, 0x102, 0xb0);
    menu_draw_button_icon(0x5b, 0xd6, 9);
    menu_draw_ascii_string(0x69, 0xd6, "select", 0, 0);
    menu_draw_button_icon(0xa0, 0xd6, menu_cancel_button_icon);
    menu_draw_ascii_string(0xaa, 0xd6, "return", 0, 0);
}

ADDRESS(0x800246bc, 0x3bc)
void menu_draw_options_rows(u8 *options)
{
    MenuGlyphString t[3];
    s32 i;

    t[0].x = 0xab;
    t[0].y = 0x3a;
    t[0].text[0] = 0;
    t[0].text[1] = 0xff;
    t[1].x = 0xc7;
    t[1].y = 0x3a;
    t[1].text[0] = 1;
    t[1].text[1] = 0xff;
    t[2].x = 0xe3;
    t[2].y = 0x3a;
    t[2].text[0] = 2;
    t[2].text[1] = 0xff;
    for (i = 0; i < 2; i++) {
        if (*options == 2) {
            menu_blit_panel_sprite_pulsing(&menu_sprite_defs[8], &t[0], menu_option_pulse_frame);
            t[0].x += 4;
            menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &t[0]);
            menu_blit_panel_sprite(&menu_sprite_defs[8], &t[1]);
            t[1].x += 4;
            menu_draw_string_dimmed(&menu_sprite_defs[MENU_FONT_TEXT], &t[1]);
            menu_blit_panel_sprite(&menu_sprite_defs[8], &t[2]);
            t[2].x += 4;
            menu_draw_string_dimmed(&menu_sprite_defs[MENU_FONT_TEXT], &t[2]);
        } else if (*options == 1) {
            menu_blit_panel_sprite(&menu_sprite_defs[8], &t[0]);
            t[0].x += 4;
            menu_draw_string_dimmed(&menu_sprite_defs[MENU_FONT_TEXT], &t[0]);
            menu_blit_panel_sprite_pulsing(&menu_sprite_defs[8], &t[1], menu_option_pulse_frame);
            t[1].x += 4;
            menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &t[1]);
            menu_blit_panel_sprite(&menu_sprite_defs[8], &t[2]);
            t[2].x += 4;
            menu_draw_string_dimmed(&menu_sprite_defs[MENU_FONT_TEXT], &t[2]);
        } else {
            menu_blit_panel_sprite(&menu_sprite_defs[8], &t[0]);
            t[0].x += 4;
            menu_draw_string_dimmed(&menu_sprite_defs[MENU_FONT_TEXT], &t[0]);
            menu_blit_panel_sprite(&menu_sprite_defs[8], &t[1]);
            t[1].x += 4;
            menu_draw_string_dimmed(&menu_sprite_defs[MENU_FONT_TEXT], &t[1]);
            menu_blit_panel_sprite_pulsing(&menu_sprite_defs[8], &t[2], menu_option_pulse_frame);
            t[2].x += 4;
            menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &t[2]);
        }
        options++;
        t[0].x = 0xab;
        t[1].x = 0xc7;
        t[2].x = 0xe3;
        t[0].y += 26;
        t[1].y += 26;
        t[2].y += 26;
    }
    t[0].x = 0xab;
    t[0].text[0] = 0x7f;
    t[0].text[1] = 0x7f;
    t[0].text[2] = 0xe;
    t[0].text[3] = 0xd;
    t[0].text[4] = 0xff;
    t[1].x = 0xe5;
    t[1].text[0] = 0x7f;
    t[1].text[1] = 0x7f;
    t[1].text[2] = 0xe;
    t[1].text[3] = 5;
    t[1].text[4] = 5;
    t[1].text[5] = 0xff;
    for (i = 0; i < 3; i++) {
        if (i == 2) {
            t[0].text[0] = 2;
            t[0].text[1] = 0xb;
            t[0].text[2] = 4;
            t[0].text[3] = 0;
            t[0].text[4] = 0x11;
            t[0].text[5] = 0xff;
            t[1].text[0] = 0x12;
            t[1].text[1] = 0xe;
            t[1].text[2] = 0xb;
            t[1].text[3] = 8;
            t[1].text[4] = 3;
            t[1].text[5] = 0xff;
        }
        if (*options == 1) {
            menu_blit_panel_sprite_pulsing(&menu_sprite_defs[4], &t[0], menu_option_pulse_frame);
            menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &t[0]);
            menu_blit_panel_sprite(&menu_sprite_defs[4], &t[1]);
            menu_draw_string_dimmed(&menu_sprite_defs[MENU_FONT_TEXT], &t[1]);
        } else {
            menu_blit_panel_sprite(&menu_sprite_defs[4], &t[0]);
            menu_draw_string_dimmed(&menu_sprite_defs[MENU_FONT_TEXT], &t[0]);
            menu_blit_panel_sprite_pulsing(&menu_sprite_defs[4], &t[1], menu_option_pulse_frame);
            menu_draw_string(&menu_sprite_defs[MENU_FONT_TEXT], &t[1]);
        }
        options++;
        t[0].y += 26;
        t[1].y += 26;
        t[2].y += 26;
    }
}

ADDRESS(0x80024a78, 0x1f8)
void menu_draw_volume_brightness_sliders(u8 *levels)
{
    s32 i;
    s32 k;

    primitive_buffer_add_draw_mode(0x32, menu_sprite_defs[10].tpage);
    for (i = 0; i < 3; i++) {
        primitive_buffer_begin_sprt();
        setRGB0(current_sprt, menu_sprite_shade, menu_sprite_shade, menu_sprite_shade);
        k = 10;
        current_sprt->clut = menu_sprite_defs[k].clut;
        current_sprt->x0 = 0xa5;
        current_sprt->y0 = i * 26 + 0x34;
        current_sprt->w = menu_sprite_defs[k].width;
        current_sprt->h = menu_sprite_defs[k].height;
        current_sprt->u0 = menu_sprite_defs[k].u;
        current_sprt->v0 = menu_sprite_defs[k].v;
        SetSemiTrans((void *)current_sprt, cur_avatar_status.panel_translucent);
        primitive_buffer_commit_sprt(0x32);
        primitive_buffer_begin_sprt();
        setRGB0(current_sprt, menu_sprite_shade, menu_sprite_shade, menu_sprite_shade);
        k = 9;
        current_sprt->clut = menu_sprite_defs[k].clut;
        current_sprt->x0 = *levels * 96 / 128 + 172;
        current_sprt->y0 = i * 26 + 0x3c;
        current_sprt->w = menu_sprite_defs[k].width;
        current_sprt->h = menu_sprite_defs[k].height;
        current_sprt->u0 = menu_sprite_defs[k].u + cur_avatar_status.panel_translucent * 16;
        current_sprt->v0 = menu_sprite_defs[k].v;
        primitive_buffer_commit_sprt(0x31);
        levels++;
    }
}

ADDRESS(0x80024c70, 0x318)
s32 menu_preview_choice(MenuList *list, s32 kind, s32 flags, u8 item)
{
    MenuGlyphString labels[2];
    s32 choice;
    s32 result;
    s32 pad;
    s32 i;

    labels[0].x = menu_window_layouts[10].x;
    labels[0].y = menu_window_layouts[10].y;
    labels[1].x = menu_window_layouts[11].x;
    labels[1].y = menu_window_layouts[11].y;
    choice = 0;
    result = MENU_NONE;
    flags |= 0x8000;
    if (kind == 0) {
        labels[0].text[0] = 0x14;
        labels[0].text[1] = 0x12;
        labels[0].text[2] = 4;
        labels[0].text[3] = 0xff;
    } else if (kind == 1) {
        labels[0].text[0] = 0x12;
        labels[0].text[1] = 0x13;
        labels[0].text[2] = 0xe;
        labels[0].text[3] = 0x11;
        labels[0].text[4] = 4;
        labels[0].text[5] = 0xff;
    } else if (kind == 2 || kind == 3 || kind == 4 || kind == 6 || kind == 7 || kind == 8) {
        labels[0].text[0] = 0x18;
        labels[0].text[1] = 4;
        labels[0].text[2] = 0x12;
        labels[0].text[3] = 0xff;
    } else if (kind == 5) {
        labels[0].text[0] = 0x14;
        labels[0].text[1] = 0x12;
        labels[0].text[2] = 4;
        labels[0].text[3] = 0xff;
    } else if (kind == 9) {
        labels[0].text[0] = 0xc;
        labels[0].text[1] = 0;
        labels[0].text[2] = 0xa;
        labels[0].text[3] = 4;
        labels[0].text[4] = 8;
        labels[0].text[5] = 0x13;
        labels[0].text[6] = 0xff;
    } else {
        labels[0].text[0] = 0xc;
        labels[0].text[1] = 0xe;
        labels[0].text[2] = 0x15;
        labels[0].text[3] = 4;
        labels[0].text[4] = 0xff;
    }
    if (kind == 2 || kind == 3 || kind == 4 || kind == 6 || kind == 7 || kind == 8) {
        labels[1].text[0] = 0xd;
        labels[1].text[1] = 0xe;
        labels[1].text[2] = 0xff;
    } else {
        labels[1].text[0] = 2;
        labels[1].text[1] = 0;
        labels[1].text[2] = 0xd;
        labels[1].text[3] = 2;
        labels[1].text[4] = 4;
        labels[1].text[5] = 0xb;
        labels[1].text[6] = 0xff;
    }
    for (;;) {
        if (result != MENU_NONE) {
            input_wait_release();
            break;
        }
        input_wait_brief_release();
        pad = input_read_mark_active();
        if ((pad & 0x1000) || (pad & 0x4000)) {
            menu_cursor_animation_state = 0;
            menu_play_sound_cue(0xc);
            if (choice == 0) {
                choice = 1;
            } else {
                choice = 0;
            }
        } else if (pad & menu_confirm_button) {
            menu_play_sound_cue(0xd);
            result = -choice;
        } else if (pad & menu_cancel_button) {
            menu_play_sound_cue(0xe);
            result = MENU_CANCEL;
        }
        for (i = 0; i < 2; i++) {
            menu_frame_begin();
            menu_update_item_preview(item);
            menu_render_list(list, flags);
            menu_draw_two_option(&labels[0], &labels[1], choice);
            menu_present_frame();
        }
    }
    return result;
}
