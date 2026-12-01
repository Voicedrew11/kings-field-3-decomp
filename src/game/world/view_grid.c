/*
 * Part of GAME.EXE object game.view (src/units/game/view.c).
 * The 25 x 25 map-cell visibility grid around the viewer: the cells in the
 * view cone, then the ones hidden behind wall cells.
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

/*
 * Hides the grid cells behind each wall cell, walking away from the viewer
 * (grid rows and columns ascending; for views facing +z).
 * z is read before p: its longer life puts it just below the x * 10 cell
 * offset in allocation priority ($s6 / $s5).
 */
ADDRESS(0x800345f4, 0x300)
void view_grid_occlude_walls_ascending(void)
{
    u8 *start;
    u8 *end;
    u8 *p;
    u8 *q;
    s32 x;
    s32 z;
    s32 i;
    s32 j;
    s32 n;
    s32 angle;
    MapCell *cell;

    j = 24;
    start = SCRATCH->u.view.grid[0];
    end = &SCRATCH->u.view.grid[24][24];
    z = SCRATCH->u.view.z;
    p = SCRATCH->u.view.grid[0];
    do {
        if (z < 80) {
            x = SCRATCH->u.view.x;
            for (i = 24; i != 0; i--) {
                if (x < 80 && *p != 0) {
                    cell = &map_world.cells[z][x];
                    if (cell->layer[1].object_index == 0xff || cell->layer[1].object_index == 0xfe ||
                        cell->layer[1].object_index == 0xfd) {
                        angle = vector_xz_to_angle(x - scene_display_sys.view_cell_x,
                                                   z - scene_display_sys.view_cell_z);
                        q = p;
                        if (angle < 256 || angle >= 3840) {
                            do {
                                *q = 0;
                                q += 25;
                            } while (q >= start && q <= end);
                        } else if (angle >= 256 && angle < 768) {
                            do {
                                *q = 0;
                                q += 24;
                            } while (q >= start && q <= end);
                        } else if (angle >= 768 && angle < 1280) {
                            n = 25 - i;
                            do {
                                *q = 0;
                                q--;
                            } while (q >= start && q <= end && --n != 0);
                        } else if (angle >= 1280 && angle < 1792) {
                            do {
                                *q = 0;
                                q -= 26;
                            } while (q >= start && q <= end);
                        } else if (angle >= 1792 && angle < 2304) {
                            do {
                                *q = 0;
                                q -= 25;
                            } while (q >= start && q <= end);
                        } else if (angle >= 2304 && angle < 2816) {
                            do {
                                *q = 0;
                                q -= 24;
                            } while (q >= start && q <= end);
                        } else if (angle >= 2816 && angle < 3328) {
                            n = i;
                            do {
                                *q = 0;
                                q++;
                            } while (q >= start && q <= end && --n != 0);
                        } else if (angle >= 3328 && angle < 3840) {
                            do {
                                *q = 0;
                                q += 26;
                            } while (q >= start && q <= end);
                        }
                    }
                }
                x++;
                p++;
            }
        } else {
            p += 25;
        }
        p++;
        z++;
    } while (--j != 0);
}

/* The same walk with grid rows and columns descending (views facing -z). */
ADDRESS(0x800348f4, 0x300)
void view_grid_occlude_walls_descending(void)
{
    u8 *start;
    u8 *end;
    u8 *p;
    u8 *q;
    s32 x;
    s32 z;
    s32 i;
    s32 j;
    s32 n;
    s32 angle;
    MapCell *cell;

    j = 24;
    start = SCRATCH->u.view.grid[0];
    end = &SCRATCH->u.view.grid[24][24];
    p = &SCRATCH->u.view.grid[24][24];
    z = SCRATCH->u.view.z + 24;
    do {
        if (z > 0) {
            x = SCRATCH->u.view.x + 24;
            for (i = 24; i != 0; i--) {
                if (x > 0 && *p != 0) {
                    cell = &map_world.cells[z][x];
                    if (cell->layer[1].object_index == 0xff || cell->layer[1].object_index == 0xfe ||
                        cell->layer[1].object_index == 0xfd) {
                        angle = vector_xz_to_angle(x - scene_display_sys.view_cell_x,
                                                   z - scene_display_sys.view_cell_z);
                        q = p;
                        if (angle < 256 || angle >= 3840) {
                            do {
                                *q = 0;
                                q += 25;
                            } while (q >= start && q <= end);
                        } else if (angle >= 256 && angle < 768) {
                            do {
                                *q = 0;
                                q += 24;
                            } while (q >= start && q <= end);
                        } else if (angle >= 768 && angle < 1280) {
                            n = i;
                            do {
                                *q = 0;
                                q--;
                            } while (q >= start && q <= end && --n != 0);
                        } else if (angle >= 1280 && angle < 1792) {
                            do {
                                *q = 0;
                                q -= 26;
                            } while (q >= start && q <= end);
                        } else if (angle >= 1792 && angle < 2304) {
                            do {
                                *q = 0;
                                q -= 25;
                            } while (q >= start && q <= end);
                        } else if (angle >= 2304 && angle < 2816) {
                            do {
                                *q = 0;
                                q -= 24;
                            } while (q >= start && q <= end);
                        } else if (angle >= 2816 && angle < 3328) {
                            n = 25 - i;
                            do {
                                *q = 0;
                                q++;
                            } while (q >= start && q <= end && --n != 0);
                        } else if (angle >= 3328 && angle < 3840) {
                            do {
                                *q = 0;
                                q += 26;
                            } while (q >= start && q <= end);
                        }
                    }
                }
                x--;
                p--;
            }
        } else {
            p -= 25;
        }
        p--;
        z--;
    } while (--j != 0);
}

/*
 * Builds the visibility grid: marks the cells inside the view cone (by the
 * yaw, the pitch-widened half angle and the view range) around the viewer,
 * hides those behind walls and copies the result to GraphicsRuntime.grid.
 */
ADDRESS(0x80034bf4, 0x4cc)
void view_build_visibility_grid(void)
{
    s32 half;
    s32 yaw;
    s32 c;
    s32 s;
    s32 cl;
    s32 sl;
    s32 cr;
    s32 sr;
    s16 eye_z;
    s16 eye_x;
    s16 back_z;
    s16 back_x;
    s32 dlx;
    s32 dlz;
    s32 drx;
    s32 drz;
    s32 kl;
    s32 kr;
    u32 range;
    ScratchPad *scratch = SCRATCH;
    u8 *p;
    s32 i;
    s32 row;
    s32 col;
    s32 lz;
    s32 lx;
    s32 rz;
    s32 rx;
    u32 d;
    s32 left;
    s32 right;

    half = scene_display_sys.view_rotation.vx & 0xfff;
    yaw = scene_display_sys.view_rotation.vy + 1024;
    if (half > 2048) {
        half = 4096 - half;
    }
    if (half > 1024) {
        half = 2048 - half;
    }
    half = half * 584 / 1024 + 440;
    c = rcos(yaw);
    s = rsin(yaw);
    cl = rcos(yaw - half);
    sl = rsin(yaw - half);
    cr = rcos(yaw + half);
    sr = rsin(yaw + half);
    back_x = (-11 * c + 0xc7ff) >> 12;
    back_z = (-11 * s + 0xc7ff) >> 12;
    dlz = (s16)((sl * 16 + -11 * s + 0xc7ff) >> 12) - back_z;
    dlx = (s16)((cl * 16 + -11 * c + 0xc7ff) >> 12) - back_x;
    drz = (s16)((sr * 16 + -11 * s + 0xc7ff) >> 12) - back_z;
    drx = (s16)((cr * 16 + -11 * c + 0xc7ff) >> 12) - back_x;
    eye_x = (u32)(0xc7ff - c * 8) >> 12;
    eye_z = (u32)(0xc7ff - s * 8) >> 12;
    p = SCRATCH->u.view.grid[0];
    kl = -dlz * back_x + dlx * back_z;
    kr = -drz * back_x + drx * back_z;
    if (half < 600) {
        range = scene_display_sys.view_range * scene_display_sys.view_range;
    } else {
        range = scene_display_sys.view_range * scene_display_sys.view_range * rcos(half >> 1) >> 12;
    }
    row = 0;
    col = 0;
    for (i = 624, rx = 0, lx = 0, rz = 0, lz = 0; i != -1; i--) {
        if (col >= 25) {
            rz = 0;
            lz = 0;
            col = 0;
            rx += drx;
            lx += dlx;
            row++;
        }
        left = lz - lx + kl;
        right = rz - rx + kr;
        d = (col - eye_x) * (col - eye_x) + (row - eye_z) * (row - eye_z);
        if (d < 5) {
            if (left <= 0 && right >= 0) {
                *p = 30;
            } else {
                *p = 0;
            }
        } else if (d < range) {
            if (left <= 0 && right >= 0) {
                *p = 26;
            } else {
                *p = 0;
            }
        } else if (d < 256) {
            *p = 8;
        } else {
            *p = 0;
        }
        p++;
        rz += drz;
        lz += dlz;
        col++;
    }
    scratch->u.view.grid[eye_z - 1][eye_x] = 30;
    scratch->u.view.grid[eye_z][eye_x - 1] = 30;
    scratch->u.view.grid[eye_z][eye_x] = 30;
    scratch->u.view.grid[eye_z][eye_x + 1] = 30;
    scratch->u.view.grid[eye_z + 1][eye_x] = 30;
    if (cur_avatar_status.reaction_mode != 0x11) {
        scratch->u.view.grid[back_z - 1][back_x] = 0;
        scratch->u.view.grid[back_z][back_x - 1] = 0;
        scratch->u.view.grid[back_z][back_x] = 0;
        scratch->u.view.grid[back_z][back_x + 1] = 0;
        scratch->u.view.grid[back_z + 1][back_x] = 0;
    }
    scene_display_sys.grid_x = eye_x - scene_display_sys.view_cell_x;
    scene_display_sys.grid_z = eye_z - scene_display_sys.view_cell_z;
    scene_display_sys.map_scan_start_x = -scene_display_sys.grid_x;
    scene_display_sys.map_scan_start_z = -scene_display_sys.grid_z;
    scratch->u.view.x = scene_display_sys.map_scan_start_x;
    scratch->u.view.z = scene_display_sys.map_scan_start_z;
    if ((yaw & 0xfff) < 2048) {
        view_grid_occlude_walls_ascending();
    } else {
        view_grid_occlude_walls_descending();
    }
    resource_copy_words((u32 *)scene_display_sys.grid, (u32 *)scratch->u.view.grid,
                        sizeof(scene_display_sys.grid) / 4);
}
