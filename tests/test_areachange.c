/*
 * Tests for smooth area transitions (src/client/areachange.c): the phases
 * from SV_SERVER to the end of the cross-fade, the fade's opacity over time,
 * dropping input while the old picture is shown, and the fallbacks.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "test.h"
#include "../src/client/areachange.h"

// SV_SERVER at t=1000, login done at 1200, then ticks every 42 ms
static void run_to_fade(struct areachange *ac, uint64_t *now)
{
	int i;

	memset(ac, 0, sizeof(*ac));
	areachange_begin(ac, 1000);
	areachange_logindone(ac);
	*now = 1200;
	for (i = 0; i < AC_LOAD_TICKS; i++) {
		areachange_tick(ac, *now);
		if (i < AC_LOAD_TICKS - 1) {
			*now += 42;
		}
	}
}

TEST(test_phases)
{
	struct areachange ac;
	int i;

	memset(&ac, 0, sizeof(ac));
	ASSERT_EQ_INT(AC_IDLE, areachange_update(&ac, 0));
	ASSERT_EQ_INT(0, areachange_alpha(&ac, 0));
	ASSERT_FALSE(areachange_blocks_input(&ac));

	// SV_SERVER: the old picture is to be captured and shown in full
	areachange_begin(&ac, 1000);
	ASSERT_EQ_INT(AC_WAIT, areachange_update(&ac, 1010));
	ASSERT_TRUE(ac.snapshot);
	ASSERT_EQ_INT(255, areachange_alpha(&ac, 1010));
	ASSERT_TRUE(areachange_blocks_input(&ac));

	// ticks before the login don't count (old area's last ticks, or none)
	areachange_tick(&ac, 1100);
	ASSERT_EQ_INT(AC_WAIT, areachange_update(&ac, 1100));

	// SV_LOGINDONE: the new area runs hidden for AC_LOAD_TICKS ticks
	areachange_logindone(&ac);
	ASSERT_EQ_INT(AC_LOAD, areachange_update(&ac, 1200));
	ASSERT_EQ_INT(255, areachange_alpha(&ac, 1200));
	ASSERT_TRUE(areachange_blocks_input(&ac));
	for (i = 0; i < AC_LOAD_TICKS - 1; i++) {
		areachange_tick(&ac, 1200 + 42 * (uint64_t)i);
		ASSERT_EQ_INT(AC_LOAD, areachange_update(&ac, 1200 + 42 * (uint64_t)i));
	}
	areachange_tick(&ac, 1300);
	ASSERT_EQ_INT(AC_FADE, areachange_update(&ac, 1300));
	ASSERT_FALSE(areachange_blocks_input(&ac)); // the new area is visible: play

	// a second SV_LOGINDONE (should not happen) changes nothing
	areachange_logindone(&ac);
	ASSERT_EQ_INT(AC_FADE, areachange_update(&ac, 1300));

	// fade over: back to normal
	ASSERT_EQ_INT(AC_IDLE, areachange_update(&ac, 1300 + AC_FADE_MS));
	ASSERT_EQ_INT(0, areachange_alpha(&ac, 1300 + AC_FADE_MS));
}

TEST(test_fade_alpha)
{
	struct areachange ac;
	uint64_t now;
	int a, last = 256;
	uint64_t t;

	run_to_fade(&ac, &now);
	ASSERT_EQ_INT(AC_FADE, ac.phase);
	ASSERT_EQ_INT(255, areachange_alpha(&ac, now));
	ASSERT_EQ_INT(128, areachange_alpha(&ac, now + AC_FADE_MS / 2)); // half way: half transparent
	ASSERT_EQ_INT(0, areachange_alpha(&ac, now + AC_FADE_MS));
	ASSERT_EQ_INT(0, areachange_alpha(&ac, now + 10 * AC_FADE_MS));

	// falls steadily, never rises
	for (t = 0; t <= AC_FADE_MS; t += 7) {
		a = areachange_alpha(&ac, now + t);
		ASSERT_TRUE(a >= 0 && a <= 255);
		ASSERT_TRUE(a <= last);
		last = a;
	}
}

TEST(test_timeout)
{
	struct areachange ac;

	// the new area never answers: give up after AC_TIMEOUT_MS
	memset(&ac, 0, sizeof(ac));
	areachange_begin(&ac, 1000);
	ASSERT_EQ_INT(AC_WAIT, areachange_update(&ac, 1000 + AC_TIMEOUT_MS - 1));
	ASSERT_EQ_INT(AC_IDLE, areachange_update(&ac, 1000 + AC_TIMEOUT_MS));
	ASSERT_EQ_INT(0, areachange_alpha(&ac, 1000 + AC_TIMEOUT_MS));
	ASSERT_FALSE(areachange_blocks_input(&ac));
	ASSERT_FALSE(ac.snapshot);

	// a late login after the timeout doesn't bring the old picture back
	areachange_logindone(&ac);
	areachange_tick(&ac, 7000);
	ASSERT_EQ_INT(AC_IDLE, areachange_update(&ac, 7000));

	// logged in, but no ticks come: also gives up
	areachange_begin(&ac, 10000);
	areachange_logindone(&ac);
	ASSERT_EQ_INT(AC_LOAD, areachange_update(&ac, 10000 + AC_TIMEOUT_MS - 1));
	ASSERT_EQ_INT(AC_IDLE, areachange_update(&ac, 10000 + AC_TIMEOUT_MS));
}

TEST(test_cancel_and_restart)
{
	struct areachange ac;
	uint64_t now;

	// no picture could be taken, or the server refused the login
	memset(&ac, 0, sizeof(ac));
	areachange_begin(&ac, 1000);
	areachange_cancel(&ac);
	ASSERT_EQ_INT(AC_IDLE, areachange_update(&ac, 1001));
	ASSERT_FALSE(areachange_blocks_input(&ac));
	ASSERT_EQ_INT(0, areachange_alpha(&ac, 1001));

	// another area change during the fade starts over with a new picture
	run_to_fade(&ac, &now);
	areachange_begin(&ac, now + 100);
	ASSERT_EQ_INT(AC_WAIT, areachange_update(&ac, now + 100));
	ASSERT_TRUE(ac.snapshot);
	ASSERT_EQ_INT(255, areachange_alpha(&ac, now + 100));
	ASSERT_TRUE(areachange_blocks_input(&ac));
	// and its timeout counts from the new start
	ASSERT_EQ_INT(AC_WAIT, areachange_update(&ac, now + 100 + AC_TIMEOUT_MS - 1));
}

TEST_MAIN(test_phases(); test_fade_alpha(); test_timeout(); test_cancel_and_restart();)
