/*
 * GAME.EXE object game.movie: the in-game movie player's Sony movie-sample
 * stream functions, movie_play_stream (0x80060d20) to movie_update_state
 * (0x80061940), 12 functions (KF3-only). Its .rdata at 0x80013680
 * (movie_play_stream's file names, then movie_update_state's jump table)
 * follows an earlier object's jump tables, and literals after a jump table
 * start a new translation unit, so the object starts at or before
 * movie_play_stream. Code: game/gfx/movie.c.
 */
#include <kf/lib/address.h>

RODATA(0x80013680, 0x64)

#include "../../game/gfx/movie.c"
