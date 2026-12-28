/*
 * Astonia 4 action bar model, see actionbar.h.
 */
#include <string.h>

#include "gui/actionbar.h"

// Codes in the order the slot picker and the spell book list them. Uses the
// ACTION_ numbers from gui_private.h: 0 attack, 1 fireball, 2 lightning ball,
// 3 flash, 4 freeze, 5 magic shield, 6 bless, 7 heal, 8 warcry, 9 pulse,
// 10 fire ring, 11 take/use/give/drop, 12 map, 13 look; +100 = self/map tile.
const int bar_abilities[] = {0, 1, 101, 2, 102, 103, 104, 105, 6, 106, 7, 107, 108, 109, 110, 11, 13, 112};
const int bar_nabilities = (int)(sizeof(bar_abilities) / sizeof(bar_abilities[0]));

// Q E R F -> 0..3, anything else -1.
int bar_key_index(int key)
{
	if (key >= 'A' && key <= 'Z') {
		key += 'a' - 'A'; // Shift may come through as a capital
	}
	switch (key) {
	case 'q':
		return 0;
	case 'e':
		return 1;
	case 'r':
		return 2;
	case 'f':
		return 3;
	default:
		return -1;
	}
}

int bar_layer(int shift, int alt)
{
	return (shift ? 1 : 0) + (alt ? 2 : 0);
}

// Slot a key press uses with the modifiers held, or -1 if it is no bar key.
int bar_key_slot(int key, int shift, int alt)
{
	int k = bar_key_index(key);

	if (k < 0) {
		return -1;
	}
	return bar_layer(shift, alt) * BAR_KEYS + k;
}

int bar_mouse_slot(int button)
{
	if (button < 0 || button >= BAR_MOUSE) {
		return -1;
	}
	return BAR_KEYS * BAR_LAYERS + button;
}

// Slot shown at position 0..BAR_SHOWN-1 while a layer is held.
int bar_shown_slot(int shown, int layer)
{
	if (shown < 0 || shown >= BAR_SHOWN || layer < 0 || layer >= BAR_LAYERS) {
		return -1;
	}
	if (shown < BAR_KEYS) {
		return layer * BAR_KEYS + shown;
	}
	return bar_mouse_slot(shown - BAR_KEYS);
}

// May code be put in slot? (Whether the character has the skill is checked
// when drawing and using, not here: a bar outlives a respec.)
int bar_valid_code(int code, int slot)
{
	int i;

	if (slot < 0 || slot >= BAR_SLOTS) {
		return 0;
	}
	if (code == BAR_EMPTY) {
		return 1;
	}
	if (code == BAR_DEFAULT) {
		return slot >= BAR_KEYS * BAR_LAYERS;
	}
	for (i = 0; i < bar_nabilities; i++) {
		if (bar_abilities[i] == code) {
			return 1;
		}
	}
	return 0;
}

// Every action on some key: plain for the everyday ones, Shift for self
// spells, Alt for the rest of the casting, Shift+Alt for tools. The left and
// mouse buttons keep doing what they did.
void bar_defaults(int *bar)
{
	static const int keys[BAR_KEYS * BAR_LAYERS] = {
	    0,
	    1,
	    2,
	    7, // Q attack, E fireball, R lightning ball, F heal (aimed)
	    103,
	    104,
	    105,
	    108, // Shift: flash, freeze, magic shield, warcry
	    106,
	    107,
	    110,
	    101, // Alt: bless self, heal self, fire ring, fireball at tile
	    102,
	    11,
	    13,
	    112, // Shift+Alt: lightning ball at tile, take/use, look, map
	};

	memcpy(bar, keys, sizeof(keys));
	bar[bar_mouse_slot(BAR_MOUSE_LEFT)] = BAR_DEFAULT;
	bar[bar_mouse_slot(BAR_MOUSE_RIGHT)] = BAR_DEFAULT;
	bar[bar_mouse_slot(BAR_MOUSE_MIDDLE)] = BAR_DEFAULT;
}

int bar_assign(int *bar, int slot, int code)
{
	if (!bar_valid_code(code, slot)) {
		return 0;
	}
	bar[slot] = code;
	return 1;
}

// Saved form: "A4AB", version 1, then BAR_SLOTS codes, all little-endian.
static void put32(unsigned char *p, int v)
{
	unsigned int u = (unsigned int)v;

	p[0] = (unsigned char)(u & 255);
	p[1] = (unsigned char)((u >> 8) & 255);
	p[2] = (unsigned char)((u >> 16) & 255);
	p[3] = (unsigned char)((u >> 24) & 255);
}

static int get32(const unsigned char *p)
{
	return (
	    int)((unsigned int)p[0] | ((unsigned int)p[1] << 8) | ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24));
}

void bar_save(const int *bar, unsigned char *buf)
{
	int i;

	memcpy(buf, "A4AB", 4);
	put32(buf + 4, 1);
	for (i = 0; i < BAR_SLOTS; i++) {
		put32(buf + 8 + 4 * i, bar[i]);
	}
}

// Fills bar from a saved block; returns 0 (and leaves bar alone) if the
// block is missing, of another version or holds a code that isn't valid.
int bar_load(int *bar, const unsigned char *buf, size_t len)
{
	int tmp[BAR_SLOTS], i;

	if (len < BAR_SAVE_SIZE || memcmp(buf, "A4AB", 4) || get32(buf + 4) != 1) {
		return 0;
	}
	for (i = 0; i < BAR_SLOTS; i++) {
		tmp[i] = get32(buf + 8 + 4 * i);
		if (!bar_valid_code(tmp[i], i)) {
			return 0;
		}
	}
	memcpy(bar, tmp, sizeof(tmp));
	return 1;
}
