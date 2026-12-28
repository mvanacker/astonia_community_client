/*
 * WASD movement (Astonia 4), see wasd.h.
 */
#include "gui/wasd.h"

static int sign(int v)
{
	return (v > 0) - (v < 0);
}

// Map direction for the held keys; returns 0 if they cancel out or none is held.
int wasd_dir(int w, int a, int s, int d, int *dx, int *dy)
{
	int x = 0, y = 0;

	if (w) {
		x -= 1;
		y -= 1;
	}
	if (s) {
		x += 1;
		y += 1;
	}
	if (a) {
		x -= 1;
		y += 1;
	}
	if (d) {
		x += 1;
		y -= 1;
	}
	*dx = sign(x);
	*dy = sign(y);

	return *dx || *dy;
}

// Map step for each walking direction 1-8 (the client's dir field; the screen
// deltas are dirxadd/diryadd in game/sprite.c, map = ((x+y)/2, (y-x)/2)).
static const int stepdx[8] = {1, 1, 0, -1, -1, -1, 0, 1};
static const int stepdy[8] = {0, 1, 1, 1, 0, -1, -1, -1};

// Tile the character will stand on once its current action ends: while it
// walks (action 1) it still counts as standing on (ox, oy), the tile it is
// leaving, so a new walk must start from the tile it is stepping onto.
void wasd_step_end(int action, int duration, int dir, int ox, int oy, int *bx, int *by)
{
	*bx = ox;
	*by = oy;
	if (action == 1 && duration && dir >= 1 && dir <= 8) {
		*bx += stepdx[dir - 1];
		*by += stepdy[dir - 1];
	}
}

// One tick: what to send for the held keys while the character stands at (ox, oy).
int wasd_update(struct wasd_state *st, int w, int a, int s, int d, int ox, int oy, int *tx, int *ty)
{
	int dx, dy;

	if (!wasd_dir(w, a, s, d, &dx, &dy)) {
		if (st->moving) {
			st->moving = 0;
			return WASD_STOP;
		}
		return WASD_NONE;
	}

	st->ticks++;
	if (st->moving && dx == st->dx && dy == st->dy && ox == st->ox && oy == st->oy && st->ticks < WASD_REISSUE) {
		return WASD_NONE;
	}

	st->moving = 1;
	st->dx = dx;
	st->dy = dy;
	st->ox = ox;
	st->oy = oy;
	st->ticks = 0;
	*tx = ox + dx * WASD_AHEAD;
	*ty = oy + dy * WASD_AHEAD;

	return WASD_MOVE;
}

static int used(const char *row0, const char *row1, int nslots, char key)
{
	int i;

	for (i = 0; i < nslots; i++) {
		if (row0[i] == key || row1[i] == key) {
			return 1;
		}
	}
	return 0;
}

// Move action keys off W, A, S and D so the keys can walk. Attack, Fireball and
// Lightning Ball (slots 0-2) get F, C and V; the self-cast Lightning Ball X. A
// replacement already in use leaves the action unbound ('-'). Returns how many
// bindings changed.
int wasd_fix_bindings(char *row0, char *row1, int nslots)
{
	static const char new0[3] = {'f', 'c', 'v'};
	static const char new1[3] = {0, 0, 'x'};
	char *rows[2] = {row0, row1};
	int r, i, changed = 0;
	char repl;

	for (r = 0; r < 2; r++) {
		for (i = 0; i < nslots; i++) {
			char k = rows[r][i];
			if (k != 'w' && k != 'a' && k != 's' && k != 'd') {
				continue;
			}
			repl = 0;
			if (i < 3) {
				repl = r == 0 ? new0[i] : new1[i];
			}
			if (!repl || used(row0, row1, nslots, repl)) {
				repl = '-';
			}
			rows[r][i] = repl;
			changed++;
		}
	}
	return changed;
}

// One tick of hold-to-walk. held: the left button is down over open ground
// whose tile is (tx, ty); the character stands at (ox, oy). Returns 1 when a
// walk to (tx, ty) should be sent now.
int hold_update(struct hold_state *st, int held, int tx, int ty, int ox, int oy)
{
	if (!held) {
		st->ticks = st->sent = 0;
		return 0;
	}

	if (++st->ticks < HOLD_DELAY) {
		return 0;
	}

	st->since++;
	if (st->sent && tx == st->tx && ty == st->ty && ox == st->ox && oy == st->oy && st->since < WASD_REISSUE) {
		return 0;
	}
	if (tx == ox && ty == oy) { // cursor on the character: nowhere to go
		return 0;
	}

	st->sent = 1;
	st->tx = tx;
	st->ty = ty;
	st->ox = ox;
	st->oy = oy;
	st->since = 0;

	return 1;
}
