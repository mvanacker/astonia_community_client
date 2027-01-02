/*
 * Area pre-connect, pure parts (see preconnect_view.h). The map commands
 * are decoded exactly like sv_map01/10/11 and sv_scroll_* in protocol.c,
 * but into the view's own buffer and with its own view distance.
 */
#include <string.h>

#include "astonia.h"
#include "client/client.h"
#include "client/client_private.h"
#include "client/protocol.h"
#include "client/ext.h"
#include "client/preconnect_view.h"

int pc_parse_msg(const unsigned char *data, size_t len, struct pc_msg *m)
{
	memset(m, 0, sizeof(*m));
	if (len < 1) {
		return 0;
	}
	m->kind = data[0];
	switch (m->kind) {
	case PC_KIND_HINT:
		if (len < 19 + PC_PASS_LEN) {
			return 0;
		}
		m->id = load_u32(data + 1);
		m->area = load_u16(data + 5);
		m->mirror = load_u16(data + 7);
		m->server = load_u32(data + 9);
		m->port = load_u16(data + 13);
		m->x = load_u16(data + 15);
		m->y = load_u16(data + 17);
		memcpy(m->pass, data + 19, PC_PASS_LEN);
		if (len >= 19 + PC_PASS_LEN + 4) {
			m->ex = load_u16(data + 19 + PC_PASS_LEN);
			m->ey = load_u16(data + 21 + PC_PASS_LEN);
			m->has_exit = 1;
		}
		if (len >= 19 + PC_PASS_LEN + 9) {
			m->dx = (int16_t)load_u16(data + 23 + PC_PASS_LEN);
			m->dy = (int16_t)load_u16(data + 25 + PC_PASS_LEN);
			m->flags = data[27 + PC_PASS_LEN];
			m->has_seam = 1;
		}
		return m->port != 0;
	case PC_KIND_CANCEL:
		if (len < 5) {
			return 0;
		}
		m->id = load_u32(data + 1);
		return 1;
	case PC_KIND_DEPART:
		if (len < 5) {
			return 0;
		}
		m->id = load_u32(data + 1);
		if (len >= 10) {
			m->x = load_u16(data + 5);
			m->y = load_u16(data + 7);
			m->dir = data[9];
			m->has_arrival = 1;
		}
		return 1;
	case PC_KIND_VIEWER:
		if (len < 5) {
			return 0;
		}
		m->x = load_u16(data + 1);
		m->y = load_u16(data + 3);
		return 1;
	default:
		return 0;
	}
}

void pc_hint_offset(const struct pc_msg *m, int *dx, int *dy)
{
	if (m->has_seam) {
		*dx = m->dx;
		*dy = m->dy;
	} else {
		*dx = (int)m->x - (int)m->ex;
		*dy = (int)m->y - (int)m->ey;
	}
}

void pc_login(unsigned char *buf, const char *name, const char *pass, int version)
{
	memset(buf, 0, PC_LOGIN_LEN);
	strncpy((char *)buf, name, 39);
	memcpy(buf + 40, pass, PC_PASS_LEN);
	store_u32(buf + 56, PC_MAGIC | (uint32_t)version);
}

size_t pc_frame(const unsigned char *buf, size_t used, size_t *head, int *compressed)
{
	size_t size;

	*compressed = 0;
	if (used >= 2 && buf[0] == 0xFF && buf[1] == 0xFF) { // big tick: 255, 255, length, body
		if (used < 4) {
			return 0;
		}
		size = 4 + (size_t)net_read16(buf + 2);
		*head = 4;
	} else if (used >= 1 && buf[0] == 0xFF && used < 2) {
		return 0; // might be a big tick, need the second byte
	} else if (used >= 1 && (buf[0] & 0x40)) { // small tick, under 64 bytes
		size = 1 + (size_t)(buf[0] & 0x3F);
		*head = 1;
		*compressed = (buf[0] & 0x80) != 0;
	} else if (used >= 2) { // normal tick
		size = 2 + (size_t)(net_read16(buf) & 0x3FFF);
		*head = 2;
		*compressed = (buf[0] & 0x80) != 0;
	} else {
		return 0;
	}
	return used >= size ? size : 0;
}

static unsigned int view_tiles(const struct pc_view *v)
{
	return (v->dist * 2 + 1) * (v->dist * 2 + 1);
}

// bytes still needed for the command being decoded: fail if cut off
#define NEED(k)                                                                                                        \
	if (p + (k) > size) {                                                                                              \
		return 0;                                                                                                      \
	}

// the tile address part shared by the three map commands; returns the
// header length or 0 for a tile outside the map or a cut-off command
static size_t map_addr(const struct pc_view *v, const unsigned char *buf, size_t size, int *last, int *c)
{
	size_t p;

	switch (buf[0] & (16 + 32)) {
	case SV_MAPTHIS:
		p = 1;
		*c = *last;
		break;
	case SV_MAPNEXT:
		p = 1;
		*c = *last + 1;
		break;
	case SV_MAPOFF:
		p = 2;
		*c = size >= 2 ? *last + buf[1] : -1;
		break;
	default:
		p = 3;
		*c = size >= 3 ? load_u16(buf + 1) : -1;
		break;
	}
	if (p > size || *c < 0 || (unsigned int)*c >= view_tiles(v)) {
		return 0;
	}
	*last = *c;
	return p;
}

static size_t map01(struct pc_view *v, const unsigned char *buf, size_t size, int *last)
{
	int c, n;
	size_t p;

	if (!(p = map_addr(v, buf, size, last, &c))) {
		return 0;
	}
	for (n = 0; n < 4; n++) {
		if (buf[0] & (1 << n)) {
			NEED(4);
			v->map[c].ef[n] = load_u32(buf + p);
			p += 4;
		}
	}
	return p;
}

static size_t map10(struct pc_view *v, const unsigned char *buf, size_t size, int *last)
{
	int c;
	size_t p;
	struct map *t;

	if (!(p = map_addr(v, buf, size, last, &c))) {
		return 0;
	}
	t = v->map + c;
	if (buf[0] & 1) {
		NEED(6);
		t->csprite = load_u32(buf + p);
		t->cn = load_u16(buf + p + 4);
		if (t->cn >= MAXCHARS) {
			t->cn = 0; // player[] is read with it everywhere
		}
		p += 6;
	}
	if (buf[0] & 2) {
		NEED(3);
		t->action = buf[p];
		t->duration = buf[p + 1];
		t->step = buf[p + 2];
		p += 3;
	}
	if (buf[0] & 4) {
		NEED(4);
		t->dir = buf[p];
		t->health = buf[p + 1];
		t->mana = buf[p + 2];
		t->shield = buf[p + 3];
		p += 4;
	}
	if (buf[0] & 8) {
		t->csprite = 0;
		t->cn = 0;
		t->action = 0;
		t->duration = 0;
		t->step = 0;
		t->dir = 0;
		t->health = 0;
	}
	return p;
}

static size_t map11(struct pc_view *v, const unsigned char *buf, size_t size, int *last)
{
	int c;
	size_t p;
	uint32_t tmp32;
	struct map *t;

	if (!(p = map_addr(v, buf, size, last, &c))) {
		return 0;
	}
	t = v->map + c;
	if (buf[0] & 1) {
		NEED(4);
		tmp32 = load_u32(buf + p);
		p += 4;
		t->gsprite = (unsigned short)(tmp32 & 0xFFFF);
		t->gsprite2 = (unsigned short)(tmp32 >> 16);
	}
	if (buf[0] & 2) {
		NEED(4);
		tmp32 = load_u32(buf + p);
		p += 4;
		t->fsprite = (unsigned short)(tmp32 & 0xFFFF);
		t->fsprite2 = (unsigned short)(tmp32 >> 16);
	}
	if (buf[0] & 4) {
		NEED(4);
		t->isprite = load_u32(buf + p);
		p += 4;
		if (t->isprite & 0x80000000) {
			NEED(6);
			t->isprite &= ~0x80000000u;
			t->ic1 = load_u16(buf + p);
			t->ic2 = load_u16(buf + p + 2);
			t->ic3 = load_u16(buf + p + 4);
			p += 6;
		} else {
			t->ic1 = t->ic2 = t->ic3 = 0;
		}
	}
	if (buf[0] & 8) {
		NEED(1);
		if (buf[p]) {
			NEED(2);
			t->flags = load_u16(buf + p);
			p += 2;
		} else {
			t->flags = buf[p];
			p++;
		}
	}
	return p;
}

static void scroll(struct pc_view *v, int cmd)
{
	size_t w = v->dist * 2 + 1, all = view_tiles(v), sz = sizeof(struct map);
	struct map *m = v->map;

	switch (cmd) {
	case SV_SCROLL_RIGHT:
		memmove(m, m + 1, sz * (all - 1));
		break;
	case SV_SCROLL_LEFT:
		memmove(m + 1, m, sz * (all - 1));
		break;
	case SV_SCROLL_DOWN:
		memmove(m, m + w, sz * (all - w));
		break;
	case SV_SCROLL_UP:
		memmove(m + w, m, sz * (all - w));
		break;
	case SV_SCROLL_LEFTUP:
		memmove(m + w + 1, m, sz * (all - w - 1));
		break;
	case SV_SCROLL_LEFTDOWN:
		memmove(m, m + w - 1, sz * (all - w + 1));
		break;
	case SV_SCROLL_RIGHTUP:
		memmove(m + w - 1, m, sz * (all - w + 1));
		break;
	case SV_SCROLL_RIGHTDOWN:
		memmove(m, m + w + 1, sz * (all - w - 1));
		break;
	}
}

static size_t cef_len(int type)
{
	switch (type) {
	case 1:
		return sizeof(struct cef_shield);
	case 2:
		return sizeof(struct cef_ball);
	case 3:
		return sizeof(struct cef_strike);
	case 4:
		return sizeof(struct cef_fireball);
	case 5:
		return sizeof(struct cef_flash);
	case 7:
		return sizeof(struct cef_explode);
	case 8:
		return sizeof(struct cef_warcry);
	case 9:
		return sizeof(struct cef_bless);
	case 10:
		return sizeof(struct cef_heal);
	case 11:
		return sizeof(struct cef_freeze);
	case 12:
		return sizeof(struct cef_burn);
	case 13:
		return sizeof(struct cef_mist);
	case 14:
		return sizeof(struct cef_potion);
	case 15:
		return sizeof(struct cef_earthrain);
	case 16:
		return sizeof(struct cef_earthmud);
	case 17:
		return sizeof(struct cef_edemonball);
	case 18:
		return sizeof(struct cef_curse);
	case 19:
		return sizeof(struct cef_cap);
	case 20:
		return sizeof(struct cef_lag);
	case 21:
		return sizeof(struct cef_pulse);
	case 22:
		return sizeof(struct cef_pulseback);
	case 23:
		return sizeof(struct cef_firering);
	case 24:
		return sizeof(struct cef_bubble);
	default:
		return 0;
	}
}

// length of the command at buf, applying it to v; 0 if unknown or cut off
static size_t command(struct pc_view *v, const unsigned char *buf, size_t size, int *last)
{
	size_t len, n;
	struct pc_msg m;
	struct cef_generic g;
	unsigned int cn;

	if ((buf[0] & (64 + 128)) == SV_MAP01) {
		return map01(v, buf, size, last);
	}
	if ((buf[0] & (64 + 128)) == SV_MAP10) {
		return map10(v, buf, size, last);
	}
	if ((buf[0] & (64 + 128)) == SV_MAP11) {
		return map11(v, buf, size, last);
	}

	switch (buf[0]) {
	case SV_SCROLL_UP:
	case SV_SCROLL_DOWN:
	case SV_SCROLL_LEFT:
	case SV_SCROLL_RIGHT:
	case SV_SCROLL_LEFTUP:
	case SV_SCROLL_LEFTDOWN:
	case SV_SCROLL_RIGHTUP:
	case SV_SCROLL_RIGHTDOWN:
		scroll(v, buf[0]);
		return 1;
	case SV_SETORIGIN:
		if (size < 5) {
			return 0;
		}
		v->originx = load_u16(buf + 1);
		v->originy = load_u16(buf + 3);
		return 5;
	case SV_SETTICK:
	case SV_REALTIME:
	case SV_MIRROR:
		return size >= 5 ? 5 : 0;
	case SV_PROTOCOL:
		return 2;
	case SV_TEXT:
		return size >= 3 ? 3 + (size_t)load_u16(buf + 1) : 0;
	case SV_EXIT:
		v->exited = 1;
		return size >= 2 ? 2 + (size_t)buf[1] : 0;
	case SV_NAME:
		if (size < 13) {
			return 0;
		}
		len = buf[12];
		cn = load_u16(buf + 1);
		if (cn >= 1 && cn < MAXCHARS && size >= 13 + len) {
			struct player *p = v->names + cn;
			n = len < sizeof(p->name) ? len : sizeof(p->name) - 1;
			memcpy(p->name, buf + 13, n);
			p->name[n] = 0;
			p->level = buf[3];
			p->c1 = load_u16(buf + 4);
			p->c2 = load_u16(buf + 6);
			p->c3 = load_u16(buf + 8);
			p->clan = buf[10];
			p->pk_status = buf[11];
		}
		return 13 + len;
	case SV_CEFFECT:
		if (size < 2 + sizeof(g)) {
			return 0;
		}
		memcpy(&g, buf + 2, sizeof(g));
		if (buf[1] >= MAXEF || !(len = cef_len(g.type)) || size < 2 + len) {
			return 0;
		}
		memcpy(v->ceffect + buf[1], buf + 2, len);
		return 2 + len;
	case SV_UEFFECT:
		if (size < 9) {
			return 0;
		}
		for (n = 0; n < MAXEF; n++) {
			v->ueffect[n] = (buf[1 + n / 8] & (1 << (n & 7))) ? 1 : 0;
		}
		return 9;
	case SV_EXT:
		if (size < 4) {
			return 0;
		}
		len = load_u16(buf + 2);
		if (size < 4 + len) {
			return 0;
		}
		if (buf[1] == EXT_SV_AREA && pc_parse_msg(buf + 4, len, &m) && m.kind == PC_KIND_VIEWER) {
			v->accepted = 1;
			v->ax = m.x;
			v->ay = m.y;
		}
		return 4 + len; // other sub-codes: skipped, as in ext_process()
	default:
		return 0;
	}
}

int pc_view_process(struct pc_view *v, const unsigned char *buf, size_t size)
{
	int last = -1;
	size_t len;

	while (size > 0) {
		len = command(v, buf, size, &last);
		if (!len || len > size) {
			return -1;
		}
		buf += len;
		size -= len;
	}
	if (v->accepted) {
		v->ticks++;
	}
	return 0;
}

void pc_view_autotick(struct pc_view *v)
{
	unsigned int n, all = view_tiles(v);

	for (n = 0; n < all; n++) {
		if (!v->map[n].csprite) {
			continue;
		}
		v->map[n].step++;
		if (v->map[n].step < v->map[n].duration) {
			continue;
		}
		v->map[n].step = 0;
	}
}

int pc_decide(const struct pc_decide *d, uint64_t now)
{
	if (!d->open || !d->accepted) {
		return PC_NO_VIEW;
	}
	if (d->ticks < 1) {
		return PC_NO_MAP;
	}
	if (now - d->last_tick > PC_STALE_MS) {
		return PC_STALE;
	}
	if (!d->departed || d->depart_id != d->hint_id) {
		return PC_NOT_HINTED;
	}
	if (d->server_port != d->hint_port) {
		return PC_OTHER_SERVER;
	}
	if (d->view_dist != d->main_dist) {
		return PC_OTHER_LAYOUT;
	}
	return PC_TAKE;
}

int pc_stitch_tile(const struct pc_stitch *s, int x, int y)
{
	int w = s->dist * 2 + 1, wx, wy, vx, vy;

	wx = s->main_ox - s->dist + x;
	wy = s->main_oy - s->dist + y;
	if (wx >= 1 && wx <= PC_AREA_SIZE - 2 && wy >= 1 && wy <= PC_AREA_SIZE - 2) {
		return -1; // inside this area: its own tiles, even dark ones
	}
	vx = wx + s->dx - (s->view_ox - s->dist);
	vy = wy + s->dy - (s->view_oy - s->dist);
	if (vx < 0 || vx >= w || vy < 0 || vy >= w) {
		return -1;
	}
	return vx + vy * w;
}

int pc_shift_tile(int dist, int x, int y, int sx, int sy)
{
	int w = dist * 2 + 1, vx = x + sx, vy = y + sy;

	if (vx < 0 || vx >= w || vy < 0 || vy >= w) {
		return -1;
	}
	return vx + vy * w;
}

int pc_click_through(const struct pc_stitch *s, int x, int y, int ex, int ey, int *wx, int *wy, int *nx, int *ny)
{
	int mx = x - (s->main_ox - s->dist), my = y - (s->main_oy - s->dist);

	if (pc_stitch_tile(s, mx, my) < 0) {
		return 0; // this area's own tile, or past the edge where the view has nothing
	}
	*wx = ex;
	*wy = ey;
	*nx = x + s->dx;
	*ny = y + s->dy;
	return 1;
}
