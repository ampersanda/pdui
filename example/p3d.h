// A small 3D renderer modelled on three.js: a Scene of Meshes, each a Geometry
// with a material and a transform, drawn through a Camera. Faces are sorted
// by depth across the whole scene and shaded with dither patterns.

#ifndef P3D_H
#define P3D_H

#include "pd_api.h"
#include "pdui.h"

// Anything beyond these limits is not drawn.
#define P3D_SCENE_MESHES 16
#define P3D_SCENE_VERTS 192
#define P3D_SCENE_FACES 128

// Faces are quads; faces[i][3] < 0 marks a triangle. Wind faces so that
// cross(v1 - v0, v2 - v0) points outward.
typedef struct {
    const float (*verts)[3];
    int nverts;
    const int (*faces)[4];
    int nfaces;
} P3dGeometry;

typedef enum {
    P3D_SHADED,
    P3D_WIREFRAME, // see-through
} P3dMaterial;

typedef struct {
    const P3dGeometry* geometry;
    P3dMaterial material;
    float position[3];
    float rotation[3]; // radians: pitch (x), yaw (y), roll (z)
    float scale; // 0 = 1
} P3dMesh;

// Sits on the -z axis and looks at the origin.
typedef struct {
    float distance; // from the origin; keep it outside the scene
    float zoom; // zoom / distance = half viewports per unit at the origin
} P3dCamera;

typedef struct {
    const P3dMesh* meshes;
    int count;
    float light[3]; // direction toward the light, about unit length
} P3dScene;

// Fills arrays of maj * min entries with a torus of ring radius `R` and tube
// radius `r`.
void p3d_make_torus(float (*verts)[3], int (*faces)[4], int maj, int min, float R, float r);

// Does not clip to `viewport`; a pdui_custom_paint already does.
void p3d_render(const P3dScene* scene, const P3dCamera* camera, PlaydateAPI* pd, PduiRect viewport);

#endif // P3D_H
