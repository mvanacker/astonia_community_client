/*
 * Tests for the Astonia 4 action bar model (src/gui/actionbar.c): keys and
 * layers, the shown slots, defaults, assigning and saving.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "test.h"
#include "../src/gui/actionbar.h"

TEST(test_keys_and_layers)
{
	ASSERT_EQ_INT(0, bar_key_index('q'));
	ASSERT_EQ_INT(1, bar_key_index('e'));
	ASSERT_EQ_INT(2, bar_key_index('r'));
	ASSERT_EQ_INT(3, bar_key_index('f'));
	ASSERT_EQ_INT(0, bar_key_index('Q')); // Shift+Q may arrive as a capital
	ASSERT_EQ_INT(3, bar_key_index('F'));
	ASSERT_EQ_INT(-1, bar_key_index('w')); // movement, not the bar
	ASSERT_EQ_INT(-1, bar_key_index('x'));

	ASSERT_EQ_INT(0, bar_layer(0, 0));
	ASSERT_EQ_INT(1, bar_layer(1, 0));
	ASSERT_EQ_INT(2, bar_layer(0, 1));
	ASSERT_EQ_INT(3, bar_layer(1, 1));

	// sixteen distinct key slots, then the mouse
	ASSERT_EQ_INT(0, bar_key_slot('q', 0, 0));
	ASSERT_EQ_INT(7, bar_key_slot('f', 1, 0));
	ASSERT_EQ_INT(9, bar_key_slot('e', 0, 1));
	ASSERT_EQ_INT(15, bar_key_slot('f', 1, 1));
	ASSERT_EQ_INT(-1, bar_key_slot('a', 1, 1));
	ASSERT_EQ_INT(16, bar_mouse_slot(BAR_MOUSE_LEFT));
	ASSERT_EQ_INT(18, bar_mouse_slot(BAR_MOUSE_MIDDLE));
	ASSERT_EQ_INT(-1, bar_mouse_slot(3));
}

TEST(test_shown)
{
	// with Shift held the bar shows the Shift layer's keys, then the mouse slots
	ASSERT_EQ_INT(4, bar_shown_slot(0, 1));
	ASSERT_EQ_INT(7, bar_shown_slot(3, 1));
	ASSERT_EQ_INT(16, bar_shown_slot(4, 1));
	ASSERT_EQ_INT(18, bar_shown_slot(6, 3));
	ASSERT_EQ_INT(-1, bar_shown_slot(7, 0));
	ASSERT_EQ_INT(-1, bar_shown_slot(0, 4));
}

TEST(test_defaults)
{
	int bar[BAR_SLOTS], i, j, seen;

	bar_defaults(bar);
	ASSERT_EQ_INT(0, bar[bar_key_slot('q', 0, 0)]); // attack on Q
	ASSERT_EQ_INT(103, bar[bar_key_slot('q', 1, 0)]); // flash on Shift+Q
	ASSERT_EQ_INT(BAR_DEFAULT, bar[bar_mouse_slot(BAR_MOUSE_LEFT)]);
	ASSERT_EQ_INT(BAR_DEFAULT, bar[bar_mouse_slot(BAR_MOUSE_RIGHT)]);
	ASSERT_EQ_INT(BAR_DEFAULT, bar[bar_mouse_slot(BAR_MOUSE_MIDDLE)]);

	// every key slot holds a valid action, and no action is on two keys
	for (i = 0; i < BAR_KEYS * BAR_LAYERS; i++) {
		ASSERT_TRUE(bar_valid_code(bar[i], i));
		ASSERT_TRUE(bar[i] >= 0);
		seen = 0;
		for (j = 0; j < BAR_KEYS * BAR_LAYERS; j++) {
			seen += bar[j] == bar[i];
		}
		ASSERT_EQ_INT(1, seen);
	}
}

TEST(test_assign)
{
	int bar[BAR_SLOTS];

	bar_defaults(bar);
	ASSERT_TRUE(bar_assign(bar, bar_key_slot('r', 0, 0), 104)); // freeze on R
	ASSERT_EQ_INT(104, bar[2]);
	ASSERT_TRUE(bar_assign(bar, bar_mouse_slot(BAR_MOUSE_MIDDLE), 1)); // fireball on the middle button
	ASSERT_TRUE(bar_assign(bar, 3, BAR_EMPTY));

	ASSERT_FALSE(bar_assign(bar, 0, 55)); // no such action
	ASSERT_FALSE(bar_assign(bar, 0, 112 + 100)); // nor this
	ASSERT_FALSE(bar_assign(bar, 0, BAR_DEFAULT)); // "default" only exists for mouse buttons
	ASSERT_FALSE(bar_assign(bar, BAR_SLOTS, 0));
	ASSERT_EQ_INT(0, bar[0]);
}

TEST(test_save_load)
{
	int bar[BAR_SLOTS], back[BAR_SLOTS], i;
	unsigned char buf[BAR_SAVE_SIZE];

	bar_defaults(bar);
	bar_assign(bar, 5, 13);
	bar_assign(bar, bar_mouse_slot(BAR_MOUSE_RIGHT), 7);
	bar_save(bar, buf);

	memset(back, 0, sizeof(back));
	ASSERT_TRUE(bar_load(back, buf, sizeof(buf)));
	for (i = 0; i < BAR_SLOTS; i++) {
		ASSERT_EQ_INT(bar[i], back[i]);
	}

	// an options file from before the bar has no block: keep the defaults
	bar_defaults(back);
	ASSERT_FALSE(bar_load(back, buf, 3));
	ASSERT_EQ_INT(0, back[0]);

	// a damaged block is refused as a whole
	buf[8] = 77;
	ASSERT_FALSE(bar_load(back, buf, sizeof(buf)));
	ASSERT_EQ_INT(0, back[0]);
	buf[8] = 0;
	buf[4] = 2; // another version
	ASSERT_FALSE(bar_load(back, buf, sizeof(buf)));
}

TEST_MAIN(test_keys_and_layers(); test_shown(); test_defaults(); test_assign(); test_save_load();)
