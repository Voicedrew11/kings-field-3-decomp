/*
 * GAME.EXE object game.matrix_rotation: angle, vector and matrix helpers,
 * angle_approach (0x80015f18) to resource_noop_callback (0x8001765c),
 * 41 functions (KF2's matrix_rotation.c with two KF3 additions). Kept at its
 * end: func_80017600 and resource_noop_callback (KF2 starts
 * resource_startup.c with the callback; nothing in KF3's bytes moves it). WIP
 * module boundary: KF2's file and contiguity only. Code:
 * game/math/matrix_rotation.c.
 */
#include <kf/lib/address.h>

#include "../../game/math/matrix_rotation.c"
