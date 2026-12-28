/*
 * Smooth area transitions: state logic (see areachange.h).
 */
#include "client/areachange.h"

struct areachange area_change;

// SV_SERVER arrived while in the game: hold the current picture. Also
// restarts a change that is still fading (two area changes in a row).
void areachange_begin(struct areachange *ac, uint64_t now)
{
	ac->phase = AC_WAIT;
	ac->start = now;
	ac->fade_start = 0;
	ac->ticks = 0;
	ac->snapshot = 1;
}

// The new area accepted the login; its first tick carries the map.
void areachange_logindone(struct areachange *ac)
{
	if (ac->phase != AC_WAIT) {
		return;
	}
	ac->phase = AC_LOAD;
	ac->ticks = 0;
}

// One tick of the new area was processed (do_tick()).
void areachange_tick(struct areachange *ac, uint64_t now)
{
	if (ac->phase != AC_LOAD) {
		return;
	}
	if (++ac->ticks >= AC_LOAD_TICKS) {
		ac->phase = AC_FADE;
		ac->fade_start = now;
	}
}

// Something failed (no picture could be taken, the server refused us): back
// to the old behaviour at once.
void areachange_cancel(struct areachange *ac)
{
	ac->phase = AC_IDLE;
	ac->snapshot = 0;
}

// Once per frame: timeouts and the end of the fade. Returns the phase.
int areachange_update(struct areachange *ac, uint64_t now)
{
	if ((ac->phase == AC_WAIT || ac->phase == AC_LOAD) && now - ac->start >= AC_TIMEOUT_MS) {
		areachange_cancel(ac);
	}
	if (ac->phase == AC_FADE && now - ac->fade_start >= AC_FADE_MS) {
		ac->phase = AC_IDLE;
	}
	return ac->phase;
}

// Opacity (0..255) to draw the old picture with, over the current frame.
int areachange_alpha(const struct areachange *ac, uint64_t now)
{
	uint64_t t;

	switch (ac->phase) {
	case AC_WAIT:
	case AC_LOAD:
		return 255;
	case AC_FADE:
		t = now - ac->fade_start;
		if (t >= AC_FADE_MS) {
			return 0;
		}
		return (int)(255 - t * 255 / AC_FADE_MS);
	default:
		return 0;
	}
}

// While the old picture hides the game, clicks and keys would act on a map
// the player cannot see (and before SV_LOGINDONE there is no live server to
// send them to), so commands are dropped.
int areachange_blocks_input(const struct areachange *ac)
{
	return ac->phase == AC_WAIT || ac->phase == AC_LOAD;
}
