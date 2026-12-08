#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "water.h"

int main(void)
{
    WaterSample a,b;
    WaterSampleAt(0.0f,0.0f,0.0f,&a);
    WaterSampleAt(0.0f,0.0f,1.0f,&b);
    assert(isfinite(a.height) && isfinite(a.slopeX) && isfinite(a.slopeZ));
    assert(isfinite(a.normal.x) && isfinite(a.normal.y) && isfinite(a.normal.z));
    assert(fabsf(a.normal.y-1.0f)<0.01f);
    assert(fabsf(a.height-b.height)>0.001f);
    assert(fabsf(WaterHeightAt(0.0f,0.0f,0.0f)-a.height)<0.00001f);

    WaterMesh mesh={0};
    assert(WaterCreate(&mesh,8,8,16.0f,16.0f));
    float before=mesh.vertices[4*9+4].y;
    WaterUpdate(&mesh,1.0f);
    float after=mesh.vertices[4*9+4].y;
    assert(fabsf(after-before)>0.001f);
    WaterDestroy(&mesh);
    assert(mesh.vertices==NULL && mesh.normals==NULL);
    puts("wave test: shared height, slope, normals, animation and mesh lifetime OK");
    return 0;
}
