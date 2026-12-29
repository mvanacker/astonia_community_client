/*
 * Astonia 4 model proof renderer: draws the baked model through the client's
 * own code path (src/game/model3d.c + src/sdl/sdl_model.c) with SDL's
 * software renderer, onto a background picture, without a window.
 *
 * Usage: proof <model.a4m> <background.bmp> <placements.txt> <out.bmp> [supersample]
 * Each placement line: cx cy facing action phase partmask
 *   cx, cy    ground point in pixels (1x, like the client's scrx/scry)
 *   facing    degrees, counter-clockwise from +X (-90 = facing the viewer)
 *   action    model action name (idle, walk, attack1, ...)
 *   phase     0..1 through the action
 *   partmask  1 body, 2 sword, 4 shield (7 = all)
 *
 * Built and run by tools/art/proof.py.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>

#include "dll.h"
#include "astonia.h"
#include "game/model3d.h"
#include "sdl/sdl.h"

// globals the SDL layer expects (normally in sdl_core.c)
SDL_Renderer *sdlren = NULL;
int sdl_scale = 1;

static uint8_t *read_file(const char *path, size_t *len)
{
	FILE *fp = fopen(path, "rb");
	uint8_t *buf;
	long n;

	if (!fp) {
		return NULL;
	}
	fseek(fp, 0, SEEK_END);
	n = ftell(fp);
	fseek(fp, 0, SEEK_SET);
	buf = malloc((size_t)n);
	if (!buf || fread(buf, 1, (size_t)n, fp) != (size_t)n) {
		free(buf);
		fclose(fp);
		return NULL;
	}
	fclose(fp);
	*len = (size_t)n;
	return buf;
}

int main(int argc, char **argv)
{
	struct a4m_model m;
	struct m3d_view v;
	struct m3d_draw d;
	SDL_Surface *bg, *surf;
	FILE *pf;
	uint8_t *data;
	size_t len;
	float *skin, bbox[4];
	struct m3d_vert2d *tris;
	char line[256], action[64];
	int ss = argc > 5 ? atoi(argv[5]) : 3, count = 0, err;

	if (argc < 5) {
		fprintf(stderr, "usage: %s model.a4m background.bmp placements.txt out.bmp [supersample]\n", argv[0]);
		return 1;
	}
	data = read_file(argv[1], &len);
	if (!data) {
		fprintf(stderr, "cannot read %s\n", argv[1]);
		return 1;
	}
	err = a4m_parse(&m, data, len);
	free(data);
	if (err != A4M_OK) {
		fprintf(stderr, "a4m_parse failed: %d\n", err);
		return 1;
	}
	bg = SDL_LoadBMP(argv[2]);
	if (!bg) {
		fprintf(stderr, "SDL_LoadBMP: %s\n", SDL_GetError());
		return 1;
	}
	surf = SDL_ConvertSurface(bg, SDL_PIXELFORMAT_ARGB8888);
	SDL_DestroySurface(bg);
	sdlren = surf ? SDL_CreateSoftwareRenderer(surf) : NULL;
	if (!sdlren) {
		fprintf(stderr, "software renderer: %s\n", SDL_GetError());
		return 1;
	}

	skin = malloc(sizeof(float) * A4M_MAT * (size_t)m.nbones);
	tris = malloc(sizeof(*tris) * (size_t)m.nindices);
	m3d_view_default(&v);
	pf = fopen(argv[3], "r");
	if (!pf || !skin || !tris) {
		fprintf(stderr, "cannot read %s\n", argv[3]);
		return 1;
	}
	while (fgets(line, sizeof(line), pf)) {
		float cx, cy, facing, phase;
		unsigned int mask;
		int n;

		if (line[0] == '#') {
			if (sscanf(line, "#view %f %f %f %f %f %f", &v.elevation, &v.zoom, &v.light_az, &v.light_el, &v.key,
			        &v.ambient) == 6) {
				continue;
			}
			continue;
		}
		if (sscanf(line, "%f %f %f %63s %f %u", &cx, &cy, &facing, action, &phase, &mask) != 6) {
			continue;
		}
		memset(&d, 0, sizeof(d));
		d.facing = facing;
		d.scale = 1.0f;
		d.brightness = 1.0f;
		d.part_mask = mask;
		a4m_sample(&m, a4m_find_action(&m, action), phase, skin);
		n = m3d_build(&m, skin, &v, &d, tris, bbox);
		sdl_model_draw(tris, n, bbox, (int)cx, (int)cy, ss, 0, 0, surf->w, surf->h, 0, 0);
		count++;
	}
	fclose(pf);
	SDL_RenderPresent(sdlren);
	if (!SDL_SaveBMP(surf, argv[4])) {
		fprintf(stderr, "SDL_SaveBMP: %s\n", SDL_GetError());
		return 1;
	}
	printf("proof: drew %d models into %s\n", count, argv[4]);
	sdl_model_shutdown();
	SDL_DestroyRenderer(sdlren);
	SDL_DestroySurface(surf);
	a4m_free(&m);
	return 0;
}
