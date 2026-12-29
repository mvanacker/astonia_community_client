/*
 * Tests for area pre-connect (src/client/preconnect_view.c): the
 * EXT_SV_AREA messages, the viewer login, tick framing, parsing the view
 * stream into its own map, and when an area change may skip the fade.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "test.h"
#include "astonia.h"
#include "client/client.h"
#include "client/client_private.h"
#include "client/ext.h"
#include "../src/client/preconnect_view.h"

#define TDIST  40u
#define TTILES ((TDIST * 2 + 1) * (TDIST * 2 + 1))

static struct map tmap[TTILES];
static struct player tnames[MAXCHARS];
static union ceffect tcef[MAXEF];
static unsigned char tuef[MAXEF];

static void new_view(struct pc_view *v)
{
	memset(v, 0, sizeof(*v));
	memset(tmap, 0, sizeof(tmap));
	memset(tnames, 0, sizeof(tnames));
	v->dist = TDIST;
	v->map = tmap;
	v->names = tnames;
	v->ceffect = tcef;
	v->ueffect = tuef;
}

// the same bytes the server's tests/unit/preconnect_test.c expects it to send
static const unsigned char hint_bytes[35] = {1, 0x78, 0x56, 0x34, 0x12, 3, 0, 1, 0, 0x7f, 0, 0, 1, 0xc1, 0x6b, 0xf9, 0,
    0xf1, 0, 'a', 'b', 'c', '1', '2', '3', 'd', 'e', 'f', '4', '5', '6', 'g', 'h', 'i', '7'};

TEST(test_messages)
{
	struct pc_msg m;
	static const unsigned char cancel[5] = {2, 7, 0, 0, 0};
	static const unsigned char depart[6] = {3, 7, 0, 0, 0, 99}; // a longer payload is fine
	static const unsigned char depart_at[10] = {3, 7, 0, 0, 0, 4, 0, 0x16, 0, 3}; // arrival 4,22, dir 3
	int dx, dy;
	static const unsigned char viewer[5] = {4, 0xf9, 0, 0xf1, 0};
	static const unsigned char unknown[5] = {9, 0, 0, 0, 0};

	ASSERT_TRUE(pc_parse_msg(hint_bytes, sizeof(hint_bytes), &m));
	ASSERT_EQ_INT(PC_KIND_HINT, m.kind);
	ASSERT_EQ_INT(0x12345678, (int)m.id);
	ASSERT_EQ_INT(3, m.area);
	ASSERT_EQ_INT(1, m.mirror);
	ASSERT_EQ_INT(27585, m.port);
	ASSERT_EQ_INT(249, m.x);
	ASSERT_EQ_INT(241, m.y);
	ASSERT_TRUE(memcmp(m.pass, "abc123def456ghi7", PC_PASS_LEN) == 0);
	ASSERT_FALSE(pc_parse_msg(hint_bytes, 34, &m)); // cut off
	ASSERT_FALSE(m.has_exit); // an older server: no exit, no looking ahead

	{
		unsigned char with_exit[39];
		memcpy(with_exit, hint_bytes, 35);
		with_exit[35] = 0xfd; // exit x 253, y 241, as the server's test sends
		with_exit[36] = 0;
		with_exit[37] = 0xf1;
		with_exit[38] = 0;
		ASSERT_TRUE(pc_parse_msg(with_exit, sizeof(with_exit), &m));
		ASSERT_TRUE(m.has_exit);
		ASSERT_EQ_INT(253, m.ex);
		ASSERT_EQ_INT(241, m.ey);
		ASSERT_EQ_INT(249, m.x);
		ASSERT_FALSE(m.has_seam);
		pc_hint_offset(&m, &dx, &dy); // no seam offset sent: arrival minus exit
		ASSERT_EQ_INT(249 - 253, dx);
		ASSERT_EQ_INT(0, dy);
	}

	{
		unsigned char paired[44]; // newer servers: seam offset and flags, as the server's test sends
		static const unsigned char tail[9] = {0xfd, 0, 0xf1, 0, 0x09, 0xff, 0x22, 0xff, 1};
		memcpy(paired, hint_bytes, 35);
		memcpy(paired + 35, tail, sizeof(tail));
		ASSERT_TRUE(pc_parse_msg(paired, sizeof(paired), &m));
		ASSERT_TRUE(m.has_exit);
		ASSERT_TRUE(m.has_seam);
		ASSERT_EQ_INT(-247, m.dx);
		ASSERT_EQ_INT(-222, m.dy);
		ASSERT_EQ_INT(PC_HINT_PAIRED, m.flags);
		pc_hint_offset(&m, &dx, &dy);
		ASSERT_EQ_INT(-247, dx);
		ASSERT_EQ_INT(-222, dy);
	}

	ASSERT_TRUE(pc_parse_msg(cancel, sizeof(cancel), &m));
	ASSERT_EQ_INT(PC_KIND_CANCEL, m.kind);
	ASSERT_EQ_INT(7, (int)m.id);
	ASSERT_TRUE(pc_parse_msg(depart, sizeof(depart), &m));
	ASSERT_EQ_INT(PC_KIND_DEPART, m.kind);
	ASSERT_EQ_INT(7, (int)m.id);
	ASSERT_FALSE(pc_parse_msg(depart, 4, &m));
	ASSERT_FALSE(m.has_arrival); // an older server: no arrival spot
	ASSERT_TRUE(pc_parse_msg(depart_at, sizeof(depart_at), &m));
	ASSERT_TRUE(m.has_arrival);
	ASSERT_EQ_INT(7, (int)m.id);
	ASSERT_EQ_INT(4, m.x);
	ASSERT_EQ_INT(22, m.y);
	ASSERT_EQ_INT(3, m.dir);
	ASSERT_TRUE(pc_parse_msg(viewer, sizeof(viewer), &m));
	ASSERT_EQ_INT(PC_KIND_VIEWER, m.kind);
	ASSERT_EQ_INT(249, m.x);
	ASSERT_FALSE(pc_parse_msg(unknown, sizeof(unknown), &m));
	ASSERT_FALSE(pc_parse_msg(unknown, 0, &m));
}

TEST(test_login)
{
	unsigned char buf[PC_LOGIN_LEN];

	pc_login(buf, "Godtest", "abc123def456ghi7", 4);
	ASSERT_TRUE(memcmp(buf, "Godtest\0", 8) == 0);
	ASSERT_EQ_INT(0, buf[39]);
	ASSERT_TRUE(memcmp(buf + 40, "abc123def456ghi7", 16) == 0);
	ASSERT_EQ_INT(0x04, buf[56]);
	ASSERT_EQ_INT(0x6a, buf[57]);
	ASSERT_EQ_INT(0xd4, buf[58]);
	ASSERT_EQ_INT(0x8f, buf[59]);
	ASSERT_EQ_INT(0, buf[71]);
}

TEST(test_frame)
{
	unsigned char small[4] = {0x40 | 3, 1, 2, 3};
	unsigned char normal[5] = {0x00, 3, 9, 9, 9};
	unsigned char packed[5] = {0x80, 3, 9, 9, 9};
	unsigned char big[6] = {0xFF, 0xFF, 0, 2, 7, 7};
	size_t head;
	int comp;

	ASSERT_EQ_INT(4, (int)pc_frame(small, 4, &head, &comp));
	ASSERT_EQ_INT(1, (int)head);
	ASSERT_FALSE(comp);
	ASSERT_EQ_INT(0, (int)pc_frame(small, 3, &head, &comp)); // not all there yet
	ASSERT_EQ_INT(5, (int)pc_frame(normal, 5, &head, &comp));
	ASSERT_EQ_INT(2, (int)head);
	ASSERT_EQ_INT(5, (int)pc_frame(packed, 5, &head, &comp));
	ASSERT_TRUE(comp);
	ASSERT_EQ_INT(6, (int)pc_frame(big, 6, &head, &comp));
	ASSERT_EQ_INT(4, (int)head);
	ASSERT_EQ_INT(0, (int)pc_frame(big, 1, &head, &comp)); // a lone 0xFF could start a big tick
	ASSERT_EQ_INT(0, (int)pc_frame(big, 3, &head, &comp));
	ASSERT_EQ_INT(0, (int)pc_frame(big, 0, &head, &comp));
}

static size_t put16(unsigned char *p, unsigned int v)
{
	p[0] = (unsigned char)(v & 255);
	p[1] = (unsigned char)(v >> 8);
	return 2;
}

static size_t put32(unsigned char *p, uint32_t v)
{
	put16(p, v & 0xffff);
	put16(p + 2, v >> 16);
	return 4;
}

TEST(test_view_stream)
{
	struct pc_view v;
	unsigned char t[256];
	size_t n = 0;
	unsigned int c = 100;

	new_view(&v);

	// before the pass is accepted the view counts no ticks
	t[n++] = SV_REALTIME;
	n += put32(t + n, 12345);
	ASSERT_EQ_INT(0, pc_view_process(&v, t, n));
	ASSERT_EQ_INT(0, v.ticks);

	n = 0;
	t[n++] = SV_EXT;
	t[n++] = EXT_SV_AREA;
	n += put16(t + n, 5);
	t[n++] = PC_KIND_VIEWER;
	n += put16(t + n, 249);
	n += put16(t + n, 241);
	t[n++] = SV_SETORIGIN;
	n += put16(t + n, 249);
	n += put16(t + n, 241);
	t[n++] = SV_MAP11 | SV_MAPPOS | 1 | 8; // ground and flags at tile c
	n += put16(t + n, c);
	n += put32(t + n, 12000 | (12001u << 16));
	n += put16(t + n, 5); // flags: two bytes, as the first is not 0
	t[n++] = SV_MAP10 | SV_MAPNEXT | 1 | 4; // a character on tile c + 1
	n += put32(t + n, 26);
	n += put16(t + n, 327);
	t[n++] = 2; // dir
	t[n++] = 100; // health
	t[n++] = 0;
	t[n++] = 0;
	t[n++] = SV_NAME;
	n += put16(t + n, 327);
	t[n++] = 9; // level
	n += put16(t + n, 1);
	n += put16(t + n, 2);
	n += put16(t + n, 3);
	t[n++] = 0; // clan
	t[n++] = 0; // pk
	t[n++] = 5;
	memcpy(t + n, "Maren", 5);
	n += 5;
	t[n++] = SV_EXT; // another sub-code is skipped by its length
	t[n++] = 2;
	n += put16(t + n, 3);
	t[n++] = 1;
	t[n++] = 2;
	t[n++] = 3;
	ASSERT_EQ_INT(0, pc_view_process(&v, t, n));
	ASSERT_TRUE(v.accepted);
	ASSERT_EQ_INT(249, v.ax);
	ASSERT_EQ_INT(241, v.ay);
	ASSERT_EQ_INT(249, v.originx);
	ASSERT_EQ_INT(1, v.ticks);
	ASSERT_EQ_INT(12000, tmap[c].gsprite);
	ASSERT_EQ_INT(12001, tmap[c].gsprite2);
	ASSERT_EQ_INT(5, (int)tmap[c].flags);
	ASSERT_EQ_INT(26, (int)tmap[c + 1].csprite);
	ASSERT_EQ_INT(327, (int)tmap[c + 1].cn);
	ASSERT_EQ_INT(100, tmap[c + 1].health);
	ASSERT_TRUE(strcmp(tnames[327].name, "Maren") == 0);
	ASSERT_EQ_INT(9, tnames[327].level);

	// the next tick clears the character, ending with a one-byte command
	n = 0;
	t[n++] = SV_MAP10 | SV_MAPPOS | 8;
	n += put16(t + n, c + 1);
	t[n++] = SV_MAP10 | SV_MAPTHIS | 8;
	ASSERT_EQ_INT(0, pc_view_process(&v, t, n));
	ASSERT_EQ_INT(0, (int)tmap[c + 1].csprite);
	ASSERT_EQ_INT(2, v.ticks);

	// scrolling moves the tiles like the game map does
	t[0] = SV_SCROLL_RIGHT;
	ASSERT_EQ_INT(0, pc_view_process(&v, t, 1));
	ASSERT_EQ_INT(12000, tmap[c - 1].gsprite);

	// the server says goodbye
	t[0] = SV_EXIT;
	t[1] = 3;
	memcpy(t + 2, "bye", 3);
	ASSERT_EQ_INT(0, pc_view_process(&v, t, 5));
	ASSERT_TRUE(v.exited);
}

TEST(test_view_rejects)
{
	struct pc_view v;
	unsigned char t[16];

	new_view(&v);

	t[0] = SV_SETITEM; // a view never gets inventory
	ASSERT_EQ_INT(-1, pc_view_process(&v, t, 10));
	t[0] = SV_SERVER; // nor area changes
	ASSERT_EQ_INT(-1, pc_view_process(&v, t, 7));
	t[0] = SV_SETORIGIN; // cut off
	ASSERT_EQ_INT(-1, pc_view_process(&v, t, 3));
	t[0] = SV_MAP11 | SV_MAPPOS | 1; // cut off in the middle of its data
	put16(t + 1, 10);
	ASSERT_EQ_INT(-1, pc_view_process(&v, t, 5));
	t[0] = SV_MAP11 | SV_MAPPOS | 1; // a tile outside the map
	put16(t + 1, TTILES);
	put32(t + 3, 1);
	ASSERT_EQ_INT(-1, pc_view_process(&v, t, 7));
}

TEST(test_autotick)
{
	struct pc_view v;

	new_view(&v);
	tmap[5].csprite = 26;
	tmap[5].duration = 3;
	tmap[5].step = 1;
	tmap[6].duration = 3; // no character: untouched
	pc_view_autotick(&v);
	ASSERT_EQ_INT(2, tmap[5].step);
	pc_view_autotick(&v);
	ASSERT_EQ_INT(0, tmap[5].step);
	ASSERT_EQ_INT(0, tmap[6].step);
}

static struct pc_decide good(void)
{
	struct pc_decide d;

	memset(&d, 0, sizeof(d));
	d.open = d.accepted = 1;
	d.ticks = 40;
	d.last_tick = 10000;
	d.view_dist = d.main_dist = 40;
	d.hint_id = d.depart_id = 7;
	d.departed = 1;
	d.hint_port = d.server_port = 27586;
	return d;
}

TEST(test_decide)
{
	struct pc_decide d;

	d = good();
	ASSERT_EQ_INT(PC_TAKE, pc_decide(&d, 10040));
	ASSERT_EQ_INT(PC_TAKE, pc_decide(&d, 10000 + PC_STALE_MS));

	d = good();
	d.open = 0;
	ASSERT_EQ_INT(PC_NO_VIEW, pc_decide(&d, 10040));
	d = good();
	d.accepted = 0;
	ASSERT_EQ_INT(PC_NO_VIEW, pc_decide(&d, 10040));
	d = good();
	d.ticks = 0;
	ASSERT_EQ_INT(PC_NO_MAP, pc_decide(&d, 10040));
	d = good();
	ASSERT_EQ_INT(PC_STALE, pc_decide(&d, 10001 + PC_STALE_MS));

	// recall, /goto, death, a transport menu: no depart, the old way
	d = good();
	d.departed = 0;
	ASSERT_EQ_INT(PC_NOT_HINTED, pc_decide(&d, 10040));
	d = good();
	d.depart_id = 6; // a depart for an older hint
	ASSERT_EQ_INT(PC_NOT_HINTED, pc_decide(&d, 10040));

	d = good();
	d.server_port = 27587; // another mirror was picked at the door
	ASSERT_EQ_INT(PC_OTHER_SERVER, pc_decide(&d, 10040));
	d = good();
	d.main_dist = 25;
	ASSERT_EQ_INT(PC_OTHER_LAYOUT, pc_decide(&d, 10040));
}

// Aston's east exit at (253,241) leads to Cameron (7,23): Cameron's west
// side is drawn past Aston's east edge, the exit tile meeting the arrival
TEST(test_stitch)
{
	struct pc_stitch s;
	int d = (int)TDIST, w = d * 2 + 1;

	s.dist = d;
	s.main_ox = 234; // standing 19 tiles west of the exit
	s.main_oy = 241;
	s.view_ox = 7; // the view stands on the arrival spot
	s.view_oy = 23;
	s.dx = 7 - 253;
	s.dy = 23 - 241;

	// world (255,241) is past Aston's edge: Cameron (9,23)
	ASSERT_EQ_INT((9 - (7 - d)) + (23 - (23 - d)) * w, pc_stitch_tile(&s, 255 - (234 - d), 241 - (241 - d)));
	// world (254,241) is Aston's own last column, (100,241) well inside
	ASSERT_EQ_INT(-1, pc_stitch_tile(&s, 254 - (234 - d), 241 - (241 - d)));
	ASSERT_EQ_INT(-1, pc_stitch_tile(&s, 200 - (234 - d), 241 - (241 - d)));
	// past the edge but further than the view reaches
	s.main_ox = 254;
	s.view_ox = 7 - 30;
	ASSERT_EQ_INT(-1, pc_stitch_tile(&s, 2 * d, d));

	// standing on the exit, the centre tile is the view's centre
	s.main_ox = 253;
	s.view_ox = 7;
	ASSERT_EQ_INT(-1, pc_stitch_tile(&s, d, d)); // (but it is inside Aston)
	ASSERT_EQ_INT((d + 2) + d * w, pc_stitch_tile(&s, d + 2, d)); // world 255 -> Cameron 9
}

// The paired Aston/Cameron seam: Aston 251,240 is Cameron 4,22 (offset
// -247,-218). Taking over, the view may be centred a few tiles off the
// arrival; clicking past Aston's edge walks to the exit, then on.
TEST(test_seam)
{
	struct pc_stitch s;
	int d = (int)TDIST, w = d * 2 + 1, wx, wy, nx, ny;

	// the view centred on Cameron 4,26, the player arriving at 4,22: game
	// tile (x, y) is view tile (x, y - 4)
	ASSERT_EQ_INT(d + (d - 4) * w, pc_shift_tile(d, d, d, 0, -4));
	ASSERT_EQ_INT(-1, pc_shift_tile(d, d, 2, 0, -4)); // the view doesn't reach that far
	ASSERT_EQ_INT(5 + 6 * w, pc_shift_tile(d, 5, 6, 0, 0));
	ASSERT_EQ_INT(-1, pc_shift_tile(d, w - 1, 0, 1, 0));

	s.dist = d;
	s.main_ox = 248; // in Aston, 3 tiles west of the exit
	s.main_oy = 240;
	s.view_ox = 4; // the view on the mirrored spot of the exit
	s.view_oy = 22;
	s.dx = -247;
	s.dy = -218;

	// a click on Aston 258,245 (past the edge): walk to the exit, then to Cameron 11,27
	ASSERT_TRUE(pc_click_through(&s, 258, 245, 251, 240, &wx, &wy, &nx, &ny));
	ASSERT_EQ_INT(251, wx);
	ASSERT_EQ_INT(240, wy);
	ASSERT_EQ_INT(11, nx);
	ASSERT_EQ_INT(27, ny);
	// a click in Aston itself is a normal walk
	ASSERT_FALSE(pc_click_through(&s, 254, 245, 251, 240, &wx, &wy, &nx, &ny));
	ASSERT_FALSE(pc_click_through(&s, 240, 240, 251, 240, &wx, &wy, &nx, &ny));
	// past the edge but beyond what the view shows
	s.view_ox = 4 - 60;
	ASSERT_FALSE(pc_click_through(&s, 258, 245, 251, 240, &wx, &wy, &nx, &ny));
}

TEST_MAIN(test_messages(); test_stitch(); test_seam(); test_login(); test_frame(); test_view_stream();
    test_view_rejects(); test_autotick(); test_decide();)
