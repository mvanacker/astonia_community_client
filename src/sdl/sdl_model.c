/*
 * Part of Astonia Client. Astonia 4: draw a 3D model's triangle list.
 *
 * The triangles come pre-skinned, projected, lit and sorted back to front
 * from src/game/model3d.c. They are drawn with SDL_RenderGeometry, either
 * straight onto the screen or (supersample > 1) into an offscreen texture at
 * a higher resolution that is then scaled down with linear filtering, which
 * smooths the edges of the small figure.
 */

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <SDL3/SDL.h>

#include "dll.h"
#include "astonia.h"
#include "sdl/sdl.h"
#include "sdl/sdl_private.h"
#include "game/model3d.h"

static SDL_Vertex *mverts = NULL;
static int mverts_cap = 0;
static SDL_Texture *mtex = NULL;
static int mtex_w = 0, mtex_h = 0;

static int ensure_verts(int n)
{
	if (n > mverts_cap) {
		SDL_Vertex *tmp = realloc(mverts, sizeof(SDL_Vertex) * (size_t)n);

		if (!tmp) {
			return 0;
		}
		mverts = tmp;
		mverts_cap = n;
	}
	return 1;
}

static int ensure_tex(int w, int h)
{
	if (mtex && w <= mtex_w && h <= mtex_h) {
		return 1;
	}
	if (mtex) {
		SDL_DestroyTexture(mtex);
		mtex = NULL;
	}
	if (w < mtex_w) {
		w = mtex_w;
	}
	if (h < mtex_h) {
		h = mtex_h;
	}
	mtex = SDL_CreateTexture(sdlren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h);
	if (!mtex) {
		mtex_w = mtex_h = 0;
		return 0;
	}
	mtex_w = w;
	mtex_h = h;
	SDL_SetTextureBlendMode(mtex, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
	SDL_SetTextureScaleMode(mtex, SDL_SCALEMODE_LINEAR);
	return 1;
}

static void fill_verts(const struct m3d_vert2d *v, int n, float ox, float oy, float mul)
{
	int i;

	for (i = 0; i < n; i++) {
		mverts[i].position.x = (ox + v[i].x) * mul;
		mverts[i].position.y = (oy + v[i].y) * mul;
		mverts[i].color.r = v[i].r / 255.0f;
		mverts[i].color.g = v[i].g / 255.0f;
		mverts[i].color.b = v[i].b / 255.0f;
		mverts[i].color.a = v[i].a / 255.0f;
		mverts[i].tex_coord.x = 0.0f;
		mverts[i].tex_coord.y = 0.0f;
	}
}

void sdl_model_draw(const struct m3d_vert2d *v, int n, const float *bbox, int ox, int oy, int supersample, int clipsx,
    int clipsy, int clipex, int clipey, int x_offset, int y_offset)
{
	SDL_Rect clip, old_clip;
	bool had_clip;
	SDL_BlendMode old_blend;

	if (n < 3 || !ensure_verts(n)) {
		return;
	}
	if (supersample < 1) {
		supersample = 1;
	}
	if (supersample > 4) {
		supersample = 4;
	}

	clip.x = (clipsx + x_offset) * sdl_scale;
	clip.y = (clipsy + y_offset) * sdl_scale;
	clip.w = (clipex - clipsx) * sdl_scale;
	clip.h = (clipey - clipsy) * sdl_scale;
	if (clip.w <= 0 || clip.h <= 0) {
		return;
	}

	had_clip = SDL_RenderClipEnabled(sdlren);
	SDL_GetRenderClipRect(sdlren, &old_clip);
	SDL_GetRenderDrawBlendMode(sdlren, &old_blend);

	if (supersample == 1) {
		fill_verts(v, n, (float)(ox + x_offset), (float)(oy + y_offset), (float)sdl_scale);
		SDL_SetRenderClipRect(sdlren, &clip);
		SDL_SetRenderDrawBlendMode(sdlren, SDL_BLENDMODE_BLEND);
		SDL_RenderGeometry(sdlren, NULL, mverts, n, NULL, 0);
	} else {
		// offscreen box: the bounding box plus a pixel of margin, in screen pixels
		float bx = floorf(bbox[0]) - 1.0f, by = floorf(bbox[1]) - 1.0f;
		int bw = (int)ceilf(bbox[2] - bx) + 2, bh = (int)ceilf(bbox[3] - by) + 2;
		int mul = sdl_scale * supersample;
		int tw = bw * mul, th = bh * mul;
		SDL_Texture *old_target = SDL_GetRenderTarget(sdlren);
		SDL_FRect src, dst;

		if (bw <= 0 || bh <= 0 || tw > 4096 || th > 4096 || !ensure_tex(tw, th)) {
			return;
		}
		SDL_SetRenderTarget(sdlren, mtex);
		SDL_SetRenderClipRect(sdlren, NULL);
		SDL_SetRenderDrawBlendMode(sdlren, SDL_BLENDMODE_NONE);
		SDL_SetRenderDrawColor(sdlren, 0, 0, 0, 0);
		SDL_RenderClear(sdlren);
		// opaque triangles written over transparent black: already premultiplied
		fill_verts(v, n, -bx, -by, (float)mul);
		SDL_RenderGeometry(sdlren, NULL, mverts, n, NULL, 0);
		SDL_SetRenderTarget(sdlren, old_target);

		src.x = 0.0f;
		src.y = 0.0f;
		src.w = (float)tw;
		src.h = (float)th;
		dst.x = ((float)(ox + x_offset) + bx) * (float)sdl_scale;
		dst.y = ((float)(oy + y_offset) + by) * (float)sdl_scale;
		dst.w = (float)(bw * sdl_scale);
		dst.h = (float)(bh * sdl_scale);
		SDL_SetRenderClipRect(sdlren, &clip);
		SDL_RenderTexture(sdlren, mtex, &src, &dst);
	}

	SDL_SetRenderClipRect(sdlren, had_clip ? &old_clip : NULL);
	SDL_SetRenderDrawBlendMode(sdlren, old_blend);
}

void sdl_model_shutdown(void)
{
	if (mtex) {
		SDL_DestroyTexture(mtex);
		mtex = NULL;
	}
	mtex_w = mtex_h = 0;
	free(mverts);
	mverts = NULL;
	mverts_cap = 0;
}
