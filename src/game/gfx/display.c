/*
 * Part of GAME.EXE object game.view (src/units/game/view.c).
 * The display: fog range, display and GTE set-up, the double-buffered ordering
 * tables and packet pools, the frame flip and the view matrices.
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

/* Sets the fog distances; equal distances turn the fog off. */
ADDRESS(0x80035358, 0x3c)
void fog_set_range(s32 near, s32 far)
{
    scene_display_sys.fog_near = near;
    scene_display_sys.fog_far = far;
    if (near == far) {
        near = 0xffff;
    }
    SetFogNear(near, 200);
}

/* Sets up the display, the GTE, the two buffers, the packet pools and the screen state. */
ADDRESS(0x80035394, 0x29c)
void display_initialize(void)
{
    u8 *heap;
    s32 i;
    u8 *queue;
    VramScroll *scroll;
    s32 h;

    VSync(0);
    SetDispMask(0);
    ResetGraph(0);
    SetGraphDebug(0);
    InitGeom();
    h = 240;
    gte_SetGeomOffset(160, 120);
    gte_SetGeomScreen(200);
    SetDefDrawEnv(&scene_display_sys.draw[0], 0, 0, 320, h);
    SetDefDispEnv(&scene_display_sys.disp[0], 0, 240, 320, h);
    SetDefDrawEnv(&scene_display_sys.draw[1], 0, 240, 320, h);
    SetDefDispEnv(&scene_display_sys.disp[1], 0, 0, 320, h);
    scene_display_sys.draw[0].dtd = 1;
    scene_display_sys.draw[1].dtd = 1;
    scene_display_sys.draw[0].isbg = 1;
    scene_display_sys.draw[1].isbg = 1;
    setRGB0(&scene_display_sys.draw[0], 0, 0, 0);
    setRGB0(&scene_display_sys.draw[1], 0, 0, 0);
    PutDispEnv(&scene_display_sys.disp[0]);
    PutDrawEnv(&scene_display_sys.draw[0]);
    gte_SetGeomScreen(200);
    gte_SetBackColor(80, 80, 80);
    gte_SetFarColor(5, 5, 5);
    fog_set_range(20000, 24000);
    scene_display_sys.frame = 0xff;
    scene_display_sys.buffer = ot_packet_memory;
    scene_display_sys.pools[0].base = ot_packet_memory;
    scene_display_sys.pools[0].end = scene_display_sys.pools[0].base + 0x1a000;
    scene_display_sys.pools[1].base = scene_display_sys.pools[0].end;
    scene_display_sys.pools[1].end = scene_display_sys.pools[1].base + 0x1a000;
    scene_display_sys.message_state = 0;
    scene_display_sys.message_tail = 0;
    scene_display_sys.message_head = 0;
    queue = scene_display_sys.message_queue;
    for (i = 7; i != -1; i--) {
        *queue++ = 0xff;
    }
    scroll = scene_display_sys.scroll;
    for (i = 1; i != -1; i--) {
        scroll->mode = 0xff;
        scroll++;
    }
    scene_display_sys.tint.mode = 0xff;
    map_placed_frame_counter = 0;
    pool_reset();
    scene_display_sys.view_range = 13;
    scene_display_sys.unk15996 = 1;
}

/* Starts a frame: flips the buffers and clears both ordering tables. */
ADDRESS(0x80035630, 0xd0)
void display_begin_frame(void)
{
    scene_display_sys.frame = !scene_display_sys.frame;
    scene_display_sys.pool = &scene_display_sys.pools[scene_display_sys.frame];
    scene_display_sys.ot = scene_display_sys.ot_buffer[scene_display_sys.frame];
    ClearOTagR(scene_display_sys.ot, OT_LENGTH);
    scene_display_sys.ot2 = scene_display_sys.ot2_buffer[scene_display_sys.frame];
    ClearOTagR(scene_display_sys.ot2, 8);
    scene_display_sys.pool->next = scene_display_sys.pool->base;
    scene_display_sys.tmd_prim_count = scene_display_sys.ot_count = scene_display_sys.prim_count = 0;
}

/* Ends a frame: shows the finished buffer and draws ot2 then ot. */
ADDRESS(0x80035700, 0xe8)
void display_present_frame(void)
{
    DrawSync(0);
    VSync(0);
    PutDispEnv(&scene_display_sys.disp[scene_display_sys.frame]);
    PutDrawEnv(&scene_display_sys.draw[scene_display_sys.frame]);
    addPrims(scene_display_sys.ot + OT_LENGTH - 2, scene_display_sys.ot2 + 7, scene_display_sys.ot2);
    DrawOTag(scene_display_sys.ot + OT_LENGTH - 1);
}

/* Sets the viewer (either may be NULL to keep it) and rebuilds the view matrices. */
ADDRESS(0x800357e8, 0x134)
void display_set_view_transform(VECTOR *pos, SVECTOR *angle)
{
    SVECTOR rotation;
    VECTOR unused;

    if (pos) {
        scene_display_sys.view_position = *pos;
        scene_display_sys.view_cell_x = scene_display_sys.view_position.vx >> 11;
        scene_display_sys.view_cell_z = scene_display_sys.view_position.vz >> 11;
    }
    if (angle) {
        scene_display_sys.view_rotation = *angle;
    }
    rotation.vx = scene_display_sys.view_rotation.vx;
    rotation.vz = scene_display_sys.view_rotation.vz;
    rotation.vy = scene_display_sys.view_rotation.vy;
    RotMatrix(&rotation, &scene_display_sys.view_matrix);
    matrix_set_rotation_x(rotation.vx, &scene_display_sys.pitch_matrix);
    matrix_rotate_quarter_turns(&scene_display_sys.view_matrix, &scene_display_sys.view_matrix_turns[0], 0);
    matrix_rotate_quarter_turns(&scene_display_sys.view_matrix, &scene_display_sys.view_matrix_turns[1], 1);
    matrix_rotate_quarter_turns(&scene_display_sys.view_matrix, &scene_display_sys.view_matrix_turns[2], 2);
    matrix_rotate_quarter_turns(&scene_display_sys.view_matrix, &scene_display_sys.view_matrix_turns[3], 3);
}
