/*
 * GAME.EXE: the last function of the game band (KF3-only, after the switch
 * movie_update_state): runs the in-game movie player.
 * Part of GAME.EXE object game.movie_play (src/units/game/movie_play.c).
 */
#include <kf/lib/address.h>
#include <kf/lib/types.h>
#include <sys/types.h>
#include <game/core/misc.h>

ADDRESS(0x80061bc4, 0x20)
void movie_play(void)
{
    movie_play_stream();
}
