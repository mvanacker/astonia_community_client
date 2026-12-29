/*
 * Astonia 4: real-time 3D character models (pure logic, no SDL).
 *
 * Loads the .a4m files baked by tools/art/warrior.py (format in
 * tools/art/README.md), samples an action into skinning matrices, skins the
 * mesh on the CPU, projects it with the same orthographic camera the 2D art
 * uses, lights it per vertex and sorts the triangles back to front. The SDL
 * side (src/sdl/sdl_model.c) only draws the resulting triangle list.
 *
 * World space: Z up, one unit = one tile edge, a model in its rest pose faces
 * -Y. The camera looks from the -Y side, tilted down by the elevation angle.
 * Facing angles are degrees in the ground plane, counter-clockwise from +X
 * (so -90 faces the viewer, screen down).
 */

#ifndef MODEL3D_H
#define MODEL3D_H

#include <stddef.h>
#include <stdint.h>

#define A4M_VERSION     1
#define A4M_MAXBONES    64
#define A4M_NAMELEN     32
#define A4M_MAXVERTS    65535
#define A4M_VERTSIZE    40
#define A4M_BONESIZE    84
#define A4M_HEADSIZE    32
#define A4M_MAT         12 // floats per 3x4 row-major matrix
#define A4M_NUMKEYS     4 // colour keys 0 (fixed) and 1..3 (player colours c1..c3)
#define A4M_PART_BODY   0
#define A4M_PART_SWORD  1
#define A4M_PART_SHIELD 2

// parse errors
#define A4M_OK          0
#define A4M_ERR_SHORT   -1
#define A4M_ERR_MAGIC   -2
#define A4M_ERR_VERSION -3
#define A4M_ERR_RANGE   -4
#define A4M_ERR_MEMORY  -5

struct a4m_vertex {
	float pos[3];
	float nrm[3];
	uint8_t rgba[4];
	uint8_t bone[4];
	uint8_t weight[4]; // sum to 255
	uint8_t key; // colour key: 0 fixed, 1..3 player colour c1..c3
	uint8_t part; // A4M_PART_*
};

struct a4m_bone {
	char name[A4M_NAMELEN];
	int parent; // -1 for the root
	float bind[A4M_MAT]; // rest pose, model space
	float inv_bind[A4M_MAT];
};

struct a4m_action {
	char name[A4M_NAMELEN];
	int nframes;
	int loops;
	float *frames; // nframes * nbones * A4M_MAT, pose matrices in model space
};

struct a4m_model {
	int nverts, nindices, nbones, nactions;
	float fps;
	struct a4m_vertex *verts;
	uint16_t *indices;
	struct a4m_bone *bones;
	struct a4m_action *actions;
};

// Camera, light and size settings. All of them can be changed live (#model in the client).
struct m3d_view {
	float elevation; // camera elevation, degrees (30 = the original 2:1 art)
	float ppu; // screen pixels per world unit at 1x (28.28 = 40 px wide tiles)
	float zoom; // extra size multiplier on the model
	float light_az; // key light around the vertical, degrees: 0 = from the camera, -90 = from screen left
	float light_el; // key light height, degrees
	float key; // key light strength
	float ambient; // ambient strength
};

struct m3d_vert2d {
	float x, y; // screen pixels, relative to the model's ground point
	uint8_t r, g, b, a;
};

struct m3d_draw {
	float facing; // degrees, see top of file
	float scale; // sprite scale, 1.0 = 100%
	float brightness; // 1.0 normal; the client's light level maps onto this
	unsigned int part_mask; // bit per A4M_PART_* to draw
	uint8_t key_rgb[A4M_NUMKEYS][3]; // replacement colours for keys 1..3
	unsigned int key_used; // bit per key: replace (1) or keep the baked colour (0)
};

// --- file format
int a4m_parse(struct a4m_model *m, const uint8_t *data, size_t len);
void a4m_free(struct a4m_model *m);
int a4m_find_action(const struct a4m_model *m, const char *name);

// --- matrices (3x4 row-major affine)
void m3d_mat_mul(float *out, const float *a, const float *b);
void m3d_mat_inverse(float *out, const float *m);
void m3d_mat_apply(const float *m, const float *v, float *out);
void m3d_mat_apply_dir(const float *m, const float *v, float *out);

// Skinning matrices (pose * inverse bind) for an action at phase 0..1,
// interpolating between neighbouring frames. skin has nbones * A4M_MAT floats.
void a4m_sample(const struct a4m_model *m, int action, double phase, float *skin);

// --- camera
void m3d_view_default(struct m3d_view *v);
// World point to screen offset (pixels) and depth (larger = farther away).
void m3d_project(const struct m3d_view *v, float scale, const float *p, float *sx, float *sy, float *depth);
// Ground-plane facing for a screen-space direction (dx right, dy down).
float m3d_screen_to_facing(const struct m3d_view *v, float dx, float dy);
// Facing for the client's direction value 1..8 (dir 1 walks down-right).
float m3d_dir_to_facing(int dir);
// Wrap an angle into [-180, 180).
float m3d_wrap(float deg);
// Turn from cur toward target by at most max_step degrees, the short way round.
float m3d_turn_toward(float cur, float target, float max_step);

// --- client actions
// Model action name for a client action id (src/game/sprite.c get_player_sprite).
const char *m3d_action_name(int action);
// Phase 0..1 within the model action for progress t (0..1) through the client
// action; the two halves of the ranged spell animations map onto one action.
double m3d_action_phase(int action, double t);

// --- build the triangle list
// Skins, projects, lights, back-face culls and sorts back to front. out needs
// room for m->nindices vertices. Returns the number of vertices written
// (a multiple of 3) and the screen bounding box of the result.
int m3d_build(const struct a4m_model *m, const float *skin, const struct m3d_view *v, const struct m3d_draw *d,
    struct m3d_vert2d *out, float *bbox);

#endif
