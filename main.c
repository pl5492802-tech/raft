/*
 * Raft 360 — first playable XSDK 3D scene.
 * The GPU calls and shader pipeline follow the official XSDK cube sample.
 * XSDK drives the Xbox 360 Xenos GPU directly; this is not PC Direct3D 9.
 */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "raft_shaders.h"
#include "models/shark_mesh.h"
#include "src3d/camera.h"
#include "src3d/gameplay.h"
#include "src3d/math3d.h"
#include "src3d/water.h"
#include "src3d/thunder_audio.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/shader.h"
#include "xsdk/splash.h"

enum {
    SPLASH_MS = 1200,
    BUFFER_COUNT = 2,
    SWAP_INTERVAL = 1,
    PRESENT_TIMEOUT_MS = 5000,
    CLEAR_SKY = 0xFF8CC4E8,
    WATER_CELLS = 96,
    WATER_VERTICES = WATER_CELLS * WATER_CELLS * 6,
    MAX_RAFT_VERTICES = 6000,
    SHARK_VERTICES = RAFT_SHARK_VERTEX_COUNT,
    PICKUP_VERTICES = GAME_PICKUP_COUNT * 500,
    RAIN_DROPS = 420,
    RAIN_VERTICES = RAIN_DROPS * 6,
    LIGHTNING_VERTICES = 180,
    HOOK_VERTICES = 512,
    VERTEX_FLOATS = 9,
    VERTEX_BYTES = VERTEX_FLOATS * 4,
    WATER_BYTES = WATER_VERTICES * VERTEX_BYTES,
    RAFT_BYTES = MAX_RAFT_VERTICES * VERTEX_BYTES,
    SHARK_BYTES = SHARK_VERTICES * VERTEX_BYTES,
    PICKUP_BYTES = PICKUP_VERTICES * VERTEX_BYTES,
    DEAD_ZONE = 8000
};

typedef struct { float v[VERTEX_FLOATS]; } Vertex;
typedef struct {
    XsdkShader vertex_shader;
    XsdkShader pixel_shader;
    XsdkDepthStencilState depth;
    volatile uint32_t *water_gpu;
    volatile uint32_t *raft_gpu;
    volatile uint32_t *shark_gpu;
    volatile uint32_t *pickup_gpu;
    volatile uint32_t *rain_gpu;
    volatile uint32_t *lightning_gpu;
    volatile uint32_t *hook_gpu;
    uint32_t raft_count;
} Scene;

static const XsdkVertexElement vertex_layout[] = {
    { .usage = XSDK_USAGE_POSITION, .format = XSDK_VERTEX_FLOAT3, .offset_bytes = 0 },
    { .usage = XSDK_USAGE_COLOR, .format = XSDK_VERTEX_FLOAT4, .offset_bytes = 12 },
    { .usage = XSDK_USAGE_TEXCOORD, .format = XSDK_VERTEX_FLOAT2, .offset_bytes = 28 }
};

static Vertex water_cpu[WATER_VERTICES];
static Vertex raft_cpu[MAX_RAFT_VERTICES];
static Vertex raft_base_cpu[MAX_RAFT_VERTICES];
static Vertex shark_cpu[SHARK_VERTICES];
static Vertex pickup_cpu[PICKUP_VERTICES];
static Vertex rain_cpu[RAIN_VERTICES];
static Vertex lightning_cpu[LIGHTNING_VERTICES];
static Vertex hook_cpu[HOOK_VERTICES];
static uint32_t hook_count;
static uint32_t lightning_count;
static uint32_t rain_count;
static uint32_t pickup_count;
static uint32_t water_count;
static uint32_t shark_count;
static uint32_t g_raft_count;
static uint32_t g_raft_float_count;

static float clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static float stick_value(int16_t value)
{
    return (value > (int16_t)DEAD_ZONE || value < -(int16_t)DEAD_ZONE) ? (float)value / 32768.0f : 0.0f;
}

static void vertex_set(Vertex *v, Vec3 p, float r, float g, float b, float kind, float u, float t)
{
    v->v[0] = p.x; v->v[1] = p.y; v->v[2] = p.z;
    v->v[3] = r;   v->v[4] = g;   v->v[5] = b; v->v[6] = kind;
    v->v[7] = u;   v->v[8] = t;
}

static void add_triangle(Vertex *dst, uint32_t *count, Vec3 a, Vec3 b, Vec3 c,
                         float r, float g, float blue, float kind)
{
    if (*count + 3 > MAX_RAFT_VERTICES) return;
    vertex_set(&dst[(*count)++], a, r, g, blue, kind, a.x, a.z);
    vertex_set(&dst[(*count)++], b, r, g, blue, kind, b.x, b.z);
    vertex_set(&dst[(*count)++], c, r, g, blue, kind, c.x, c.z);
}

static void add_quad(Vertex *dst, uint32_t *count, Vec3 a, Vec3 b, Vec3 c, Vec3 d,
                     float r, float g, float blue, float kind)
{
    add_triangle(dst, count, a, b, c, r, g, blue, kind);
    add_triangle(dst, count, c, b, d, r, g, blue, kind);
}

static void add_box(Vertex *dst, uint32_t *count, Vec3 center, Vec3 half,
                    float r, float g, float blue)
{
    float x0=center.x-half.x, x1=center.x+half.x;
    float y0=center.y-half.y, y1=center.y+half.y;
    float z0=center.z-half.z, z1=center.z+half.z;
    Vec3 a,b,c,d;
    a=V3(x0,y1,z0); b=V3(x1,y1,z0); c=V3(x0,y1,z1); d=V3(x1,y1,z1);
    add_quad(dst,count,a,c,b,d,r,g,blue,1.0f);
    a=V3(x0,y0,z1); b=V3(x1,y0,z1); c=V3(x0,y1,z1); d=V3(x1,y1,z1);
    add_quad(dst,count,a,b,c,d,r*0.78f,g*0.78f,blue*0.78f,1.0f);
    a=V3(x1,y0,z0); b=V3(x0,y0,z0); c=V3(x1,y1,z0); d=V3(x0,y1,z0);
    add_quad(dst,count,a,b,c,d,r*0.70f,g*0.70f,blue*0.70f,1.0f);
    a=V3(x0,y0,z0); b=V3(x0,y0,z1); c=V3(x0,y1,z0); d=V3(x0,y1,z1);
    add_quad(dst,count,a,b,c,d,r*0.84f,g*0.84f,blue*0.84f,1.0f);
    a=V3(x1,y0,z1); b=V3(x1,y0,z0); c=V3(x1,y1,z1); d=V3(x1,y1,z0);
    add_quad(dst,count,a,b,c,d,r*0.82f,g*0.82f,blue*0.82f,1.0f);
    a=V3(x0,y0,z0); b=V3(x1,y0,z0); c=V3(x0,y0,z1); d=V3(x1,y0,z1);
    add_quad(dst,count,a,c,b,d,r*0.55f,g*0.55f,blue*0.55f,1.0f);
}

static void add_rotated_box(Vertex *dst, uint32_t *count, Vec3 center, Vec3 half,
                            float angle, float r, float g, float blue)
{
    uint32_t first=*count;
    add_box(dst,count,V3(0.0f,0.0f,0.0f),half,r,g,blue);
    float cs=cosf(angle), sn=sinf(angle);
    for(uint32_t i=first;i<*count;i++){
        float x=dst[i].v[0], z=dst[i].v[2];
        dst[i].v[0]=center.x+x*cs-z*sn;
        dst[i].v[1]=center.y+dst[i].v[1];
        dst[i].v[2]=center.z+x*sn+z*cs;
    }
}

static void add_ellipsoid(Vertex *dst, uint32_t *count, Vec3 center, Vec3 radius,
                          float r, float g, float blue, float kind)
{
    const int latitudes=6, longitudes=10;
    for(int lat=0;lat<latitudes;lat++){
        float p0=-1.5707963f+3.1415926f*(float)lat/(float)latitudes;
        float p1=-1.5707963f+3.1415926f*(float)(lat+1)/(float)latitudes;
        for(int lon=0;lon<longitudes;lon++){
            float t0=6.2831853f*(float)lon/(float)longitudes;
            float t1=6.2831853f*(float)(lon+1)/(float)longitudes;
            Vec3 a=V3(center.x+radius.x*cosf(p0)*cosf(t0),center.y+radius.y*sinf(p0),center.z+radius.z*cosf(p0)*sinf(t0));
            Vec3 b=V3(center.x+radius.x*cosf(p0)*cosf(t1),center.y+radius.y*sinf(p0),center.z+radius.z*cosf(p0)*sinf(t1));
            Vec3 c=V3(center.x+radius.x*cosf(p1)*cosf(t0),center.y+radius.y*sinf(p1),center.z+radius.z*cosf(p1)*sinf(t0));
            Vec3 d=V3(center.x+radius.x*cosf(p1)*cosf(t1),center.y+radius.y*sinf(p1),center.z+radius.z*cosf(p1)*sinf(t1));
            add_triangle(dst,count,a,c,b,r,g,blue,kind);
            add_triangle(dst,count,b,c,d,r,g,blue,kind);
        }
    }
}

static void add_crate(Vertex *dst, uint32_t *count, Vec3 c, float scale, float time, uint32_t seed)
{
    (void)time; (void)seed;
    float hx=0.36f*scale, hy=0.30f*scale, hz=0.32f*scale;
    /* Dark inner box, then raised timber boards on every visible face. */
    add_box(dst,count,V3(c.x,c.y,c.z),V3(hx,hy,hz),0.34f,0.19f,0.085f);
    for(int side=-1;side<=1;side++){
        float z=c.z+(float)side*hz*0.93f;
        add_box(dst,count,V3(c.x,c.y,z),V3(hx*0.96f,hy*0.88f,0.025f*scale),0.43f,0.25f,0.12f);
        float x=c.x+(float)side*hx*0.93f;
        add_box(dst,count,V3(x,c.y,c.z),V3(0.025f*scale,hy*0.88f,hz*0.94f),0.39f,0.22f,0.10f);
    }
    /* Reinforced corner battens and lid cross slats. */
    for(int sx=-1;sx<=1;sx+=2) for(int sz=-1;sz<=1;sz+=2)
        add_box(dst,count,V3(c.x+(float)sx*hx*0.91f,c.y,c.z+(float)sz*hz*0.91f),
                V3(0.045f*scale,hy*1.02f,0.045f*scale),0.22f,0.12f,0.055f);
    for(int k=-1;k<=1;k++)
        add_box(dst,count,V3(c.x+(float)k*hx*0.58f,c.y+hy*0.99f,c.z),
                V3(0.075f*scale,0.025f*scale,hz*0.98f),0.48f,0.29f,0.14f);
    /* Iron corner straps, darkened by salt and sea water. */
    for(int sx=-1;sx<=1;sx+=2)
        add_box(dst,count,V3(c.x+(float)sx*hx*0.96f,c.y,c.z-hz*1.01f),
                V3(0.018f*scale,hy*0.96f,0.012f*scale),0.16f,0.19f,0.18f);
}

static void add_barrel(Vertex *dst, uint32_t *count, Vec3 c, float scale, float time, uint32_t seed)
{
    const int sides=18;
    const float profile[5]={0.29f,0.35f,0.38f,0.35f,0.29f};
    (void)time;
    float ybase=c.y-0.35f*scale;
    for(int ring=0;ring<4;ring++){
        float y0=ybase+(float)ring*0.175f*scale;
        float y1=ybase+(float)(ring+1)*0.175f*scale;
        for(int i=0;i<sides;i++){
            float a=(float)i*6.2831853f/(float)sides;
            float b=(float)(i+1)*6.2831853f/(float)sides;
            float shade=0.90f+0.10f*sinf(a*3.0f+(float)seed);
            Vec3 p0=V3(c.x+cosf(a)*profile[ring]*scale,y0,c.z+sinf(a)*profile[ring]*scale);
            Vec3 p1=V3(c.x+cosf(b)*profile[ring]*scale,y0,c.z+sinf(b)*profile[ring]*scale);
            Vec3 p2=V3(c.x+cosf(a)*profile[ring+1]*scale,y1,c.z+sinf(a)*profile[ring+1]*scale);
            Vec3 p3=V3(c.x+cosf(b)*profile[ring+1]*scale,y1,c.z+sinf(b)*profile[ring+1]*scale);
            add_quad(dst,count,p0,p1,p2,p3,0.39f*shade,0.22f*shade,0.105f*shade,1.0f);
        }
    }
    /* Two raised steel hoops with a subtle weathered tint. */
    for(int band=0;band<2;band++){
        float y=ybase+(band==0?0.13f:0.48f)*scale;
        for(int i=0;i<sides;i++){
            float a=(float)i*6.2831853f/(float)sides;
            float b=(float)(i+1)*6.2831853f/(float)sides;
            float r=0.365f*scale;
            Vec3 p0=V3(c.x+cosf(a)*r,y-0.025f*scale,c.z+sinf(a)*r);
            Vec3 p1=V3(c.x+cosf(b)*r,y-0.025f*scale,c.z+sinf(b)*r);
            Vec3 p2=V3(c.x+cosf(a)*r,y+0.025f*scale,c.z+sinf(a)*r);
            Vec3 p3=V3(c.x+cosf(b)*r,y+0.025f*scale,c.z+sinf(b)*r);
            add_quad(dst,count,p0,p1,p2,p3,0.17f,0.20f,0.19f,4.0f);
        }
    }
    /* Circular lid and end grain rings. */
    Vec3 top=V3(c.x,ybase+0.70f*scale,c.z);
    for(int i=0;i<sides;i++){
        float a=(float)i*6.2831853f/(float)sides,b=(float)(i+1)*6.2831853f/(float)sides;
        Vec3 p0=V3(c.x+cosf(a)*0.29f*scale,top.y,c.z+sinf(a)*0.29f*scale);
        Vec3 p1=V3(c.x+cosf(b)*0.29f*scale,top.y,c.z+sinf(b)*0.29f*scale);
        add_triangle(dst,count,top,p0,p1,0.46f,0.28f,0.14f,1.0f);
    }
}

static void add_plank(Vertex *dst, uint32_t *count, Vec3 c, float length, float width, float angle, float time, uint32_t seed)
{
    (void)time; (void)seed;
    float cs=cosf(angle), sn=sinf(angle);
    /* Long timber with rounded-looking bevel strips and visible grain. */
    Vec3 half=V3(length*0.5f,0.075f,width*0.5f);
    uint32_t begin=*count;
    add_rotated_box(dst,count,V3(c.x,c.y,c.z),half,angle,0.48f,0.29f,0.14f);
    for(int stripe=-1;stripe<=1;stripe++){
        float localz=(float)stripe*width*0.25f;
        Vec3 center=V3(c.x-sn*localz,c.y+0.077f,c.z+cs*localz);
        /* Thin grain lines are separate dark timber inlays, rotated with the board. */
        Vec3 a=V3(center.x-cs*length*0.39f,center.y,center.z-sn*length*0.39f);
        Vec3 b=V3(center.x+cs*length*0.39f,center.y,center.z+sn*length*0.39f);
        Vec3 mid=V3((a.x+b.x)*0.5f,center.y,(a.z+b.z)*0.5f);
        (void)mid;
        /* Narrow inlay follows the plank direction; its footprint is approximated by a slim rotated quad. */
        Vec3 p0=V3(center.x-cs*length*0.38f-sn*0.009f,center.y,center.z-sn*length*0.38f+cs*0.009f);
        Vec3 p1=V3(center.x+cs*length*0.38f-sn*0.009f,center.y,center.z+sn*length*0.38f+cs*0.009f);
        Vec3 p2=V3(center.x-cs*length*0.38f+sn*0.009f,center.y+0.002f,center.z-sn*length*0.38f-cs*0.009f);
        Vec3 p3=V3(center.x+cs*length*0.38f+sn*0.009f,center.y+0.002f,center.z+sn*length*0.38f-cs*0.009f);
        add_quad(dst,count,p0,p1,p2,p3,0.27f,0.15f,0.075f,4.0f);
    }
    (void)begin;
}

static void add_jerrycan(Vertex *dst, uint32_t *count, Vec3 c, float time)
{
    (void)time;
    add_box(dst,count,V3(c.x,c.y,c.z),V3(0.23f,0.30f,0.16f),0.035f,0.38f,0.48f);
    add_box(dst,count,V3(c.x,c.y+0.31f,c.z),V3(0.12f,0.035f,0.09f),0.045f,0.30f,0.38f);
    add_box(dst,count,V3(c.x+0.13f,c.y+0.24f,c.z),V3(0.06f,0.12f,0.045f),0.045f,0.30f,0.38f);
}

static void add_leaf_bundle(Vertex *dst, uint32_t *count, Vec3 c, float time)
{
    (void)time;
    for(int i=0;i<3;i++){
        float a=(float)i*2.0943951f;
        Vec3 center=V3(c.x+cosf(a)*0.10f,c.y,c.z+sinf(a)*0.10f);
        add_ellipsoid(dst,count,center,V3(0.17f,0.045f,0.08f),0.13f,0.42f,0.16f,3.0f);
    }
}

static void make_water(void)
{
    uint32_t out = 0;
    const float extent = 70.0f;
    for (uint32_t z=0; z<WATER_CELLS; ++z) {
        for (uint32_t x=0; x<WATER_CELLS; ++x) {
            float x0 = -extent + (2.0f*extent*(float)x)/(float)WATER_CELLS;
            float x1 = -extent + (2.0f*extent*(float)(x+1))/(float)WATER_CELLS;
            float z0 = -extent + (2.0f*extent*(float)z)/(float)WATER_CELLS;
            float z1 = -extent + (2.0f*extent*(float)(z+1))/(float)WATER_CELLS;
            Vec3 a=V3(x0,-0.28f,z0), b=V3(x1,-0.28f,z0);
            Vec3 c=V3(x0,-0.28f,z1), d=V3(x1,-0.28f,z1);
            vertex_set(&water_cpu[out++],a,0.02f,0.24f,0.34f,0.0f,x0,z0);
            vertex_set(&water_cpu[out++],d,0.02f,0.24f,0.34f,0.0f,x1,z1);
            vertex_set(&water_cpu[out++],b,0.02f,0.24f,0.34f,0.0f,x1,z0);
            vertex_set(&water_cpu[out++],a,0.02f,0.24f,0.34f,0.0f,x0,z0);
            vertex_set(&water_cpu[out++],c,0.02f,0.24f,0.34f,0.0f,x0,z1);
            vertex_set(&water_cpu[out++],d,0.02f,0.24f,0.34f,0.0f,x1,z1);
        }
    }
    water_count = out;
}

static void make_raft(void)
{
    uint32_t out = 0;
    for (int z=0; z<7; ++z) {
        for (int x=0; x<7; ++x) {
            float shade = (float)((x*7 + z*3) % 5) * 0.025f;
            add_box(raft_cpu,&out,V3(-2.55f+(float)x*0.85f,0.02f,-2.55f+(float)z*0.85f),
                    V3(0.405f,0.16f,0.405f),0.48f+shade,0.245f+shade,0.105f+shade*0.5f);
        }
    }
    /* Dark support beams under the floating deck. */
    add_box(raft_cpu,&out,V3(0.0f,-0.22f,-2.55f),V3(3.05f,0.13f,0.18f),0.24f,0.12f,0.055f);
    add_box(raft_cpu,&out,V3(0.0f,-0.22f, 2.55f),V3(3.05f,0.13f,0.18f),0.24f,0.12f,0.055f);
    add_box(raft_cpu,&out,V3(-2.55f,-0.22f,0.0f),V3(0.18f,0.13f,2.55f),0.24f,0.12f,0.055f);
    add_box(raft_cpu,&out,V3( 2.55f,-0.22f,0.0f),V3(0.18f,0.13f,2.55f),0.24f,0.12f,0.055f);
    /* A small storage crate and a water barrel give the raft a lived-in silhouette. */
    add_box(raft_cpu,&out,V3(-1.85f,0.56f,-1.65f),V3(0.48f,0.40f,0.42f),0.34f,0.18f,0.075f);
    add_box(raft_cpu,&out,V3(-1.85f,0.56f,-1.65f),V3(0.50f,0.035f,0.44f),0.20f,0.105f,0.045f);
    add_box(raft_cpu,&out,V3(1.85f,0.92f,-1.75f),V3(0.09f,0.92f,0.09f),0.34f,0.19f,0.085f);
    /* Barrel: faceted cylinder, with darker hoops. */
    const int sides=16;
    const float cx=1.55f, cz=-1.35f, radius=0.34f, y0=0.20f, y1=0.95f;
    for(int i=0;i<sides;i++){
        float a=(float)i*6.2831853f/(float)sides;
        float b=(float)(i+1)*6.2831853f/(float)sides;
        Vec3 p0=V3(cx+cosf(a)*radius,y0,cz+sinf(a)*radius);
        Vec3 p1=V3(cx+cosf(b)*radius,y0,cz+sinf(b)*radius);
        Vec3 p2=V3(cx+cosf(a)*radius,y1,cz+sinf(a)*radius);
        Vec3 p3=V3(cx+cosf(b)*radius,y1,cz+sinf(b)*radius);
        add_quad(raft_cpu,&out,p0,p1,p2,p3,0.38f,0.20f,0.085f,1.0f);
        add_triangle(raft_cpu,&out,V3(cx,y1,cz),p2,p3,0.43f,0.24f,0.11f,1.0f);
    }
    add_box(raft_cpu,&out,V3(cx,y0+0.16f,cz),V3(0.355f,0.045f,0.355f),0.19f,0.20f,0.18f);
    add_box(raft_cpu,&out,V3(cx,y1-0.12f,cz),V3(0.36f,0.035f,0.36f),0.19f,0.20f,0.18f);
    /* Everything built so far belongs to the floating raft and follows its rigid wave pose. */
    g_raft_float_count=out;
    memcpy(raft_base_cpu,raft_cpu,(size_t)g_raft_float_count*sizeof(Vertex));
    /* Distant low-poly islands, a warm sun and soft cloud clusters give the horizon depth. */
    add_ellipsoid(raft_cpu,&out,V3(-39.0f,-0.05f,-63.0f),V3(8.0f,1.5f,5.0f),0.12f,0.25f,0.20f,3.0f);
    add_ellipsoid(raft_cpu,&out,V3( 42.0f,-0.05f,-72.0f),V3(9.0f,1.8f,6.0f),0.13f,0.27f,0.21f,3.0f);
    add_ellipsoid(raft_cpu,&out,V3(-18.0f,45.0f,-22.0f),V3(3.2f,3.2f,0.7f),1.0f,0.72f,0.38f,3.0f);
    add_ellipsoid(raft_cpu,&out,V3(-20.0f,14.0f,-45.0f),V3(3.0f,1.2f,0.8f),0.91f,0.95f,0.96f,3.0f);
    add_ellipsoid(raft_cpu,&out,V3(-16.0f,14.6f,-45.0f),V3(2.4f,1.6f,0.8f),0.96f,0.98f,1.0f,3.0f);
    add_ellipsoid(raft_cpu,&out,V3(-12.0f,14.0f,-45.0f),V3(3.0f,1.2f,0.8f),0.91f,0.95f,0.96f,3.0f);
    if(out>MAX_RAFT_VERTICES) out=MAX_RAFT_VERTICES;
    g_raft_count=out;
    memcpy(raft_base_cpu,raft_cpu,(size_t)g_raft_count*sizeof(Vertex));
}


static Vec3 wave_rotate(Vec3 p,float angle_z,float angle_x)
{
    float cz=cosf(angle_z),sz=sinf(angle_z);
    float cx=cosf(angle_x),sx=sinf(angle_x);
    Vec3 q=V3(p.x*cz-p.y*sz,p.x*sz+p.y*cz,p.z);
    return V3(q.x,q.y*cx-q.z*sx,q.y*sx+q.z*cx);
}

static void update_raft_wave(float time)
{
    WaterSample sample;
    WaterSampleAt(0.0f,0.0f,time,&sample);
    const float angle_z=atanf(sample.slopeX);
    const float angle_x=-atanf(sample.slopeZ);
    const float storm=WaterStormIntensity(time);
    const float windX=storm*(0.18f*sinf(time*0.7f)+0.12f);
    memcpy(raft_cpu,raft_base_cpu,(size_t)g_raft_count*sizeof(Vertex));
    for(uint32_t i=0;i<g_raft_float_count;i++){
        Vec3 local=V3(raft_base_cpu[i].v[0],raft_base_cpu[i].v[1],raft_base_cpu[i].v[2]);
        Vec3 moved=wave_rotate(local,angle_z,angle_x);
        raft_cpu[i].v[0]=moved.x+windX;
        raft_cpu[i].v[1]=moved.y+sample.height;
        raft_cpu[i].v[2]=moved.z;
    }
}

static void apply_pickup_wave_pose(Vertex *vertices,uint32_t first,uint32_t last,
                                   Vec3 center,float time,uint32_t seed)
{
    WaterSample sample;
    WaterSampleAt(center.x,center.z,time,&sample);
    const float phase=(float)seed*1.37f;
    const float rock=0.018f*sinf(time*1.65f+phase);
    const float angle_z=atanf(sample.slopeX)+rock;
    const float angle_x=-atanf(sample.slopeZ)+rock*0.7f;
    for(uint32_t i=first;i<last;i++){
        Vec3 local=V3(vertices[i].v[0]-center.x,
                      vertices[i].v[1]-center.y,
                      vertices[i].v[2]-center.z);
        Vec3 moved=wave_rotate(local,angle_z,angle_x);
        vertices[i].v[0]=center.x+moved.x;
        vertices[i].v[1]=center.y+moved.y;
        vertices[i].v[2]=center.z+moved.z;
    }
}

static void make_pickups(const GameState *game,float time)
{
    uint32_t out=0;
    for(uint32_t i=0;i<GAME_PICKUP_COUNT;i++){
        const Pickup *p=&game->pickups[i];
        if(!p->active) continue;
        const float storm=WaterStormIntensity(time);
        const float drift_speed=1.0f+storm*3.4f;
        const float drift_x=sinf(time*0.22f*drift_speed+(float)i*1.31f)*0.16f*(1.0f+storm);
        const float drift_z=cosf(time*0.19f*drift_speed+(float)i*1.17f)*0.14f*(1.0f+storm);
        const float x=p->position.x+drift_x;
        const float z=p->position.z+drift_z;
        const float surface=-0.28f+WaterHeightAt(x,z,time);
        float float_offset=0.075f;
        if(p->visual==PICKUP_CRATE) float_offset=0.30f*(0.82f+(float)(i%3)*0.08f);
        else if(p->visual==PICKUP_BARREL) float_offset=0.35f*0.90f;
        else if(p->visual==PICKUP_JERRYCAN) float_offset=0.30f;
        else if(p->visual==PICKUP_LEAF_BUNDLE) float_offset=0.045f;
        Vec3 c=V3(x,surface+float_offset,z);
        uint32_t first=out;
        switch(p->visual){
            case PICKUP_CRATE: add_crate(pickup_cpu,&out,c,0.82f+(float)(i%3)*0.08f,time,i); break;
            case PICKUP_BARREL: add_barrel(pickup_cpu,&out,c,0.90f,time,i); break;
            case PICKUP_PLANKS:
                add_plank(pickup_cpu,&out,c,1.10f,0.30f,0.45f+(float)i*0.31f,time,i);
                add_plank(pickup_cpu,&out,V3(c.x+0.12f,c.y+0.055f,c.z-0.08f),0.82f,0.23f,-0.32f+(float)i*0.19f,time+0.4f,i+3);
                break;
            case PICKUP_JERRYCAN: add_jerrycan(pickup_cpu,&out,c,time); break;
            case PICKUP_LEAF_BUNDLE: add_leaf_bundle(pickup_cpu,&out,c,time); break;
            default: break;
        }
        apply_pickup_wave_pose(pickup_cpu,first,out,c,time,i);
    }
    pickup_count=out;
}

static void make_shark(float x_offset)
{
    for(uint32_t i=0;i<RAFT_SHARK_VERTEX_COUNT;i++){
        const float x=raft_shark_mesh[i][0]+x_offset;
        const float y=raft_shark_mesh[i][1]-0.12f;
        const float z=raft_shark_mesh[i][2]-5.6f;
        const float belly=(y < -0.18f) ? 0.32f : 0.20f;
        vertex_set(&shark_cpu[i],V3(x,y,z),belly,0.34f,0.39f,2.0f,x,z);
    }
    shark_count=RAFT_SHARK_VERTEX_COUNT;
}

static void write_gpu(volatile uint32_t *memory,const void *data,uint32_t size_bytes)
{
    for(uint32_t i=0;i<size_bytes/4;i++){
        uint32_t word;
        memcpy(&word,(const uint8_t*)data+i*4,4);
        memory[i]=word;
    }
    xsdk_gpu_invalidate(xsdk_gpu_address(memory),size_bytes);
}

static uint32_t rain_hash(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return x;
}

/* Camera-following streaks make rainfall visible without relying on textures. */
static void make_rain(float time, const Camera3D *camera)
{
    rain_count=0;
    const float storm=WaterStormIntensity(time);
    if(storm<0.12f) return;
    const float fall=time*(7.0f+storm*15.0f);
    for(uint32_t i=0;i<RAIN_DROPS;i++){
        uint32_t h=rain_hash(i*0x9e3779b9u);
        float x=((float)(h&0xffffu)/32767.5f-1.0f)*8.5f;
        float z=((float)((h>>16)&0xffffu)/32767.5f-1.0f)*8.5f;
        float y=0.5f+((float)((h>>7)&0xffffu)/65535.0f)*6.0f;
        y=fmodf(y-fall,6.0f); if(y<0.0f)y+=6.0f; y+=0.35f;
        x+=camera->position.x; z+=camera->position.z;
        const float dx=0.045f+storm*0.12f, dy=0.24f+storm*0.18f;
        Vec3 a=V3(x,y,z), b=V3(x+dx,y-dy,z+dx*0.35f);
        Vec3 c=V3(x+0.012f,y,z), d=V3(b.x+0.012f,b.y,b.z);
        float shade=0.48f+storm*0.28f;
        add_triangle(rain_cpu,&rain_count,a,b,c,shade,shade*1.04f,shade*1.12f,3.0f);
        add_triangle(rain_cpu,&rain_count,c,b,d,shade,shade*1.04f,shade*1.12f,3.0f);
    }
}

static float lightning_flash(float time)
{
    /* Sparse, sharp flashes; each event has a brief bright peak and decay. */
    float cycle=fmodf(time*0.31f+0.17f,1.0f);
    float pulse=cycle<0.035f ? (1.0f-cycle/0.035f) : 0.0f;
    float storm=WaterStormIntensity(time);
    return pulse*storm;
}

/* Jagged, branching lightning bolt in the distant sky, built from bright tapered quads. */
static void add_bolt_segment(Vec3 a, Vec3 b, float width, float brightness)
{
    Vec3 l=V3(-width,0.0f,0.0f), r=V3(width,0.0f,0.0f);
    Vec3 aL=V3(a.x+l.x,a.y,a.z), aR=V3(a.x+r.x,a.y,a.z);
    Vec3 bL=V3(b.x+l.x,b.y,b.z), bR=V3(b.x+r.x,b.y,b.z);
    add_quad(lightning_cpu,&lightning_count,aL,aR,bL,bR,
             brightness,brightness,brightness*0.92f,3.0f);
}

static void make_lightning(float time,const Camera3D *camera)
{
    lightning_count=0;
    float flash=lightning_flash(time);
    if(flash<0.08f) return;
    /* Deterministic jagged path; the flash envelope controls both bolt and sky. */
    uint32_t seed=rain_hash((uint32_t)(time*0.31f+0.17f)*0x45d9f3bu);
    float x=camera->position.x+(((seed&255u)/127.5f)-1.0f)*3.2f;
    float z=camera->position.z-13.0f;
    Vec3 prev=V3(x,7.5f,z);
    for(int i=0;i<9;i++){
        seed=rain_hash(seed+0x9e3779b9u);
        x+=(((seed&65535u)/32767.5f)-1.0f)*0.72f;
        Vec3 next=V3(x,7.5f-(float)(i+1)*0.72f,z);
        add_bolt_segment(prev,next,0.045f+flash*0.025f,0.72f+flash*0.28f);
        if(i==3 || i==6){
            Vec3 branch=V3(next.x+(((seed>>16)&255u)/127.5f-1.0f)*1.4f,next.y-0.9f,z);
            add_bolt_segment(next,branch,0.022f,0.55f+flash*0.25f);
        }
        prev=next;
    }
}

typedef struct {
    bool active;
    Vec3 position;
    Vec3 velocity;
    float age;
    float throw_anim;
} HookState;

static void camera_basis(const Camera3D *camera, Vec3 *forward, Vec3 *right, Vec3 *up)
{
    *forward=CameraForward(camera);
    *right=V3Normalize(V3Cross(*forward,V3(0.0f,1.0f,0.0f)));
    *up=V3Normalize(V3Cross(*right,*forward));
}

static Vec3 hook_hand_position(const Camera3D *camera, float throw_anim)
{
    Vec3 f,r,u;
    camera_basis(camera,&f,&r,&u);
    float reach=0.42f+0.44f*throw_anim;
    float lift=-0.24f+0.22f*throw_anim;
    return V3Add(camera->position,V3Add(V3Scale(f,reach),
           V3Add(V3Scale(r,0.34f),V3Scale(u,lift))));
}

/* A rectangular 3D limb segment oriented between two world-space points. */
static void add_limb_segment(Vec3 a, Vec3 b, float width, float depth,
                             float r, float g, float blue)
{
    Vec3 axis=V3Normalize(V3Sub(b,a));
    Vec3 side=V3Normalize(V3Cross(axis,V3(0.0f,0.0f,1.0f)));
    if(V3Dot(side,side)<0.01f) side=V3(1.0f,0.0f,0.0f);
    Vec3 normal=V3Normalize(V3Cross(axis,side));
    side=V3Scale(side,width); normal=V3Scale(normal,depth);
    Vec3 a1=V3Add(V3Add(a,side),normal), a2=V3Add(V3Sub(a,side),normal);
    Vec3 a3=V3Sub(V3Add(a,side),normal), a4=V3Sub(V3Sub(a,side),normal);
    Vec3 b1=V3Add(V3Add(b,side),normal), b2=V3Add(V3Sub(b,side),normal);
    Vec3 b3=V3Sub(V3Add(b,side),normal), b4=V3Sub(V3Sub(b,side),normal);
    add_quad(hook_cpu,&hook_count,a1,a2,b1,b2,r,g,blue,1.0f);
    add_quad(hook_cpu,&hook_count,a3,a4,b3,b4,r*0.82f,g*0.82f,blue*0.82f,1.0f);
    add_quad(hook_cpu,&hook_count,a1,a3,b1,b3,r*0.92f,g*0.92f,blue*0.92f,1.0f);
    add_quad(hook_cpu,&hook_count,a2,a4,b2,b4,r*0.72f,g*0.72f,blue*0.72f,1.0f);
}

static void hook_mesh_build(const Camera3D *camera, const HookState *hook)
{
    hook_count=0;
    Vec3 f,r,u;
    camera_basis(camera,&f,&r,&u);
    float anim=hook->throw_anim;
    Vec3 hand=hook_hand_position(camera,anim);
    Vec3 elbow=V3Add(camera->position,V3Add(V3Scale(f,0.12f),
                V3Add(V3Scale(r,0.46f),V3Scale(u,-0.58f))));
    Vec3 shoulder=V3Add(camera->position,V3Add(V3Scale(f,-0.02f),
                   V3Add(V3Scale(r,0.54f),V3Scale(u,-0.83f))));
    /* Dark blue sleeve, skin forearm and a visible hand: all rendered as 3D geometry. */
    add_limb_segment(shoulder,elbow,0.145f,0.105f,0.12f,0.22f,0.31f);
    add_limb_segment(elbow,hand,0.105f,0.085f,0.72f,0.48f,0.31f);
    Vec3 palm=V3Add(hand,V3Scale(f,0.055f));
    add_limb_segment(V3Add(palm,V3Scale(u,-0.045f)),V3Add(palm,V3Scale(u,0.045f)),
                     0.075f,0.055f,0.76f,0.53f,0.35f);

    if(hook->active){
        /* Rope is split into short sagging 3D spans instead of a flat straight line. */
        Vec3 previous=hand;
        for(int i=1;i<=10;i++){
            float t=(float)i/10.0f;
            Vec3 point=V3Add(hand,V3Scale(V3Sub(hook->position,hand),t));
            point.y-=0.11f*sinf(t*3.14159265f);
            Vec3 side=V3Scale(r,0.012f);
            Vec3 p0=V3Add(previous,side),p1=V3Sub(previous,side);
            Vec3 p2=V3Add(point,side),p3=V3Sub(point,side);
            add_quad(hook_cpu,&hook_count,p0,p1,p2,p3,0.68f,0.58f,0.42f,1.0f);
            previous=point;
        }
        Vec3 head=V3Add(hook->position,V3Scale(u,-0.055f));
        add_limb_segment(V3Add(head,V3Scale(f,-0.08f)),V3Add(head,V3Scale(f,0.10f)),
                         0.045f,0.045f,0.68f,0.70f,0.72f);
        add_limb_segment(V3Add(head,V3Scale(f,0.08f)),V3Add(head,V3Scale(r,0.13f)),
                         0.035f,0.035f,0.68f,0.70f,0.72f);
        add_limb_segment(V3Add(head,V3Scale(f,0.08f)),V3Add(head,V3Scale(r,-0.13f)),
                         0.035f,0.035f,0.68f,0.70f,0.72f);
    } else {
        /* Hook remains visibly gripped in the hand while idle. */
        Vec3 grip=V3Add(hand,V3Add(V3Scale(f,0.16f),V3Scale(u,-0.04f)));
        add_limb_segment(V3Add(grip,V3Scale(f,-0.12f)),V3Add(grip,V3Scale(f,0.18f)),
                         0.035f,0.035f,0.70f,0.72f,0.74f);
        add_limb_segment(V3Add(grip,V3Scale(f,0.16f)),V3Add(grip,V3Add(V3Scale(f,0.23f),V3Scale(r,0.11f))),
                         0.028f,0.028f,0.70f,0.72f,0.74f);
        add_limb_segment(V3Add(grip,V3Scale(f,0.16f)),V3Add(grip,V3Add(V3Scale(f,0.23f),V3Scale(r,-0.11f))),
                         0.028f,0.028f,0.70f,0.72f,0.74f);
    }
}

static void hook_update(HookState *hook, GameState *game, const Camera3D *camera,
                        bool cast_pressed, float dt)
{
    if(cast_pressed && !hook->active){
        Vec3 f=CameraForward(camera);
        hook->active=true;
        hook->age=0.0f;
        hook->throw_anim=0.32f;
        hook->position=hook_hand_position(camera,0.0f);
        hook->velocity=V3Add(V3Scale(f,8.2f),V3(0.0f,2.8f,0.0f));
    }
    if(hook->throw_anim>0.0f){
        hook->throw_anim-=dt;
        if(hook->throw_anim<0.0f) hook->throw_anim=0.0f;
    }
    if(!hook->active) return;
    hook->age+=dt;
    hook->velocity.y-=9.8f*dt;
    hook->position=V3Add(hook->position,V3Scale(hook->velocity,dt));
    if(hook->position.y<WaterHeightAt(hook->position.x,hook->position.z,game->survival_clock)-0.18f || hook->age>2.2f){
        hook->active=false;
        return;
    }
    int collected=GameTryCollect(game,hook->position,0.62f);
    if(collected>=0){
        hook->active=false;
        xsdk_log_write("raft: hook retrieved resource=%d inventory wood=%u plastic=%u leaves=%u",
                       collected,(unsigned)game->wood,(unsigned)game->plastic,(unsigned)game->leaves);
    }
}

static bool scene_create(Scene *scene)
{
    NTSTATUS status=xsdk_shader_load(&scene->vertex_shader,raft_vert.container,raft_vert.container_bytes);
    if(NT_SUCCESS(status)) status=xsdk_shader_load(&scene->pixel_shader,raft_frag.container,raft_frag.container_bytes);
    if(NT_SUCCESS(status)) status=xsdk_shader_set_vertex_layout(&scene->vertex_shader,vertex_layout,
        (uint32_t)(sizeof(vertex_layout)/sizeof(vertex_layout[0])),(const uint32_t[]){VERTEX_BYTES});
    if(!NT_SUCCESS(status)){
        xsdk_log_write("raft: shader load/layout failed 0x%08X",(unsigned)status);
        return false;
    }
    const XsdkDepthStencil depth={.depth_test=true,.depth_write=true,.depth_compare=XSDK_COMPARE_LESS_EQUAL};
    xsdk_gpu_depth_stencil_state(&scene->depth,&depth);
    make_water();
    make_raft();
    make_shark(0.0f);
    scene->raft_count=g_raft_count;
    scene->water_gpu=xsdk_gpu_alloc(WATER_BYTES);
    scene->raft_gpu=xsdk_gpu_alloc(RAFT_BYTES);
    scene->shark_gpu=xsdk_gpu_alloc(SHARK_BYTES);
    scene->pickup_gpu=xsdk_gpu_alloc(PICKUP_BYTES);
    scene->rain_gpu=xsdk_gpu_alloc(RAIN_VERTICES*VERTEX_BYTES);
    scene->lightning_gpu=xsdk_gpu_alloc(LIGHTNING_VERTICES*VERTEX_BYTES);
    scene->hook_gpu=xsdk_gpu_alloc(HOOK_VERTICES*VERTEX_BYTES);
    if(!scene->water_gpu||!scene->raft_gpu||!scene->shark_gpu||!scene->pickup_gpu||!scene->rain_gpu||!scene->lightning_gpu||!scene->hook_gpu){
        xsdk_log_write("raft: GPU mesh allocation failed");
        return false;
    }
    write_gpu(scene->water_gpu,water_cpu,WATER_BYTES);
    write_gpu(scene->raft_gpu,raft_cpu,scene->raft_count*VERTEX_BYTES);
    write_gpu(scene->shark_gpu,shark_cpu,SHARK_BYTES);
    GameState initial_game; GameInit(&initial_game);
    make_pickups(&initial_game,0.0f);
    write_gpu(scene->pickup_gpu,pickup_cpu,pickup_count*VERTEX_BYTES);
    xsdk_log_write("raft: meshes ready water=%u raft=%u shark=%u pickups=%u vertices",
        (unsigned)water_count,(unsigned)scene->raft_count,(unsigned)shark_count,(unsigned)pickup_count);
    return true;
}

static void draw_mesh(volatile uint32_t *gpu,uint32_t count,uint32_t bytes)
{
    xsdk_gpu_set_vertices(0,xsdk_gpu_address(gpu),bytes);
    xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST,count);
}

static void scene_draw(Scene *scene,const Camera3D *camera,uint32_t address,uint32_t width,uint32_t height,float time)
{
    Mat4 view=CameraView(camera);
    Mat4 projection=CameraProjection(camera);
    Mat4 mvp=M4Multiply(projection,view);
    float push[20]={0};
    memcpy(push,mvp.m,sizeof(mvp.m));
    push[16]=time;

    xsdk_gpu_set_target(width,height);
    xsdk_gpu_set_depth_stencil(&scene->depth);
    xsdk_gpu_set_shaders(&scene->vertex_shader,&scene->pixel_shader);
    xsdk_built_shader_set_literals(&raft_vert);
    xsdk_built_shader_set_literals(&raft_frag);
    xsdk_gpu_set_vertex_constants(RAFT_VERT_PUSH,push,RAFT_VERT_PUSH_REGISTERS);

    draw_mesh(scene->water_gpu,water_count,WATER_BYTES);

    draw_mesh(scene->shark_gpu,shark_count,SHARK_BYTES);

    if(pickup_count) draw_mesh(scene->pickup_gpu,pickup_count,pickup_count*VERTEX_BYTES);

    draw_mesh(scene->raft_gpu,scene->raft_count,scene->raft_count*VERTEX_BYTES);
    if(hook_count) draw_mesh(scene->hook_gpu,hook_count,hook_count*VERTEX_BYTES);
    if(rain_count) draw_mesh(scene->rain_gpu,rain_count,rain_count*VERTEX_BYTES);
    if(lightning_count) draw_mesh(scene->lightning_gpu,lightning_count,lightning_count*VERTEX_BYTES);
    float storm=WaterStormIntensity(time);
    float flash=lightning_flash(time);
    float skyR=140.0f-78.0f*storm+flash*115.0f;
    float skyG=196.0f-102.0f*storm+flash*125.0f;
    float skyB=232.0f-118.0f*storm+flash*100.0f;
    uint32_t sky=(uint32_t)(0xFF000000u | ((uint32_t)clampf(skyR,0,255)<<16)
                  | ((uint32_t)clampf(skyG,0,255)<<8)
                  | (uint32_t)clampf(skyB,0,255));
    xsdk_gpu_resolve(address,width,height,sky);
}

static void scene_destroy(Scene *scene)
{
    if(scene->hook_gpu) xsdk_gpu_free(scene->hook_gpu);
    if(scene->lightning_gpu) xsdk_gpu_free(scene->lightning_gpu);
    if(scene->rain_gpu) xsdk_gpu_free(scene->rain_gpu);
    if(scene->pickup_gpu) xsdk_gpu_free(scene->pickup_gpu);
    if(scene->shark_gpu) xsdk_gpu_free(scene->shark_gpu);
    if(scene->raft_gpu) xsdk_gpu_free(scene->raft_gpu);
    if(scene->water_gpu) xsdk_gpu_free(scene->water_gpu);
    xsdk_shader_free(&scene->pixel_shader);
    xsdk_shader_free(&scene->vertex_shader);
}

static void run(Scene *scene,uint32_t width,uint32_t height)
{
    Camera3D camera;
    CameraInit(&camera,V3(0.0f,1.55f,2.20f),(float)width/(float)height);
    camera.pitch=-0.08f;
    float time=0.0f;
    GameState game; GameInit(&game);
    HookState hook={0};
    bool was_a=false,was_y=false,was_b=false;
    enum { MENU_MAIN=0, MENU_SETTINGS=1, MENU_ONLINE=2, MENU_EXIT=3 };
    int menu_page=MENU_MAIN, menu_choice=0;
    bool in_menu=true, storm_enabled=true, sound_enabled=true;
    (void)storm_enabled; (void)sound_enabled;
    bool was_up=false,was_down=false,was_left=false,was_right=false,was_x=false;
    for(;;){
        INPUT_STATE input={0};
        (void)XamInputGetState(0,0,&input);
        const uint16_t buttons=input.gamepad.buttons;
        const bool a_now=(buttons&INPUT_GAMEPAD_A)!=0;
        const bool b_now=(buttons&INPUT_GAMEPAD_B)!=0;
        const bool up_now=(buttons&0x0001u)!=0;
        const bool down_now=(buttons&0x0002u)!=0;
        const bool left_now=(buttons&0x0004u)!=0;
        const bool right_now=(buttons&0x0008u)!=0;
        const bool x_now=(buttons&INPUT_GAMEPAD_X)!=0;
        const float dt=1.0f/60.0f;
        if(in_menu){
            if(menu_page==MENU_MAIN){
                if(up_now&&!was_up) menu_choice=(menu_choice+3)%4;
                if(down_now&&!was_down) menu_choice=(menu_choice+1)%4;
                if(a_now&&!was_a){
                    if(menu_choice==0){in_menu=false;menu_page=MENU_MAIN;}
                    else if(menu_choice==1){menu_page=MENU_ONLINE;}
                    else if(menu_choice==2){menu_page=MENU_SETTINGS;}
                    else { menu_page=MENU_EXIT; }
                }
            } else if(menu_page==MENU_SETTINGS){
                if(b_now&&!was_b) menu_page=MENU_MAIN;
                if((left_now&&!was_left)||(right_now&&!was_right)|| (x_now&&!was_x)){
                    if(menu_choice==2) storm_enabled=!storm_enabled;
                    else if(menu_choice==3) sound_enabled=!sound_enabled;
                }
                if(up_now&&!was_up) menu_choice=(menu_choice+3)%4;
                if(down_now&&!was_down) menu_choice=(menu_choice+1)%4;
            } else if(menu_page==MENU_ONLINE){
                if(b_now&&!was_b) menu_page=MENU_MAIN;
                if(a_now&&!was_a) xsdk_log_write("raft: online selected; multiplayer provider integration is deferred until user supplies provider details");
            } else if(menu_page==MENU_EXIT){
                if(b_now&&!was_b) menu_page=MENU_MAIN;
                if(a_now&&!was_a) break;
            }
            was_a=a_now; was_b=b_now; was_up=up_now; was_down=down_now;
            was_left=left_now; was_right=right_now; was_x=x_now;
            /* Until the bitmap-font/menu texture pass is integrated, menu selection is logged for controller testing. */
            if(a_now&&!was_a) xsdk_log_write("raft: menu selection=%d page=%d",menu_choice,menu_page);
            make_rain(time,&camera);
            make_lightning(time,&camera);
            uint32_t menu_address=0;
            NTSTATUS menu_status=xsdk_present_begin(&menu_address,PRESENT_TIMEOUT_MS);
            if(NT_SUCCESS(menu_status)){
                scene_draw(scene,&camera,menu_address,width,height,time);
                xsdk_present_end();
            }
            time+=dt;
            continue;
        }
        if(b_now&&!was_b){in_menu=true;menu_page=MENU_MAIN;menu_choice=0;}

        bool a_down=a_now;
        bool y_down=(input.gamepad.buttons&INPUT_GAMEPAD_Y)!=0;
        bool b_down=b_now;
        if(a_down&&!was_a){
            int collected=GameTryCollect(&game,camera.position,2.15f);
            if(collected>=0){
                xsdk_log_write("raft: inventory wood=%u plastic=%u leaves=%u",(unsigned)game.wood,(unsigned)game.plastic,(unsigned)game.leaves);
            }
        }
        if(y_down&&!was_y && GameEat(&game)) xsdk_log_write("raft: ate leaves; hunger %.0f%%",game.hunger);
        if(b_down&&!was_b && GameDrink(&game)) xsdk_log_write("raft: drank water; thirst %.0f%%",game.thirst);
        bool x_pressed=x_now&&!was_x;
        was_a=a_down; was_y=y_down; was_b=b_down; was_x=x_now;
        GameUpdate(&game,dt);
        hook_update(&hook,&game,&camera,x_pressed,dt);
        /* Rain follows the camera while streak motion scales with storm intensity. */
        make_rain(time,&camera);
        if(rain_count) write_gpu(scene->rain_gpu,rain_cpu,rain_count*VERTEX_BYTES);
        make_lightning(time,&camera);
        if(lightning_count) write_gpu(scene->lightning_gpu,lightning_cpu,lightning_count*VERTEX_BYTES);
        ThunderAudioUpdate(time,lightning_flash(time));
        /* Raft, debris and the water shader sample one shared wave field. */
        update_raft_wave(time);
        write_gpu(scene->raft_gpu,raft_cpu,scene->raft_count*VERTEX_BYTES);
        make_pickups(&game,time);
        if(pickup_count) write_gpu(scene->pickup_gpu,pickup_cpu,pickup_count*VERTEX_BYTES);
        hook_mesh_build(&camera,&hook);
        if(hook_count) write_gpu(scene->hook_gpu,hook_cpu,hook_count*VERTEX_BYTES);
        if(!GameIsAlive(&game)){
            xsdk_log_write("raft: survival ended; hunger/thirst depleted");
            break;
        }
        CameraLook(&camera,stick_value(input.gamepad.thumb_rx)*1.75f*dt,
                   -stick_value(input.gamepad.thumb_ry)*1.35f*dt);
        CameraMove(&camera,-stick_value(input.gamepad.thumb_ly)*4.0f,
                   stick_value(input.gamepad.thumb_lx)*4.0f,0.0f,dt);
        camera.position.x=clampf(camera.position.x,-2.35f,2.35f);
        camera.position.z=clampf(camera.position.z,-2.35f,2.35f);
        WaterSample raft_wave;
        WaterSampleAt(0.0f,0.0f,time,&raft_wave);
        camera.position.y=1.55f+raft_wave.height
                         +raft_wave.slopeX*camera.position.x
                         +raft_wave.slopeZ*camera.position.z;
        camera.roll=atanf(raft_wave.slopeX);
        camera.wavePitch=-atanf(raft_wave.slopeZ);
        uint32_t address=0;
        NTSTATUS status=xsdk_present_begin(&address,PRESENT_TIMEOUT_MS);
        if(!NT_SUCCESS(status)){
            xsdk_log_write("raft: present_begin failed 0x%08X",(unsigned)status);
            break;
        }
        scene_draw(scene,&camera,address,width,height,time);
        xsdk_present_end();
        time+=dt;
    }
}

int main(void)
{
    xsdk_log_write("raft360: starting first-person ocean scene; menu: D-pad navigates, A selects, B returns; gameplay: left stick moves, right stick looks, A collects nearby, X casts hook to retrieve floating items, Y eats, B opens menu");
    NTSTATUS status=xsdk_splash_show(SPLASH_MS);
    if(!NT_SUCCESS(status)) xsdk_log_write("raft: splash failed 0x%08X",(unsigned)status);
    status=xsdk_gpu_open();
    if(!NT_SUCCESS(status)){
        xsdk_log_write("raft: gpu_open failed 0x%08X",(unsigned)status);
        return 1;
    }
    static Scene scene;
    memset(&scene,0,sizeof(scene));
    if(!scene_create(&scene)){
        scene_destroy(&scene);
        (void)xsdk_gpu_close();
        return 1;
    }
    uint32_t width=0,height=0;
    status=xsdk_present_open(XSDK_DISPLAY_720P,BUFFER_COUNT,SWAP_INTERVAL,&width,&height);
    if(!NT_SUCCESS(status)){
        xsdk_log_write("raft: present_open failed 0x%08X",(unsigned)status);
        scene_destroy(&scene);
        (void)xsdk_gpu_close();
        return 1;
    }
    if(!ThunderAudioInit()) xsdk_log_write("raft: XAudio2 thunder initialization failed; visuals remain active");
    run(&scene,width,height);
    ThunderAudioShutdown();
    xsdk_present_close();
    scene_destroy(&scene);
    status=xsdk_gpu_close();
    if(!NT_SUCCESS(status)) xsdk_log_write("raft: gpu_close failed 0x%08X",(unsigned)status);
    xsdk_log_write("raft360: stopped cleanly");
    return 0;
}
