/*
 * GAME.EXE object game.audio_sound_wrappers: two sound-effect wrappers from
 * audio_play_sound_16 (0x8005bd34), the collision probe
 * collision_probe_forward_floor and the empty func_8005be18 and func_8005be20,
 * 5 functions (KF2's audio_sound_wrappers.c; KF2 puts the empty pair at the
 * head of event_pose_interpolate.c, but KF3's bytes do not place them). WIP
 * module boundary: KF2's file and contiguity only. Code:
 * game/sound/audio_sound_wrappers.c.
 */
#include <kf/lib/address.h>

#include "../../game/sound/audio_sound_wrappers.c"
