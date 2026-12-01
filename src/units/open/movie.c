/*
 * OPEN.EXE object open.movie: the opening movies' player (END.EXE's Sony
 * movie-sample player bar the CdRead2 mode), play_movie (0x800136d8) to
 * strKickCD (0x80013fc8), 8 functions. One object: it follows NONE2.OBJ in the
 * retail link, its .rdata (0x80011014) follows open.main's, and its two unused
 * .sdata words lie between open.main's data and open.card's literals. Code:
 * frontend/title/movie.c.
 */
#include <kf/lib/address.h>

RODATA(0x80011014, 0x78)

#include "../../frontend/title/movie.c"
