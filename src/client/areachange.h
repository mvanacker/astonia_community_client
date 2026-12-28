/*
 * Smooth area transitions (Astonia 4): when the server moves us to another
 * area (SV_SERVER), keep showing the last frame of the old area while the
 * client connects and logs in to the new area's server, let the new area run
 * a few ticks hidden under that picture (its map and textures load), then
 * cross-fade from the old picture to the new area.
 *
 * Pure state logic here, driven by the time in ms (SDL_GetTicks()); the
 * hooks are in protocol.c (SV_SERVER, SV_LOGINDONE), client.c (ticks, input)
 * and gui_core.c (the picture).
 */
#ifndef CLIENT_AREACHANGE_H
#define CLIENT_AREACHANGE_H

#include <stdint.h>

#define AC_IDLE 0 // no area change in progress
#define AC_WAIT 1 // waiting for the new area's SV_LOGINDONE, old picture shown
#define AC_LOAD 2 // new area runs hidden under the old picture
#define AC_FADE 3 // old picture fades out over the new area

#define AC_LOAD_TICKS 3 // new-area ticks to run hidden before the fade (1/8 s)
#define AC_FADE_MS    300 // cross-fade length
#define AC_TIMEOUT_MS 5000 // give up waiting for the new area: drop the old picture

struct areachange {
	int phase;
	uint64_t start; // when SV_SERVER arrived
	uint64_t fade_start;
	int ticks; // new-area ticks processed since SV_LOGINDONE
	int snapshot; // the renderer still has to capture the old picture
};

extern struct areachange area_change;

void areachange_begin(struct areachange *ac, uint64_t now);
void areachange_logindone(struct areachange *ac);
void areachange_tick(struct areachange *ac, uint64_t now);
void areachange_cancel(struct areachange *ac);
int areachange_update(struct areachange *ac, uint64_t now);
int areachange_alpha(const struct areachange *ac, uint64_t now);
int areachange_blocks_input(const struct areachange *ac);

#endif
