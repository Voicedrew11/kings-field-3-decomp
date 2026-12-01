/*
 * END.EXE object end.movie: the closing movies' player in the shape of Sony's
 * movie playback sample, play_movie (0x80011d14) to strKickCD (0x800123c0),
 * 8 functions. One object: it sits between NONE2.OBJ and MALLOC.OBJ in the
 * retail link, its literals open the image's .rdata at 0x80011000 and its two
 * unused words are the image's whole .sdata. Code: frontend/ending/movie.c.
 */
#include <kf/lib/address.h>

RODATA(0x80011000, 0x48)

#include "../../frontend/ending/movie.c"
