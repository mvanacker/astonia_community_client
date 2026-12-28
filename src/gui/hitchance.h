/*
 * Hit chance on hover (Astonia 4): the server's EXT_SV_HITCHANCE answers
 * (docs/protocol.md in the server repo), a small cache per character, when
 * to ask again, and the label text. Pure, no SDL (tests/test_hitchance.c);
 * the drawing and sending glue is in hitchance_display.c.
 */
#ifndef GUI_HITCHANCE_H
#define GUI_HITCHANCE_H

#include <stddef.h>
#include <stdint.h>

#define HITCHANCE_WIRE_LEN 22
#define HITCHANCE_CACHE    16

#define HITCHANCE_ASK_GAP   250 // ms between two requests at most (4 per second)
#define HITCHANCE_REFRESH   1000 // ms: ask again while the same character stays hovered
#define HITCHANCE_DETAIL_MS 600 // ms of hover before the modifier line shows

// modifiers in wire order, each as its effect on the difference (+ helps you)
enum { HC_POSITION, HC_DARK_YOU, HC_DARK_THEM, HC_TERRAIN_YOU, HC_TERRAIN_THEM, HC_DEMON, HC_MODS };

struct hitchance_info {
	int cn;
	int shown; // 0: no chance for this character (can't see it, may not attack it)
	int percent;
	int offense, defense;
	int mod[HC_MODS];
	int diff;
};

struct hitchance_asker {
	int last_cn; // character of the last request
	uint64_t last_ask; // time of the last request
	int asked; // any request sent yet
};

// Parse an EXT_SV_HITCHANCE payload; returns 0 if it is too short.
int hitchance_parse(const unsigned char *data, size_t len, struct hitchance_info *out);

// Cache of the latest answer per character.
void hitchance_store(const struct hitchance_info *info);
const struct hitchance_info *hitchance_lookup(int cn);
void hitchance_clear(void);

// Should we ask about cn now (hovered character, 0 for none, self excluded
// by the caller)? Updates the asker when it says yes.
int hitchance_should_ask(struct hitchance_asker *a, int cn, uint64_t now);

// "Hit 64%"; returns 0 (empty buf) if nothing should show.
int hitchance_label(const struct hitchance_info *info, char *buf, size_t size);

// Modifier line, e.g. "skill +10, behind +8, dark -8"; only nonzero parts.
int hitchance_detail(const struct hitchance_info *info, char *buf, size_t size);

// Client glue (hitchance_display.c): handle an EXT_SV_HITCHANCE message, and
// once per frame ask about the hovered character and draw its label.
void hitchance_receive(const unsigned char *data, size_t len);
void hitchance_frame(void);

#endif
