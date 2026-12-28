/*
 * Astonia 4 action bar: four keys (Q, E, R, F), each with four layers (none,
 * Shift, Alt, Shift+Alt), plus three mouse slots (left, right, middle).
 * A slot holds an action code: an ACTION_ number for the version aimed at a
 * character (or with no target), 100 + ACTION_ number for the version aimed
 * at yourself or a map tile, as in the old action rows. This file is the
 * model only (no SDL), so it can be unit tested; display.c draws it and
 * context.c runs the actions.
 */
#ifndef GUI_ACTIONBAR_H
#define GUI_ACTIONBAR_H

#include <stddef.h>

#define BAR_KEYS   4
#define BAR_LAYERS 4
#define BAR_MOUSE  3
#define BAR_SLOTS  (BAR_KEYS * BAR_LAYERS + BAR_MOUSE)

#define BAR_EMPTY   (-1)
#define BAR_DEFAULT (-2) // mouse slots only: what the button did before (walk/attack/use, look)

#define BAR_MOUSE_LEFT   0
#define BAR_MOUSE_RIGHT  1
#define BAR_MOUSE_MIDDLE 2

#define BAR_SHOWN 7 // slots on screen at once: the 4 keys of the held layer, then the 3 mouse slots

#define BAR_SAVE_SIZE (8 + 4 * BAR_SLOTS)

extern const int bar_abilities[];
extern const int bar_nabilities;

int bar_key_index(int key);
int bar_layer(int shift, int alt);
int bar_key_slot(int key, int shift, int alt);
int bar_mouse_slot(int button);
int bar_shown_slot(int shown, int layer);
int bar_valid_code(int code, int slot);
void bar_defaults(int *bar);
int bar_assign(int *bar, int slot, int code);
void bar_save(const int *bar, unsigned char *buf);
int bar_load(int *bar, const unsigned char *buf, size_t len);

// The client's bar (display.c)
void actionbar_reset(void);
void actionbar_save(unsigned char *buf);
void actionbar_load(const unsigned char *buf, size_t len);
int actionbar_code(int slot);
int actionbar_usable(int code);
int actionbar_button_shown(int btn);
void actionbar_open_picker(int btn);
void actionbar_toggle_book(void);
void actionbar_close(void);
int actionbar_mouse(int what);

#endif
