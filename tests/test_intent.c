/*
 * Tests for the enemy intent list (src/client/intent.c): decoding
 * EXT_SV_INTENT, one intent per attacker, expiry and the fade timing.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "test.h"
#include "../src/client/intent.h"

// attacker 0x234 casts a fireball (danger high) at tile (0x110, 0xff), on
// character 5, landing in 9 ticks, radius 1
static const unsigned char fireball[INTENT_PAYLOAD_LEN] = {
    0x34, 0x02, INTENT_FIREBALL, INTENT_DANGER_HIGH, 9, 1, 0x05, 0x00, 0x10, 0x01, 0xff, 0x00};

static struct intent make(unsigned int attacker, int kind)
{
	struct intent in;

	memset(&in, 0, sizeof(in));
	in.attacker = attacker;
	in.kind = kind;
	return in;
}

TEST(test_parse)
{
	struct intent in;
	uint32_t ticks = 0;
	unsigned char longer[INTENT_PAYLOAD_LEN + 3];
	unsigned char bad[INTENT_PAYLOAD_LEN];

	ASSERT_TRUE(intent_parse(fireball, sizeof(fireball), &in, &ticks));
	ASSERT_EQ_INT(0x234, (int)in.attacker);
	ASSERT_EQ_INT(INTENT_FIREBALL, in.kind);
	ASSERT_EQ_INT(INTENT_DANGER_HIGH, in.danger);
	ASSERT_EQ_INT(9, (int)ticks);
	ASSERT_EQ_INT(1, in.radius);
	ASSERT_EQ_INT(5, (int)in.target);
	ASSERT_EQ_INT(0x110, in.x);
	ASSERT_EQ_INT(0xff, in.y);

	// too short is refused, longer (a newer server) is fine
	ASSERT_FALSE(intent_parse(fireball, INTENT_PAYLOAD_LEN - 1, &in, &ticks));
	memcpy(longer, fireball, sizeof(fireball));
	ASSERT_TRUE(intent_parse(longer, sizeof(longer), &in, &ticks));

	// no attacker or no kind is nonsense; an unknown danger is capped
	memcpy(bad, fireball, sizeof(bad));
	bad[0] = bad[1] = 0;
	ASSERT_FALSE(intent_parse(bad, sizeof(bad), &in, &ticks));
	memcpy(bad, fireball, sizeof(bad));
	bad[2] = INTENT_NONE;
	ASSERT_FALSE(intent_parse(bad, sizeof(bad), &in, &ticks));
	memcpy(bad, fireball, sizeof(bad));
	bad[3] = 200;
	ASSERT_TRUE(intent_parse(bad, sizeof(bad), &in, &ticks));
	ASSERT_EQ_INT(INTENT_DANGER_DEADLY, in.danger);
}

TEST(test_expiry)
{
	static struct intent_list l;
	struct intent in = make(7, INTENT_MELEE);

	intent_clear(&l);
	intent_add(&l, &in, 12, 1000);
	ASSERT_EQ_INT(1, intent_count(&l));
	intent_expire(&l, 1011);
	ASSERT_EQ_INT(1, intent_count(&l)); // still winding up
	intent_expire(&l, 1012);
	ASSERT_EQ_INT(0, intent_count(&l)); // landed

	// the tick counter went back (new login): stale intents go
	intent_add(&l, &in, 12, 1000);
	intent_expire(&l, 5);
	ASSERT_EQ_INT(0, intent_count(&l));
}

TEST(test_one_per_attacker)
{
	static struct intent_list l;
	struct intent a = make(7, INTENT_MELEE), b = make(8, INTENT_FIREBALL), c = make(7, INTENT_WARCRY);
	int s1, s2;

	intent_clear(&l);
	s1 = intent_add(&l, &a, 12, 100);
	intent_add(&l, &b, 6, 100);
	ASSERT_EQ_INT(2, intent_count(&l));

	// the same attacker starting something new replaces its old intent
	s2 = intent_add(&l, &c, 10, 104);
	ASSERT_EQ_INT(s1, s2);
	ASSERT_EQ_INT(2, intent_count(&l));
	ASSERT_EQ_INT(INTENT_WARCRY, l.e[s2].kind);
	ASSERT_EQ_INT(114, (int)l.e[s2].end);

	// an attacker that died or left the view takes its intent along
	intent_drop_attacker(&l, 7);
	ASSERT_EQ_INT(1, intent_count(&l));
	ASSERT_EQ_INT(8, (int)l.e[1].attacker);
}

TEST(test_full_list)
{
	static struct intent_list l;
	struct intent in;
	int n, slot;

	intent_clear(&l);
	for (n = 0; n < INTENT_MAX; n++) {
		in = make((unsigned int)(n + 1), INTENT_MELEE);
		intent_add(&l, &in, (uint32_t)(20 + n), 0);
	}
	ASSERT_EQ_INT(INTENT_MAX, intent_count(&l));

	// full: the newest replaces the one about to land (attacker 1, end 20)
	in = make(999, INTENT_FLASH);
	slot = intent_add(&l, &in, 30, 0);
	ASSERT_EQ_INT(0, slot);
	ASSERT_EQ_INT(999, (int)l.e[0].attacker);
	ASSERT_EQ_INT(INTENT_MAX, intent_count(&l));
}

TEST(test_fade)
{
	static struct intent_list l;
	struct intent in = make(3, INTENT_FIREBALL);
	int s;

	intent_clear(&l);
	s = intent_add(&l, &in, 8, 200);
	ASSERT_EQ_INT(0, intent_progress(&l.e[s], 200));
	ASSERT_EQ_INT(128, intent_progress(&l.e[s], 204));
	ASSERT_EQ_INT(256, intent_progress(&l.e[s], 208));
	ASSERT_EQ_INT(256, intent_progress(&l.e[s], 300));

	ASSERT_EQ_INT(INTENT_ALPHA_MAX, intent_alpha(&l.e[s], 200));
	ASSERT_EQ_INT(INTENT_ALPHA_MIN, intent_alpha(&l.e[s], 208));
	ASSERT_TRUE(intent_alpha(&l.e[s], 204) < INTENT_ALPHA_MAX);
	ASSERT_TRUE(intent_alpha(&l.e[s], 204) > INTENT_ALPHA_MIN);
	ASSERT_TRUE(intent_alpha(&l.e[s], 206) < intent_alpha(&l.e[s], 202)); // fades as the impact nears

	// zero ticks lands at once
	s = intent_add(&l, &in, 0, 50);
	ASSERT_EQ_INT(256, intent_progress(&l.e[s], 50));
}

TEST_MAIN(test_parse(); test_expiry(); test_one_per_attacker(); test_full_list(); test_fade();)
