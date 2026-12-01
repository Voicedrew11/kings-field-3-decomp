/*
 * GAME.EXE object game.audio_runtime: libsnd start-up and shutdown, the
 * background sequence, sound effects and VAB bank loading,
 * audio_initialize_runtime (0x8001509c) to audio_queue_vab_stream
 * (0x80015ce0), 14 functions, with the CD request service
 * cd_request_service_vab kept among them (KF2's audio_runtime.c). WIP module
 * boundary: KF2's file and contiguity only. Code: game/sound/audio_runtime.c.
 */
#include <kf/lib/address.h>

#include "../../game/sound/audio_runtime.c"
