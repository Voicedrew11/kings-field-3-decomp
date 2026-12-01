/*
 * GAME.EXE object game.conversation_record: the conversation slot tables
 * (KF3-only), conversation_records_initialize (0x80060800) to
 * conversation_records_find_character (0x80060cd0), 7 functions. It starts
 * after the -G0 game.card_payload; its end is not fixed by data and there is
 * no KF2 file to compare (WIP module boundary). Code:
 * game/ui/conversation_record.c.
 */
#include <kf/lib/address.h>

#include "../../game/ui/conversation_record.c"
