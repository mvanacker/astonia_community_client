/*
 * Item impact (Astonia 4): the tooltip block that shows what equipping the
 * hovered item would do to damage per second dealt and taken. The server
 * computes the numbers (EXT_SV_ITEMIMPACT, see the server's
 * docs/protocol.md); this file parses, caches and formats them. Pure logic,
 * no SDL; tests/test_itemimpact.c. The glue is in hover.c.
 */
#ifndef GUI_ITEMIMPACT_H
#define GUI_ITEMIMPACT_H

#include <stddef.h>

#define ITEMIMPACT_CURSOR 255 // request slot: the item on the mouse cursor

#define ITEMIMPACT_OK     0 // numbers follow
#define ITEMIMPACT_NOREQ  1 // numbers follow, requirements not met yet
#define ITEMIMPACT_NOWEAR 2 // can't be worn, no numbers
#define ITEMIMPACT_EMPTY  3 // nothing there, no numbers

#define ITEMIMPACT_ONE  1 // situation: one monster of your level
#define ITEMIMPACT_PACK 2 // situation: a pack of monsters of your level
#define ITEMIMPACT_PVP  3 // situation: a player like you

#define ITEMIMPACT_MAXROWS  3
#define ITEMIMPACT_SLOTS    256 // cache entries, by slot byte
#define ITEMIMPACT_RETRY    48 // ticks before asking again when no answer came (2 s)
#define ITEMIMPACT_LIFETIME 240 // ticks an answer is shown before it is refreshed (10 s)
#define ITEMIMPACT_LINELEN  96

struct itemimpact_row {
	int situation, enemies;
	int dealt_now, dealt_new, taken_now, taken_new; // 1000 = 1 HP per second
};

struct itemimpact {
	int slot, tag, status, level, count;
	struct itemimpact_row row[ITEMIMPACT_MAXROWS];
};

// Parse an EXT_SV_ITEMIMPACT payload. Returns 1 if well-formed.
int itemimpact_parse(const unsigned char *p, size_t len, struct itemimpact *out);

// The EXT_CL_ITEMIMPACT payload for slot with tag: always 2 bytes.
size_t itemimpact_request(int slot, int tag, unsigned char *buf);

// One line for a row, e.g. "1 target: DPS 12.4 -> 15.1 (+22%), taken 6.0 -> 5.2".
void itemimpact_format_row(const struct itemimpact_row *r, char *buf, size_t size);

// The tooltip lines for an answer (header first); removing = the item is
// worn, so the numbers are for taking it off. Returns the number of lines.
int itemimpact_lines(const struct itemimpact *ii, int removing, char lines[][ITEMIMPACT_LINELEN], int max);

struct itemimpact_entry {
	int have; // data holds a current answer
	unsigned int answered; // tick it arrived
	int asked; // a question is out
	unsigned int asked_at; // tick it was sent
	int asked_tag; // generation it was sent in
	struct itemimpact data;
};

struct itemimpact_cache {
	int tag; // current generation: answers with another tag are stale
	struct itemimpact_entry e[ITEMIMPACT_SLOTS];
};

// Forget every answer (the inventory or the character's values changed).
void itemimpact_invalidate(struct itemimpact_cache *c);

// Should we ask about slot now? If so, records the question and returns 1
// with *tag set to the tag to send.
int itemimpact_want(struct itemimpact_cache *c, int slot, unsigned int now, int *tag);

// Store an answer. Returns 1 if it was current and stored.
int itemimpact_store(struct itemimpact_cache *c, const struct itemimpact *ii, unsigned int now);

// The current answer for slot, or NULL.
const struct itemimpact *itemimpact_get(const struct itemimpact_cache *c, int slot);

#endif
