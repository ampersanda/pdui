// p3d — software 3D pipeline for the Playdate (see p3d.h).

#include "p3d.h"

#include <math.h>
#include <stdlib.h>

// Flat-shading ramp: 4 dither densities (bit set = white), opaque mask.
static LCDPattern p3d_shades[4] = {
    // ~12% black
    { 0xFF, 0xBB, 0xFF, 0xEE, 0xFF, 0xBB, 0xFF, 0xEE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF },
    // 25% black
    { 0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77, 0xDD, 0x77, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF },
    // 50% black
    { 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF },
    // 75% black
    { 0x44, 0x11, 0x44, 0x11, 0x44, 0x11, 0x44, 0x11, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF },
};

void p3d_make_torus(float (*verts)[3], int (*faces)[4], int maj, int min, float R, float r) {
    const float tau = 6.2831853f;
    for (int i = 0; i < maj; i++) {
        float a = tau * (float)i / (float)maj;
        float ca = cosf(a), sa = sinf(a);
        for (int j = 0; j < min; j++) {
            float b = tau * (float)j / (float)min;
            float ring = R + r * cosf(b);
            float* v = verts[i * min + j];
            v[0] = ca * ring;
            v[1] = r * sinf(b);
            v[2] = sa * ring;
        }
    }
    // Wound so cross(e1, e2) points out of the tube.
    for (int i = 0; i < maj; i++) {
        int i2 = (i + 1) % maj;
        for (int j = 0; j < min; j++) {
            int j2 = (j + 1) % min;
            int* f = faces[i * min + j];
            f[0] = i * min + j;
            f[1] = i * min + j2;
            f[2] = i2 * min + j2;
            f[3] = i2 * min + j;
        }
    }
}

// View-space vertices for the whole scene (camera is axis-aligned, so view
// space = world space) plus their screen projections.
static float p3d_vx[P3D_SCENE_VERTS];
static float p3d_vy[P3D_SCENE_VERTS];
static float p3d_vz[P3D_SCENE_VERTS];
static float p3d_px[P3D_SCENE_VERTS];
static float p3d_py[P3D_SCENE_VERTS];

typedef struct {
    short mesh;
    short face;
    float depth; // mean view-space z of the face
} P3dDrawn;

static P3dDrawn p3d_drawn[P3D_SCENE_FACES];

static int p3d_depth_cmp(const void* a, const void* b) {
    float da = ((const P3dDrawn*)a)->depth;
    float db = ((const P3dDrawn*)b)->depth;
    return (da < db) - (da > db); // farthest (largest z) first
}

void p3d_render(const P3dScene* scene, const P3dCamera* camera, PlaydateAPI* pd, PuiRect viewport) {
    float cx = viewport.x + viewport.width * 0.5f;
    float cyc = viewport.y + viewport.height * 0.5f;
    float half = (viewport.width < viewport.height ? viewport.width : viewport.height) * 0.5f;
    float ppu = half * camera->zoom; // projected px per unit at z = 0
    float dist = camera->distance;

    // Pass 1: transform + project every vertex; remember each mesh's base.
    int base[16];
    int used = 0;
    int count = scene->count;
    if (count > 16)
        count = 16;
    for (int m = 0; m < count; m++) {
        const P3dMesh* mesh = &scene->meshes[m];
        const P3dGeometry* g = mesh->geometry;
        base[m] = used;
        if (g == NULL || used + g->nverts > P3D_SCENE_VERTS) {
            base[m] = -1;
            continue;
        }
        float s = (mesh->scale != 0.0f) ? mesh->scale : 1.0f;
        float cp = cosf(mesh->rotation[0]), sp = sinf(mesh->rotation[0]);
        float cy = cosf(mesh->rotation[1]), sy = sinf(mesh->rotation[1]);
        float cr = cosf(mesh->rotation[2]), sr = sinf(mesh->rotation[2]);
        for (int i = 0; i < g->nverts; i++) {
            float x = g->verts[i][0] * s;
            float y = g->verts[i][1] * s;
            float z = g->verts[i][2] * s;
            // yaw (y), then pitch (x), then roll (z)
            float x1 = x * cy + z * sy;
            float z1 = -x * sy + z * cy;
            float y1 = y * cp - z1 * sp;
            float z2 = y * sp + z1 * cp;
            float x2 = x1 * cr - y1 * sr;
            float y2 = x1 * sr + y1 * cr;
            x2 += mesh->position[0];
            y2 += mesh->position[1];
            z2 += mesh->position[2];
            float w = ppu / (z2 + dist);
            p3d_vx[used] = x2;
            p3d_vy[used] = y2;
            p3d_vz[used] = z2;
            p3d_px[used] = cx + x2 * w;
            p3d_py[used] = cyc + y2 * w;
            used++;
        }
    }

    // Pass 2: cull (shaded only) and collect faces with their depth.
    int ndrawn = 0;
    for (int m = 0; m < count; m++) {
        const P3dMesh* mesh = &scene->meshes[m];
        if (base[m] < 0)
            continue;
        const P3dGeometry* g = mesh->geometry;
        for (int f = 0; f < g->nfaces && ndrawn < P3D_SCENE_FACES; f++) {
            const int* q = g->faces[f];
            int npts = (q[3] < 0) ? 3 : 4;
            int a = base[m] + q[0], b = base[m] + q[1], c = base[m] + q[2];
            if (mesh->material == P3D_SHADED) {
                float e1x = p3d_vx[b] - p3d_vx[a], e1y = p3d_vy[b] - p3d_vy[a];
                float e2x = p3d_vx[c] - p3d_vx[a], e2y = p3d_vy[c] - p3d_vy[a];
                float nz = e1x * e2y - e1y * e2x;
                if (nz >= 0.0f)
                    continue; // facing away from the -z camera
            }
            float depth = 0.0f;
            for (int k = 0; k < npts; k++)
                depth += p3d_vz[base[m] + q[k]];
            p3d_drawn[ndrawn].mesh = (short)m;
            p3d_drawn[ndrawn].face = (short)f;
            p3d_drawn[ndrawn].depth = depth / (float)npts;
            ndrawn++;
        }
    }
    // Painter's algorithm: farthest faces first, across all meshes.
    qsort(p3d_drawn, (size_t)ndrawn, sizeof(P3dDrawn), p3d_depth_cmp);

    // Pass 3: draw.
    for (int d = 0; d < ndrawn; d++) {
        const P3dMesh* mesh = &scene->meshes[p3d_drawn[d].mesh];
        const P3dGeometry* g = mesh->geometry;
        const int* q = g->faces[p3d_drawn[d].face];
        int npts = (q[3] < 0) ? 3 : 4;
        int b0 = base[p3d_drawn[d].mesh];
        int coords[8];
        for (int k = 0; k < npts; k++) {
            coords[2 * k] = (int)(p3d_px[b0 + q[k]] + 0.5f);
            coords[2 * k + 1] = (int)(p3d_py[b0 + q[k]] + 0.5f);
        }
        if (mesh->material == P3D_SHADED) {
            int a = b0 + q[0], b = b0 + q[1], c = b0 + q[2];
            float e1x = p3d_vx[b] - p3d_vx[a], e1y = p3d_vy[b] - p3d_vy[a],
                  e1z = p3d_vz[b] - p3d_vz[a];
            float e2x = p3d_vx[c] - p3d_vx[a], e2y = p3d_vy[c] - p3d_vy[a],
                  e2z = p3d_vz[c] - p3d_vz[a];
            float nx = e1y * e2z - e1z * e2y;
            float ny = e1z * e2x - e1x * e2z;
            float nz = e1x * e2y - e1y * e2x;
            float len = sqrtf(nx * nx + ny * ny + nz * nz);
            float lum = 0.0f;
            if (len > 0.0f)
                lum = (nx * scene->light[0] + ny * scene->light[1] + nz * scene->light[2]) / len;
            int shade = (lum > 0.5f) ? 0 : (lum > 0.0f) ? 1 : (lum > -0.5f) ? 2 : 3;
            pd->graphics->fillPolygon(
                npts, coords, (LCDColor)(uintptr_t)p3d_shades[shade], kPolygonFillNonZero);
        }
        for (int k = 0; k < npts; k++) {
            int j = (k + 1) % npts;
            pd->graphics->drawLine(
                coords[2 * k], coords[2 * k + 1], coords[2 * j], coords[2 * j + 1], 1, kColorBlack);
        }
    }
}
