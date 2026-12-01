/*
 * GAME.EXE object game.card_payload: the game state a memory card save holds,
 * card_payload_capture_game_state (0x8005f7bc) and
 * card_payload_restore_game_state (0x8005ffd0). One object of its own: it is
 * -G0 (every global, the menu's .sdata cursors included, is reached through
 * lui/low pairs) between the -G8 objects game.event_pose_interpolate and
 * game.conversation_record, and -G is set per translation unit (KF2 keeps the
 * two functions at the end of event_pose_interpolate.c). Code:
 * game/save/card_payload.c.
 */
#include <kf/lib/address.h>

#include "../../game/save/card_payload.c"
