/*
 * Tests for the item-impact tooltip block (src/gui/itemimpact.c): parsing
 * EXT_SV_ITEMIMPACT, the request payload, the text lines, and the cache
 * (ask once, retry, refresh, drop stale answers).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "test.h"
#include "../src/gui/itemimpact.h"

static size_t put_i32(unsigned char *p, int v)
{
	unsigned int u = (unsigned int)v;
	p[0] = u & 255;
	p[1] = (u >> 8) & 255;
	p[2] = (u >> 16) & 255;
	p[3] = (u >> 24) & 255;
	return 4;
}

// An answer like the server sends: slot 31, tag 7, level 300, three rows.
static size_t sample(unsigned char *buf, int status)
{
	static const int rows[3][6] = {
	    {1, 1, 12400, 15100, 6000, 5200},
	    {2, 3, 12400, 15100, 18000, 15600},
	    {3, 1, 9000, 9000, 9000, 9500},
	};
	size_t len = 0;
	int n, k;

	buf[len++] = 31;
	buf[len++] = 7;
	buf[len++] = (unsigned char)status;
	buf[len++] = 300 & 255;
	buf[len++] = 300 >> 8;
	buf[len++] = 3;
	for (n = 0; n < 3; n++) {
		buf[len++] = (unsigned char)rows[n][0];
		buf[len++] = (unsigned char)rows[n][1];
		for (k = 2; k < 6; k++) {
			len += put_i32(buf + len, rows[n][k]);
		}
	}
	return len;
}

TEST(test_parse)
{
	unsigned char buf[128];
	struct itemimpact ii;
	size_t len = sample(buf, ITEMIMPACT_OK);

	ASSERT_EQ_INT(60, len);
	ASSERT_TRUE(itemimpact_parse(buf, len, &ii));
	ASSERT_EQ_INT(31, ii.slot);
	ASSERT_EQ_INT(7, ii.tag);
	ASSERT_EQ_INT(ITEMIMPACT_OK, ii.status);
	ASSERT_EQ_INT(300, ii.level);
	ASSERT_EQ_INT(3, ii.count);
	ASSERT_EQ_INT(ITEMIMPACT_PACK, ii.row[1].situation);
	ASSERT_EQ_INT(3, ii.row[1].enemies);
	ASSERT_EQ_INT(18000, ii.row[1].taken_now);
	ASSERT_EQ_INT(9500, ii.row[2].taken_new);

	// wrong lengths and too many rows are refused
	ASSERT_FALSE(itemimpact_parse(buf, len - 1, &ii));
	ASSERT_FALSE(itemimpact_parse(buf, 5, &ii));
	buf[5] = 4;
	ASSERT_FALSE(itemimpact_parse(buf, 6 + 18 * 4, &ii));

	// an answer without numbers
	buf[2] = ITEMIMPACT_EMPTY;
	buf[5] = 0;
	ASSERT_TRUE(itemimpact_parse(buf, 6, &ii));
	ASSERT_EQ_INT(0, ii.count);

	// the request is slot and tag
	ASSERT_EQ_INT(2, itemimpact_request(ITEMIMPACT_CURSOR, 9, buf));
	ASSERT_EQ_INT(255, buf[0]);
	ASSERT_EQ_INT(9, buf[1]);
}

TEST(test_format)
{
	unsigned char buf[128];
	char lines[8][ITEMIMPACT_LINELEN];
	struct itemimpact ii;
	struct itemimpact_row r = {ITEMIMPACT_ONE, 1, 12400, 15100, 6000, 5200};
	char line[ITEMIMPACT_LINELEN];
	int n;

	itemimpact_format_row(&r, line, sizeof(line));
	ASSERT_TRUE(strcmp(line, "1 target: DPS 12.4 -> 15.1 (+22%), taken 6.0 -> 5.2") == 0);

	// worse, rounding to one decimal, and no percentage from nothing
	r.situation = ITEMIMPACT_PACK;
	r.enemies = 3;
	r.dealt_now = 2049;
	r.dealt_new = 1951;
	itemimpact_format_row(&r, line, sizeof(line));
	ASSERT_TRUE(strcmp(line, "Pack of 3: DPS 2.0 -> 2.0 (-5%), taken 6.0 -> 5.2") == 0);
	r.dealt_now = 0;
	r.dealt_new = 1000;
	itemimpact_format_row(&r, line, sizeof(line));
	ASSERT_TRUE(strcmp(line, "Pack of 3: DPS 0.0 -> 1.0, taken 6.0 -> 5.2") == 0);

	itemimpact_parse(buf, sample(buf, ITEMIMPACT_OK), &ii);
	n = itemimpact_lines(&ii, 0, lines, 8);
	ASSERT_EQ_INT(4, n);
	ASSERT_TRUE(strcmp(lines[0], "If equipped:") == 0);
	ASSERT_TRUE(strcmp(lines[3], "PvP: DPS 9.0 -> 9.0 (+0%), taken 9.0 -> 9.5") == 0);
	ASSERT_EQ_INT(4, itemimpact_lines(&ii, 1, lines, 8));
	ASSERT_TRUE(strcmp(lines[0], "If taken off:") == 0);
	ASSERT_EQ_INT(2, itemimpact_lines(&ii, 0, lines, 2)); // respects max

	itemimpact_parse(buf, sample(buf, ITEMIMPACT_NOREQ), &ii);
	ASSERT_EQ_INT(5, itemimpact_lines(&ii, 0, lines, 8));

	ii.status = ITEMIMPACT_NOWEAR;
	ASSERT_EQ_INT(0, itemimpact_lines(&ii, 0, lines, 8));
}

TEST(test_cache)
{
	static struct itemimpact_cache c;
	unsigned char buf[128];
	struct itemimpact ii;
	int tag = -1;

	memset(&c, 0, sizeof(c));
	ASSERT_TRUE(itemimpact_get(&c, 31) == NULL);

	// asks once, then waits for the answer or the retry time
	ASSERT_TRUE(itemimpact_want(&c, 31, 1000, &tag));
	ASSERT_EQ_INT(0, tag);
	ASSERT_FALSE(itemimpact_want(&c, 31, 1001, &tag));
	ASSERT_FALSE(itemimpact_want(&c, 31, 1000 + ITEMIMPACT_RETRY - 1, &tag));
	ASSERT_TRUE(itemimpact_want(&c, 31, 1000 + ITEMIMPACT_RETRY, &tag));
	ASSERT_TRUE(itemimpact_want(&c, 32, 1001, &tag)); // other slots are separate

	// an answer is kept and shown until it is refreshed
	itemimpact_parse(buf, sample(buf, ITEMIMPACT_OK), &ii);
	ii.tag = tag;
	ASSERT_TRUE(itemimpact_store(&c, &ii, 1100));
	ASSERT_TRUE(itemimpact_get(&c, 31) != NULL);
	ASSERT_EQ_INT(15100, itemimpact_get(&c, 31)->row[0].dealt_new);
	ASSERT_FALSE(itemimpact_want(&c, 31, 1100 + ITEMIMPACT_LIFETIME - 1, &tag));
	ASSERT_TRUE(itemimpact_want(&c, 31, 1100 + ITEMIMPACT_LIFETIME, &tag));
	ASSERT_TRUE(itemimpact_get(&c, 31) != NULL); // old numbers stay up while refreshing

	// the inventory changed: everything is forgotten, answers to old
	// questions are dropped, and we ask again right away
	itemimpact_invalidate(&c);
	ASSERT_TRUE(itemimpact_get(&c, 31) == NULL);
	ASSERT_FALSE(itemimpact_store(&c, &ii, 1200));
	ASSERT_TRUE(itemimpact_get(&c, 31) == NULL);
	ASSERT_TRUE(itemimpact_want(&c, 31, 1201, &tag));
	ASSERT_EQ_INT(1, tag);
	ii.tag = 1;
	ASSERT_TRUE(itemimpact_store(&c, &ii, 1202));
	ASSERT_TRUE(itemimpact_get(&c, 31) != NULL);

	// bad slots are ignored
	ASSERT_FALSE(itemimpact_want(&c, -1, 0, &tag));
	ASSERT_FALSE(itemimpact_want(&c, ITEMIMPACT_SLOTS, 0, &tag));
	ASSERT_TRUE(itemimpact_get(&c, ITEMIMPACT_SLOTS) == NULL);

	// the generation wraps at 256 like the tag byte
	c.tag = 255;
	itemimpact_invalidate(&c);
	ASSERT_EQ_INT(0, c.tag);
}

TEST_MAIN(test_parse(); test_format(); test_cache();)
