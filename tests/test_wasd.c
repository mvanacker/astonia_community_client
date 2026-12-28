/*
 * Tests for WASD movement (src/gui/wasd.c): which way the keys walk on the
 * isometric map, when moves are sent, and moving old action keys off WASD.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "test.h"
#include "../src/gui/wasd.h"

TEST(test_directions)
{
	int dx, dy;

	// W is up on screen: map (-1,-1). S down (+1,+1), A left (-1,+1), D right (+1,-1).
	ASSERT_TRUE(wasd_dir(1, 0, 0, 0, &dx, &dy));
	ASSERT_EQ_INT(-1, dx);
	ASSERT_EQ_INT(-1, dy);
	wasd_dir(0, 0, 1, 0, &dx, &dy);
	ASSERT_EQ_INT(1, dx);
	ASSERT_EQ_INT(1, dy);
	wasd_dir(0, 1, 0, 0, &dx, &dy);
	ASSERT_EQ_INT(-1, dx);
	ASSERT_EQ_INT(1, dy);
	wasd_dir(0, 0, 0, 1, &dx, &dy);
	ASSERT_EQ_INT(1, dx);
	ASSERT_EQ_INT(-1, dy);

	// W+D is up-right on screen: straight along the map's -y axis
	wasd_dir(1, 0, 0, 1, &dx, &dy);
	ASSERT_EQ_INT(0, dx);
	ASSERT_EQ_INT(-1, dy);
	// W+A up-left: -x
	wasd_dir(1, 1, 0, 0, &dx, &dy);
	ASSERT_EQ_INT(-1, dx);
	ASSERT_EQ_INT(0, dy);

	// nothing held, or opposite keys cancel
	ASSERT_FALSE(wasd_dir(0, 0, 0, 0, &dx, &dy));
	ASSERT_FALSE(wasd_dir(1, 0, 1, 0, &dx, &dy));
	ASSERT_FALSE(wasd_dir(1, 1, 1, 1, &dx, &dy));
}

TEST(test_orders)
{
	struct wasd_state st;
	int tx = 0, ty = 0, i, sent;

	memset(&st, 0, sizeof(st));

	// nothing held: nothing sent
	ASSERT_EQ_INT(WASD_NONE, wasd_update(&st, 0, 0, 0, 0, 100, 100, &tx, &ty));

	// press D: walk two tiles ahead
	ASSERT_EQ_INT(WASD_MOVE, wasd_update(&st, 0, 0, 0, 1, 100, 100, &tx, &ty));
	ASSERT_EQ_INT(102, tx);
	ASSERT_EQ_INT(98, ty);

	// held, character hasn't moved yet: no repeat every tick
	ASSERT_EQ_INT(WASD_NONE, wasd_update(&st, 0, 0, 0, 1, 100, 100, &tx, &ty));

	// one step done: the target moves along
	ASSERT_EQ_INT(WASD_MOVE, wasd_update(&st, 0, 0, 0, 1, 101, 99, &tx, &ty));
	ASSERT_EQ_INT(103, tx);
	ASSERT_EQ_INT(97, ty);

	// turn (add W): new direction at once
	ASSERT_EQ_INT(WASD_MOVE, wasd_update(&st, 1, 0, 0, 1, 101, 99, &tx, &ty));
	ASSERT_EQ_INT(101, tx);
	ASSERT_EQ_INT(97, ty);

	// blocked (position never changes): the order is repeated now and then, not every tick
	sent = 0;
	for (i = 0; i < 48; i++) {
		if (wasd_update(&st, 1, 0, 0, 1, 101, 99, &tx, &ty) == WASD_MOVE) {
			sent++;
		}
	}
	ASSERT_IN_RANGE(sent, 2, 5);

	// release: stop once, then nothing
	ASSERT_EQ_INT(WASD_STOP, wasd_update(&st, 0, 0, 0, 0, 101, 99, &tx, &ty));
	ASSERT_EQ_INT(WASD_NONE, wasd_update(&st, 0, 0, 0, 0, 101, 99, &tx, &ty));
}

TEST(test_bindings)
{
	// the old 3.5 defaults: Attack a, Fireball s, Lightning Ball d; self-cast Lightning Ball w
	char row0[14] = {'a', 's', 'd', ' ', ' ', ' ', ' ', 'b', ' ', ' ', ' ', 'g', ' ', 'l'};
	char row1[14] = {' ', 'q', 'w', 'e', 'r', 't', 'z', 'u', 'i', 'o', 'p', ' ', 'm', ' '};

	ASSERT_EQ_INT(4, wasd_fix_bindings(row0, row1, 14));
	ASSERT_EQ_INT('f', row0[0]);
	ASSERT_EQ_INT('c', row0[1]);
	ASSERT_EQ_INT('v', row0[2]);
	ASSERT_EQ_INT('x', row1[2]);
	ASSERT_EQ_INT('b', row0[7]); // others untouched
	ASSERT_EQ_INT('q', row1[1]);

	// already fixed: no change
	ASSERT_EQ_INT(0, wasd_fix_bindings(row0, row1, 14));

	// a player who bound Heal to s and already uses f elsewhere
	{
		char r0[14] = {'a', ' ', ' ', ' ', ' ', ' ', ' ', 's', ' ', ' ', ' ', 'f', ' ', 'l'};
		char r1[14] = {' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '};

		ASSERT_EQ_INT(2, wasd_fix_bindings(r0, r1, 14));
		ASSERT_EQ_INT('-', r0[0]); // f is taken: Attack left unbound
		ASSERT_EQ_INT('-', r0[7]); // no replacement for Heal
		ASSERT_EQ_INT('f', r0[11]);
	}
}

TEST(test_hold)
{
	struct hold_state st;
	int i, sent = 0;

	memset(&st, 0, sizeof(st));

	// a click (held a few ticks) sends nothing extra: the release walks, as before
	for (i = 0; i < HOLD_DELAY - 1; i++) {
		ASSERT_EQ_INT(0, hold_update(&st, 1, 110, 100, 100, 100));
	}
	ASSERT_EQ_INT(0, hold_update(&st, 0, 110, 100, 100, 100));

	// held long enough: walk toward the cursor
	for (i = 0; i < HOLD_DELAY - 1; i++) {
		hold_update(&st, 1, 110, 100, 100, 100);
	}
	ASSERT_EQ_INT(1, hold_update(&st, 1, 110, 100, 100, 100));
	// same cursor, same spot: not every tick
	ASSERT_EQ_INT(0, hold_update(&st, 1, 110, 100, 100, 100));
	// cursor moved: follow it at once
	ASSERT_EQ_INT(1, hold_update(&st, 1, 110, 104, 100, 100));
	// character stepped: send again so the walk goes on
	ASSERT_EQ_INT(1, hold_update(&st, 1, 110, 104, 101, 100));
	// cursor on the character itself: nothing
	ASSERT_EQ_INT(0, hold_update(&st, 1, 101, 100, 101, 100));

	// stuck in place: repeated now and then
	for (i = 0; i < 48; i++) {
		sent += hold_update(&st, 1, 110, 104, 101, 100);
	}
	ASSERT_IN_RANGE(sent, 2, 5);
}

TEST(test_turn_mid_step)
{
	struct wasd_state st = {0};
	int bx, by, tx, ty, dx, dy, i;

	// standing still: the step ends where the character stands
	wasd_step_end(0, 0, 6, 50, 50, &bx, &by);
	ASSERT_EQ_INT(50, bx);
	ASSERT_EQ_INT(50, by);

	// every walking direction ends one tile along the map direction its
	// screen delta points to (screen up, dir 6, is map -1,-1 like W)
	{
		static const int want[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
		for (i = 0; i < 8; i++) {
			wasd_step_end(1, 8, i + 1, 50, 50, &bx, &by);
			ASSERT_EQ_INT(50 + want[i][0], bx);
			ASSERT_EQ_INT(50 + want[i][1], by);
		}
	}
	wasd_step_end(1, 8, 9, 50, 50, &bx, &by); // no such direction
	ASSERT_EQ_INT(50, bx);

	// the reported case: walking up with W (dir 6) from (50,50), D joins mid-step
	ASSERT_EQ_INT(WASD_MOVE, wasd_update(&st, 1, 0, 0, 0, 50, 50, &tx, &ty));
	wasd_step_end(1, 8, 6, 50, 50, &bx, &by); // half way to (49,49)
	ASSERT_EQ_INT(WASD_MOVE, wasd_update(&st, 1, 0, 0, 1, bx, by, &tx, &ty));
	wasd_dir(1, 0, 0, 1, &dx, &dy);
	// the new target lies straight along W+D from the tile being stepped onto,
	// so the server never has to step sideways back to (50,50)'s line
	ASSERT_EQ_INT(49 + dx * WASD_AHEAD, tx);
	ASSERT_EQ_INT(49 + dy * WASD_AHEAD, ty);
}

TEST_MAIN(test_directions(); test_orders(); test_bindings(); test_hold(); test_turn_mid_step();)
