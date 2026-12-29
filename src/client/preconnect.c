/*
 * Area pre-connect: the view connection and the hooks (see preconnect.h).
 */
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include <SDL3/SDL.h>

#include "astonia.h"
#include "astonia_net.h"
#include "client/client.h"
#include "client/client_private.h"
#include "client/protocol.h"
#include "client/ext.h"
#include "client/preconnect.h"
#include "client/preconnect_view.h"
#include "game/game.h"

#define PCS_NONE       0
#define PCS_CONNECTING 1 // socket opened, login not sent yet
#define PCS_OPEN       2 // login sent: the view streams (or is refused)
#define PCS_TAKEOVER   3 // shown in place of the game until the new area's first tick

#define PC_INBUF          (65536 * 4)
#define PC_CONNECT_MS     5000 // give up connecting
#define PC_KEEPALIVE_MS   1000 // the server closes a silent view
#define PC_PREFETCH_TICKS 12 // load the view's textures every half second
#define PC_TAKEOVER_MS    5000 // the new area never answered: stop copying the view
#define PC_CLICK_MS       20000 // a click into the next area is forgotten after this long

static struct map view_map[(DISTMAX * 2 + 1) * (DISTMAX * 2 + 1)];
static struct player view_names[MAXCHARS];
static union ceffect view_ceffect[MAXEF];
static unsigned char view_ueffect[MAXEF];
static unsigned char view_inbuf[PC_INBUF];
static unsigned char view_tick[65536];
static struct map stitch_map[(DISTMAX * 2 + 1) * (DISTMAX * 2 + 1)];

static struct {
	int phase;
	astonia_sock *sock;
	struct pc_msg hint;
	struct pc_view view;
	size_t inused;
	z_stream zs;
	int zsinit;
	uint64_t started, last_tick, last_keepalive, takeover_start;
	int departed;
	uint32_t depart_id;
	tick_t depart_tick;
	struct pc_msg depart; // the last depart (arrival spot and facing, from newer servers)
	int sx, sy; // taking over: the game's map centre minus the view's (the player arrives off the view's centre)
	int click; // a click into the next area: walk on to (click_x, click_y) there once it took over
	int click_x, click_y, click_dx, click_dy;
	uint16_t click_area;
	uint64_t click_time;
	int prefetched, copied; // view ticks at the last prefetch and copy
	struct map self; // our own character, as it stood when SV_SERVER came
	struct player self_name;
} pc;

static void view_close(void)
{
	if (pc.sock) {
		astonia_net_close(pc.sock);
		pc.sock = NULL;
	}
	if (pc.zsinit) {
		inflateEnd(&pc.zs);
		pc.zsinit = 0;
	}
	pc.phase = PCS_NONE;
	pc.inused = 0;
	memset(&pc.view, 0, sizeof(pc.view));
}

static void view_open(const struct pc_msg *m)
{
	view_close();
	if (!target_server) {
		return;
	}

	memset(view_map, 0, sizeof(view_map));
	memset(view_names, 0, sizeof(view_names));
	memset(view_ceffect, 0, sizeof(view_ceffect));
	memset(view_ueffect, 0, sizeof(view_ueffect));
	pc.view.dist = DISTMAX; // the server sends views at full distance
	pc.view.map = view_map;
	pc.view.names = view_names;
	pc.view.ceffect = view_ceffect;
	pc.view.ueffect = view_ueffect;
	pc.prefetched = pc.copied = 0;
	pc.hint = *m;

	// same host as the game connection, like SV_SERVER (see sv_server())
	pc.sock = astonia_net_connect(target_server, m->port, 0);
	if (!pc.sock) {
		return;
	}
	pc.phase = PCS_CONNECTING;
	pc.started = SDL_GetTicks();
}

void preconnect_ext(const unsigned char *data, size_t len)
{
	struct pc_msg m;

	if (!pc_parse_msg(data, len, &m)) {
		return;
	}
	switch (m.kind) {
	case PC_KIND_HINT:
		if (pc.phase == PCS_TAKEOVER || (pc.phase != PCS_NONE && pc.hint.id == m.id)) {
			return;
		}
		view_open(&m);
		break;
	case PC_KIND_CANCEL:
		if (pc.phase != PCS_TAKEOVER && m.id == pc.hint.id) {
			view_close();
			pc.hint.id = 0;
		}
		break;
	case PC_KIND_DEPART:
		pc.departed = 1;
		pc.depart_id = m.id;
		pc.depart_tick = tick;
		pc.depart = m;
		break;
	}
}

// the view into the game's map, names and effects, with us on the arrival spot
static void copy_view(void)
{
	map_index_t c = mapmn(MAPDX / 2, MAPDY / 2);
	unsigned int cn = pc.self.cn, x, y;
	struct map *t;
	int v;

	if (!pc.sx && !pc.sy) {
		memcpy(map, view_map, sizeof(struct map) * MAPDX * MAPDY);
	} else { // we arrive off the view's centre: move it so we stand in the middle
		for (y = 0; y < MAPDY; y++) {
			for (x = 0; x < MAPDX; x++) {
				v = pc_shift_tile((int)DIST, (int)x, (int)y, pc.sx, pc.sy);
				if (v < 0) {
					memset(map + mapmn(x, y), 0, sizeof(struct map));
				} else {
					map[mapmn(x, y)] = view_map[v];
				}
			}
		}
	}
	memcpy(player, view_names, sizeof(view_names));
	memcpy(ceffect, view_ceffect, sizeof(view_ceffect));
	memcpy(ueffect, view_ueffect, sizeof(view_ueffect));
	originx = (uint16_t)(pc.view.originx + pc.sx);
	originy = (uint16_t)(pc.view.originy + pc.sy);

	t = map + c;
	t->csprite = pc.self.csprite;
	t->cn = cn;
	t->cflags = pc.self.cflags;
	t->dir =
	    pc.depart.has_arrival && pc.depart.dir >= 1 && pc.depart.dir <= 8 ? (unsigned char)pc.depart.dir : pc.self.dir;
	t->health = pc.self.health;
	t->mana = pc.self.mana;
	t->shield = pc.self.shield;
	t->action = t->duration = t->step = 0; // standing, as the real login will show us
	if (cn >= 1 && cn < MAXCHARS) {
		player[cn] = pc.self_name;
	}
	pc.copied = pc.view.ticks;
}

int preconnect_server(uint16_t port)
{
	struct pc_decide d;
	map_index_t c;
	int r;

	memset(&d, 0, sizeof(d));
	d.open = pc.phase == PCS_OPEN;
	d.accepted = pc.view.accepted;
	d.ticks = pc.view.ticks;
	d.last_tick = pc.last_tick;
	d.view_dist = pc.view.dist;
	d.main_dist = DIST;
	d.hint_id = pc.hint.id;
	d.hint_port = pc.hint.port;
	d.departed = pc.departed && pc.depart_tick == tick;
	d.depart_id = pc.depart_id;
	d.server_port = port;
	pc.departed = 0;

	r = pc_decide(&d, SDL_GetTicks());
	if (r != PC_TAKE) {
		if (pc.phase != PCS_NONE) {
			note("pre-connect: changing areas the old way (%d)", r);
		}
		view_close();
		pc.click = 0;
		return 0;
	}

	// where we arrive: the depart says (newer servers), else the view's centre
	pc.sx = pc.sy = 0;
	if (pc.depart.has_arrival) {
		pc.sx = (int)pc.depart.x - (int)pc.view.originx;
		pc.sy = (int)pc.depart.y - (int)pc.view.originy;
		if (abs(pc.sx) > (int)DIST / 2 || abs(pc.sy) > (int)DIST / 2) {
			pc.sx = pc.sy = 0; // can't happen (the server allows 16 tiles); the real map will put it right
		}
	}
	if (pc.click) { // a click into the next area through another passage: forget it
		int dx, dy;
		pc_hint_offset(&pc.hint, &dx, &dy);
		if (pc.click_area != pc.hint.area || pc.click_dx != dx || pc.click_dy != dy) {
			pc.click = 0;
		}
	}

	c = mapmn(MAPDX / 2, MAPDY / 2);
	pc.self = map[c];
	if (pc.self.cn >= 1 && pc.self.cn < MAXCHARS) {
		pc.self_name = player[pc.self.cn];
	}
	pc.phase = PCS_TAKEOVER;
	pc.takeover_start = SDL_GetTicks();
	copy_view();
	return 1;
}

void preconnect_logindone(void)
{
	if (pc.phase == PCS_TAKEOVER) {
		note("pre-connect: the new area took over after %d ms", (int)(SDL_GetTicks() - pc.takeover_start));
		view_close();
		pc.hint.id = 0;
		if (pc.click && SDL_GetTicks() - pc.click_time < PC_CLICK_MS) {
			cmd_move(pc.click_x, pc.click_y); // walk on to where the player clicked
		}
	}
	pc.click = 0;
}

// the stitch of the look-ahead for this frame, or 0 if none is drawn
static int stitch_now(struct pc_stitch *s)
{
	if (pc.phase != PCS_OPEN || !pc.view.accepted || !pc.view.ticks || !pc.hint.has_exit || pc.view.dist != DIST) {
		return 0;
	}
	s->dist = (int)DIST;
	s->main_ox = originx;
	s->main_oy = originy;
	s->view_ox = pc.view.originx;
	s->view_oy = pc.view.originy;
	pc_hint_offset(&pc.hint, &s->dx, &s->dy);
	return 1;
}

int preconnect_move(int *x, int *y)
{
	struct pc_stitch s;
	int wx, wy, nx, ny, v;

	if (pc.phase == PCS_TAKEOVER) {
		return 0; // dropped anyway (client_send()); keep a click made before
	}
	if (!stitch_now(&s) || !pc_click_through(&s, *x, *y, pc.hint.ex, pc.hint.ey, &wx, &wy, &nx, &ny)) {
		pc.click = 0; // a walk in this area replaces a click into the next
		return 0;
	}
	v = pc_stitch_tile(&s, *x - (s.main_ox - s.dist), *y - (s.main_oy - s.dist));
	if (v < 0 || !view_map[v].rlight) {
		pc.click = 0; // dark there: nothing drawn to click on
		return 0;
	}
	pc.click = 1;
	pc.click_x = nx;
	pc.click_y = ny;
	pc.click_dx = s.dx;
	pc.click_dy = s.dy;
	pc.click_area = pc.hint.area;
	pc.click_time = SDL_GetTicks();
	*x = wx;
	*y = wy;
	return 1;
}

void preconnect_click_cancel(void)
{
	if (pc.phase != PCS_TAKEOVER) {
		pc.click = 0;
	}
}

int preconnect_taking_over(void)
{
	return pc.phase == PCS_TAKEOVER;
}

void preconnect_close(void)
{
	view_close();
	pc.hint.id = 0;
	pc.departed = 0;
	pc.click = 0;
}

// read what arrived on the view connection and parse whole ticks; 0 if it closed
static int view_read(uint64_t now)
{
	size_t size, head, blen;
	int compressed, n;
	unsigned char *body;

	while (astonia_net_poll(pc.sock, 1, 0) > 0) {
		if (pc.inused == PC_INBUF) {
			return 0;
		}
		n = (int)astonia_net_recv(pc.sock, view_inbuf + pc.inused, PC_INBUF - pc.inused);
		if (n == 0) {
			return 0;
		}
		if (n < 0) {
			break;
		}
		pc.inused += (size_t)n;
	}

	while ((size = pc_frame(view_inbuf, pc.inused, &head, &compressed))) {
		body = view_inbuf + head;
		blen = size - head;
		if (compressed) {
			pc.zs.next_in = body;
			pc.zs.avail_in = (unsigned int)blen;
			pc.zs.next_out = view_tick;
			pc.zs.avail_out = sizeof(view_tick);
			if (inflate(&pc.zs, Z_SYNC_FLUSH) != Z_OK || pc.zs.avail_in) {
				return 0;
			}
			body = view_tick;
			blen = sizeof(view_tick) - pc.zs.avail_out;
		}
		pc_view_autotick(&pc.view);
		if (pc_view_process(&pc.view, body, blen) < 0) {
			note("pre-connect: unexpected data on the view, closing it");
			return 0;
		}
		memmove(view_inbuf, view_inbuf + size, pc.inused - size);
		pc.inused -= size;
		pc.last_tick = now;
		if (pc.phase == PCS_TAKEOVER) {
			tick++; // keep the animations going while no game ticks come
		}
	}
	return !pc.view.exited;
}

void preconnect_frame(void)
{
	uint64_t now = SDL_GetTicks();
	unsigned char buf[PC_LOGIN_LEN];
	int n;

	if (pc.phase == PCS_NONE) {
		return;
	}

	if (pc.phase == PCS_TAKEOVER && (now - pc.takeover_start > PC_TAKEOVER_MS || kicked_out || sockstate < 0)) {
		view_close();
		return;
	}

	if (pc.phase == PCS_CONNECTING) {
		n = astonia_net_poll(pc.sock, 2, 0);
		if (n < 0 || now - pc.started > PC_CONNECT_MS) {
			view_close();
			return;
		}
		if (!(n & 2)) {
			return;
		}
		if (inflateInit(&pc.zs)) {
			view_close();
			return;
		}
		pc.zsinit = 1;
		pc_login(buf, username, pc.hint.pass, EXT_PROTOCOL);
		if (astonia_net_send(pc.sock, buf, PC_LOGIN_LEN) != PC_LOGIN_LEN) {
			view_close();
			return;
		}
		pc.phase = PCS_OPEN;
		pc.last_keepalive = now;
	}

	if (!view_read(now)) {
		view_close(); // refused, closed, or broken: area changes go the old way
		return;
	}

	if (now - pc.last_keepalive >= PC_KEEPALIVE_MS) {
		buf[0] = CL_TICKER;
		store_u32(buf + 1, tick);
		(void)astonia_net_send(pc.sock, buf, 5);
		pc.last_keepalive = now;
	}

	if (pc.phase == PCS_OPEN && pc.view.accepted && pc.view.ticks &&
	    (!pc.prefetched || pc.view.ticks - pc.prefetched >= PC_PREFETCH_TICKS)) {
		prefetch_game_map(view_map, tick); // the textures are ready when we step through
		pc.prefetched = pc.view.ticks;
	}

	if (pc.phase == PCS_TAKEOVER && pc.view.ticks != pc.copied) {
		copy_view();
	}
}

// Looking ahead (preconnect_view.h, pc_stitch_tile()): the next area past
// this area's edge, lined up with the exit. Those tiles are only drawn:
// no character numbers, effects or take/use flags from the other area, so
// names, clicks and spells never mix the two areas up.
struct map *preconnect_display_map(void)
{
	struct pc_stitch s;
	uint16_t ox, oy;
	unsigned int x, y;
	int v, copied = 0;
	map_index_t mn;
	struct map *t;

	if (!stitch_now(&s)) {
		return map;
	}

	// the view's sprites and lights for now, with its own origin (some
	// animations are phased by world position)
	ox = originx;
	oy = originy;
	originx = pc.view.originx;
	originy = pc.view.originy;
	set_map_values(view_map, tick);
	originx = ox;
	originy = oy;

	for (y = 0; y < MAPDY; y++) {
		for (x = 0; x < MAPDX; x++) {
			if ((v = pc_stitch_tile(&s, (int)x, (int)y)) < 0 || !view_map[v].rlight) {
				continue;
			}
			mn = mapmn(x, y);
			if (!copied) {
				memcpy(stitch_map, map, sizeof(struct map) * MAPDX * MAPDY);
				copied = 1;
			}
			t = stitch_map + mn;
			*t = view_map[v];
			t->cn = 0;
			t->flags &= ~(unsigned int)(CMF_TAKE | CMF_USE);
			memset(t->ef, 0, sizeof(t->ef));
		}
	}
	return copied ? stitch_map : map;
}

int preconnect_is_display_map(const struct map *cmap)
{
	return cmap == stitch_map;
}
