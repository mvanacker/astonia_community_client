/*
 * WASD movement (Astonia 4): in action-key mode, with the chat line closed,
 * holding W, A, S or D walks the character. W is up on screen, which on the
 * isometric map is (-1,-1); D is right, (+1,-1). Two keys give diagonals.
 * Pure logic here; context_wasd_tick() in context.c feeds it the keyboard.
 */
#ifndef GUI_WASD_H
#define GUI_WASD_H

#define WASD_AHEAD   2 // walk target this many tiles ahead of the character
#define WASD_REISSUE 12 // ticks after which an unchanged order is sent again

#define WASD_NONE 0
#define WASD_MOVE 1 // send a move to (*tx, *ty)
#define WASD_STOP 2 // keys released: stop walking

struct wasd_state {
	int moving, dx, dy, ox, oy, ticks;
};

int wasd_dir(int w, int a, int s, int d, int *dx, int *dy);
void wasd_step_end(int action, int duration, int dir, int ox, int oy, int *bx, int *by);
int wasd_update(struct wasd_state *st, int w, int a, int s, int d, int ox, int oy, int *tx, int *ty);
int wasd_fix_bindings(char *row0, char *row1, int nslots);

// Holding the left mouse button on open ground keeps walking toward the
// cursor (the click itself still walks on release, as before).
#define HOLD_DELAY 6 // ticks the button must be held before walking starts (1/4 s)

struct hold_state {
	int ticks, sent, tx, ty, ox, oy, since;
};

int hold_update(struct hold_state *st, int held, int tx, int ty, int ox, int oy);

#endif
