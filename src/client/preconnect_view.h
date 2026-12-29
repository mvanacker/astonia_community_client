/*
 * Area pre-connect (Astonia 4, protocol 4, EXT_SV_AREA), the pure parts:
 * the server's hint/cancel/depart messages, the tick framing and command
 * parsing of the second (view-only) connection into a separate map buffer,
 * and the decision whether an area change may skip the freeze and fade.
 * No globals, no SDL, no network: tests/test_preconnect.c. The connection
 * and the hooks are in preconnect.c. Protocol: the server's
 * docs/protocol.md, "Area pre-connect".
 */
#ifndef CLIENT_PRECONNECT_VIEW_H
#define CLIENT_PRECONNECT_VIEW_H

#include <stddef.h>
#include <stdint.h>

#define PC_MAGIC    0x8fd46a00u // viewer login: sent in place of 0x8fd46100 | version
#define PC_PASS_LEN 16

// EXT_SV_AREA kinds
#define PC_KIND_HINT   1
#define PC_KIND_CANCEL 2
#define PC_KIND_DEPART 3
#define PC_KIND_VIEWER 4

#define PC_STALE_MS 1000 // a view that sent nothing for this long is not shown

struct pc_msg {
	int kind;
	uint32_t id; // hint, cancel, depart
	uint16_t area, mirror, port, x, y; // hint (x, y also for viewer)
	uint32_t server; // hint (as in SV_SERVER; the client keeps its host name, like SV_SERVER)
	char pass[PC_PASS_LEN];
	int has_exit; // hint: the server said where the exit is (newer servers)
	uint16_t ex, ey; // hint: the exit in this area
	int has_seam; // hint: the server sent the seam offset and flags (newer servers)
	int dx, dy; // hint: next area minus this one (else arrival minus exit)
	int flags; // hint: PC_HINT_PAIRED
	int has_arrival; // depart: the server said where the player arrives (newer servers)
	uint16_t dir; // depart: the player's facing (x, y: the arrival spot)
};

#define PC_HINT_PAIRED 1 // a paired edge exit: arriving keeps position and facing

// The seam offset of a hint: what the server sent, or arrival minus exit.
void pc_hint_offset(const struct pc_msg *m, int *dx, int *dy);

// Parse an EXT_SV_AREA payload. Returns 1 if it is a known, complete kind
// (longer payloads are fine: fields may be added at the end).
int pc_parse_msg(const unsigned char *data, size_t len, struct pc_msg *m);

// Looking ahead: the next area drawn past this area's edge. A tile of the
// game's map that lies outside this area (world x or y outside
// 1..PC_AREA_SIZE-2) shows the view's tile at the same spot moved by the
// exit-to-arrival offset, so the exit tile meets the arrival spot and
// nothing moves when the view takes over. Both maps are laid out for dist.
#define PC_AREA_SIZE 256

struct pc_stitch {
	int dist;
	int main_ox, main_oy; // origin of the game's map (its centre, in world tiles)
	int view_ox, view_oy; // origin of the view
	int dx, dy; // arrival minus exit
};

// The view tile for game map tile (x, y), or -1 if it stays as it is.
int pc_stitch_tile(const struct pc_stitch *s, int x, int y);

// Taking over: the view is centred on the hint's arrival spot, the player
// may arrive a few tiles from it (a paired edge exit has a spot per trap).
// The view tile for game map tile (x, y) when the game's map is centred
// shift (sx, sy) tiles from the view's centre, or -1 outside the view.
int pc_shift_tile(int dist, int x, int y, int sx, int sy);

// Clicking into the next area: a move order to world tile (x, y) of this
// area's map. If that tile lies past the edge where the next area is drawn
// (the same test as pc_stitch_tile(), in world tiles), the player walks to
// the exit instead (*wx, *wy) and, once the new area took over, on to the
// clicked spot there (*nx, *ny). Returns 1 then, else 0.
int pc_click_through(const struct pc_stitch *s, int x, int y, int ex, int ey, int *wx, int *wy, int *nx, int *ny);

// The 72-byte viewer login: name (40), pass (16), magic | version (4), 12 zero bytes.
#define PC_LOGIN_LEN 72
void pc_login(unsigned char *buf, const char *name, const char *pass, int version);

// Tick framing (as next_tick() in client.c). Returns the tick's full size
// if buf holds a whole tick, else 0; *head is the size of its header and
// *compressed whether the body is zlib data.
size_t pc_frame(const unsigned char *buf, size_t used, size_t *head, int *compressed);

struct map;
struct player;
union ceffect;

// What the view connection has told us so far.
struct pc_view {
	unsigned int dist; // view distance the map is laid out for
	struct map *map; // (2 * dist + 1)^2 tiles
	struct player *names; // MAXCHARS entries, by the target area's character numbers
	union ceffect *ceffect; // MAXEF
	unsigned char *ueffect; // MAXEF
	uint16_t originx, originy;
	int accepted; // the server took the pass (PC_KIND_VIEWER)
	uint16_t ax, ay; // the arrival spot it shows
	int exited; // the server closed the view (SV_EXIT)
	int ticks; // ticks parsed since it was accepted
};

// Parse one tick of the view stream into v. Only what a view server sends
// is accepted (map, scroll, origin, names, effects, ticker, realtime, text,
// SV_EXIT, SV_EXT); anything else returns -1 and the view is to be dropped.
int pc_view_process(struct pc_view *v, const unsigned char *buf, size_t size);

// Advance the characters' animation steps once, like auto_tick() does for
// the main map each tick.
void pc_view_autotick(struct pc_view *v);

// May the area change that SV_SERVER just announced show the view instead
// of freezing and fading?
struct pc_decide {
	int open; // a view connection is open
	int accepted; // and the server accepted its pass
	int ticks; // ticks received since then
	uint64_t last_tick; // ms when the last one arrived
	unsigned int view_dist, main_dist;
	uint32_t hint_id;
	uint16_t hint_port;
	int departed; // EXT_SV_AREA depart came in this tick, right before SV_SERVER
	uint32_t depart_id;
	uint16_t server_port; // the port SV_SERVER sends us to
};

#define PC_TAKE         0
#define PC_NO_VIEW      1 // no view open, or not accepted
#define PC_NO_MAP       2 // accepted but no map yet
#define PC_STALE        3 // the view stopped sending
#define PC_NOT_HINTED   4 // no depart for this hint: an unpredictable jump (recall, /goto, death...)
#define PC_OTHER_SERVER 5 // SV_SERVER points elsewhere (another mirror got picked)
#define PC_OTHER_LAYOUT 6 // view distance differs

int pc_decide(const struct pc_decide *d, uint64_t now);

#endif
