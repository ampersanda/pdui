// Page 5: a 3D scene in a CustomPaint: a big model with two others in orbit.
// The crank turns the model, A changes it, up/down toggle wireframe.

#include "demo.h"
#include "p3d.h"

#include <math.h>

static const float cube_v[8][3] = {
    { -1.0f, -1.0f, -1.0f },
    { 1.0f, -1.0f, -1.0f },
    { 1.0f, 1.0f, -1.0f },
    { -1.0f, 1.0f, -1.0f },
    { -1.0f, -1.0f, 1.0f },
    { 1.0f, -1.0f, 1.0f },
    { 1.0f, 1.0f, 1.0f },
    { -1.0f, 1.0f, 1.0f },
};
static const int cube_f[6][4] = {
    { 3, 2, 1, 0 }, // -z
    { 6, 7, 4, 5 }, // +z
    { 7, 3, 0, 4 }, // -x
    { 2, 6, 5, 1 }, // +x
    { 0, 1, 5, 4 }, // -y
    { 7, 6, 2, 3 }, // +y
};

#define ICO_P 1.618034f // the golden ratio
static const float ico_v[12][3] = {
    { -1.0f, ICO_P, 0.0f },
    { 1.0f, ICO_P, 0.0f },
    { -1.0f, -ICO_P, 0.0f },
    { 1.0f, -ICO_P, 0.0f },
    { 0.0f, -1.0f, ICO_P },
    { 0.0f, 1.0f, ICO_P },
    { 0.0f, -1.0f, -ICO_P },
    { 0.0f, 1.0f, -ICO_P },
    { ICO_P, 0.0f, -1.0f },
    { ICO_P, 0.0f, 1.0f },
    { -ICO_P, 0.0f, -1.0f },
    { -ICO_P, 0.0f, 1.0f },
};
static const int ico_f[20][4] = {
    { 0, 11, 5, -1 },
    { 0, 5, 1, -1 },
    { 0, 1, 7, -1 },
    { 0, 7, 10, -1 },
    { 0, 10, 11, -1 },
    { 1, 5, 9, -1 },
    { 5, 11, 4, -1 },
    { 11, 10, 2, -1 },
    { 10, 7, 6, -1 },
    { 7, 1, 8, -1 },
    { 3, 9, 4, -1 },
    { 3, 4, 2, -1 },
    { 3, 2, 6, -1 },
    { 3, 6, 8, -1 },
    { 3, 8, 9, -1 },
    { 4, 9, 5, -1 },
    { 2, 4, 11, -1 },
    { 6, 2, 10, -1 },
    { 8, 6, 7, -1 },
    { 9, 8, 1, -1 },
};

#define TOR_MAJ 10
#define TOR_MIN 6
static float tor_v[TOR_MAJ * TOR_MIN][3];
static int tor_f[TOR_MAJ * TOR_MIN][4];

static const P3dGeometry geo_cube = { cube_v, 8, cube_f, 6 };
static const P3dGeometry geo_ico = { ico_v, 12, ico_f, 20 };
static const P3dGeometry geo_torus
    = { tor_v, TOR_MAJ* TOR_MIN, tor_f, TOR_MAJ* TOR_MIN }; // filled by init

// `scale` evens out their sizes.
static const struct {
    const P3dGeometry* geo;
    float scale;
    const char* name;
} models[] = {
    { &geo_cube, 1.0f, "cube" },
    { &geo_ico, 0.9f, "icosahedron" },
    { &geo_torus, 1.1f, "torus" },
};
#define MODELS ((int)(sizeof(models) / sizeof(models[0])))

static int model = 2;
static int wireframe;
static float yaw;
static float pitch;

static void init(Demo* d) {
    (void)d;
    p3d_make_torus(tor_v, tor_f, TOR_MAJ, TOR_MIN, 1.05f, 0.45f);
}

static void input(Demo* d) {
    yaw += 0.010f + d->crank * 0.0174533f; // degrees to radians
    pitch += 0.006f;
    if (d->pushed & kButtonA)
        model = (model + 1) % MODELS;
    if (d->pushed & (kButtonUp | kButtonDown))
        wireframe = !wireframe;
}

static void scene_paint(PlaydateAPI* pd, PuiRect b, void* userdata) {
    float t = *(const float*)userdata;
    P3dMesh meshes[3] = {
        {
            .geometry = models[model].geo,
            .material = wireframe ? P3D_WIREFRAME : P3D_SHADED,
            .rotation = { pitch, yaw, 0.0f },
            .scale = models[model].scale,
        },
        {
            .geometry = &geo_cube,
            .material = P3D_SHADED,
            .rotation = { t * 1.7f, t * 2.3f, 0.0f },
            .scale = 0.35f,
            .position = { cosf(t) * 2.4f, sinf(t * 0.7f) * 0.9f, sinf(t) * 2.4f },
        },
        {
            .geometry = &geo_ico,
            .material = P3D_WIREFRAME,
            .rotation = { -t * 2.0f, t * 1.3f, 0.0f },
            .scale = 0.3f,
            .position = { -cosf(t) * 2.4f, -sinf(t * 0.7f) * 0.9f, -sinf(t) * 2.4f },
        },
    };
    P3dScene scene = { meshes, 3, { 0.40f, -0.60f, -0.69f } };
    P3dCamera camera = { .distance = 5.5f, .zoom = 2.4f };
    p3d_render(&scene, &camera, pd, b);
}

static PuiWidget* build(Demo* d) {
    PuiArena* a = &d->arena;
    return pui_default_text_style(a, d->font,
        pui_column(a,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 4.0f,
            },
            PUI_CHILDREN(
                pui_text(a, pui_arena_printf(a, "%s - CustomPaint 3D (p3d)", d->number), NULL),
                pui_expanded(a, 1, pui_custom_paint(a, scene_paint, &d->time)),
                pui_center(a,
                    pui_text(a,
                        pui_arena_printf(a, "%s%s - A model, up wire", models[model].name,
                            wireframe ? " (wire)" : ""),
                        NULL)))));
}

const DemoPage page_scene = { .init = init, .input = input, .build = build };
