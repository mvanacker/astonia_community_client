/*
 * Astonia 4: draw the male warrior as a live 3D model instead of its sprites.
 *
 * The map code still queues the character's sprite on the display list (so
 * it sorts with walls and items exactly like before); model3d_mark_dl turns
 * that entry into a DLC_MODEL call carrying the character's action, step,
 * duration and direction, and dl_play hands it to model3d_draw_dl, which
 * samples the model's action, turns the character toward its facing at a
 * limited turn rate and draws it through render_model_tris.
 *
 * Toggle and tune live with "#model" (see model3d_command); the model file is
 * res/models/warrior.a4m, built by tools/art (see tools/art/README.md).
 */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>

#include "astonia.h"
#include "game/game.h"
#include "game/game_private.h"
#include "gui/gui.h"
#include "client/client.h"
#include "client/preconnect.h"
#include "game/model3d.h"
#include "game/model3d_game.h"

#define MODEL_FILE "res/models/warrior.a4m"

extern int mousex, mousey;

double model3d_frac = 0.0;

static struct {
	int enabled; // 1 = draw models (default when the file loads), 0 = classic sprites
	int supersample; // offscreen resolution multiplier for smooth edges (1 = off)
	float turn_rate; // degrees per second
	int face_cursor; // own character faces the mouse cursor when idle
	struct m3d_view view;
} cfg = {1, 3, 720.0f, 1, {0}};

static int cfg_init = 0;
static int load_state = 0; // 0 not tried, 1 loaded, -1 failed
static struct a4m_model model;
static float *skin = NULL;
static struct m3d_vert2d *tris = NULL;

static float facing[MAXCHARS];
static uint64_t facing_time[MAXCHARS];

static void init_cfg(void)
{
	if (!cfg_init) {
		m3d_view_default(&cfg.view);
		cfg_init = 1;
	}
}

static int load_model(void)
{
	FILE *fp;
	long len;
	uint8_t *buf;
	int err;

	if (load_state) {
		return load_state > 0;
	}
	load_state = -1;
	init_cfg();

	fp = fopen(MODEL_FILE, "rb");
	if (!fp) {
		note("model3d: %s not found, using sprites", MODEL_FILE);
		return 0;
	}
	fseek(fp, 0, SEEK_END);
	len = ftell(fp);
	fseek(fp, 0, SEEK_SET);
	if (len <= 0 || len > 64L * 1024 * 1024) {
		fclose(fp);
		return 0;
	}
	buf = malloc((size_t)len);
	if (!buf || fread(buf, 1, (size_t)len, fp) != (size_t)len) {
		free(buf);
		fclose(fp);
		return 0;
	}
	fclose(fp);
	err = a4m_parse(&model, buf, (size_t)len);
	free(buf);
	if (err != A4M_OK) {
		warn("model3d: %s is not a valid model (error %d)", MODEL_FILE, err);
		return 0;
	}
	skin = malloc(sizeof(float) * A4M_MAT * (size_t)model.nbones);
	tris = malloc(sizeof(struct m3d_vert2d) * (size_t)model.nindices);
	if (!skin || !tris) {
		a4m_free(&model);
		return 0;
	}
	note("model3d: loaded %s: %d vertices, %d triangles, %d bones, %d actions", MODEL_FILE, model.nverts,
	    model.nindices / 3, model.nbones, model.nactions);
	load_state = 1;
	return 1;
}

// Character base sprites drawn with the warrior model: the male warrior
// (85..89) and male arch warrior (80..84); base % 5 is what is in the hands.
static int is_model_sprite(int base)
{
	return base >= 80 && base <= 89;
}

void model3d_mark_dl(struct dl *dl, unsigned int mn, struct map *cmap)
{
	int base;

	// near an exit the drawn map is the stitched copy (preconnect_display_map())
	if (!dl || !cfg.enabled || (cmap != map && !preconnect_is_display_map(cmap))) {
		return;
	}
	base = ((int)cmap[mn].rc.sprite - 100000) / 1000;
	if (!is_model_sprite(base) || !load_model()) {
		return;
	}
	dl->call = DLC_MODEL;
	dl->call_x1 = (int)mn;
	dl->call_y1 = (int)cmap[mn].cn;
	dl->call_x2 = cmap[mn].action | (cmap[mn].step << 8) | (cmap[mn].duration << 16);
	dl->call_y2 = cmap[mn].dir;
	dl->call_x3 = base;
}

static void key_colour(unsigned short c, uint8_t *rgb)
{
	// 15-bit player colour (as used by sdl_colorize_pix), brightened a little
	// because the sprites scale it by the shading of the keyed area
	int k;
	int ch[3] = {(c >> 10) & 31, (c >> 5) & 31, c & 31};

	for (k = 0; k < 3; k++) {
		int v = ch[k] * 9;
		rgb[k] = (uint8_t)(v > 255 ? 255 : v);
	}
}

void model3d_draw_dl(struct dl *dl)
{
	int mn = dl->call_x1, cn = dl->call_y1;
	int action = dl->call_x2 & 255, step = (dl->call_x2 >> 8) & 255, duration = (dl->call_x2 >> 16) & 255;
	int dir = dl->call_y2, base = dl->call_x3, off = base % 5, ai, n, light;
	uint64_t now = SDL_GetTicks();
	struct m3d_draw d;
	float target, bbox[4];
	double t, phase;
	const char *name;
	int x = dl->x, y = dl->y - dl->h;

	if (load_state <= 0) {
		return;
	}

	// action and phase, in step with the client's own animation timing
	name = m3d_action_name(action);
	ai = a4m_find_action(&model, name);
	if (ai < 0) {
		ai = a4m_find_action(&model, "idle");
	}
	if (ai >= 0 && !strcmp(model.actions[ai].name, "idle")) {
		double len = model.actions[ai].nframes / (model.fps > 0 ? (double)model.fps : 24.0);
		phase = fmod(
		    (double)(now % 3600000u) / 1000.0 / len + cn * 0.37, 1.0); // idle runs on real time, desynced per character
	} else {
		t = duration ? (step + model3d_frac) / duration : 0.0;
		if (t > 1.0) {
			t = 1.0;
		}
		phase = m3d_action_phase(action, t);
	}
	a4m_sample(&model, ai, phase, skin);

	// facing: the direction of motion or action; the own character looks at the mouse when idle
	target = dir >= 1 && dir <= 8 ? m3d_dir_to_facing(dir) : -90.0f;
	if (cfg.face_cursor && (action == 0 || action == 60) && mn == (int)mapmn(MAPDX / 2, MAPDY / 2)) {
		float dx = (float)(mousex - x), dy = (float)(mousey - y);

		if (dx * dx + dy * dy > 15.0f * 15.0f && mousex >= 0) {
			target = m3d_screen_to_facing(&cfg.view, dx, dy);
		}
	}
	if (cn >= 0 && cn < MAXCHARS) {
		static int self_cn;
		uint64_t dt;

		// our own character got a new number (another area took over): it
		// keeps the facing it had, instead of a first-sight snap
		if (mn == (int)mapmn(MAPDX / 2, MAPDY / 2)) {
			if (self_cn > 0 && self_cn < MAXCHARS && self_cn != cn && facing_time[self_cn] &&
			    now - facing_time[self_cn] <= 1000) {
				facing[cn] = facing[self_cn];
				facing_time[cn] = facing_time[self_cn];
			}
			self_cn = cn;
		}
		dt = now - facing_time[cn];

		if (!facing_time[cn] || dt > 1000) {
			facing[cn] = target; // first sight, or not drawn for a while: no turn
		} else {
			facing[cn] = m3d_turn_toward(facing[cn], target, cfg.turn_rate * (float)dt / 1000.0f);
		}
		facing_time[cn] = now ? now : 1;
		d.facing = facing[cn];
	} else {
		d.facing = target;
	}

	d.scale = dl->renderfx.scale ? dl->renderfx.scale / 100.0f : 1.0f;
	light = dl->renderfx.ml;
	d.brightness = light == 0 ? 1.6f : (float)light / 15.0f;
	d.part_mask = 1u << A4M_PART_BODY;
	if (off == 1 || off == 2 || off == 4) {
		d.part_mask |= 1u << A4M_PART_SWORD;
	}
	if (off == 1) {
		d.part_mask |= 1u << A4M_PART_SHIELD;
	}
	d.key_used = 0;
	memset(d.key_rgb, 0, sizeof(d.key_rgb));
	if (dl->renderfx.c1) {
		key_colour(dl->renderfx.c1, d.key_rgb[1]);
		d.key_used |= 1u << 1;
	}
	if (dl->renderfx.c2) {
		key_colour(dl->renderfx.c2, d.key_rgb[2]);
		d.key_used |= 1u << 2;
	}
	if (dl->renderfx.c3) {
		key_colour(dl->renderfx.c3, d.key_rgb[3]);
		d.key_used |= 1u << 3;
	}

	n = m3d_build(&model, skin, &cfg.view, &d, tris, bbox);
	render_model_tris(tris, n, bbox, x, y, cfg.supersample);
}

int model3d_command(const char *args)
{
	float a, b;
	int i;

	init_cfg();
	while (*args == ' ') {
		args++;
	}
	if (!*args) {
		cfg.enabled = !cfg.enabled;
	} else if (!strcmp(args, "on")) {
		cfg.enabled = 1;
	} else if (!strcmp(args, "off")) {
		cfg.enabled = 0;
	} else if (sscanf(args, "elev %f", &a) == 1) {
		cfg.view.elevation = a < 5 ? 5 : (a > 90 ? 90 : a);
	} else if (sscanf(args, "zoom %f", &a) == 1) {
		cfg.view.zoom = a < 0.2f ? 0.2f : (a > 5 ? 5 : a);
	} else if (sscanf(args, "light %f %f", &a, &b) == 2) {
		cfg.view.light_az = a;
		cfg.view.light_el = b;
	} else if (sscanf(args, "key %f", &a) == 1) {
		cfg.view.key = a;
	} else if (sscanf(args, "amb %f", &a) == 1) {
		cfg.view.ambient = a;
	} else if (sscanf(args, "ss %d", &i) == 1) {
		cfg.supersample = i < 1 ? 1 : (i > 4 ? 4 : i);
	} else if (sscanf(args, "turn %f", &a) == 1) {
		cfg.turn_rate = a < 30 ? 30 : a;
	} else if (sscanf(args, "cursor %d", &i) == 1) {
		cfg.face_cursor = i != 0;
	} else if (!strcmp(args, "reset")) {
		m3d_view_default(&cfg.view);
		cfg.supersample = 3;
		cfg.turn_rate = 720.0f;
		cfg.face_cursor = 1;
	} else if (strcmp(args, "info") != 0) {
		addline("#model [on|off|info|reset|elev DEG|zoom X|light AZ EL|key X|amb X|ss N|turn DEG/S|cursor 0/1]");
		return 1;
	}
	addline("3D models %s%s: elev %.1f zoom %.2f light %.0f/%.0f key %.2f amb %.2f ss %d turn %.0f cursor %d",
	    cfg.enabled ? "on" : "off", load_state < 0 ? " (model file missing)" : "", (double)cfg.view.elevation,
	    (double)cfg.view.zoom, (double)cfg.view.light_az, (double)cfg.view.light_el, (double)cfg.view.key,
	    (double)cfg.view.ambient, cfg.supersample, (double)cfg.turn_rate, cfg.face_cursor);
	return 1;
}
