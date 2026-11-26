#ifndef CHAO_MESH_H
#define CHAO_MESH_H

// Building Model3D meshes in code.
//
// Winding: front faces are counter-clockwise when seen from outside. Back faces are culled,
// so for something thin that must be visible from both sides (a sheet of paper, a flag),
// add each triangle twice with opposite windings.

#include <stdlib.h>
#include "types.h"

// Frees the model and its geometry. The texture is not freed, since textures are often shared.
void model3d_free(Model3D* model) {
    if (model == NULL) return;
    free(model->vertices);
    free(model->normals);
    free(model->uvs);
    free(model->tris);
    free(model->tri_uvs);
    free(model->tri_normals);
    free(model->colors);
    free(model);
}

// Allocates an empty model; the caller fills in every array.
Model3D* model3d_create(int vertex_count, int normal_count, int uv_count, int tris_count) {
    Model3D* m = (Model3D*)malloc(sizeof(Model3D));
    m->vertices    = (Vector3*)malloc(sizeof(Vector3) * (vertex_count > 0 ? vertex_count : 1));
    m->normals     = (Vector3*)malloc(sizeof(Vector3) * (normal_count > 0 ? normal_count : 1));
    m->uvs         = (Vector2*)malloc(sizeof(Vector2) * (uv_count > 0 ? uv_count : 1));
    m->tris        = (Vector3Int*)malloc(sizeof(Vector3Int) * (tris_count > 0 ? tris_count : 1));
    m->tri_uvs     = (Vector3Int*)malloc(sizeof(Vector3Int) * (tris_count > 0 ? tris_count : 1));
    m->tri_normals = (Vector3Int*)malloc(sizeof(Vector3Int) * (tris_count > 0 ? tris_count : 1));
    m->vertex_count = vertex_count;
    m->normal_count = normal_count;
    m->uv_count     = uv_count;
    m->tris_count  = tris_count;
    m->colors      = NULL;
    m->texture     = NULL;
    m->color       = 0xFFFFFFFF;
    return m;
}

// Gives the model per-vertex colours, all set to fill, and returns the array to fill in
// (colors[i] belongs to vertices[i]). Replaces any colours the model already had.
// Triangles that share a vertex share its colour and blend smoothly; for flat per-face colours,
// every triangle needs its own vertices (model3d_create_from_triangles builds models that way,
// so there colors[i * 3 .. i * 3 + 2] are the corners of triangle i).
uint32_t* model3d_add_vertex_colors(Model3D* m, uint32_t fill) {
    int count = 0;
    for (int i = 0; i < m->tris_count; ++i) {
        Vector3Int t = m->tris[i];
        if (t.x >= count) count = t.x + 1;
        if (t.y >= count) count = t.y + 1;
        if (t.z >= count) count = t.z + 1;
    }
    free(m->colors);
    m->colors = (uint32_t*)malloc(sizeof(uint32_t) * (count > 0 ? count : 1));
    for (int i = 0; i < count; ++i) m->colors[i] = fill;
    return m->colors;
}

// A flat-shaded model from a list of triangles: positions holds 3 corners per triangle.
// Every triangle gets its own face normal; UVs are all (0, 0), so use model->color to colour it.
Model3D* model3d_create_from_triangles(const Vector3* positions, int tris_count) {
    Model3D* m = model3d_create(tris_count * 3, tris_count, 1, tris_count);
    m->uvs[0] = VECTOR2_ZERO;
    for (int i = 0; i < tris_count; ++i) {
        Vector3 a = positions[i * 3], b = positions[i * 3 + 1], c = positions[i * 3 + 2];
        m->vertices[i * 3]     = a;
        m->vertices[i * 3 + 1] = b;
        m->vertices[i * 3 + 2] = c;
        m->normals[i] = vector3_get_normalized(vector3_cross(vector3_subtract(b, a), vector3_subtract(c, a)));
        m->tris[i] = (Vector3Int){ i * 3, i * 3 + 1, i * 3 + 2 };
        m->tri_normals[i] = (Vector3Int){ i, i, i };
        m->tri_uvs[i] = (Vector3Int){ 0, 0, 0 };
    }
    return m;
}

// Box centred on the origin.
Model3D* model3d_create_box(Vector3 size) {
    float x = size.x * 0.5f, y = size.y * 0.5f, z = size.z * 0.5f;
    Vector3 p[8] = {
        {-x, -y, -z}, { x, -y, -z}, { x,  y, -z}, {-x,  y, -z},  // back (z-)
        {-x, -y,  z}, { x, -y,  z}, { x,  y,  z}, {-x,  y,  z},  // front (z+)
    };
    // two triangles per face, counter-clockwise seen from outside
    int quads[6][4] = {
        {4, 5, 6, 7},  // +z
        {1, 0, 3, 2},  // -z
        {5, 1, 2, 6},  // +x
        {0, 4, 7, 3},  // -x
        {7, 6, 2, 3},  // +y
        {0, 1, 5, 4},  // -y
    };
    Vector3 tris[36];
    for (int f = 0; f < 6; ++f) {
        int* q = quads[f];
        tris[f * 6 + 0] = p[q[0]]; tris[f * 6 + 1] = p[q[1]]; tris[f * 6 + 2] = p[q[2]];
        tris[f * 6 + 3] = p[q[0]]; tris[f * 6 + 4] = p[q[2]]; tris[f * 6 + 5] = p[q[3]];
    }
    return model3d_create_from_triangles(tris, 12);
}

// Cylinder standing on the origin, from y = 0 to y = height, with both caps.
Model3D* model3d_create_cylinder(float radius, float height, int segments) {
    if (segments < 3) segments = 3;
    Vector3* tris = (Vector3*)malloc(sizeof(Vector3) * segments * 12);
    int n = 0;
    Vector3 bottom = { 0, 0, 0 }, top = { 0, height, 0 };
    for (int i = 0; i < segments; ++i) {
        float a0 = (float)i / segments * 2.0f * (float)M_PI;
        float a1 = (float)(i + 1) / segments * 2.0f * (float)M_PI;
        Vector3 b0 = { cosf(a0) * radius, 0, sinf(a0) * radius };
        Vector3 b1 = { cosf(a1) * radius, 0, sinf(a1) * radius };
        Vector3 t0 = { b0.x, height, b0.z };
        Vector3 t1 = { b1.x, height, b1.z };
        // side
        tris[n++] = b0; tris[n++] = t1; tris[n++] = b1;
        tris[n++] = b0; tris[n++] = t0; tris[n++] = t1;
        // caps
        tris[n++] = top; tris[n++] = t1; tris[n++] = t0;
        tris[n++] = bottom; tris[n++] = b0; tris[n++] = b1;
    }
    Model3D* m = model3d_create_from_triangles(tris, n / 3);
    free(tris);
    return m;
}

// Cone standing on the origin: base circle at y = 0, tip at y = height.
Model3D* model3d_create_cone(float radius, float height, int segments) {
    if (segments < 3) segments = 3;
    Vector3* tris = (Vector3*)malloc(sizeof(Vector3) * segments * 6);
    int n = 0;
    Vector3 bottom = { 0, 0, 0 }, tip = { 0, height, 0 };
    for (int i = 0; i < segments; ++i) {
        float a0 = (float)i / segments * 2.0f * (float)M_PI;
        float a1 = (float)(i + 1) / segments * 2.0f * (float)M_PI;
        Vector3 b0 = { cosf(a0) * radius, 0, sinf(a0) * radius };
        Vector3 b1 = { cosf(a1) * radius, 0, sinf(a1) * radius };
        tris[n++] = b0; tris[n++] = tip; tris[n++] = b1;
        tris[n++] = bottom; tris[n++] = b0; tris[n++] = b1;
    }
    Model3D* m = model3d_create_from_triangles(tris, n / 3);
    free(tris);
    return m;
}

typedef float (*HeightmapFunc)(float x, float z, void* user);

// Square heightmap grid of cells x cells, centred on the origin, with heights from height_at().
// Normals are smooth (central differences of height_at), UVs span 0..1 over the whole grid,
// so a texture painted for the same area lines up with the terrain.
Model3D* model3d_create_heightmap(int cells, float cell_size, HeightmapFunc height_at, void* user) {
    const int side = cells + 1;
    const int verts = side * side;
    const float half = cells * cell_size * 0.5f;
    Model3D* m = model3d_create(verts, verts, verts, cells * cells * 2);

    for (int j = 0; j < side; ++j) {
        for (int i = 0; i < side; ++i) {
            float x = i * cell_size - half;
            float z = j * cell_size - half;
            int idx = j * side + i;
            m->vertices[idx] = (Vector3){ x, height_at(x, z, user), z };
            m->uvs[idx] = (Vector2){ (float)i / cells, (float)j / cells };
            float dx = height_at(x + cell_size, z, user) - height_at(x - cell_size, z, user);
            float dz = height_at(x, z + cell_size, user) - height_at(x, z - cell_size, user);
            m->normals[idx] = vector3_get_normalized((Vector3){ -dx, 2.0f * cell_size, -dz });
        }
    }

    // two counter-clockwise (seen from above) triangles per cell
    int t = 0;
    for (int j = 0; j < cells; ++j) {
        for (int i = 0; i < cells; ++i) {
            int a = j * side + i;  // (i,   j)
            int b = a + 1;         // (i+1, j)
            int c = a + side;      // (i,   j+1)
            int d = c + 1;         // (i+1, j+1)
            Vector3Int t0 = { a, c, b };
            Vector3Int t1 = { b, c, d };
            m->tris[t] = m->tri_uvs[t] = m->tri_normals[t] = t0; ++t;
            m->tris[t] = m->tri_uvs[t] = m->tri_normals[t] = t1; ++t;
        }
    }
    return m;
}

// Flat disc in the XZ plane, centred on the origin and facing +y (a blob shadow, a puddle,
// a coin seen from above). UVs map the disc onto the 0..1 square.
Model3D* model3d_create_disc(float radius, int segments) {
    if (segments < 3) segments = 3;
    Model3D* m = model3d_create(segments + 1, 1, segments + 1, segments);
    m->vertices[0] = VECTOR3_ZERO;
    m->uvs[0] = (Vector2){ 0.5f, 0.5f };
    m->normals[0] = VECTOR3_UP;
    for (int i = 0; i < segments; ++i) {
        float a = 2.0f * (float)M_PI * i / segments;
        float c = cosf(a), s = sinf(a);
        m->vertices[i + 1] = (Vector3){ c * radius, 0, -s * radius };
        m->uvs[i + 1] = (Vector2){ 0.5f + 0.5f * c, 0.5f - 0.5f * s };
        // counter-clockwise seen from above
        Vector3Int t = { 0, 1 + i, 1 + (i + 1) % segments };
        m->tris[i] = m->tri_uvs[i] = t;
        m->tri_normals[i] = (Vector3Int){ 0, 0, 0 };
    }
    return m;
}

// Flat quad in the XY plane, centred on the origin.
Model3D* model3d_create_quad(Vector2 size) {
    Model3D* m = model3d_create(4, 4, 4, 2);

    float hw = size.x * 0.5f;
    float hh = size.y * 0.5f;

    m->vertices[0] = (Vector3){ -hw, -hh, 0 };
    m->vertices[1] = (Vector3){  hw, -hh, 0 };
    m->vertices[2] = (Vector3){  hw,  hh, 0 };
    m->vertices[3] = (Vector3){ -hw,  hh, 0 };

    m->uvs[0] = (Vector2){0,1};
    m->uvs[1] = (Vector2){1,1};
    m->uvs[2] = (Vector2){1,0};
    m->uvs[3] = (Vector2){0,0};

    for (int i = 0; i < 4; i++) {
        m->normals[i] = (Vector3){0,0,1};  // counter-clockwise seen from +z, so it faces +z
    }

    m->tris[0] = (Vector3Int){0, 1, 2};
    m->tris[1] = (Vector3Int){0, 2, 3};
    m->tri_uvs[0] = (Vector3Int){0,1,2};
    m->tri_uvs[1] = (Vector3Int){0,2,3};
    m->tri_normals[0] = (Vector3Int){0,1,2};
    m->tri_normals[1] = (Vector3Int){0,2,3};

    return m;
}

void model3d_get_bounds(const Model3D* m, Vector3* min, Vector3* max) {
    *min = *max = m->vertex_count > 0 ? m->vertices[0] : VECTOR3_ZERO;
    for (int i = 1; i < m->vertex_count; ++i) {
        Vector3 p = m->vertices[i];
        *min = (Vector3){ fminf(min->x, p.x), fminf(min->y, p.y), fminf(min->z, p.z) };
        *max = (Vector3){ fmaxf(max->x, p.x), fmaxf(max->y, p.y), fmaxf(max->z, p.z) };
    }
}

void model3d_translate(Model3D* m, Vector3 offset) {
    for (int i = 0; i < m->vertex_count; ++i) m->vertices[i] = vector3_add(m->vertices[i], offset);
}

void model3d_scale(Model3D* m, Vector3 s) {
    for (int i = 0; i < m->vertex_count; ++i) m->vertices[i] = vector3_multiply(m->vertices[i], s);
    for (int i = 0; i < m->normal_count; ++i) {
        Vector3 n = m->normals[i];
        m->normals[i] = vector3_get_normalized((Vector3){ n.x / s.x, n.y / s.y, n.z / s.z });
    }
    if (s.x * s.y * s.z >= 0.0f) return;
    for (int i = 0; i < m->tris_count; ++i) {
        int t;
        t = m->tris[i].y; m->tris[i].y = m->tris[i].z; m->tris[i].z = t;
        t = m->tri_uvs[i].y; m->tri_uvs[i].y = m->tri_uvs[i].z; m->tri_uvs[i].z = t;
        t = m->tri_normals[i].y; m->tri_normals[i].y = m->tri_normals[i].z; m->tri_normals[i].z = t;
    }
}

// ---------------------------------------------------------------------------------------------
// MeshBuilder: grows a flat-shaded, vertex-coloured model one triangle or quad at a time, for
// geometry generated in code (levels from a tile map, procedural props).
//
//     MeshBuilder b = {0};
//     mesh_builder_quad(&b, p0, p1, p2, p3, 0x8FA6AFFF);
//     Model3D* model = mesh_builder_finish(&b);
//
// Every face gets its own vertices and face normal, so colours never bleed between faces.

typedef struct {
    Vector3* vertices;
    uint32_t* colors;        // one per vertex
    Vector3* normals;        // one per face
    Vector3Int* tris;
    Vector3Int* tri_normals;
    int vertex_count, normal_count, tris_count;
    int vertex_capacity, normal_capacity, tris_capacity;
} MeshBuilder;

static void mesh_builder_reserve(MeshBuilder* b, int vertices, int normals, int tris) {
    if (b->vertex_count + vertices > b->vertex_capacity) {
        b->vertex_capacity = (b->vertex_count + vertices) * 2;
        b->vertices = (Vector3*)realloc(b->vertices, sizeof(Vector3) * b->vertex_capacity);
        b->colors = (uint32_t*)realloc(b->colors, sizeof(uint32_t) * b->vertex_capacity);
    }
    if (b->normal_count + normals > b->normal_capacity) {
        b->normal_capacity = (b->normal_count + normals) * 2;
        b->normals = (Vector3*)realloc(b->normals, sizeof(Vector3) * b->normal_capacity);
    }
    if (b->tris_count + tris > b->tris_capacity) {
        b->tris_capacity = (b->tris_count + tris) * 2;
        b->tris = (Vector3Int*)realloc(b->tris, sizeof(Vector3Int) * b->tris_capacity);
        b->tri_normals = (Vector3Int*)realloc(b->tri_normals, sizeof(Vector3Int) * b->tris_capacity);
    }
}

// A flat polygon of 3 or 4 corners, counter-clockwise seen from the side it faces.
static void mesh_builder_face(MeshBuilder* b, const Vector3* corners, int count, uint32_t color) {
    mesh_builder_reserve(b, count, 1, count - 2);
    int v = b->vertex_count, n = b->normal_count;
    for (int k = 0; k < count; ++k) {
        b->vertices[v + k] = corners[k];
        b->colors[v + k] = color;
    }
    b->normals[n] = vector3_get_normalized(vector3_cross(vector3_subtract(corners[1], corners[0]), vector3_subtract(corners[2], corners[0])));
    for (int k = 1; k + 1 < count; ++k) {
        b->tris[b->tris_count] = (Vector3Int){ v, v + k, v + k + 1 };
        b->tri_normals[b->tris_count] = (Vector3Int){ n, n, n };
        b->tris_count++;
    }
    b->vertex_count += count;
    b->normal_count++;
}

void mesh_builder_tri(MeshBuilder* b, Vector3 p0, Vector3 p1, Vector3 p2, uint32_t color) {
    Vector3 corners[3] = { p0, p1, p2 };
    mesh_builder_face(b, corners, 3, color);
}

// The four corners must lie in one plane.
void mesh_builder_quad(MeshBuilder* b, Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, uint32_t color) {
    Vector3 corners[4] = { p0, p1, p2, p3 };
    mesh_builder_face(b, corners, 4, color);
}

// Hands the geometry to a new model and leaves the builder empty, ready for reuse.
// The model has no UVs; set model->texture only if it should be sampled at (0, 0).
Model3D* mesh_builder_finish(MeshBuilder* b) {
    Model3D* m = (Model3D*)malloc(sizeof(Model3D));
    int tris = b->tris_count;
    m->vertices = b->vertices ? b->vertices : (Vector3*)malloc(sizeof(Vector3));
    m->colors = b->colors;
    m->normals = b->normals ? b->normals : (Vector3*)malloc(sizeof(Vector3));
    m->tris = b->tris ? b->tris : (Vector3Int*)malloc(sizeof(Vector3Int));
    m->tri_normals = b->tri_normals ? b->tri_normals : (Vector3Int*)malloc(sizeof(Vector3Int));
    m->uvs = (Vector2*)malloc(sizeof(Vector2));
    m->uvs[0] = VECTOR2_ZERO;
    m->tri_uvs = (Vector3Int*)calloc(tris > 0 ? tris : 1, sizeof(Vector3Int));
    m->vertex_count = b->vertex_count;
    m->normal_count = b->normal_count;
    m->uv_count = 1;
    m->tris_count = tris;
    m->texture = NULL;
    m->color = 0xFFFFFFFF;
    MeshBuilder empty = {0};
    *b = empty;
    return m;
}

#endif // CHAO_MESH_H
