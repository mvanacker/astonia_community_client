/*
 * Tests for the hit chance label (src/gui/hitchance.c): parsing the
 * server's EXT_SV_HITCHANCE payload, the per-character cache, when to ask
 * again, and the label text.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "test.h"
#include "../src/gui/hitchance.h"

static void put16(unsigned char *p, int v)
{
	p[0] = (unsigned char)(v & 255);
	p[1] = (unsigned char)((v >> 8) & 255);
}

// offense 70, defense 60, behind +8, dark -8, demon -6, diff 4
static void sample(unsigned char *buf, int cn, int percent)
{
	memset(buf, 0, HITCHANCE_WIRE_LEN);
	put16(buf, cn);
	buf[2] = 1;
	buf[3] = (unsigned char)percent;
	put16(buf + 4, 70);
	put16(buf + 6, 60);
	put16(buf + 8, 8);
	put16(buf + 10, -8);
	put16(buf + 18, -6);
	put16(buf + 20, 4);
}

TEST(test_parse)
{
	unsigned char buf[HITCHANCE_WIRE_LEN];
	struct hitchance_info info;

	sample(buf, 1234, 51);
	ASSERT_TRUE(hitchance_parse(buf, sizeof(buf), &info));
	ASSERT_EQ_INT(1234, info.cn);
	ASSERT_EQ_INT(1, info.shown);
	ASSERT_EQ_INT(51, info.percent);
	ASSERT_EQ_INT(70, info.offense);
	ASSERT_EQ_INT(60, info.defense);
	ASSERT_EQ_INT(8, info.mod[HC_POSITION]);
	ASSERT_EQ_INT(-8, info.mod[HC_DARK_YOU]);
	ASSERT_EQ_INT(0, info.mod[HC_DARK_THEM]);
	ASSERT_EQ_INT(-6, info.mod[HC_DEMON]);
	ASSERT_EQ_INT(4, info.diff);

	// too short: rejected
	ASSERT_FALSE(hitchance_parse(buf, HITCHANCE_WIRE_LEN - 1, &info));

	// "no chance shown": the rest is ignored
	buf[2] = 0;
	ASSERT_TRUE(hitchance_parse(buf, sizeof(buf), &info));
	ASSERT_EQ_INT(0, info.shown);
	ASSERT_EQ_INT(0, info.percent);
}

TEST(test_label)
{
	unsigned char buf[HITCHANCE_WIRE_LEN];
	struct hitchance_info info;
	char line[120];

	sample(buf, 5, 64);
	hitchance_parse(buf, sizeof(buf), &info);
	ASSERT_TRUE(hitchance_label(&info, line, sizeof(line)));
	ASSERT_TRUE(strcmp(line, "Hit 64%") == 0);
	ASSERT_TRUE(hitchance_detail(&info, line, sizeof(line)));
	ASSERT_TRUE(strcmp(line, "skill +10, behind +8, dark -8, demon -6") == 0);

	info.mod[HC_POSITION] = 4;
	info.mod[HC_DARK_YOU] = 0;
	info.mod[HC_DEMON] = 0;
	info.mod[HC_TERRAIN_THEM] = 3;
	hitchance_detail(&info, line, sizeof(line));
	ASSERT_TRUE(strcmp(line, "skill +10, side +4, their swamp +3") == 0);

	// even fight, no modifiers: no detail line
	info.offense = info.defense;
	info.mod[HC_POSITION] = info.mod[HC_TERRAIN_THEM] = 0;
	ASSERT_FALSE(hitchance_detail(&info, line, sizeof(line)));
	ASSERT_EQ_INT(0, line[0]);

	// tiny buffers stay terminated
	hitchance_label(&info, line, 4);
	ASSERT_EQ_INT(3, (int)strlen(line));

	// nothing for hidden or unknown characters
	info.shown = 0;
	ASSERT_FALSE(hitchance_label(&info, line, sizeof(line)));
	ASSERT_FALSE(hitchance_label(NULL, line, sizeof(line)));
	ASSERT_FALSE(hitchance_detail(NULL, line, sizeof(line)));
}

TEST(test_cache)
{
	struct hitchance_info info;
	int i;

	hitchance_clear();
	ASSERT_TRUE(hitchance_lookup(7) == NULL);
	memset(&info, 0, sizeof(info));
	info.cn = 7;
	info.shown = 1;
	info.percent = 40;
	hitchance_store(&info);
	info.percent = 45; // a newer answer replaces the old one
	hitchance_store(&info);
	ASSERT_PTR_NOT_NULL(hitchance_lookup(7));
	ASSERT_EQ_INT(45, hitchance_lookup(7)->percent);

	// a full cache drops the oldest entry
	for (i = 0; i < HITCHANCE_CACHE; i++) {
		info.cn = 100 + i;
		hitchance_store(&info);
	}
	ASSERT_TRUE(hitchance_lookup(7) == NULL);
	ASSERT_PTR_NOT_NULL(hitchance_lookup(100 + HITCHANCE_CACHE - 1));
}

TEST(test_asking)
{
	struct hitchance_asker a;
	uint64_t t = 10000;

	memset(&a, 0, sizeof(a));
	ASSERT_FALSE(hitchance_should_ask(&a, 0, t)); // nothing hovered
	ASSERT_TRUE(hitchance_should_ask(&a, 5, t)); // first hover: ask at once
	ASSERT_FALSE(hitchance_should_ask(&a, 5, t + 100));
	ASSERT_FALSE(hitchance_should_ask(&a, 6, t + 100)); // another character too soon: wait
	ASSERT_TRUE(hitchance_should_ask(&a, 6, t + HITCHANCE_ASK_GAP));
	ASSERT_FALSE(hitchance_should_ask(&a, 6, t + HITCHANCE_ASK_GAP + 500));
	ASSERT_TRUE(hitchance_should_ask(&a, 6, t + HITCHANCE_ASK_GAP + HITCHANCE_REFRESH)); // refresh while hovered

	// sweeping the mouse over many characters: at most 4 requests a second
	{
		int n = 0, ms;
		memset(&a, 0, sizeof(a));
		for (ms = 0; ms < 1000; ms += 16) {
			n += hitchance_should_ask(&a, 1 + ms / 16, t + (uint64_t)ms);
		}
		ASSERT_IN_RANGE(n, 1, 4);
	}
}

TEST_MAIN(test_parse(); test_label(); test_cache(); test_asking();)
