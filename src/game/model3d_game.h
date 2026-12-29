/*
 * Astonia 4: hooks that draw 3D character models in place of sprites.
 */

#ifndef MODEL3D_GAME_H
#define MODEL3D_GAME_H

struct dl;
struct map;

#define DLC_MODEL 11 // display list call: draw a 3D model (see model3d_game.c)

// Fraction 0..1 of the way into the current client tick (set by the smooth
// camera code each frame, 0 when it is off); used to animate between ticks.
extern double model3d_frac;

// Called where a character sprite was queued: turns the display list entry
// into a model draw if this character has a model and models are on.
void model3d_mark_dl(struct dl *dl, unsigned int mn, struct map *cmap);
// Called from dl_play for DLC_MODEL entries.
void model3d_draw_dl(struct dl *dl);
// "#model ..." client command. Returns 1 if handled.
int model3d_command(const char *args);

#endif
