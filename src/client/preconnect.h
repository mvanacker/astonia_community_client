/*
 * Area pre-connect (Astonia 4, protocol 4): seamless area changes through
 * predictable exits. Near an exit to another area the server sends a hint
 * with a one-time pass (EXT_SV_AREA); we open a second, view-only
 * connection to the target area with it and keep its map in a buffer of
 * our own (textures loaded in the background). When the player steps
 * through and the server marks that change as the hinted one, the view is
 * shown instead of freezing and fading (client/areachange.c), with the
 * player standing on the arrival spot, while the real login runs; the
 * real map takes over at the new area's first tick.
 *
 * Pure parts: preconnect_view.c. Hooks: ext.c (EXT_SV_AREA), protocol.c
 * (SV_SERVER, SV_LOGINDONE), client.c (input, close), gui_core.c (each
 * frame).
 */
#ifndef CLIENT_PRECONNECT_H
#define CLIENT_PRECONNECT_H

#include <stddef.h>
#include <stdint.h>

// EXT_SV_AREA from the game connection
void preconnect_ext(const unsigned char *data, size_t len);

// SV_SERVER while in the game, port = where it sends us. Returns 1 if the
// view takes over (no freeze and fade), 0 to change areas the old way.
int preconnect_server(uint16_t port);

// SV_LOGINDONE of the game connection: the real map is in this tick
void preconnect_logindone(void);

// once per frame, before the display: the view connection, texture
// prefetch, and while taking over, the view copied into the game's map
void preconnect_frame(void);

// the view stands in for the game: commands are dropped (as during the
// old freeze) and the minimap is not fed (the view is not this area yet)
int preconnect_taking_over(void);

// the map to draw this frame: the game's map, or a copy of it with the
// next area drawn past this area's edge while a view near an exit is open
struct map *preconnect_display_map(void);
// is cmap that copy? (display_game_map() draws it as the game's map, not
// as a texture prefetch)
int preconnect_is_display_map(const struct map *cmap);

// cmd_move(): a walk to world tile (*x, *y). If that tile is in the next
// area drawn past the edge, the walk goes to the exit instead (*x, *y
// changed, returns 1) and on to the clicked spot once the new area took
// over (preconnect_logindone()). Any other walk forgets such a click.
int preconnect_move(int *x, int *y);

// another command than a walk (attack, use, ...): forget a click into the
// next area
void preconnect_click_cancel(void);

// the game connection is closed (logout, kicked, quit): drop the view
void preconnect_close(void);

#endif
