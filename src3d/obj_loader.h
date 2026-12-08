#ifndef OBJ_LOADER_H
#define OBJ_LOADER_H
#include <stddef.h>
#include "math3d.h"
typedef struct {
    Vec3 position;
    Vec3 normal;
    float u, v;
} ObjVertex;
typedef struct {
    ObjVertex *vertices;
    size_t vertexCount;
    size_t triangleCount;
} ObjMesh;
/* Loads Wavefront OBJ positions/UVs/normals and triangulates polygon faces.
   Returns 1 on success. Call ObjMeshDestroy after use. */
int ObjMeshLoad(const char *path, ObjMesh *outMesh);
void ObjMeshDestroy(ObjMesh *mesh);
#endif
