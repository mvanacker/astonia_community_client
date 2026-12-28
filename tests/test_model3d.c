/*
 * Tests for the Astonia 4 3D model core (src/game/model3d.c): .a4m parsing and
 * its error checks, matrix helpers, action sampling, the iso projection
 * matching the 2D art, facing and turning, client action mapping, and the
 * triangle build (culling, depth sort, part mask, player colours). The last
 * test loads the real res/models/warrior.a4m when it is present.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "test.h"
#include "../src/game/model3d.h"

#define NEAR(a, b, eps) (fabs((double)(a) - (double)(b)) < (eps))

// ---------------------------------------------------------------- tiny .a4m writer

struct buf {
	uint8_t d[8192];
	size_t n;
};

static void put8(struct buf *b, int v)
{
	b->d[b->n++] = (uint8_t)v;
}

static void put16(struct buf *b, int v)
{
	put8(b, v & 255);
	put8(b, (v >> 8) & 255);
}

static void put32(struct buf *b, uint32_t v)
{
	put16(b, (int)(v & 0xffff));
	put16(b, (int)(v >> 16));
}

static void putf(struct buf *b, float f)
{
	uint32_t u;

	memcpy(&u, &f, 4);
	put32(b, u);
}

static void putname(struct buf *b, const char *s)
{
	int i;

	for (i = 0; i < A4M_NAMELEN; i++) {
		put8(b, i < (int)strlen(s) ? s[i] : 0);
	}
}

static void putmat(struct buf *b, float tx, float ty, float tz)
{
	float m[12] = {1, 0, 0, tx, 0, 1, 0, ty, 0, 0, 1, tz};
	int i;

	for (i = 0; i < 12; i++) {
		putf(b, m[i]);
	}
}

static void putvert(struct buf *b, float x, float y, float z, float nx, float ny, float nz, int bone, int key, int part)
{
	putf(b, x);
	putf(b, y);
	putf(b, z);
	putf(b, nx);
	putf(b, ny);
	putf(b, nz);
	put8(b, 200);
	put8(b, 100);
	put8(b, 50);
	put8(b, 255); // rgba
	put8(b, bone);
	put8(b, 0);
	put8(b, 0);
	put8(b, 0);
	put8(b, 255);
	put8(b, 0);
	put8(b, 0);
	put8(b, 0); // weights
	put8(b, key);
	put8(b, part);
	put8(b, 0);
	put8(b, 0);
}

// Two triangles facing the camera (-Y side), one on bone 0 at y=0 (part 0, key 1),
// one on bone 1 behind it at y=+1 (part 1). Bone 1's "walk" moves it up by 1.
// Then one triangle wound the other way (facing away). Two actions.
static void make_model(struct buf *b)
{
	int i;

	memset(b, 0, sizeof(*b));
	b->d[0] = 'A';
	b->d[1] = '4';
	b->d[2] = 'M';
	b->d[3] = 0;
	b->n = 4;
	put16(b, A4M_VERSION);
	put16(b, A4M_HEADSIZE);
	put32(b, 9); // verts
	put32(b, 9); // indices
	put16(b, 2); // bones
	put16(b, 2); // actions
	putf(b, 24.0f);
	put32(b, 0);
	put32(b, 0);
	// front-facing in world: counter-clockwise seen from -Y (x right, z up)
	putvert(b, 0, 0, 0, 0, -1, 0, 0, 1, 0);
	putvert(b, 1, 0, 0, 0, -1, 0, 0, 1, 0);
	putvert(b, 0, 0, 1, 0, -1, 0, 0, 1, 0);
	putvert(b, 0, 1, 0, 0, -1, 0, 1, 0, 1);
	putvert(b, 1, 1, 0, 0, -1, 0, 1, 0, 1);
	putvert(b, 0, 1, 1, 0, -1, 0, 1, 0, 1);
	// facing away: same corners, reversed winding
	putvert(b, 0, -1, 0, 0, 1, 0, 0, 0, 0);
	putvert(b, 0, -1, 1, 0, 1, 0, 0, 0, 0);
	putvert(b, 1, -1, 0, 0, 1, 0, 0, 0, 0);
	for (i = 0; i < 9; i++) {
		put16(b, i);
	}
	put16(b, 0); // pad to 4 bytes (odd index count)
	putname(b, "root");
	put16(b, 0xffff); // parent -1
	put16(b, 0);
	putmat(b, 0, 0, 0);
	putname(b, "arm");
	put16(b, 0);
	put16(b, 0);
	putmat(b, 0, 0, 1);
	// idle: 1 frame, rest pose
	putname(b, "idle");
	put16(b, 1);
	put16(b, 1);
	putmat(b, 0, 0, 0);
	putmat(b, 0, 0, 1);
	// walk: 2 frames, not looping; bone 1 goes from rest to +1 up
	putname(b, "walk");
	put16(b, 2);
	put16(b, 0);
	putmat(b, 0, 0, 0);
	putmat(b, 0, 0, 1);
	putmat(b, 0, 0, 0);
	putmat(b, 0, 0, 2);
}

TEST(test_parse_ok)
{
	struct buf b;
	struct a4m_model m;

	make_model(&b);
	ASSERT_EQ_INT(A4M_OK, a4m_parse(&m, b.d, b.n));
	ASSERT_EQ_INT(9, m.nverts);
	ASSERT_EQ_INT(9, m.nindices);
	ASSERT_EQ_INT(2, m.nbones);
	ASSERT_EQ_INT(2, m.nactions);
	ASSERT_EQ_INT(-1, m.bones[0].parent);
	ASSERT_EQ_INT(0, m.bones[1].parent);
	ASSERT_TRUE(!strcmp(m.bones[1].name, "arm"));
	ASSERT_EQ_INT(1, a4m_find_action(&m, "walk"));
	ASSERT_EQ_INT(-1, a4m_find_action(&m, "fly"));
	ASSERT_EQ_INT(1, m.actions[0].loops);
	ASSERT_EQ_INT(0, m.actions[1].loops);
	ASSERT_TRUE(NEAR(m.bones[1].inv_bind[11], -1.0, 1e-6));
	ASSERT_EQ_INT(1, m.verts[0].key);
	ASSERT_EQ_INT(1, m.verts[3].part);
	a4m_free(&m);
}

TEST(test_parse_errors)
{
	struct buf b;
	struct a4m_model m;
	size_t cut;

	make_model(&b);
	b.d[0] = 'X';
	ASSERT_EQ_INT(A4M_ERR_MAGIC, a4m_parse(&m, b.d, b.n));

	make_model(&b);
	b.d[4] = 9; // version
	ASSERT_EQ_INT(A4M_ERR_VERSION, a4m_parse(&m, b.d, b.n));

	make_model(&b);
	for (cut = 0; cut < b.n; cut += 7) { // every truncation fails cleanly
		ASSERT_TRUE(a4m_parse(&m, b.d, cut) != A4M_OK);
	}

	make_model(&b);
	b.d[A4M_HEADSIZE + 9 * A4M_VERTSIZE] = 50; // first index out of range
	ASSERT_EQ_INT(A4M_ERR_RANGE, a4m_parse(&m, b.d, b.n));

	make_model(&b);
	b.d[A4M_HEADSIZE + 28] = 7; // vertex 0 bone 7 of 2
	ASSERT_EQ_INT(A4M_ERR_RANGE, a4m_parse(&m, b.d, b.n));

	make_model(&b);
	b.d[12] = 4; // 4 indices: not a multiple of 3
	ASSERT_EQ_INT(A4M_ERR_RANGE, a4m_parse(&m, b.d, b.n));
}

TEST(test_matrices)
{
	float a[12] = {0, -1, 0, 1, 1, 0, 0, 2, 0, 0, 1, 3}; // 90 degrees about Z, then move
	float inv[12], id[12], p[3] = {1, 0, 0}, q[3];

	m3d_mat_inverse(inv, a);
	m3d_mat_mul(id, a, inv);
	ASSERT_TRUE(NEAR(id[0], 1, 1e-6) && NEAR(id[5], 1, 1e-6) && NEAR(id[10], 1, 1e-6));
	ASSERT_TRUE(NEAR(id[1], 0, 1e-6) && NEAR(id[3], 0, 1e-6) && NEAR(id[7], 0, 1e-6) && NEAR(id[11], 0, 1e-6));
	m3d_mat_apply(a, p, q);
	ASSERT_TRUE(NEAR(q[0], 1, 1e-6) && NEAR(q[1], 3, 1e-6) && NEAR(q[2], 3, 1e-6));
	m3d_mat_apply_dir(a, p, q);
	ASSERT_TRUE(NEAR(q[0], 0, 1e-6) && NEAR(q[1], 1, 1e-6) && NEAR(q[2], 0, 1e-6));
}

TEST(test_sample)
{
	struct buf b;
	struct a4m_model m;
	float skin[2 * A4M_MAT];

	make_model(&b);
	ASSERT_EQ_INT(A4M_OK, a4m_parse(&m, b.d, b.n));
	// rest pose: skinning matrices are identity
	a4m_sample(&m, 0, 0.3, skin);
	ASSERT_TRUE(NEAR(skin[A4M_MAT + 11], 0, 1e-6));
	// walk halfway: bone 1 moved up by 0.5
	a4m_sample(&m, 1, 0.5, skin);
	ASSERT_TRUE(NEAR(skin[A4M_MAT + 11], 0.5, 1e-6));
	ASSERT_TRUE(NEAR(skin[11], 0, 1e-6));
	// non-looping actions clamp
	a4m_sample(&m, 1, 7.0, skin);
	ASSERT_TRUE(NEAR(skin[A4M_MAT + 11], 1.0, 1e-6));
	// unknown action: identity
	a4m_sample(&m, 9, 0.5, skin);
	ASSERT_TRUE(NEAR(skin[A4M_MAT + 0], 1, 1e-6) && NEAR(skin[A4M_MAT + 11], 0, 1e-6));
	a4m_free(&m);
}

TEST(test_projection_matches_tiles)
{
	struct m3d_view v;
	float sx, sy, depth;
	float step[3] = {0.70710678f, -0.70710678f, 0}; // one tile along a map axis
	float up[3] = {0, 0, 1.837f}; // measured warrior height
	float near_[3] = {0, -1, 0}, far_[3] = {0, 1, 0};
	float dn, df;

	m3d_view_default(&v);
	m3d_project(&v, 1.0f, step, &sx, &sy, &depth);
	ASSERT_TRUE(NEAR(sx, 20, 0.01)); // the engine steps 20 px right, 10 px down
	ASSERT_TRUE(NEAR(sy, 10, 0.01));
	m3d_project(&v, 1.0f, up, &sx, &sy, &depth);
	ASSERT_TRUE(NEAR(sy, -45, 0.1)); // old sprite: top 45 px above the ground point
	m3d_project(&v, 1.0f, near_, &sx, &sy, &dn);
	m3d_project(&v, 1.0f, far_, &sx, &sy, &df);
	ASSERT_TRUE(df > dn);
	v.zoom = 2.0f;
	m3d_project(&v, 1.0f, step, &sx, &sy, &depth);
	ASSERT_TRUE(NEAR(sx, 40, 0.01));
}

TEST(test_facing)
{
	struct m3d_view v;
	int dir;

	m3d_view_default(&v);
	// the 8 client directions step (20,10), (0,20), (-20,10), (-40,0), ... on screen
	{
		static const int dx[8] = {20, 0, -20, -40, -20, 0, 20, 40};
		static const int dy[8] = {10, 20, 10, 0, -10, -20, -10, 0};

		for (dir = 1; dir <= 8; dir++) {
			float a = m3d_dir_to_facing(dir);
			float b = m3d_screen_to_facing(&v, (float)dx[dir - 1], (float)dy[dir - 1]);
			ASSERT_TRUE(NEAR(m3d_wrap(a - b), 0, 0.01));
		}
	}
	ASSERT_TRUE(NEAR(m3d_dir_to_facing(2), -90, 1e-4)); // walking down faces the viewer
	ASSERT_TRUE(NEAR(m3d_wrap(190), -170, 1e-4));
	ASSERT_TRUE(NEAR(m3d_wrap(-180), -180, 1e-4));
	// turning takes the short way round and stops at the target
	ASSERT_TRUE(NEAR(m3d_turn_toward(170, -170, 5), 175, 1e-4));
	ASSERT_TRUE(NEAR(m3d_turn_toward(-170, 170, 5), -175, 1e-4));
	ASSERT_TRUE(NEAR(m3d_turn_toward(10, 12, 5), 12, 1e-4));
	ASSERT_TRUE(NEAR(m3d_turn_toward(0, 90, 30), 30, 1e-4));
}

TEST(test_actions)
{
	ASSERT_TRUE(!strcmp(m3d_action_name(0), "idle"));
	ASSERT_TRUE(!strcmp(m3d_action_name(60), "idle"));
	ASSERT_TRUE(!strcmp(m3d_action_name(1), "walk"));
	ASSERT_TRUE(!strcmp(m3d_action_name(4), "attack1"));
	ASSERT_TRUE(!strcmp(m3d_action_name(5), "attack2"));
	ASSERT_TRUE(!strcmp(m3d_action_name(6), "attack3"));
	ASSERT_TRUE(!strcmp(m3d_action_name(3), "take"));
	ASSERT_TRUE(!strcmp(m3d_action_name(24), "use"));
	ASSERT_TRUE(!strcmp(m3d_action_name(11), "cast"));
	ASSERT_TRUE(!strcmp(m3d_action_name(23), "cast_self"));
	ASSERT_TRUE(!strcmp(m3d_action_name(50), "die"));
	ASSERT_TRUE(NEAR(m3d_action_phase(10, 1.0), 0.5, 1e-9));
	ASSERT_TRUE(NEAR(m3d_action_phase(11, 0.0), 0.5, 1e-9));
	ASSERT_TRUE(NEAR(m3d_action_phase(11, 1.0), 1.0, 1e-9));
	ASSERT_TRUE(NEAR(m3d_action_phase(4, 0.25), 0.25, 1e-9));
}

TEST(test_build)
{
	struct buf b;
	struct a4m_model m;
	struct m3d_view v;
	struct m3d_draw d;
	struct m3d_vert2d out[9];
	float skin[2 * A4M_MAT], bbox[4];
	int n;

	make_model(&b);
	ASSERT_EQ_INT(A4M_OK, a4m_parse(&m, b.d, b.n));
	m3d_view_default(&v);
	memset(&d, 0, sizeof(d));
	d.facing = -90.0f; // rest pose: faces the camera
	d.scale = 1.0f;
	d.brightness = 1.0f;
	d.part_mask = 3;
	a4m_sample(&m, 0, 0.0, skin);

	n = m3d_build(&m, skin, &v, &d, out, bbox);
	ASSERT_EQ_INT(6, n); // the back-facing triangle is culled
	// far triangle (part 1, y=+1) first, then the near one (part 0, y=0)
	ASSERT_TRUE(out[0].y < out[3].y);
	ASSERT_TRUE(bbox[0] <= 0.0f && bbox[2] >= 28.0f);

	// part mask hides part 1
	d.part_mask = 1;
	n = m3d_build(&m, skin, &v, &d, out, bbox);
	ASSERT_EQ_INT(3, n);

	// colour key 1 replaced, brightness scales
	d.key_used = 1u << 1;
	d.key_rgb[1][0] = 0;
	d.key_rgb[1][1] = 250;
	d.key_rgb[1][2] = 0;
	n = m3d_build(&m, skin, &v, &d, out, bbox);
	ASSERT_EQ_INT(0, out[0].r);
	ASSERT_TRUE(out[0].g > 100);

	// turned around: the triangles that faced the camera now face away
	d.part_mask = 3;
	d.key_used = 0;
	d.facing = 90.0f;
	n = m3d_build(&m, skin, &v, &d, out, bbox);
	ASSERT_EQ_INT(3, n);
	a4m_free(&m);
}

TEST(test_real_model)
{
	static const char *names[] = {
	    "idle", "walk", "attack1", "attack2", "attack3", "use", "take", "cast", "cast_self", "die"};
	struct a4m_model m;
	struct m3d_view v;
	struct m3d_draw d;
	FILE *fp = fopen("res/models/warrior.a4m", "rb");
	uint8_t *data;
	long len;
	float *skin, bbox[4];
	struct m3d_vert2d *out;
	int i, n;

	if (!fp) {
		printf("  (res/models/warrior.a4m not found, skipped)\n");
		return;
	}
	fseek(fp, 0, SEEK_END);
	len = ftell(fp);
	fseek(fp, 0, SEEK_SET);
	data = malloc((size_t)len);
	ASSERT_TRUE(data && fread(data, 1, (size_t)len, fp) == (size_t)len);
	fclose(fp);
	ASSERT_EQ_INT(A4M_OK, a4m_parse(&m, data, (size_t)len));
	free(data);
	for (i = 0; i < (int)(sizeof(names) / sizeof(names[0])); i++) {
		ASSERT_TRUE(a4m_find_action(&m, names[i]) >= 0);
	}
	skin = malloc(sizeof(float) * A4M_MAT * (size_t)m.nbones);
	out = malloc(sizeof(*out) * (size_t)m.nindices);
	m3d_view_default(&v);
	memset(&d, 0, sizeof(d));
	d.facing = -90.0f;
	d.scale = 1.0f;
	d.brightness = 1.0f;
	d.part_mask = 7;
	a4m_sample(&m, a4m_find_action(&m, "idle"), 0.0, skin);
	n = m3d_build(&m, skin, &v, &d, out, bbox);
	ASSERT_TRUE(n > 0 && n < m.nindices); // some faces culled, many drawn
	// the figure stands on the ground point and is as tall as the old sprite (45..47 px)
	ASSERT_TRUE(bbox[3] > -1.0f && bbox[3] < 4.0f);
	ASSERT_TRUE(bbox[1] < -42.0f && bbox[1] > -52.0f);
	ASSERT_TRUE(bbox[0] > -20.0f && bbox[2] < 20.0f);
	free(skin);
	free(out);
	a4m_free(&m);
}

TEST_MAIN(test_parse_ok(); test_parse_errors(); test_matrices(); test_sample(); test_projection_matches_tiles();
    test_facing(); test_actions(); test_build(); test_real_model();)
