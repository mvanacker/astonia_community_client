/*
 * Hit chance on hover (Astonia 4), see hitchance.h.
 */
#include <stdio.h>
#include <string.h>

#include "gui/hitchance.h"

static struct hitchance_info cache[HITCHANCE_CACHE];
static int cache_used, cache_next;

static int get16(const unsigned char *p)
{
	return (int16_t)(uint16_t)(p[0] | (p[1] << 8));
}

int hitchance_parse(const unsigned char *data, size_t len, struct hitchance_info *out)
{
	int i;

	if (len < HITCHANCE_WIRE_LEN) {
		return 0;
	}
	memset(out, 0, sizeof(*out));
	out->cn = data[0] | (data[1] << 8);
	out->shown = data[2] & 1;
	if (!out->shown) {
		return 1;
	}
	out->percent = data[3];
	out->offense = get16(data + 4);
	out->defense = get16(data + 6);
	for (i = 0; i < HC_MODS; i++) {
		out->mod[i] = get16(data + 8 + i * 2);
	}
	out->diff = get16(data + 20);
	return 1;
}

void hitchance_store(const struct hitchance_info *info)
{
	int i;

	for (i = 0; i < cache_used; i++) {
		if (cache[i].cn == info->cn) {
			cache[i] = *info;
			return;
		}
	}
	if (cache_used < HITCHANCE_CACHE) {
		cache[cache_used++] = *info;
		return;
	}
	cache[cache_next] = *info; // full: replace the oldest
	cache_next = (cache_next + 1) % HITCHANCE_CACHE;
}

const struct hitchance_info *hitchance_lookup(int cn)
{
	int i;

	for (i = 0; i < cache_used; i++) {
		if (cache[i].cn == cn) {
			return &cache[i];
		}
	}
	return NULL;
}

void hitchance_clear(void)
{
	cache_used = cache_next = 0;
}

int hitchance_should_ask(struct hitchance_asker *a, int cn, uint64_t now)
{
	uint64_t since = now - a->last_ask;

	if (cn <= 0) {
		return 0;
	}
	if (a->asked && since < HITCHANCE_ASK_GAP) {
		return 0;
	}
	if (a->asked && cn == a->last_cn && since < HITCHANCE_REFRESH) {
		return 0;
	}
	a->asked = 1;
	a->last_cn = cn;
	a->last_ask = now;
	return 1;
}

int hitchance_label(const struct hitchance_info *info, char *buf, size_t size)
{
	if (!size) {
		return 0;
	}
	buf[0] = 0;
	if (!info || !info->shown) {
		return 0;
	}
	snprintf(buf, size, "Hit %d%%", info->percent);
	return 1;
}

static void add_part(char *buf, size_t size, const char *name, int value)
{
	size_t n = strlen(buf);

	if (!value || n + 1 >= size) {
		return;
	}
	snprintf(buf + n, size - n, "%s%s %+d", n ? ", " : "", name, value);
}

int hitchance_detail(const struct hitchance_info *info, char *buf, size_t size)
{
	const char *pos;

	if (!size) {
		return 0;
	}
	buf[0] = 0;
	if (!info || !info->shown) {
		return 0;
	}
	// position is +4 from the side, +8 from behind (the server's combat_position_bonus)
	pos = info->mod[HC_POSITION] >= 8 ? "behind" : "side";
	add_part(buf, size, "skill", info->offense - info->defense);
	add_part(buf, size, pos, info->mod[HC_POSITION]);
	add_part(buf, size, "dark", info->mod[HC_DARK_YOU]);
	add_part(buf, size, "unseen", info->mod[HC_DARK_THEM]);
	add_part(buf, size, "swamp", info->mod[HC_TERRAIN_YOU]);
	add_part(buf, size, "their swamp", info->mod[HC_TERRAIN_THEM]);
	add_part(buf, size, "demon", info->mod[HC_DEMON]);
	return buf[0] != 0;
}
