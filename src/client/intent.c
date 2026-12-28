/*
 * Enemy intent list, see intent.h.
 */

#include <string.h>

#include "client/intent.h"

static unsigned int get16(const unsigned char *p)
{
	return (unsigned int)p[0] | ((unsigned int)p[1] << 8);
}

int intent_parse(const unsigned char *data, size_t len, struct intent *out, uint32_t *ticks)
{
	if (len < INTENT_PAYLOAD_LEN) { // longer is fine: a newer server may add fields at the end
		return 0;
	}
	memset(out, 0, sizeof(*out));
	out->attacker = get16(data + 0);
	out->kind = data[2];
	out->danger = data[3];
	out->radius = data[5];
	out->target = get16(data + 6);
	out->x = (int)get16(data + 8);
	out->y = (int)get16(data + 10);
	if (!out->attacker || out->kind == INTENT_NONE) {
		return 0;
	}
	if (out->danger > INTENT_DANGER_DEADLY) {
		out->danger = INTENT_DANGER_DEADLY;
	}
	*ticks = data[4];
	return 1;
}

int intent_add(struct intent_list *l, const struct intent *in, uint32_t ticks, uint32_t now)
{
	int n, slot = -1;

	for (n = 0; n < INTENT_MAX; n++) {
		if (l->e[n].used && l->e[n].attacker == in->attacker) {
			slot = n;
			break;
		}
	}
	if (slot < 0) {
		for (n = 0; n < INTENT_MAX; n++) {
			if (!l->e[n].used) {
				slot = n;
				break;
			}
		}
	}
	if (slot < 0) {
		// full: replace the one closest to landing
		slot = 0;
		for (n = 1; n < INTENT_MAX; n++) {
			if (l->e[n].end < l->e[slot].end) {
				slot = n;
			}
		}
	}
	l->e[slot] = *in;
	l->e[slot].used = 1;
	l->e[slot].start = now;
	l->e[slot].end = now + ticks;
	return slot;
}

void intent_expire(struct intent_list *l, uint32_t now)
{
	int n;

	for (n = 0; n < INTENT_MAX; n++) {
		if (l->e[n].used && (now >= l->e[n].end || now < l->e[n].start)) {
			l->e[n].used = 0;
		}
	}
}

void intent_drop_attacker(struct intent_list *l, unsigned int attacker)
{
	int n;

	for (n = 0; n < INTENT_MAX; n++) {
		if (l->e[n].used && l->e[n].attacker == attacker) {
			l->e[n].used = 0;
		}
	}
}

void intent_clear(struct intent_list *l)
{
	memset(l, 0, sizeof(*l));
}

int intent_count(const struct intent_list *l)
{
	int n, cnt = 0;

	for (n = 0; n < INTENT_MAX; n++) {
		if (l->e[n].used) {
			cnt++;
		}
	}
	return cnt;
}

int intent_progress(const struct intent *in, uint32_t now)
{
	uint32_t total = in->end - in->start;

	if (now <= in->start || !total) {
		return total ? 0 : 256;
	}
	if (now >= in->end) {
		return 256;
	}
	return (int)((now - in->start) * 256 / total);
}

int intent_alpha(const struct intent *in, uint32_t now)
{
	return INTENT_ALPHA_MAX - (INTENT_ALPHA_MAX - INTENT_ALPHA_MIN) * intent_progress(in, now) / 256;
}
