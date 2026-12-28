/*
 * Enemy intent (Astonia 4, protocol 4, EXT_SV_INTENT): the server tells us
 * when a monster starts an attack or offensive spell aimed at a player we
 * can see, so we can draw a telegraph until it lands. Payload layout and
 * kinds: the server's docs/protocol.md and src/intent.h.
 *
 * Pure logic here (list, expiry, timing; tests/test_intent.c); drawing is
 * in src/game/game_intent.c.
 */
#ifndef CLIENT_INTENT_H
#define CLIENT_INTENT_H

#include <stddef.h>
#include <stdint.h>

#define INTENT_PAYLOAD_LEN 12
#define INTENT_MAX         64 // active intents kept at once (one per attacker)

// kinds (as sent by the server, never renumbered)
#define INTENT_NONE      0
#define INTENT_MELEE     1
#define INTENT_FIREBALL  2
#define INTENT_LBALL     3 // lightning ball
#define INTENT_FIRERING  4
#define INTENT_FLASH     5
#define INTENT_FREEZE    6
#define INTENT_WARCRY    7
#define INTENT_EARTHRAIN 8
#define INTENT_EARTHMUD  9

// danger levels
#define INTENT_DANGER_LOW    0
#define INTENT_DANGER_MEDIUM 1
#define INTENT_DANGER_HIGH   2
#define INTENT_DANGER_DEADLY 3

struct intent {
	int used;
	unsigned int attacker; // server character number (map[].cn)
	int kind, danger, radius;
	unsigned int target; // character number, 0 for a tile or an area
	int x, y; // target tile, absolute map coordinates
	uint32_t start, end; // tick it arrived, tick it resolves
};

struct intent_list {
	struct intent e[INTENT_MAX];
};

// Decode a payload into *out and the ticks until it resolves into *ticks
// (start/end are set by intent_add()). Returns 0 if malformed. Extra bytes
// after the known fields are ignored.
int intent_parse(const unsigned char *data, size_t len, struct intent *out, uint32_t *ticks);

// Add an intent that arrived at tick now; it replaces an older one from the
// same attacker (a monster does one thing at a time). Returns its slot or -1.
int intent_add(struct intent_list *l, const struct intent *in, uint32_t ticks, uint32_t now);

// Drop intents that have resolved by tick now (or arrived "after" now,
// e.g. after the tick counter was reset by a new login).
void intent_expire(struct intent_list *l, uint32_t now);

// Drop the intents of an attacker that died or left our view.
void intent_drop_attacker(struct intent_list *l, unsigned int attacker);

void intent_clear(struct intent_list *l);

int intent_count(const struct intent_list *l);

// How far the wind-up has run at tick now, 0 (just started) to 256 (impact).
int intent_progress(const struct intent *in, uint32_t now);

// Telegraph opacity at tick now: full when it starts, fading to
// INTENT_ALPHA_MIN as the impact nears.
#define INTENT_ALPHA_MAX 230
#define INTENT_ALPHA_MIN 70
int intent_alpha(const struct intent *in, uint32_t now);

// In src/game/game_intent.c: the game's intent list.
void intent_receive(const unsigned char *data, size_t len); // an EXT_SV_INTENT payload
void intent_display(void); // draw the telegraphs (with the map)

#endif
