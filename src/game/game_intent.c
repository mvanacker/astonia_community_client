/*
 * Enemy intent telegraphs (Astonia 4): keeps the EXT_SV_INTENT messages in
 * a list (src/client/intent.c) and draws a placeholder telegraph for each:
 * a line from the attacker to its target and a diamond on the target tile
 * or area, coloured by danger, fading as the impact nears.
 */

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <SDL3/SDL.h>

#include "astonia.h"
#include "game/game.h"
#include "game/game_private.h"
#include "gui/gui.h"
#include "client/client.h"
#include "client/intent.h"

static struct intent_list intents;

void intent_receive(const unsigned char *data, size_t len)
{
	struct intent in;
	uint32_t ticks;

	if (intent_parse(data, len, &in, &ticks)) {
		intent_add(&intents, &in, ticks, tick);
	}
}

static unsigned short danger_color(int danger)
{
	switch (danger) {
	case INTENT_DANGER_LOW:
		return IRGB(31, 28, 8); // yellow
	case INTENT_DANGER_MEDIUM:
		return IRGB(31, 18, 4); // orange
	case INTENT_DANGER_HIGH:
		return IRGB(31, 6, 4); // red
	default:
		return IRGB(31, 4, 24); // deadly: magenta
	}
}

// screen position of world tile (x, y), 0 if it is outside the view
static int tile_screen(int x, int y, int *sx, int *sy)
{
	int mx = x - (int)originx + (int)DIST;
	int my = y - (int)originy + (int)DIST;

	if (mx < 0 || my < 0 || mx >= (int)MAPDX || my >= (int)MAPDY) {
		return 0;
	}
	mtos((unsigned int)mx, (unsigned int)my, sx, sy);
	return 1;
}

static void draw_diamond(int cx, int cy, int radius, unsigned short col, int alpha)
{
	int hw = (2 * radius + 1) * FDX / 2, hh = (2 * radius + 1) * FDY / 2;

	render_triangle_filled_alpha(cx - hw, cy, cx, cy - hh, cx + hw, cy, col, (unsigned char)(alpha / 4));
	render_triangle_filled_alpha(cx - hw, cy, cx, cy + hh, cx + hw, cy, col, (unsigned char)(alpha / 4));
	render_line_aa(cx - hw, cy, cx, cy - hh, col, (unsigned char)alpha);
	render_line_aa(cx, cy - hh, cx + hw, cy, col, (unsigned char)alpha);
	render_line_aa(cx + hw, cy, cx, cy + hh, col, (unsigned char)alpha);
	render_line_aa(cx, cy + hh, cx - hw, cy, col, (unsigned char)alpha);
}

void intent_display(void)
{
	int n, i, ax, ay, tx, ty, alpha, found_a, found_t;
	unsigned int mn;
	unsigned short col;
	struct intent *in;

	intent_expire(&intents, tick);
	if (!intent_count(&intents)) {
		return;
	}

	for (n = 0; n < INTENT_MAX; n++) {
		in = &intents.e[n];
		if (!in->used) {
			continue;
		}

		// find the attacker (and a moving target) on our map
		found_a = found_t = 0;
		ax = ay = tx = ty = 0;
		for (mn = 0; mn < MAXMN; mn++) {
			if (!map[mn].csprite || !map[mn].cn) {
				continue;
			}
			if (map[mn].cn == in->attacker && !found_a) {
				mtos(mn % MAPDX, mn / MAPDX, &ax, &ay);
				ax += map[mn].xadd;
				ay += map[mn].yadd;
				found_a = 1;
			}
			if (in->target && map[mn].cn == in->target && !found_t) {
				mtos(mn % MAPDX, mn / MAPDX, &tx, &ty);
				tx += map[mn].xadd;
				ty += map[mn].yadd;
				found_t = 1;
			}
			if (found_a && (found_t || !in->target)) {
				break;
			}
		}
		if (!found_a) { // died or left our view: the attack won't come
			intent_drop_attacker(&intents, in->attacker);
			continue;
		}
		if (!found_t && !tile_screen(in->x, in->y, &tx, &ty)) {
			continue;
		}

		col = danger_color(in->danger);
		alpha = intent_alpha(in, tick);

		// line from the attacker, unless the area is centred on it
		if (abs(tx - ax) + abs(ty - ay) > FDY) {
			render_thick_line_alpha(ax, ay, tx, ty, 2, col, (unsigned char)(alpha * 3 / 4));
		}
		draw_diamond(tx, ty, in->radius, col, alpha);

		// the diamond closes in as the impact nears
		i = 256 - intent_progress(in, tick);
		if (i > 16) {
			int hw = FDX / 2 * i / 256 + 2, hh = FDY / 2 * i / 256 + 1;
			render_line_aa(tx - hw, ty, tx, ty - hh, col, (unsigned char)alpha);
			render_line_aa(tx, ty - hh, tx + hw, ty, col, (unsigned char)alpha);
			render_line_aa(tx + hw, ty, tx, ty + hh, col, (unsigned char)alpha);
			render_line_aa(tx, ty + hh, tx - hw, ty, col, (unsigned char)alpha);
		}
	}
}
