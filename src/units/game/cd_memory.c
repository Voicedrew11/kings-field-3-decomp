/*
 * GAME.EXE: KF2's cd_memory.c (the same functions in the same order): VRAM
 * image streaming (cd_map_stream_read queues an archive entry as an image
 * request; cd_request_service_stream uploads each 16-sector part and asks
 * for the next, or restarts the read when a part's RECT header is damaged),
 * memory helpers (word and halfword copies and fills, a block arena with
 * cached blocks that an allocation may reclaim and a compaction that moves
 * used blocks down, a block's header bytes, malloc/free wrappers), frame
 * pacing and CD access (the root counter 3 event counts VSyncs; the CD event
 * handlers walk a ring of read requests: whole reads checked by a word
 * checksum, sector streams, sound banks and VRAM images; synchronous reads,
 * BCD sector positions and the archive file table). Its unit is -G8: the
 * "\CD\" and ";1" path literals are .sdata, while the CD state is one
 * aggregate reached absolutely. One object: one .rdata and one .sdata range
 * (the claims below) and KF2's single file with the same function order.
 *
 * Fragments in link order (58 functions, all under game/): cd/cd_stream.c
 * (4), core/memory.c (21), cd/cd.c (33, with the CD state cdrom_ctl). Each
 * fragment keeps its own macros; none is shared. Kept with a neighbour: the
 * empty func_8001a62c ends cd/cd.c.
 */
/* The CD state's VSync counter is volatile only here (see game/cd/cd.h). */
#define GAME_CD_MODULE
#include <kf/lib/address.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <psyq/sdk.h>
#include <psyq/cd.h>
#include <psyq/kernel.h>
#include <game/cd/cd.h>
#include <game/cd/cd_stream.h>
#include <MALLOC.H>
#include <game/core/memory.h>
#include <psyq/libc.h>
#include <game/sound/sound.h>
#include <game/core/data.h>
#include <game/core/funcs.h>

RODATA(0x8001108c, 0x21)
SDATA(0x8009c220, 0xb)

#include "../../game/cd/cd_stream.c"
#include "../../game/core/memory.c"
#include "../../game/cd/cd.c"
