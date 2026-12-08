#ifndef WATER_H
#define WATER_H
#include "math3d.h"
typedef struct {
    float height;
    float slopeX;
    float slopeZ;
    Vec3 normal;
} WaterSample;

typedef struct {
    Vec3 *vertices;
    Vec3 *normals;
    int vertexCount, gridX, gridZ;
    float width, depth, time;
} WaterMesh;
int WaterCreate(WaterMesh *w,int gridX,int gridZ,float width,float depth);
void WaterUpdate(WaterMesh *w,float dt);
float WaterStormIntensity(float time);
void WaterSampleAt(float x,float z,float time,WaterSample *sample);
float WaterHeightAt(float x,float z,float time);
void WaterDestroy(WaterMesh *w);
#endif
