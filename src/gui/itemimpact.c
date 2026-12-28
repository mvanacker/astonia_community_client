/*
 * Item impact (Astonia 4): parsing, caching and formatting, see itemimpact.h.
 */

#include <stdio.h>
#include <string.h>

#include "gui/itemimpact.h"

static int get_u16(const unsigned char *p)
{
	return p[0] | (p[1] << 8);
}

static int get_i32(const unsigned char *p)
{
	unsigned int u =
	    (unsigned int)p[0] | ((unsigned int)p[1] << 8) | ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
	return (int)u;
}

int itemimpact_parse(const unsigned char *p, size_t len, struct itemimpact *out)
{
	int n;

	if (len < 6) {
		return 0;
	}
	memset(out, 0, sizeof(*out));
	out->slot = p[0];
	out->tag = p[1];
	out->status = p[2];
	out->level = get_u16(p + 3);
	out->count = p[5];
	if (out->count > ITEMIMPACT_MAXROWS || len != 6 + 18 * (size_t)out->count) {
		return 0;
	}
	for (n = 0; n < out->count; n++) {
		const unsigned char *r = p + 6 + 18 * n;
		out->row[n].situation = r[0];
		out->row[n].enemies = r[1];
		out->row[n].dealt_now = get_i32(r + 2);
		out->row[n].dealt_new = get_i32(r + 6);
		out->row[n].taken_now = get_i32(r + 10);
		out->row[n].taken_new = get_i32(r + 14);
	}
	return 1;
}

size_t itemimpact_request(int slot, int tag, unsigned char *buf)
{
	buf[0] = (unsigned char)slot;
	buf[1] = (unsigned char)tag;
	return 2;
}

// 1000 = 1 HP per second, shown with one decimal
static void hps(int v, char *buf, size_t size)
{
	int tenths;

	if (v < 0) {
		v = 0;
	}
	tenths = (v + 50) / 100;
	snprintf(buf, size, "%d.%d", tenths / 10, tenths % 10);
}

void itemimpact_format_row(const struct itemimpact_row *r, char *buf, size_t size)
{
	char label[32], dn[16], dw[16], tn[16], tw[16], pct[16];

	switch (r->situation) {
	case ITEMIMPACT_ONE:
		snprintf(label, sizeof(label), "1 target");
		break;
	case ITEMIMPACT_PACK:
		snprintf(label, sizeof(label), "Pack of %d", r->enemies);
		break;
	case ITEMIMPACT_PVP:
		snprintf(label, sizeof(label), "PvP");
		break;
	default:
		snprintf(label, sizeof(label), "Case %d", r->situation);
		break;
	}

	hps(r->dealt_now, dn, sizeof(dn));
	hps(r->dealt_new, dw, sizeof(dw));
	hps(r->taken_now, tn, sizeof(tn));
	hps(r->taken_new, tw, sizeof(tw));

	pct[0] = 0;
	if (r->dealt_now > 0) {
		long long d = (long long)(r->dealt_new - r->dealt_now) * 100;
		long long p = (d >= 0 ? d + r->dealt_now / 2 : d - r->dealt_now / 2) / r->dealt_now;
		snprintf(pct, sizeof(pct), " (%+lld%%)", p);
	}

	snprintf(buf, size, "%s: DPS %s -> %s%s, taken %s -> %s", label, dn, dw, pct, tn, tw);
}

int itemimpact_lines(const struct itemimpact *ii, int removing, char lines[][ITEMIMPACT_LINELEN], int max)
{
	int n, cnt = 0;

	if ((ii->status != ITEMIMPACT_OK && ii->status != ITEMIMPACT_NOREQ) || ii->count < 1) {
		return 0;
	}
	if (cnt < max) {
		snprintf(lines[cnt++], ITEMIMPACT_LINELEN, "%s", removing ? "If taken off:" : "If equipped:");
	}
	for (n = 0; n < ii->count && cnt < max; n++) {
		itemimpact_format_row(&ii->row[n], lines[cnt++], ITEMIMPACT_LINELEN);
	}
	if (ii->status == ITEMIMPACT_NOREQ && cnt < max) {
		snprintf(lines[cnt++], ITEMIMPACT_LINELEN, "(you don't meet its requirements yet)");
	}
	return cnt;
}

void itemimpact_invalidate(struct itemimpact_cache *c)
{
	int n;

	c->tag = (c->tag + 1) & 255;
	for (n = 0; n < ITEMIMPACT_SLOTS; n++) {
		c->e[n].have = 0;
		c->e[n].asked = 0;
	}
}

int itemimpact_want(struct itemimpact_cache *c, int slot, unsigned int now, int *tag)
{
	struct itemimpact_entry *e;

	if (slot < 0 || slot >= ITEMIMPACT_SLOTS) {
		return 0;
	}
	e = &c->e[slot];
	if (e->have && now - e->answered < ITEMIMPACT_LIFETIME) {
		return 0;
	}
	if (e->asked && e->asked_tag == c->tag && now - e->asked_at < ITEMIMPACT_RETRY) {
		return 0;
	}
	e->asked = 1;
	e->asked_at = now;
	e->asked_tag = c->tag;
	*tag = c->tag;
	return 1;
}

int itemimpact_store(struct itemimpact_cache *c, const struct itemimpact *ii, unsigned int now)
{
	struct itemimpact_entry *e;

	if (ii->tag != c->tag || ii->slot < 0 || ii->slot >= ITEMIMPACT_SLOTS) {
		return 0;
	}
	e = &c->e[ii->slot];
	e->have = 1;
	e->answered = now;
	e->asked = 0;
	e->data = *ii;
	return 1;
}

const struct itemimpact *itemimpact_get(const struct itemimpact_cache *c, int slot)
{
	if (slot < 0 || slot >= ITEMIMPACT_SLOTS || !c->e[slot].have) {
		return NULL;
	}
	return &c->e[slot].data;
}
