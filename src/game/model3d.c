/*
 * Astonia 4: real-time 3D character models (pure logic, no SDL). See model3d.h.
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "game/model3d.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define DEG2RAD(d) ((double)(d) * M_PI / 180.0)

// ---------------------------------------------------------------- reading

static uint16_t rd16(const uint8_t *p)
{
	return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t rd32(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static float rdf(const uint8_t *p)
{
	uint32_t u = rd32(p);
	float f;

	memcpy(&f, &u, sizeof(f));
	return f;
}

static void rdname(char *dst, const uint8_t *p)
{
	memcpy(dst, p, A4M_NAMELEN);
	dst[A4M_NAMELEN - 1] = 0;
}

void a4m_free(struct a4m_model *m)
{
	int i;

	if (m->actions) {
		for (i = 0; i < m->nactions; i++) {
			free(m->actions[i].frames);
		}
	}
	free(m->verts);
	free(m->indices);
	free(m->bones);
	free(m->actions);
	memset(m, 0, sizeof(*m));
}

int a4m_parse(struct a4m_model *m, const uint8_t *data, size_t len)
{
	size_t pos, need;
	uint32_t nverts, nindices;
	int nbones, nactions, i, j, k;

	memset(m, 0, sizeof(*m));
	if (len < A4M_HEADSIZE) {
		return A4M_ERR_SHORT;
	}
	if (memcmp(data, "A4M\0", 4) != 0) {
		return A4M_ERR_MAGIC;
	}
	if (rd16(data + 4) != A4M_VERSION) {
		return A4M_ERR_VERSION;
	}
	pos = rd16(data + 6); // header size: later versions may grow the header
	nverts = rd32(data + 8);
	nindices = rd32(data + 12);
	nbones = rd16(data + 16);
	nactions = rd16(data + 18);
	if (pos < A4M_HEADSIZE || nverts == 0 || nverts > A4M_MAXVERTS || nindices == 0 || nindices % 3 ||
	    nindices > 3u * 1024u * 1024u || nbones == 0 || nbones > A4M_MAXBONES || nactions == 0) {
		return A4M_ERR_RANGE;
	}
	m->fps = rdf(data + 20);

	need = pos + (size_t)nverts * A4M_VERTSIZE + (size_t)nindices * 2 + (nindices % 2 ? 2 : 0) +
	       (size_t)nbones * A4M_BONESIZE;
	if (len < need) {
		return A4M_ERR_SHORT;
	}

	m->verts = calloc(nverts, sizeof(struct a4m_vertex));
	m->indices = calloc(nindices, sizeof(uint16_t));
	m->bones = calloc((size_t)nbones, sizeof(struct a4m_bone));
	m->actions = calloc((size_t)nactions, sizeof(struct a4m_action));
	if (!m->verts || !m->indices || !m->bones || !m->actions) {
		a4m_free(m);
		return A4M_ERR_MEMORY;
	}
	m->nverts = (int)nverts;
	m->nindices = (int)nindices;
	m->nbones = nbones;
	m->nactions = nactions;

	for (i = 0; i < (int)nverts; i++, pos += A4M_VERTSIZE) {
		struct a4m_vertex *v = &m->verts[i];
		const uint8_t *p = data + pos;

		for (k = 0; k < 3; k++) {
			v->pos[k] = rdf(p + 4 * k);
			v->nrm[k] = rdf(p + 12 + 4 * k);
		}
		memcpy(v->rgba, p + 24, 4);
		memcpy(v->bone, p + 28, 4);
		memcpy(v->weight, p + 32, 4);
		v->key = p[36];
		v->part = p[37];
		for (k = 0; k < 4; k++) {
			if (v->weight[k] && v->bone[k] >= nbones) {
				a4m_free(m);
				return A4M_ERR_RANGE;
			}
		}
		if (v->key >= A4M_NUMKEYS) {
			v->key = 0;
		}
	}
	for (i = 0; i < (int)nindices; i++, pos += 2) {
		m->indices[i] = rd16(data + pos);
		if (m->indices[i] >= nverts) {
			a4m_free(m);
			return A4M_ERR_RANGE;
		}
	}
	if (nindices % 2) {
		pos += 2;
	}
	for (i = 0; i < nbones; i++, pos += A4M_BONESIZE) {
		struct a4m_bone *b = &m->bones[i];
		const uint8_t *p = data + pos;

		rdname(b->name, p);
		b->parent = (int16_t)rd16(p + 32);
		if (b->parent >= i || b->parent < -1) { // parents come first
			a4m_free(m);
			return A4M_ERR_RANGE;
		}
		for (k = 0; k < A4M_MAT; k++) {
			b->bind[k] = rdf(p + 36 + 4 * k);
		}
		m3d_mat_inverse(b->inv_bind, b->bind);
	}
	for (i = 0; i < nactions; i++) {
		struct a4m_action *a = &m->actions[i];
		size_t nf;

		if (len < pos + 36) {
			a4m_free(m);
			return A4M_ERR_SHORT;
		}
		rdname(a->name, data + pos);
		a->nframes = rd16(data + pos + 32);
		a->loops = rd16(data + pos + 34) & 1;
		pos += 36;
		if (a->nframes == 0) {
			a4m_free(m);
			return A4M_ERR_RANGE;
		}
		nf = (size_t)a->nframes * (size_t)nbones * A4M_MAT;
		if (len < pos + nf * 4) {
			a4m_free(m);
			return A4M_ERR_SHORT;
		}
		a->frames = malloc(nf * sizeof(float));
		if (!a->frames) {
			a4m_free(m);
			return A4M_ERR_MEMORY;
		}
		for (j = 0; j < (int)nf; j++, pos += 4) {
			a->frames[j] = rdf(data + pos);
		}
	}
	return A4M_OK;
}

int a4m_find_action(const struct a4m_model *m, const char *name)
{
	int i;

	for (i = 0; i < m->nactions; i++) {
		if (!strcmp(m->actions[i].name, name)) {
			return i;
		}
	}
	return -1;
}

// ---------------------------------------------------------------- matrices

void m3d_mat_mul(float *out, const float *a, const float *b)
{
	float r[A4M_MAT];
	int i, j;

	for (i = 0; i < 3; i++) {
		for (j = 0; j < 4; j++) {
			r[i * 4 + j] = a[i * 4 + 0] * b[0 * 4 + j] + a[i * 4 + 1] * b[1 * 4 + j] + a[i * 4 + 2] * b[2 * 4 + j] +
			               (j == 3 ? a[i * 4 + 3] : 0.0f);
		}
	}
	memcpy(out, r, sizeof(r));
}

void m3d_mat_inverse(float *out, const float *m)
{
	// general 3x3 inverse plus translation
	float a = m[0], b = m[1], c = m[2], d = m[4], e = m[5], f = m[6], g = m[8], h = m[9], i = m[10];
	float A = e * i - f * h, B = -(d * i - f * g), C = d * h - e * g;
	float det = a * A + b * B + c * C;
	float r[A4M_MAT];
	int k;

	if (fabsf(det) < 1e-12f) {
		memset(out, 0, sizeof(float) * A4M_MAT);
		out[0] = out[5] = out[10] = 1.0f;
		return;
	}
	det = 1.0f / det;
	r[0] = A * det;
	r[1] = -(b * i - c * h) * det;
	r[2] = (b * f - c * e) * det;
	r[4] = B * det;
	r[5] = (a * i - c * g) * det;
	r[6] = -(a * f - c * d) * det;
	r[8] = C * det;
	r[9] = -(a * h - b * g) * det;
	r[10] = (a * e - b * d) * det;
	for (k = 0; k < 3; k++) {
		r[k * 4 + 3] = -(r[k * 4 + 0] * m[3] + r[k * 4 + 1] * m[7] + r[k * 4 + 2] * m[11]);
	}
	memcpy(out, r, sizeof(r));
}

void m3d_mat_apply(const float *m, const float *v, float *out)
{
	float r[3];
	int i;

	for (i = 0; i < 3; i++) {
		r[i] = m[i * 4 + 0] * v[0] + m[i * 4 + 1] * v[1] + m[i * 4 + 2] * v[2] + m[i * 4 + 3];
	}
	memcpy(out, r, sizeof(r));
}

void m3d_mat_apply_dir(const float *m, const float *v, float *out)
{
	float r[3];
	int i;

	for (i = 0; i < 3; i++) {
		r[i] = m[i * 4 + 0] * v[0] + m[i * 4 + 1] * v[1] + m[i * 4 + 2] * v[2];
	}
	memcpy(out, r, sizeof(r));
}

void a4m_sample(const struct a4m_model *m, int action, double phase, float *skin)
{
	const struct a4m_action *a;
	int b, k, i0, i1, n;
	double f;
	float w;

	if (action < 0 || action >= m->nactions) {
		for (b = 0; b < m->nbones; b++) {
			memset(skin + b * A4M_MAT, 0, sizeof(float) * A4M_MAT);
			skin[b * A4M_MAT + 0] = skin[b * A4M_MAT + 5] = skin[b * A4M_MAT + 10] = 1.0f;
		}
		return;
	}
	a = &m->actions[action];
	n = a->nframes;
	if (a->loops) {
		phase -= floor(phase);
		f = phase * n;
		i0 = (int)f;
		if (i0 >= n) {
			i0 = n - 1;
		}
		i1 = (i0 + 1) % n;
	} else {
		if (phase < 0.0) {
			phase = 0.0;
		} else if (phase > 1.0) {
			phase = 1.0;
		}
		f = phase * (n - 1);
		i0 = (int)f;
		if (i0 > n - 1) {
			i0 = n - 1;
		}
		i1 = i0 + 1 < n ? i0 + 1 : n - 1;
	}
	w = (float)(f - i0);
	for (b = 0; b < m->nbones; b++) {
		const float *p0 = a->frames + ((size_t)i0 * (size_t)m->nbones + (size_t)b) * A4M_MAT;
		const float *p1 = a->frames + ((size_t)i1 * (size_t)m->nbones + (size_t)b) * A4M_MAT;
		float pose[A4M_MAT];

		for (k = 0; k < A4M_MAT; k++) {
			pose[k] = p0[k] + (p1[k] - p0[k]) * w;
		}
		m3d_mat_mul(skin + b * A4M_MAT, pose, m->bones[b].inv_bind);
	}
}

// ---------------------------------------------------------------- camera

void m3d_view_default(struct m3d_view *v)
{
	v->elevation = 30.0f; // measured: 40x20 floor diamonds (tools/art/projection.json)
	v->ppu = 28.2843f; // 40 / sqrt(2)
	v->zoom = 1.0f;
	v->light_az = -60.0f; // the old art is lit from the upper left
	v->light_el = 50.0f;
	v->key = 0.75f;
	v->ambient = 0.45f;
}

void m3d_project(const struct m3d_view *v, float scale, const float *p, float *sx, float *sy, float *depth)
{
	double e = DEG2RAD(v->elevation);
	double s = (double)v->ppu * (double)v->zoom * (double)scale;
	double se = sin(e), ce = cos(e);
	double x = (double)p[0], y = (double)p[1], z = (double)p[2];

	*sx = (float)(s * x);
	*sy = (float)(-s * (y * se + z * ce));
	*depth = (float)(y * ce - z * se);
}

float m3d_wrap(float deg)
{
	double d = fmod((double)deg + 180.0, 360.0);

	if (d < 0) {
		d += 360.0;
	}
	return (float)(d - 180.0);
}

float m3d_screen_to_facing(const struct m3d_view *v, float dx, float dy)
{
	double se = sin(DEG2RAD(v->elevation));

	if (se < 0.05) {
		se = 0.05;
	}
	if (dx == 0.0f && dy == 0.0f) {
		return -90.0f;
	}
	return m3d_wrap((float)(atan2(-(double)dy / se, (double)dx) * 180.0 / M_PI));
}

float m3d_dir_to_facing(int dir)
{
	// dir 1..8 steps (dirxadd, diryadd) = (+1,+1), (0,+2), (-1,+1), (-2,0), ... on screen
	return m3d_wrap(-45.0f * (float)dir);
}

float m3d_turn_toward(float cur, float target, float max_step)
{
	float diff = m3d_wrap(target - cur);

	if (diff > max_step) {
		diff = max_step;
	} else if (diff < -max_step) {
		diff = -max_step;
	}
	return m3d_wrap(cur + diff);
}

// ---------------------------------------------------------------- actions

const char *m3d_action_name(int action)
{
	switch (action) {
	case 1:
		return "walk";
	case 2:
	case 3:
		return "take";
	case 4:
		return "attack1";
	case 5:
		return "attack2";
	case 6:
		return "attack3";
	case 7:
	case 24:
		return "use";
	case 10:
	case 11:
	case 12:
	case 13:
	case 17:
	case 18:
	case 20:
	case 21:
		return "cast";
	case 14:
	case 15:
	case 16:
	case 19:
	case 22:
	case 23:
	case 25:
	case 26:
	case 27:
	case 28:
		return "cast_self";
	case 50:
		return "die";
	default:
		return "idle";
	}
}

double m3d_action_phase(int action, double t)
{
	switch (action) {
	case 10:
	case 12:
	case 17:
	case 20:
		return t * 0.5; // first half of a ranged spell
	case 11:
	case 13:
	case 18:
	case 21:
		return 0.5 + t * 0.5; // second half
	default:
		return t;
	}
}

// ---------------------------------------------------------------- build

struct m3d_scratch {
	int cap, tcap;
	float *sx, *sy, *depth;
	uint8_t *rgb;
	float *tdepth;
	int *order;
};

static struct m3d_scratch scratch;
static const float *sort_depth;

static int grow(int nverts, int ntris)
{
	if (nverts > scratch.cap) {
		float *a = realloc(scratch.sx, sizeof(float) * (size_t)nverts);
		float *b = a ? realloc(scratch.sy, sizeof(float) * (size_t)nverts) : NULL;
		float *c = b ? realloc(scratch.depth, sizeof(float) * (size_t)nverts) : NULL;
		uint8_t *d = c ? realloc(scratch.rgb, 3u * (size_t)nverts) : NULL;

		if (a) {
			scratch.sx = a;
		}
		if (b) {
			scratch.sy = b;
		}
		if (c) {
			scratch.depth = c;
		}
		if (!d) {
			return 0;
		}
		scratch.rgb = d;
		scratch.cap = nverts;
	}
	if (ntris > scratch.tcap) {
		float *a = realloc(scratch.tdepth, sizeof(float) * (size_t)ntris);
		int *b = a ? realloc(scratch.order, sizeof(int) * (size_t)ntris) : NULL;

		if (a) {
			scratch.tdepth = a;
		}
		if (!b) {
			return 0;
		}
		scratch.order = b;
		scratch.tcap = ntris;
	}
	return 1;
}

static int cmp_far_first(const void *pa, const void *pb)
{
	float a = sort_depth[*(const int *)pa], b = sort_depth[*(const int *)pb];

	if (a > b) {
		return -1;
	}
	if (a < b) {
		return 1;
	}
	return *(const int *)pa - *(const int *)pb; // stable for equal depths
}

static uint8_t clamp255(double v)
{
	if (v < 0) {
		return 0;
	}
	if (v > 255) {
		return 255;
	}
	return (uint8_t)(v + 0.5);
}

int m3d_build(const struct a4m_model *m, const float *skin, const struct m3d_view *v, const struct m3d_draw *d,
    struct m3d_vert2d *out, float *bbox)
{
	double r = DEG2RAD((double)d->facing + 90.0), cr = cos(r), sr = sin(r);
	double az = DEG2RAD(v->light_az), el = DEG2RAD(v->light_el);
	double L[3] = {sin(az) * cos(el), -cos(az) * cos(el), sin(el)};
	int i, k, ntris = m->nindices / 3, nvis = 0, n = 0;

	bbox[0] = bbox[1] = 1e9f;
	bbox[2] = bbox[3] = -1e9f;
	if (!grow(m->nverts, ntris)) {
		return 0;
	}

	// skin, face, project and light every vertex
	for (i = 0; i < m->nverts; i++) {
		const struct a4m_vertex *vx = &m->verts[i];
		float p[3] = {0, 0, 0}, nn[3] = {0, 0, 0}, w[3], tmp[3];
		double wn[3];
		double lit, len;

		for (k = 0; k < 4; k++) {
			float wt = vx->weight[k] / 255.0f;
			int j;

			if (!vx->weight[k]) {
				continue;
			}
			m3d_mat_apply(skin + vx->bone[k] * A4M_MAT, vx->pos, tmp);
			for (j = 0; j < 3; j++) {
				p[j] += tmp[j] * wt;
			}
			m3d_mat_apply_dir(skin + vx->bone[k] * A4M_MAT, vx->nrm, tmp);
			for (j = 0; j < 3; j++) {
				nn[j] += tmp[j] * wt;
			}
		}
		w[0] = (float)((double)p[0] * cr - (double)p[1] * sr);
		w[1] = (float)((double)p[0] * sr + (double)p[1] * cr);
		w[2] = p[2];
		wn[0] = (double)nn[0] * cr - (double)nn[1] * sr;
		wn[1] = (double)nn[0] * sr + (double)nn[1] * cr;
		wn[2] = (double)nn[2];
		len = sqrt(wn[0] * wn[0] + wn[1] * wn[1] + wn[2] * wn[2]);
		if (len > 1e-6) {
			for (k = 0; k < 3; k++) {
				wn[k] /= len;
			}
		}
		m3d_project(v, d->scale, w, &scratch.sx[i], &scratch.sy[i], &scratch.depth[i]);

		lit = wn[0] * L[0] + wn[1] * L[1] + wn[2] * L[2];
		lit = ((double)v->ambient + (double)v->key * (lit > 0 ? lit : 0)) * (double)d->brightness;
		for (k = 0; k < 3; k++) {
			int base = vx->rgba[k];

			if (vx->key && (d->key_used & (1u << vx->key))) {
				base = d->key_rgb[vx->key][k];
			}
			scratch.rgb[i * 3 + k] = clamp255((double)base * lit);
		}
	}

	// cull triangles facing away from the camera, collect the rest with their depth
	for (i = 0; i < ntris; i++) {
		int a = m->indices[i * 3], b = m->indices[i * 3 + 1], c = m->indices[i * 3 + 2];
		float cross;

		if (!(d->part_mask & (1u << m->verts[a].part))) {
			continue;
		}
		// faces are counter-clockwise seen from outside; on a y-down screen a
		// front face therefore has a negative cross product
		cross = (scratch.sx[b] - scratch.sx[a]) * (scratch.sy[c] - scratch.sy[a]) -
		        (scratch.sy[b] - scratch.sy[a]) * (scratch.sx[c] - scratch.sx[a]);
		if (cross >= 0.0f) {
			continue;
		}
		scratch.tdepth[i] = (scratch.depth[a] + scratch.depth[b] + scratch.depth[c]) / 3.0f;
		scratch.order[nvis++] = i;
	}
	sort_depth = scratch.tdepth;
	qsort(scratch.order, (size_t)nvis, sizeof(int), cmp_far_first);

	for (i = 0; i < nvis; i++) {
		int t = scratch.order[i];

		for (k = 0; k < 3; k++) {
			int vi = m->indices[t * 3 + k];
			struct m3d_vert2d *o = &out[n++];

			o->x = scratch.sx[vi];
			o->y = scratch.sy[vi];
			o->r = scratch.rgb[vi * 3 + 0];
			o->g = scratch.rgb[vi * 3 + 1];
			o->b = scratch.rgb[vi * 3 + 2];
			o->a = 255;
			if (o->x < bbox[0]) {
				bbox[0] = o->x;
			}
			if (o->y < bbox[1]) {
				bbox[1] = o->y;
			}
			if (o->x > bbox[2]) {
				bbox[2] = o->x;
			}
			if (o->y > bbox[3]) {
				bbox[3] = o->y;
			}
		}
	}
	return n;
}
