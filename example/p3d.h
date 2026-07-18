// p3d — a palm-sized three.js for the Playdate.
//
// Same mental model as three.js, shrunk to 1-bit: build Geometry (shared
// vertex/face data), give each Mesh a geometry + material + transform, put
// the meshes in a Scene with a light, and render through a Camera into a
// viewport rect. The renderer is a software pipeline: euler rotation,
// perspective projection, backface culling, a global painter's-algorithm
// depth sort across all meshes, and flat shading via ordered-dither fills.

#ifndef P3D_H
#define P3D_H

#include "pd_api.h"
#include "pui.h" // PuiRect

// Per-geometry / per-scene hard caps (static work buffers, no allocation).
#define P3D_MAX_VERTS 64 // vertices per geometry
#define P3D_SCENE_VERTS 192 // vertices across the whole scene
#define P3D_SCENE_FACES 128 // faces across the whole scene

// Shared, immutable vertex/face data (three.js BufferGeometry).
// Faces are quads; faces[i][3] < 0 marks a triangle. Wind faces so that
// cross(v1 - v0, v2 - v0) points outward.
typedef struct {
    const float (*verts)[3];
    int nverts;
    const int (*faces)[4];
    int nfaces;
} P3dGeometry;

// three.js Material, reduced to the two looks that read on 1-bit.
typedef enum {
    P3D_SHADED, // dither fill from the scene light + black edges
    P3D_WIREFRAME, // edges only, no culling (see-through)
} P3dMaterial;

// three.js Mesh: geometry + material + object transform.
typedef struct {
    const P3dGeometry* geometry;
    P3dMaterial material;
    float position[3]; // world-space offset
    float rotation[3]; // euler radians: [0] pitch (x), [1] yaw (y), [2] roll (z)
    float scale; // uniform; 0 is treated as 1
} P3dMesh;

// Orbit-style camera on the -z axis looking at the origin.
typedef struct {
    float distance; // world units from the origin; keep > scene radius
    float zoom; // 1.0 ≈ a unit at the origin spans half the viewport
} P3dCamera;

typedef struct {
    const P3dMesh* meshes;
    int count;
    float light[3]; // unit-ish vector pointing toward the light
} P3dScene;

// Fills caller-owned arrays (each maj * min long) with a torus: `R` ring
// radius, `r` tube radius, maj/min segment counts.
void p3d_make_torus(float (*verts)[3], int (*faces)[4], int maj, int min, float R, float r);

// Draws the scene into `viewport` (already clipped by pui_custom_paint).
void p3d_render(
    const P3dScene* scene, const P3dCamera* camera, PlaydateAPI* pd, PuiRect viewport);

#endif // P3D_H
