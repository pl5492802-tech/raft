#include <stdlib.h>
#include <math.h>
#include "water.h"

/* A slow storm cycle makes the sea visibly rougher without a hard transition. */
float WaterStormIntensity(float time)
{
    float cycle=0.5f+0.5f*sinf(time*0.055f-1.1f);
    return cycle*cycle;
}

/* Keep this wave equation identical to raft.vert so every floating object
 * samples the same surface that the Xenos vertex shader renders. */
void WaterSampleAt(float x,float z,float time,WaterSample *sample)
{
    if(!sample) return;
    const float storm=WaterStormIntensity(time);
    const float swell=1.0f+storm*2.15f;
    const float speed=1.0f+storm*1.35f;
    const float ax=x*0.55f+time*1.15f*speed;
    const float az=z*0.42f-time*0.82f*speed;
    const float ad=(x+z)*0.30f+time*0.63f*speed;
    const float ae=x*1.13f-z*0.74f+time*1.82f*speed;
    sample->height=swell*(0.080f*sinf(ax)+0.070f*cosf(az)+0.035f*sinf(ad))
                  +storm*0.115f*sinf(ae);
    sample->slopeX=swell*(0.044f*cosf(ax)+0.0105f*cosf(ad))
                  +storm*0.12995f*cosf(ae);
    sample->slopeZ=swell*(-0.0294f*sinf(az)+0.0105f*cosf(ad))
                  -storm*0.0851f*cosf(ae);
    sample->normal=V3Normalize(V3(-sample->slopeX,1.0f,-sample->slopeZ));
}

float WaterHeightAt(float x,float z,float time)
{
    WaterSample sample;
    WaterSampleAt(x,z,time,&sample);
    return sample.height;
}

int WaterCreate(WaterMesh*w,int gx,int gz,float width,float depth)
{
    if(!w||gx<2||gz<2||width<=0||depth<=0) return 0;
    w->gridX=gx; w->gridZ=gz; w->width=width; w->depth=depth; w->time=0;
    w->vertexCount=(gx+1)*(gz+1);
    w->vertices=(Vec3*)malloc(sizeof(Vec3)*(size_t)w->vertexCount);
    w->normals=(Vec3*)malloc(sizeof(Vec3)*(size_t)w->vertexCount);
    if(!w->vertices||!w->normals){ WaterDestroy(w); return 0; }
    for(int z=0;z<=gz;z++) for(int x=0;x<=gx;x++){
        int i=z*(gx+1)+x;
        float px=-width*0.5f+width*(float)x/(float)gx;
        float pz=-depth*0.5f+depth*(float)z/(float)gz;
        w->vertices[i]=V3(px,0,pz);
        w->normals[i]=V3(0,1,0);
    }
    WaterUpdate(w,0);
    return 1;
}

void WaterUpdate(WaterMesh*w,float dt)
{
    if(!w||!w->vertices||!w->normals) return;
    w->time+=dt;
    for(int z=0;z<=w->gridZ;z++) for(int x=0;x<=w->gridX;x++){
        int i=z*(w->gridX+1)+x;
        WaterSample sample;
        WaterSampleAt(w->vertices[i].x,w->vertices[i].z,w->time,&sample);
        w->vertices[i].y=sample.height;
        w->normals[i]=sample.normal;
    }
}

void WaterDestroy(WaterMesh*w)
{
    if(!w) return;
    free(w->vertices); free(w->normals);
    w->vertices=NULL; w->normals=NULL; w->vertexCount=0;
}
