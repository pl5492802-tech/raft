/*
 * Raft 360 — first playable XSDK 3D scene.
 * The GPU calls and shader pipeline follow the official XSDK cube sample.
 * XSDK drives the Xbox 360 Xenos GPU directly; this is not PC Direct3D 9.
 */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "raft360_shaders.h"
#include "src3d/menu_image.h"
#include "src3d/settings_image.h"
#include "src3d/lobby_image.h"
#include "src3d/lobby_hi_image.h"
#include "src3d/play_image.h"
#include "models/shark_mesh.h"
#include "src3d/camera.h"
#include "src3d/gameplay.h"
#include "src3d/savegame.h"
#include "src3d/math3d.h"
#include "src3d/water.h"
#include "src3d/thunder_audio.h"
#ifndef INPUT_GAMEPAD_BACK
#define INPUT_GAMEPAD_BACK 0x0020 /* botão Back (padrão XInput) */
#endif
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/shader.h"
#include "xsdk/splash.h"
#include "xsdk/text.h"
#include "xsdk/texture.h"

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
    HOOK_VERTICES = 1024,
    VERTEX_FLOATS = 9,
    VERTEX_BYTES = VERTEX_FLOATS * 4,
    WATER_BYTES = WATER_VERTICES * VERTEX_BYTES,
    RAFT_BYTES = MAX_RAFT_VERTICES * VERTEX_BYTES,
    SHARK_BYTES = SHARK_VERTICES * VERTEX_BYTES,
    PICKUP_BYTES = PICKUP_VERTICES * VERTEX_BYTES,
    DEAD_ZONE = 8000,
    UI_MAX_VERTICES = 2048
};

enum { MENU_MAIN=0, MENU_SETTINGS=1, MENU_LOBBY=2, MENU_INVENTORY=3, MENU_PLAY=4 };
enum { MAIN_ITEMS=3, SETTINGS_ITEMS=6, LOBBY_ITEMS=4, PLAY_ITEMS=3, INV_COLS=5, INV_ROWS=4, INV_SLOTS=20, HOTBAR_SLOTS=10 };
/* Lobby (tela inicial): 0 Jogar, 1 Online, 2 Configurações, 3 Sair do jogo. */
/* Settings rows: 0 volume geral, 1 música, 2 efeitos, 3 inverter Y, 4 inverter X, 5 voltar. */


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
    /* Pause menu (Start): full-screen artwork texture plus a few flat quads. */
    XsdkShader ui_vs, ui_ps;
    XsdkTexture menu_tex, settings_tex, lobby_tex, lobby_hi_tex, play_tex;
    XsdkSamplerState menu_sampler;
    XsdkDepthStencilState ui_depth;
    XsdkBlendState ui_blend;
    volatile uint32_t *ui_gpu;
    bool ui_ready;       /* menu shaders, sampler, blend and vertex buffer */
    bool menu_art;       /* pause menu picture uploaded */
    bool settings_art;   /* settings picture uploaded */
    bool lobby_art;      /* lobby (tela inicial) picture uploaded */
    bool lobby_hi_art;   /* lobby highlight strip (botões azuis) uploaded */
    bool play_art;       /* menu JOGAR (carregar/criar jangada) uploaded */
} Scene;

typedef struct {
    bool active;
    int page, choice;
    bool invert_y, invert_x;
    float vol_master, vol_music, vol_sfx;
    float pulse;
    const GameState *hud; /* when set (and no menu is open) the survival HUD is drawn */
    float notice;        /* seconds left for the "online indisponível" message in the lobby */
    int notice_kind;     /* menu JOGAR: 0 = nenhum save, 1 = save corrompido/ilegível */
    float toast;         /* segundos restantes da mensagem "Jogo salvo" durante o jogo */
    bool toast_ok;       /* true = salvo, false = falha ao salvar */
} MenuView;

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

/* Sombreamento embutido na cor (a normal do shader é fixa em +Y para a madeira). */
static float log_shade(float nx,float ny,float nz)
{
    float d=nx*-0.34f+ny*0.84f+nz*-0.42f;
    return 0.58f+0.50f*(d>0.0f?d:0.0f);
}

/* Tronco redondo (10 lados) ao longo de Z, com topo em anéis de madeira. u=Z, t=ângulo: veios correm no comprimento. */
static void add_log(Vertex *dst,uint32_t *count,float cx,float cy,float radius,float z0,float z1,uint32_t seed)
{
    enum { SIDES=10 };
    const float tone=((float)((seed*5u)%7u)-3.0f)*0.018f;
    const float br=0.50f+tone, bg=0.30f+tone*0.8f, bb=0.14f+tone*0.4f; /* casca marrom */
    for(int i=0;i<SIDES;i++){
        float a0=6.2831853f*(float)i/(float)SIDES, a1=6.2831853f*(float)(i+1)/(float)SIDES;
        float am=(a0+a1)*0.5f;
        float k=log_shade(cosf(am),sinf(am),0.0f);
        Vec3 p00=V3(cx+cosf(a0)*radius,cy+sinf(a0)*radius,z0), p10=V3(cx+cosf(a1)*radius,cy+sinf(a1)*radius,z0);
        Vec3 p01=V3(cx+cosf(a0)*radius,cy+sinf(a0)*radius,z1), p11=V3(cx+cosf(a1)*radius,cy+sinf(a1)*radius,z1);
        if(*count+6>MAX_RAFT_VERTICES) return;
        float t0=(float)i*0.37f+(float)seed*1.9f, t1=(float)(i+1)*0.37f+(float)seed*1.9f;
        vertex_set(&dst[(*count)++],p00,br*k,bg*k,bb*k,1.0f,z0,t0);
        vertex_set(&dst[(*count)++],p01,br*k,bg*k,bb*k,1.0f,z1,t0);
        vertex_set(&dst[(*count)++],p10,br*k,bg*k,bb*k,1.0f,z0,t1);
        vertex_set(&dst[(*count)++],p10,br*k,bg*k,bb*k,1.0f,z0,t1);
        vertex_set(&dst[(*count)++],p01,br*k,bg*k,bb*k,1.0f,z1,t0);
        vertex_set(&dst[(*count)++],p11,br*k,bg*k,bb*k,1.0f,z1,t1);
    }
    /* Topos: miolo claro + anel escuro de casca, nas duas pontas. */
    for(int end=0;end<2;end++){
        float z=end?z1:z0, nz=end?1.0f:-1.0f, k=log_shade(0.0f,0.0f,nz);
        for(int i=0;i<SIDES;i++){
            float a0=6.2831853f*(float)i/(float)SIDES, a1=6.2831853f*(float)(i+1)/(float)SIDES;
            Vec3 c=V3(cx,cy,z+nz*0.004f);
            Vec3 i0=V3(cx+cosf(a0)*radius*0.62f,cy+sinf(a0)*radius*0.62f,z+nz*0.004f);
            Vec3 i1=V3(cx+cosf(a1)*radius*0.62f,cy+sinf(a1)*radius*0.62f,z+nz*0.004f);
            Vec3 o0=V3(cx+cosf(a0)*radius,cy+sinf(a0)*radius,z), o1=V3(cx+cosf(a1)*radius,cy+sinf(a1)*radius,z);
            float ring=(i&1)?0.92f:1.0f;
            add_triangle(dst,count,c,i0,i1,0.70f*k*ring,0.52f*k*ring,0.30f*k*ring,2.0f+0.0f*(float)seed);
            add_quad(dst,count,i0,o0,i1,o1,0.55f*k,0.38f*k,0.20f*k,2.0f);
        }
    }
}

/* Corda enrolada em volta de todo o feixe de troncos (faixa em torno do contorno do convés). */
static void add_rope_band(Vertex *dst,uint32_t *count,float z,float half_w,float y_top,float y_bot,float width)
{
    const float r=0.78f,g=0.62f,b=0.38f;
    add_box(dst,count,V3(0.0f,y_top,z),V3(half_w,0.035f,width),r,g,b);
    add_box(dst,count,V3(0.0f,y_bot,z),V3(half_w,0.035f,width),r*0.7f,g*0.7f,b*0.7f);
    add_box(dst,count,V3(-half_w,(y_top+y_bot)*0.5f,z),V3(0.035f,(y_top-y_bot)*0.5f+0.035f,width),r*0.85f,g*0.85f,b*0.85f);
    add_box(dst,count,V3( half_w,(y_top+y_bot)*0.5f,z),V3(0.035f,(y_top-y_bot)*0.5f+0.035f,width),r*0.85f,g*0.85f,b*0.85f);
}

static void make_raft(void)
{
    uint32_t out = 0;
    /* Deck de 9 troncos redondos amarrados com corda (modelo de referência da Meshy). */
    {
        const int logs=9;
        const float pitch=0.655f, radius=0.325f;
        for(int i=0;i<logs;i++){
            float x=((float)i-(float)(logs-1)*0.5f)*pitch;
            float len=2.97f+(float)((i*3)%3)*0.045f-0.045f;
            add_log(raft_cpu,&out,x,-0.02f,radius,-len,len,(uint32_t)i);
        }
        const float half_w=((float)(logs-1)*0.5f)*pitch+radius+0.035f;
        add_rope_band(raft_cpu,&out,-1.85f,half_w,radius-0.02f,-radius-0.02f,0.07f);
        add_rope_band(raft_cpu,&out, 1.85f,half_w,radius-0.02f,-radius-0.02f,0.07f);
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

/* Point in a plane spanned by rx (right) and uy (up) around origin o. */
static Vec3 hook_pt(Vec3 o,Vec3 rx,Vec3 uy,float x,float y)
{
    return V3Add(o,V3Add(V3Scale(rx,x),V3Scale(uy,y)));
}

/* Gancho de ferro: bloco grosso no topo do cabo e uma curva larga para a esquerda (rx<0) que termina apontando para baixo. */
static void add_iron_hook(Vec3 o,Vec3 rx,Vec3 uy,float k)
{
    add_limb_segment(hook_pt(o,rx,uy,0.0f,-0.03f*k),hook_pt(o,rx,uy,0.0f,0.07f*k),0.052f*k,0.044f*k,0.46f,0.48f,0.54f);
    const float cx=-0.15f*k, cy=0.07f*k, rad=0.15f*k;
    Vec3 prev=hook_pt(o,rx,uy,0.0f,0.07f*k);
    for(int i=1;i<=9;i++){
        const float th=3.8397f*(float)i/9.0f; /* 0 a 220 graus */
        Vec3 cur=hook_pt(o,rx,uy,cx+rad*cosf(th),cy+rad*sinf(th));
        const float wd=(0.050f-0.034f*(float)i/9.0f)*k;
        const float tone=(i&1)?0.52f:0.58f;
        add_limb_segment(prev,cur,wd,wd*0.85f,tone,tone+0.02f,tone+0.08f);
        prev=cur;
    }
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
        /* Gancho arremessado: haste para frente e curva para a esquerda. */
        add_limb_segment(V3Add(hook->position,V3Scale(f,-0.20f)),hook->position,0.028f,0.028f,0.40f,0.26f,0.14f);
        add_iron_hook(hook->position,r,f,0.85f);
    } else {
        /* Gancho na mão: cabo de madeira em pé, corda enrolada e cabeça de ferro curvada para a esquerda. */
        Vec3 axis=V3Normalize(V3Add(u,V3Add(V3Scale(r,-0.10f),V3Scale(f,0.06f))));
        Vec3 base=V3Add(hand,V3Add(V3Scale(f,0.10f),V3Scale(u,-0.10f)));
        Vec3 top=V3Add(base,V3Scale(axis,0.36f));
        add_limb_segment(base,top,0.030f,0.030f,0.40f,0.26f,0.14f);
        for(int j=0;j<4;j++){
            Vec3 w0=V3Add(base,V3Scale(axis,0.19f+0.037f*(float)j));
            const float tone=(j&1)?0.70f:0.82f;
            add_limb_segment(w0,V3Add(w0,V3Scale(axis,0.034f)),0.043f,0.043f,tone,tone*0.80f,tone*0.42f);
        }
        add_iron_hook(top,r,axis,0.95f);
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


static bool g_text_ok=false;
static uint32_t menu_texels[MENU_IMG_W*MENU_IMG_H];

/* Decodes an embedded base85 RGB image (src3d, files *_image.h) into 0xAARRGGBB texels of MENU_IMG_W x MENU_IMG_H. */
static bool image_decode(const char *src,size_t chars,const char *alphabet,uint32_t *out,size_t texels)
{
    int8_t table[256];
    memset(table,-1,sizeof(table));
    for(int i=0;alphabet[i];i++) table[(uint8_t)alphabet[i]]=(int8_t)i;
    if(chars%5) return false;
    uint32_t pixel=0; int channel=0; size_t p=0;
    for(size_t i=0;i<chars;i+=5){
        uint32_t v=0;
        for(int k=0;k<5;k++){
            int8_t d=table[(uint8_t)src[i+(size_t)k]];
            if(d<0) return false;
            v=v*85u+(uint32_t)d;
        }
        for(int b=3;b>=0;b--){
            uint32_t byte=(v>>(8*b))&0xFFu;
            pixel=(pixel<<8)|byte;
            if(++channel==3){
                if(p>=texels) return false;
                out[p++]=0xFF000000u|pixel;
                pixel=0; channel=0;
            }
        }
    }
    return p==texels;
}

static bool image_texture(XsdkTexture *tex,const char *src,size_t chars,const char *alphabet,const char *name,uint32_t iw,uint32_t ih)
{
    NTSTATUS status=xsdk_texture_create(tex,XSDK_FORMAT_A8R8G8B8,iw,ih,1,true);
    if(!NT_SUCCESS(status)){
        xsdk_log_write("raft: %s texture create failed 0x%08X",name,(unsigned)status);
        return false;
    }
    if(!image_decode(src,chars,alphabet,menu_texels,(size_t)iw*ih)){
        xsdk_log_write("raft: %s image decode failed",name);
        xsdk_texture_free(tex);
        memset(tex,0,sizeof(*tex));
        return false;
    }
    xsdk_texture_upload(tex,0,menu_texels,iw*4);
    xsdk_gpu_invalidate(tex->address,tex->size_bytes);
    return true;
}

static bool ui_create(Scene *scene)
{
    NTSTATUS status=xsdk_shader_load(&scene->ui_vs,ui_vert.container,ui_vert.container_bytes);
    if(NT_SUCCESS(status)) status=xsdk_shader_load(&scene->ui_ps,ui_frag.container,ui_frag.container_bytes);
    if(NT_SUCCESS(status)) status=xsdk_shader_set_vertex_layout(&scene->ui_vs,vertex_layout,
        (uint32_t)(sizeof(vertex_layout)/sizeof(vertex_layout[0])),(const uint32_t[]){VERTEX_BYTES});
    if(!NT_SUCCESS(status)){
        xsdk_log_write("raft: menu shader load failed 0x%08X",(unsigned)status);
        return false;
    }
    scene->menu_art=image_texture(&scene->menu_tex,menu_img_b85,sizeof(menu_img_b85)-1,MENU_IMG_ALPHABET,"menu",MENU_IMG_W,MENU_IMG_H);
    scene->settings_art=image_texture(&scene->settings_tex,settings_img_b85,sizeof(settings_img_b85)-1,SETTINGS_IMG_ALPHABET,"settings",SETTINGS_IMG_W,SETTINGS_IMG_H);
    scene->lobby_art=image_texture(&scene->lobby_tex,lobby_img_b85,sizeof(lobby_img_b85)-1,LOBBY_IMG_ALPHABET,"lobby",LOBBY_IMG_W,LOBBY_IMG_H);
    scene->lobby_hi_art=image_texture(&scene->lobby_hi_tex,lobby_hi_img_b85,sizeof(lobby_hi_img_b85)-1,LOBBY_HI_IMG_ALPHABET,"lobby highlight",LOBBY_HI_IMG_W,LOBBY_HI_IMG_H);
    scene->play_art=image_texture(&scene->play_tex,play_img_b85,sizeof(play_img_b85)-1,PLAY_IMG_ALPHABET,"play",PLAY_IMG_W,PLAY_IMG_H);
    const XsdkSampler sampler={.mag_filter=XSDK_FILTER_LINEAR,.min_filter=XSDK_FILTER_LINEAR,
        .mip_filter=XSDK_FILTER_POINT,.address_u=XSDK_ADDRESS_CLAMP,.address_v=XSDK_ADDRESS_CLAMP};
    xsdk_texture_sampler_state(&scene->menu_sampler,&sampler);
    const XsdkDepthStencil depth={.depth_test=false,.depth_write=false,.depth_compare=XSDK_COMPARE_ALWAYS};
    xsdk_gpu_depth_stencil_state(&scene->ui_depth,&depth);
    const XsdkBlend blend={.color_source=XSDK_BLEND_SRC_ALPHA,.color_dest=XSDK_BLEND_ONE_MINUS_SRC_ALPHA,
        .color_op=XSDK_BLEND_OP_ADD,.alpha_source=XSDK_BLEND_ONE,.alpha_dest=XSDK_BLEND_ZERO,
        .alpha_op=XSDK_BLEND_OP_ADD,.write_mask=XSDK_WRITE_ALL};
    xsdk_gpu_blend_state(&scene->ui_blend,&blend);
    scene->ui_gpu=xsdk_gpu_alloc(UI_MAX_VERTICES*VERTEX_BYTES);
    if(!scene->ui_gpu){
        xsdk_log_write("raft: menu vertex allocation failed");
        return false;
    }
    return true;
}

/* Pixel coordinates (from the top-left of the 1280x720 frame) to clip space. */
static void ui_vertex(Vertex *v,float x,float y,float w,float h,float r,float g,float b,float a,float u,float t)
{
    vertex_set(v,V3(x/w*2.0f-1.0f,1.0f-y/h*2.0f,0.0f),r,g,b,a,u,t);
}

typedef struct { Vertex *dst; uint32_t n; float w,h; } UiBatch;

static void ui_quad(UiBatch *q,float x0,float y0,float x1,float y1,float r,float g,float b,float a,bool textured)
{
    if(q->n+6>UI_MAX_VERTICES) return;
    const float u0=textured?0.0f:-1.0f, u1=textured?1.0f:-1.0f;
    const float t0=textured?0.0f:-1.0f, t1=textured?1.0f:-1.0f;
    ui_vertex(&q->dst[q->n++],x0,y0,q->w,q->h,r,g,b,a,u0,t0);
    ui_vertex(&q->dst[q->n++],x1,y0,q->w,q->h,r,g,b,a,u1,t0);
    ui_vertex(&q->dst[q->n++],x0,y1,q->w,q->h,r,g,b,a,u0,t1);
    ui_vertex(&q->dst[q->n++],x1,y0,q->w,q->h,r,g,b,a,u1,t0);
    ui_vertex(&q->dst[q->n++],x1,y1,q->w,q->h,r,g,b,a,u1,t1);
    ui_vertex(&q->dst[q->n++],x0,y1,q->w,q->h,r,g,b,a,u0,t1);
}
static void ui_quad_uv(UiBatch *q,float x0,float y0,float x1,float y1,float u0,float t0,float u1,float t1,float r,float g,float b,float a)
{
    if(q->n+6>UI_MAX_VERTICES) return;
    ui_vertex(&q->dst[q->n++],x0,y0,q->w,q->h,r,g,b,a,u0,t0);
    ui_vertex(&q->dst[q->n++],x1,y0,q->w,q->h,r,g,b,a,u1,t0);
    ui_vertex(&q->dst[q->n++],x0,y1,q->w,q->h,r,g,b,a,u0,t1);
    ui_vertex(&q->dst[q->n++],x1,y0,q->w,q->h,r,g,b,a,u1,t0);
    ui_vertex(&q->dst[q->n++],x1,y1,q->w,q->h,r,g,b,a,u1,t1);
    ui_vertex(&q->dst[q->n++],x0,y1,q->w,q->h,r,g,b,a,u0,t1);
}
static void ui_tri(UiBatch *q,float ax,float ay,float bx,float by,float cx,float cy,float r,float g,float b,float a)
{
    if(q->n+3>UI_MAX_VERTICES) return;
    ui_vertex(&q->dst[q->n++],ax,ay,q->w,q->h,r,g,b,a,-1.0f,-1.0f);
    ui_vertex(&q->dst[q->n++],bx,by,q->w,q->h,r,g,b,a,-1.0f,-1.0f);
    ui_vertex(&q->dst[q->n++],cx,cy,q->w,q->h,r,g,b,a,-1.0f,-1.0f);
}
static void ui_circle(UiBatch *q,float cx,float cy,float rad,float r,float g,float b,float a)
{
    enum { SEGMENTS=10 };
    for(int i=0;i<SEGMENTS;i++){
        const float a0=6.2831853f*(float)i/(float)SEGMENTS, a1=6.2831853f*(float)(i+1)/(float)SEGMENTS;
        ui_tri(q,cx,cy,cx+cosf(a0)*rad,cy+sinf(a0)*rad,cx+cosf(a1)*rad,cy+sinf(a1)*rad,r,g,b,a);
    }
}
/* A thick line as a quad. */
static void ui_line(UiBatch *q,float x0,float y0,float x1,float y1,float thick,float r,float g,float b,float a)
{
    float dx=x1-x0, dy=y1-y0;
    const float len=sqrtf(dx*dx+dy*dy);
    if(len<0.001f) return;
    const float nx=-dy/len*thick*0.5f, ny=dx/len*thick*0.5f;
    ui_tri(q,x0+nx,y0+ny,x0-nx,y0-ny,x1+nx,y1+ny,r,g,b,a);
    ui_tri(q,x1+nx,y1+ny,x0-nx,y0-ny,x1-nx,y1-ny,r,g,b,a);
}
/* A rounded bar: rectangle plus a circle at each end. */
static void ui_pill(UiBatch *q,float x0,float y0,float x1,float y1,float r,float g,float b,float a)
{
    const float rad=(y1-y0)*0.5f, cy=(y0+y1)*0.5f;
    ui_quad(q,x0+rad,y0,x1-rad,y1,r,g,b,a,false);
    ui_circle(q,x0+rad,cy,rad,r,g,b,a);
    ui_circle(q,x1-rad,cy,rad,r,g,b,a);
}
/* Gold selection arrow with a dark outline, pointing at `tip_x` from the left (dir=+1) or the right (dir=-1). */
static void ui_arrow(UiBatch *q,float tip_x,float cy,float dir,float aw,float ah,float pulse)
{
    const float ob=3.0f;
    ui_tri(q,tip_x-dir*(aw+ob),cy-ah-ob,tip_x-dir*(aw+ob),cy+ah+ob,tip_x+dir*ob*1.6f,cy,0.10f,0.05f,0.02f,0.9f);
    ui_tri(q,tip_x-dir*aw,cy-ah,tip_x-dir*aw,cy+ah,tip_x,cy,1.0f,0.80f,0.28f,pulse);
}

/* Button rectangles of the pause-menu artwork, in 1280x720 pixels. */
static const float menu_buttons[MAIN_ITEMS][4]={
    {406.0f,179.0f,867.0f,300.0f},  /* Continuar */
    {394.0f,322.0f,883.0f,443.0f},  /* Configurações */
    {426.0f,465.0f,858.0f,579.0f}   /* Sair */
};

/* Lobby buttons (1280x720 pixels): where each highlighted strip is drawn; the strips are stacked in lobby_hi.png. */
static const float lobby_buttons[LOBBY_ITEMS][4]={
    {40.0f,295.0f,360.0f,387.0f},   /* Jogar */
    {40.0f,383.0f,360.0f,475.0f},   /* Online */
    {40.0f,475.0f,360.0f,567.0f},   /* Configurações */
    {40.0f,565.0f,360.0f,657.0f}    /* Sair do jogo */
};

/* Menu JOGAR (1280x720): moldura dos 3 botões (Carregar jangada, Criar jangada, Voltar). */
static const float play_buttons[PLAY_ITEMS][4]={
    {454.0f,264.0f,824.5f,337.6f},
    {454.0f,346.0f,824.5f,419.5f},
    {454.0f,428.0f,824.5f,501.4f}
};
/* Contorno dourado brilhante ao redor do botão escolhido. */
static void ui_glow_frame(UiBatch *q,const float *b,float pulse)
{
    static const float th[3]={9.0f,5.0f,2.6f};
    static const float al[3]={0.16f,0.34f,1.0f};
    for(int k=0;k<3;k++){
        const float t=th[k], x0=b[0]-t*0.5f, y0=b[1]-t*0.5f, x1=b[2]+t*0.5f, y1=b[3]+t*0.5f;
        const float a=al[k]*(k==2?1.0f:pulse);
        const float r=k==2?1.0f:1.0f, g=k==2?0.85f:0.62f, bl=k==2?0.35f:0.10f;
        ui_quad(q,x0,y0,x1,y0+t,r,g,bl,a,false);
        ui_quad(q,x0,y1-t,x1,y1,r,g,bl,a,false);
        ui_quad(q,x0,y0+t,x0+t,y1-t,r,g,bl,a,false);
        ui_quad(q,x1-t,y0+t,x1,y1-t,r,g,bl,a,false);
    }
}

/* Settings artwork geometry (1280x720): slider tracks, switch pills, Voltar button. */
enum { SET_VOL_MASTER=0, SET_VOL_MUSIC=1, SET_VOL_SFX=2, SET_INVERT_Y=3, SET_INVERT_X=4, SET_BACK=5 };
static const float settings_row_y[SETTINGS_ITEMS]={244.0f,287.5f,330.5f,415.5f,458.5f,538.0f};
static const float slider_x0=646.0f, slider_x1=849.0f;
static const float switch_x0=647.5f, switch_x1=708.5f, switch_half_h=12.0f;
static const float back_x0=444.0f, back_x1=841.0f;

static void ui_slider(UiBatch *q,float cy,float value)
{
    if(value<0.0f) value=0.0f;
    if(value>1.0f) value=1.0f;
    const float kx=slider_x0+value*(slider_x1-slider_x0);
    ui_pill(q,slider_x0-2.0f,cy-8.0f,slider_x1+2.0f,cy+8.0f,0.20f,0.10f,0.04f,1.0f);
    ui_pill(q,slider_x0,cy-6.0f,slider_x1,cy+6.0f,0.47f,0.28f,0.15f,1.0f);
    if(kx>slider_x0+6.0f){
        ui_pill(q,slider_x0,cy-6.0f,kx,cy+6.0f,0.96f,0.52f,0.10f,1.0f);
        ui_quad(q,slider_x0+5.0f,cy-4.5f,kx,cy-1.5f,1.0f,0.76f,0.36f,0.65f,false);
    }
    ui_circle(q,kx,cy,13.5f,0.30f,0.17f,0.08f,1.0f);
    ui_circle(q,kx,cy,11.0f,0.88f,0.76f,0.55f,1.0f);
    ui_circle(q,kx,cy-1.0f,7.5f,0.98f,0.92f,0.78f,1.0f);
}
static void ui_switch(UiBatch *q,float cy,bool on)
{
    if(on) ui_pill(q,switch_x0+2.0f,cy-switch_half_h+2.0f,switch_x1-2.0f,cy+switch_half_h-2.0f,0.96f,0.52f,0.10f,1.0f);
    const float kx=on?switch_x1-switch_half_h:switch_x0+switch_half_h;
    ui_circle(q,kx,cy,9.5f,0.30f,0.17f,0.08f,1.0f);
    ui_circle(q,kx,cy,7.5f,on?0.98f:0.75f,on?0.92f:0.62f,on?0.78f:0.44f,1.0f);
}

/* Bounded append, so the menu text needs no stdio. */
static void str_append(char *dst,size_t cap,const char *src)
{
    size_t n=strlen(dst);
    while(*src && n+1<cap) dst[n++]=*src++;
    dst[n]=0;
}

static void ui_text_centered(float frame_w,int32_t y,uint32_t scale,uint32_t argb,const char *text)
{
    uint32_t tw=0,th=0;
    xsdk_text_measure(text,scale,&tw,&th);
    xsdk_text_draw((int32_t)((frame_w-(float)tw)*0.5f),y,scale,argb,text);
}

static void ui_percent(char *dst,size_t cap,float v)
{
    int p=(int)(v*100.0f+0.5f);
    char digits[4]={0,0,0,0};
    if(p>=100){digits[0]='1';digits[1]='0';digits[2]='0';}
    else if(p>=10){digits[0]=(char)('0'+p/10);digits[1]=(char)('0'+p%10);}
    else digits[0]=(char)('0'+(p<0?0:p));
    str_append(dst,cap,digits);
    str_append(dst,cap,"%");
}

static void ui_draw(Scene *scene,const MenuView *menu,uint32_t width,uint32_t height)
{
    static Vertex ui_cpu[UI_MAX_VERTICES];
    UiBatch q={ui_cpu,0,(float)width,(float)height};
    const float w=q.w, h=q.h;
    const bool on_main=menu->page==MENU_MAIN;
    const bool on_lobby=menu->page==MENU_LOBBY;
    const bool on_play=menu->page==MENU_PLAY;
    const XsdkTexture *art=NULL;
    if(scene->ui_ready){
        if(menu->page==MENU_PLAY && scene->play_art) art=&scene->play_tex;
        else if(on_lobby && scene->lobby_art) art=&scene->lobby_tex;
        else if(on_main && scene->menu_art) art=&scene->menu_tex;
        else if(menu->page==MENU_SETTINGS && scene->settings_art) art=&scene->settings_tex;
    }
    uint32_t image_vertices=0, hi_vertices=0;
    const float pulse_wave=sinf(menu->pulse*6.0f);
    const float pulse=0.88f+0.12f*pulse_wave;
    if(art){
        ui_quad(&q,0.0f,0.0f,w,h,1.0f,1.0f,1.0f,1.0f,true);
        image_vertices=q.n;
        if(on_play){
            ui_glow_frame(&q,play_buttons[menu->choice],pulse);
        } else if(on_lobby){
            /* Botão escolhido: tira azul da arte original por cima do botão escuro. */
            if(scene->lobby_hi_art){
                const float *btn=lobby_buttons[menu->choice];
                const float sh=(float)LOBBY_HI_IMG_H/(float)4.0f;
                const float u0=0.5f/(float)LOBBY_HI_IMG_W, u1=1.0f-u0;
                const float t0=((float)menu->choice*sh+0.5f)/(float)LOBBY_HI_IMG_H;
                const float t1=((float)(menu->choice+1)*sh-0.5f)/(float)LOBBY_HI_IMG_H;
                const float bright=0.95f+0.05f*pulse_wave;
                ui_quad_uv(&q,btn[0],btn[1],btn[2],btn[3],u0,t0,u1,t1,bright,bright,bright,1.0f);
                hi_vertices=q.n-image_vertices;
            }
        } else if(on_main){
            /* Gold arrows on both sides of the selected button. */
            const float *btn=menu_buttons[menu->choice];
            const float cy=(btn[1]+btn[3])*0.5f, nudge=5.0f*pulse_wave;
            ui_arrow(&q,btn[0]-10.0f+nudge,cy,1.0f,34.0f,24.0f,pulse);
            ui_arrow(&q,btn[2]+10.0f-nudge,cy,-1.0f,34.0f,24.0f,pulse);
        } else {
            ui_slider(&q,settings_row_y[SET_VOL_MASTER],menu->vol_master);
            ui_slider(&q,settings_row_y[SET_VOL_MUSIC],menu->vol_music);
            ui_slider(&q,settings_row_y[SET_VOL_SFX],menu->vol_sfx);
            ui_switch(&q,settings_row_y[SET_INVERT_Y],menu->invert_y);
            ui_switch(&q,settings_row_y[SET_INVERT_X],menu->invert_x);
            const float cy=settings_row_y[menu->choice], nudge=2.5f*pulse_wave;
            if(menu->choice==SET_BACK){
                ui_arrow(&q,back_x0-6.0f+nudge,cy,1.0f,20.0f,15.0f,pulse);
                ui_arrow(&q,back_x1+6.0f-nudge,cy,-1.0f,20.0f,15.0f,pulse);
            } else {
                ui_arrow(&q,432.0f+nudge,cy,1.0f,15.0f,11.0f,pulse);
            }
        }
    } else {
        ui_quad(&q,0.0f,0.0f,w,h,0.02f,0.03f,0.05f,0.78f,false);
    }
    if(scene->ui_ready){
        write_gpu(scene->ui_gpu,ui_cpu,q.n*VERTEX_BYTES);
        xsdk_gpu_set_depth_stencil(&scene->ui_depth);
        xsdk_gpu_set_blend(&scene->ui_blend);
        xsdk_gpu_set_shaders(&scene->ui_vs,&scene->ui_ps);
        xsdk_built_shader_set_literals(&ui_vert);
        xsdk_built_shader_set_literals(&ui_frag);
        /* Slot 0 needs some texture bound even for flat quads; the shader ignores it there. */
        const XsdkTexture *bound=art?art:(scene->menu_art?&scene->menu_tex:(scene->settings_art?&scene->settings_tex:(scene->lobby_art?&scene->lobby_tex:(scene->play_art?&scene->play_tex:NULL))));
        if(bound) xsdk_gpu_set_texture(UI_FRAG_SAMPLER_0_0,bound,&scene->menu_sampler);
        const uint32_t base=xsdk_gpu_address(scene->ui_gpu);
        if(image_vertices){
            xsdk_gpu_set_vertices(0,base,image_vertices*VERTEX_BYTES);
            xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST,image_vertices);
        }
        if(hi_vertices){
            xsdk_gpu_set_texture(UI_FRAG_SAMPLER_0_0,&scene->lobby_hi_tex,&scene->menu_sampler);
            xsdk_gpu_set_vertices(0,base+image_vertices*VERTEX_BYTES,hi_vertices*VERTEX_BYTES);
            xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST,hi_vertices);
            if(bound) xsdk_gpu_set_texture(UI_FRAG_SAMPLER_0_0,bound,&scene->menu_sampler);
        }
        const uint32_t flat_start=image_vertices+hi_vertices;
        if(q.n>flat_start && bound){
            xsdk_gpu_set_vertices(0,base+flat_start*VERTEX_BYTES,(q.n-flat_start)*VERTEX_BYTES);
            xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST,q.n-flat_start);
        }
    }
    const uint32_t gold=0xFFFFD24Du, cream=0xFFEBDDBBu;
    if(menu->notice>0.0f && g_text_ok){
        if(on_lobby) ui_text_centered(w,640,2,cream,"ONLINE ainda não disponível nesta versão");
        else if(on_play) ui_text_centered(w,560,2,cream,menu->notice_kind==1?"Não foi possível ler o save":"Nenhuma jangada salva ainda");
    }
    if(art||!g_text_ok) return;
    /* Fallback if an artwork could not be loaded: plain text menus. */
    if(on_play){
        static const char *names[PLAY_ITEMS]={"Carregar jangada","Criar jangada","Voltar"};
        ui_text_centered(w,100,5,gold,"JOGAR");
        for(int i=0;i<PLAY_ITEMS;i++){
            char row[64];
            row[0]=0;
            str_append(row,sizeof(row),i==menu->choice?"> ":"  ");
            str_append(row,sizeof(row),names[i]);
            xsdk_text_draw(420,240+i*80,4,i==menu->choice?gold:cream,row);
        }
    } else if(on_lobby){
        static const char *names[LOBBY_ITEMS]={"Jogar","Online","Configurações","Sair do jogo"};
        ui_text_centered(w,100,6,gold,"RAFT");
        for(int i=0;i<LOBBY_ITEMS;i++){
            char row[64];
            row[0]=0;
            str_append(row,sizeof(row),i==menu->choice?"> ":"  ");
            str_append(row,sizeof(row),names[i]);
            xsdk_text_draw(420,240+i*80,4,i==menu->choice?gold:cream,row);
        }
    } else if(on_main){
        static const char *names[MAIN_ITEMS]={"Continuar","Configurações","Sair"};
        for(int i=0;i<MAIN_ITEMS;i++){
            char row[64];
            row[0]=0;
            str_append(row,sizeof(row),i==menu->choice?"> ":"  ");
            str_append(row,sizeof(row),names[i]);
            xsdk_text_draw(420,240+i*100,4,i==menu->choice?gold:cream,row);
        }
    } else {
        static const char *labels[SETTINGS_ITEMS]={"Volume geral:    ","Música:          ","Efeitos sonoros: ",
            "Inverter eixo Y: ","Inverter eixo X: ","Voltar"};
        ui_text_centered(w,60,4,gold,"Configurações");
        for(int i=0;i<SETTINGS_ITEMS;i++){
            char row[112];
            row[0]=0;
            str_append(row,sizeof(row),i==menu->choice?"> ":"  ");
            str_append(row,sizeof(row),labels[i]);
            if(i==SET_VOL_MASTER) ui_percent(row,sizeof(row),menu->vol_master);
            else if(i==SET_VOL_MUSIC) ui_percent(row,sizeof(row),menu->vol_music);
            else if(i==SET_VOL_SFX) ui_percent(row,sizeof(row),menu->vol_sfx);
            else if(i==SET_INVERT_Y) str_append(row,sizeof(row),menu->invert_y?"SIM":"NÃO");
            else if(i==SET_INVERT_X) str_append(row,sizeof(row),menu->invert_x?"SIM":"NÃO");
            xsdk_text_draw(200,170+i*70,3,i==menu->choice?gold:cream,row);
        }
        ui_text_centered(w,640,2,cream,"Cima/Baixo escolhe   Esquerda/Direita muda   B volta");
    }
}

/* ---- HUD de sobrevivência: sede, fome, vida (canto inferior esquerdo), hotbar embaixo, mira no centro. ---- */
static void ui_ring(UiBatch *q,float cx,float cy,float rad,float thick,float r,float g,float b,float a)
{
    enum { SEG=16 };
    for(int i=0;i<SEG;i++){
        const float a0=6.2831853f*(float)i/(float)SEG, a1=6.2831853f*(float)(i+1)/(float)SEG;
        ui_line(q,cx+cosf(a0)*rad,cy+sinf(a0)*rad,cx+cosf(a1)*rad,cy+sinf(a1)*rad,thick,r,g,b,a);
    }
}
static void hud_bar(UiBatch *q,float cy,float value,float fr,float fg,float fb)
{
    const float x0=54.0f,x1=216.0f,hh=11.5f;
    const float v=clampf(value/100.0f,0.0f,1.0f);
    ui_quad(q,x0-3.0f,cy-hh-3.0f,x1+3.0f,cy+hh+3.0f,0.36f,0.20f,0.10f,1.0f,false);
    ui_quad(q,x0,cy-hh,x1,cy+hh,0.30f,0.13f,0.08f,1.0f,false);
    if(v>0.0f){
        ui_quad(q,x0,cy-hh,x0+(x1-x0)*v,cy+hh,fr,fg,fb,1.0f,false);
        ui_quad(q,x0,cy-hh,x0+(x1-x0)*v,cy-hh+4.0f,1.0f,1.0f,1.0f,0.18f,false);
    }
    ui_circle(q,33.0f,cy,15.5f,0.36f,0.20f,0.10f,1.0f);
    ui_circle(q,33.0f,cy,12.5f,0.64f,0.47f,0.30f,1.0f);
}
static void ui_uint(char *dst,size_t cap,uint32_t v)
{
    char tmp[12]; int n=0;
    if(v==0) tmp[n++]='0';
    while(v&&n<11){ tmp[n++]=(char)('0'+v%10u); v/=10u; }
    size_t len=strlen(dst);
    while(n>0 && len+1<cap) dst[len++]=tmp[--n];
    dst[len]=0;
}
/* Ícones de item (cx,cy = centro do espaço, k = escala; 1.0 cabe numa hotbar de 56 px). */
static void icon_hook(UiBatch *q,float cx,float cy,float k)
{
    ui_line(q,cx+8.0f*k,cy+20.0f*k,cx+8.0f*k,cy-6.0f*k,5.0f*k,0.42f,0.28f,0.16f,1.0f);
    for(int i=0;i<7;i++){
        const float t0=0.5236f*(float)i, t1=0.5236f*(float)(i+1);
        ui_line(q,cx+(-2.0f+10.0f*cosf(t0))*k,cy+(-6.0f-10.0f*sinf(t0))*k,cx+(-2.0f+10.0f*cosf(t1))*k,cy+(-6.0f-10.0f*sinf(t1))*k,
                5.0f*k,0.52f,0.56f,0.64f,1.0f);
    }
}
static void icon_wood(UiBatch *q,float cx,float cy,float k)
{
    ui_quad(q,cx-14.0f*k,cy-10.0f*k,cx+14.0f*k,cy-1.0f*k,0.55f,0.36f,0.18f,1.0f,false);
    ui_quad(q,cx-14.0f*k,cy+1.0f*k,cx+14.0f*k,cy+10.0f*k,0.50f,0.32f,0.16f,1.0f,false);
    ui_circle(q,cx+14.0f*k,cy-5.5f*k,4.5f*k,0.78f,0.60f,0.38f,1.0f);
    ui_circle(q,cx+14.0f*k,cy+5.5f*k,4.5f*k,0.74f,0.56f,0.34f,1.0f);
}
static void icon_plastic(UiBatch *q,float cx,float cy,float k)
{
    ui_quad(q,cx-7.0f*k,cy-3.0f*k,cx+7.0f*k,cy+15.0f*k,0.72f,0.88f,0.94f,1.0f,false);
    ui_quad(q,cx-3.5f*k,cy-11.0f*k,cx+3.5f*k,cy-3.0f*k,0.72f,0.88f,0.94f,1.0f,false);
    ui_quad(q,cx-4.0f*k,cy-15.0f*k,cx+4.0f*k,cy-11.0f*k,0.20f,0.45f,0.80f,1.0f,false);
}
static void icon_leaf(UiBatch *q,float cx,float cy,float k)
{
    ui_circle(q,cx,cy,12.0f*k,0.30f,0.62f,0.25f,1.0f);
    ui_line(q,cx-10.0f*k,cy+10.0f*k,cx+10.0f*k,cy-10.0f*k,2.5f*k,0.14f,0.36f,0.12f,1.0f);
}

/* Slot de madeira escura com miolo de couro, como na arte do inventário. */
static void ui_slot(UiBatch *q,float x0,float y0,float x1,float y1,bool selected)
{
    if(selected) ui_quad(q,x0-3.0f,y0-3.0f,x1+3.0f,y1+3.0f,1.0f,0.78f,0.30f,1.0f,false);
    ui_quad(q,x0,y0,x1,y1,0.30f,0.17f,0.08f,1.0f,false);
    ui_quad(q,x0+2.5f,y0+2.5f,x1-2.5f,y1-2.5f,0.70f,0.46f,0.25f,1.0f,false);
    ui_quad(q,x0+2.5f,y0+2.5f,x1-2.5f,y0+7.0f,1.0f,1.0f,1.0f,0.10f,false);
}

static void hud_draw(Scene *scene,const GameState *game,uint32_t width,uint32_t height,bool inventory,int cursor)
{
    static Vertex hud_cpu[UI_MAX_VERTICES];
    UiBatch q={hud_cpu,0,(float)width,(float)height};
    const float w=q.w, h=q.h;
    /* Barras: sede (azul), fome (amarelo), vida (vermelho). */
    const float by0=h-120.0f;
    hud_bar(&q,by0,game->thirst,0.40f,0.72f,0.80f);
    hud_bar(&q,by0+37.0f,game->hunger,0.88f,0.80f,0.45f);
    hud_bar(&q,by0+76.0f,game->health,0.85f,0.25f,0.22f);
    {   /* gota */
        const float cy=by0;
        ui_circle(&q,33.0f,cy+3.0f,6.0f,0.40f,0.70f,0.80f,1.0f);
        ui_tri(&q,33.0f,cy-9.0f,27.0f,cy+2.0f,39.0f,cy+2.0f,0.40f,0.70f,0.80f,1.0f);
        /* fome: coxa */
        const float hy=by0+37.0f;
        ui_circle(&q,30.0f,hy-2.0f,6.5f,0.86f,0.74f,0.42f,1.0f);
        ui_line(&q,33.0f,hy+1.0f,39.0f,hy+8.0f,4.0f,0.86f,0.74f,0.42f,1.0f);
        ui_circle(&q,40.0f,hy+8.0f,2.5f,0.95f,0.90f,0.75f,1.0f);
        /* coração */
        const float vy=by0+76.0f;
        ui_circle(&q,29.5f,vy-3.0f,5.5f,0.85f,0.20f,0.18f,1.0f);
        ui_circle(&q,36.5f,vy-3.0f,5.5f,0.85f,0.20f,0.18f,1.0f);
        ui_tri(&q,24.0f,vy-1.0f,43.0f,vy-1.0f,33.5f,vy+9.0f,0.85f,0.20f,0.18f,1.0f);
    }
    /* Hotbar de 10 espaços, centralizada embaixo. */
    const float sw=56.0f, hx0=(w-(float)HOTBAR_SLOTS*sw)*0.5f, hy0=h-66.0f, hy1=h-10.0f;
    ui_quad(&q,hx0-3.0f,hy0-3.0f,hx0+(float)HOTBAR_SLOTS*sw+3.0f,hy1+3.0f,0.30f,0.17f,0.08f,0.95f,false);
    for(int i=0;i<HOTBAR_SLOTS;i++){
        const float x0=hx0+(float)i*sw;
        if(i==0) ui_quad(&q,x0+1.0f,hy0+1.0f,x0+sw-1.0f,hy1-1.0f,1.0f,0.78f,0.30f,1.0f,false);
        ui_quad(&q,x0+3.0f,hy0+3.0f,x0+sw-3.0f,hy1-3.0f,0.74f,0.57f,0.37f,0.92f,false);
        ui_quad(&q,x0+3.0f,hy0+3.0f,x0+sw-3.0f,hy0+8.0f,1.0f,1.0f,1.0f,0.12f,false);
    }
    const float icy=(hy0+hy1)*0.5f;
    icon_hook(&q,hx0+sw*0.5f,icy,1.0f);
    if(game->wood) icon_wood(&q,hx0+sw*1.5f,icy,1.0f);
    if(game->plastic) icon_plastic(&q,hx0+sw*2.5f,icy,1.0f);
    if(game->leaves) icon_leaf(&q,hx0+sw*3.5f,icy,1.0f);

    /* Painel "Inventário": 5 x 4 espaços, aberto com Back. */
    const float gx0=w*0.5f-231.0f, gy0=205.0f, gdx=93.0f, gdy=73.0f, gw=84.0f, gh=66.0f;
    if(inventory){
        ui_quad(&q,w*0.5f-256.0f,160.0f,w*0.5f+257.0f,516.0f,0.26f,0.14f,0.06f,1.0f,false);
        ui_quad(&q,w*0.5f-250.0f,166.0f,w*0.5f+251.0f,510.0f,0.52f,0.32f,0.16f,1.0f,false);
        ui_quad(&q,w*0.5f-250.0f,166.0f,w*0.5f+251.0f,174.0f,1.0f,1.0f,1.0f,0.10f,false);
        ui_quad(&q,w*0.5f-148.0f,140.0f,w*0.5f+148.0f,194.0f,0.26f,0.14f,0.06f,1.0f,false);
        ui_quad(&q,w*0.5f-144.0f,144.0f,w*0.5f+144.0f,190.0f,0.47f,0.29f,0.14f,1.0f,false);
        for(int i=0;i<INV_SLOTS;i++){
            const float x0=gx0+(float)(i%INV_COLS)*gdx, y0=gy0+(float)(i/INV_COLS)*gdy;
            ui_slot(&q,x0,y0,x0+gw,y0+gh,i==cursor);
            const float cx=x0+gw*0.5f-6.0f, cy=y0+gh*0.5f-4.0f;
            if(i==0&&game->wood) icon_wood(&q,cx,cy,1.25f);
            else if(i==1&&game->leaves) icon_leaf(&q,cx,cy,1.25f);
            else if(i==2&&game->plastic) icon_plastic(&q,cx,cy,1.25f);
            else if(i==4) icon_hook(&q,cx+2.0f,cy,1.2f);
        }
        /* Abas à esquerda: personagem, mochila (ativa), construção. */
        for(int t=0;t<3;t++){
            const float ty0=20.0f+(float)t*76.0f;
            ui_quad(&q,8.0f,ty0,86.0f,ty0+68.0f,t==1?1.0f:0.26f,t==1?0.78f:0.14f,t==1?0.30f:0.06f,1.0f,false);
            ui_quad(&q,11.0f,ty0+3.0f,83.0f,ty0+65.0f,0.50f,0.31f,0.16f,1.0f,false);
            const float cx=47.0f, cy=ty0+34.0f;
            if(t==0){ ui_circle(&q,cx,cy-18.0f,7.0f,0.90f,0.72f,0.45f,1.0f); ui_quad(&q,cx-9.0f,cy-10.0f,cx+9.0f,cy+8.0f,0.90f,0.72f,0.45f,1.0f,false); ui_quad(&q,cx-8.0f,cy+8.0f,cx+8.0f,cy+24.0f,0.90f,0.72f,0.45f,1.0f,false); }
            else if(t==1){ ui_quad(&q,cx-15.0f,cy-12.0f,cx+15.0f,cy+22.0f,0.92f,0.74f,0.48f,1.0f,false); ui_circle(&q,cx,cy-14.0f,9.0f,0.92f,0.74f,0.48f,1.0f); ui_quad(&q,cx-9.0f,cy+4.0f,cx+9.0f,cy+16.0f,0.62f,0.42f,0.22f,1.0f,false); }
            else { ui_line(&q,cx-16.0f,cy+16.0f,cx+16.0f,cy-16.0f,5.0f,0.92f,0.74f,0.48f,1.0f); ui_line(&q,cx-16.0f,cy-16.0f,cx+16.0f,cy+16.0f,5.0f,0.78f,0.80f,0.84f,1.0f); }
        }
    } else {
        /* Mira: anel com ponto. */
        ui_ring(&q,w*0.5f,h*0.5f,13.0f,1.6f,1.0f,1.0f,1.0f,0.9f);
        ui_circle(&q,w*0.5f,h*0.5f,2.2f,1.0f,1.0f,1.0f,1.0f);
    }

    write_gpu(scene->ui_gpu,hud_cpu,q.n*VERTEX_BYTES);
    xsdk_gpu_set_depth_stencil(&scene->ui_depth);
    xsdk_gpu_set_blend(&scene->ui_blend);
    xsdk_gpu_set_shaders(&scene->ui_vs,&scene->ui_ps);
    xsdk_built_shader_set_literals(&ui_vert);
    xsdk_built_shader_set_literals(&ui_frag);
    const XsdkTexture *bound=scene->menu_art?&scene->menu_tex:(scene->settings_art?&scene->settings_tex:(scene->lobby_art?&scene->lobby_tex:NULL));
    if(bound){
        xsdk_gpu_set_texture(UI_FRAG_SAMPLER_0_0,bound,&scene->menu_sampler);
        xsdk_gpu_set_vertices(0,xsdk_gpu_address(scene->ui_gpu),q.n*VERTEX_BYTES);
        xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST,q.n);
    }
    if(g_text_ok){   /* quantidades */
        const uint32_t counts[3]={game->wood,game->plastic,game->leaves};
        for(int i=0;i<3;i++){
            if(!counts[i]) continue;
            char num[12]; num[0]=0;
            ui_uint(num,sizeof(num),counts[i]);
            if(inventory) xsdk_text_draw((int32_t)(gx0+(float)i*gdx+gw-28.0f),(int32_t)(gy0+gh-24.0f),2,0xFFFFFFFFu,num);
            xsdk_text_draw((int32_t)(hx0+(float)(i+1)*sw+sw-22.0f),(int32_t)(hy1-22.0f),2,0xFFFFFFFFu,num);
        }
        if(inventory){
            ui_text_centered(w,153,3,0xFFF6E7C4u,"Inventário");
            ui_text_centered(w,524,2,0xFFEBDDBBu,"D-pad move   B ou Back fecham");
        }
    }
}

static void ui_destroy(Scene *scene)
{
    if(scene->ui_gpu) xsdk_gpu_free(scene->ui_gpu);
    if(scene->play_art) xsdk_texture_free(&scene->play_tex);
    if(scene->lobby_hi_art) xsdk_texture_free(&scene->lobby_hi_tex);
    if(scene->lobby_art) xsdk_texture_free(&scene->lobby_tex);
    if(scene->settings_art) xsdk_texture_free(&scene->settings_tex);
    if(scene->menu_art) xsdk_texture_free(&scene->menu_tex);
    xsdk_shader_free(&scene->ui_ps);
    xsdk_shader_free(&scene->ui_vs);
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
    scene->ui_ready=ui_create(scene);
    if(!scene->ui_ready || !scene->menu_art || !scene->settings_art || !scene->lobby_art || !scene->lobby_hi_art || !scene->play_art)
        xsdk_log_write("raft: menu artwork unavailable (ui=%d menu=%d settings=%d lobby=%d lobby_hi=%d); plain text fallback in use",
                       (int)scene->ui_ready,(int)scene->menu_art,(int)scene->settings_art,(int)scene->lobby_art,(int)scene->lobby_hi_art);
    return true;
}

static void draw_mesh(volatile uint32_t *gpu,uint32_t count,uint32_t bytes)
{
    xsdk_gpu_set_vertices(0,xsdk_gpu_address(gpu),bytes);
    xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST,count);
}

static void scene_draw(Scene *scene,const Camera3D *camera,uint32_t address,uint32_t width,uint32_t height,float time,const MenuView *menu)
{
    Mat4 view=CameraView(camera);
    Mat4 projection=CameraProjection(camera);
    Mat4 mvp=M4Multiply(projection,view);
    float push[20]={0};
    memcpy(push,mvp.m,sizeof(mvp.m));
    push[16]=time;

    xsdk_gpu_set_target(width,height);
    /* Both menu pages are full-screen pictures, so the 3D world is skipped behind them. */
    const bool covered=menu->active && scene->ui_ready &&
        ((menu->page==MENU_MAIN && scene->menu_art) || (menu->page==MENU_SETTINGS && scene->settings_art) ||
         (menu->page==MENU_LOBBY && scene->lobby_art) || (menu->page==MENU_PLAY && scene->play_art));
    if(!covered){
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
    }
    if(menu->active && menu->page==MENU_INVENTORY){
        if(menu->hud && scene->ui_ready) hud_draw(scene,menu->hud,width,height,true,menu->choice);
    } else if(menu->active) ui_draw(scene,menu,width,height);
    else if(menu->hud && scene->ui_ready) hud_draw(scene,menu->hud,width,height,false,0);
    if(menu->toast>0.0f && g_text_ok && !menu->active)
        ui_text_centered((float)width,40,2,menu->toast_ok?0xFFEBDDBBu:0xFFFF8080u,menu->toast_ok?"Jogo salvo":"Falha ao salvar o jogo");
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
    ui_destroy(scene);
    xsdk_shader_free(&scene->pixel_shader);
    xsdk_shader_free(&scene->vertex_shader);
}

/* Thunder is the only sound so far: master x effects, scaled so the 80%/80% defaults play at full level. */
static float thunder_gain(float master,float sfx)
{
    return clampf(master*sfx/0.64f,0.0f,1.0f);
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
    bool was_up=false,was_down=false,was_left=false,was_right=false,was_x=false,was_start=false,was_back=false;
    /* O jogo abre no lobby (tela inicial); Start durante o jogo abre o menu de pausa. */
    int menu_page=MENU_LOBBY, menu_choice=0, settings_from=MENU_LOBBY;
    float online_notice=0.0f;
    int notice_kind=0;
    float toast=0.0f, autosave_clock=0.0f;
    bool toast_ok=true;
    bool in_menu=true;
    bool invert_look_y=false, invert_look_x=false; /* Settings: vertical / horizontal look inversion */
    float vol_master=0.8f, vol_music=0.8f, vol_sfx=0.8f; /* Settings sliders, 0..1 */
    int hold_dir=0, hold_frames=0;
    ThunderAudioSetVolume(thunder_gain(vol_master,vol_sfx));
    float ui_time=0.0f;
#define DO_SAVE() do{ \
        if(GameIsAlive(&game)){ \
            SaveData sd; sd.game=game; sd.world_time=time; \
            sd.cam_x=camera.position.x; sd.cam_z=camera.position.z; sd.cam_yaw=camera.yaw; sd.cam_pitch=camera.pitch; \
            sd.vol_master=vol_master; sd.vol_music=vol_music; sd.vol_sfx=vol_sfx; \
            sd.invert_y=invert_look_y; sd.invert_x=invert_look_x; \
            toast_ok=SaveGameToDisk(&sd); toast=2.5f; autosave_clock=0.0f; \
            xsdk_log_write("raft: salvar jogo -> %s",toast_ok?"ok":"FALHOU"); \
        } \
    }while(0)
    for(;;){
        INPUT_STATE input={0};
        (void)XamInputGetState(0,0,&input);
        const uint16_t buttons=input.gamepad.buttons;
        const bool a_now=(buttons&INPUT_GAMEPAD_A)!=0;
        const bool b_now=(buttons&INPUT_GAMEPAD_B)!=0;
        const bool y_now=(buttons&INPUT_GAMEPAD_Y)!=0;
        const bool up_now=(buttons&INPUT_GAMEPAD_DPAD_UP)!=0;
        const bool down_now=(buttons&INPUT_GAMEPAD_DPAD_DOWN)!=0;
        const bool left_now=(buttons&INPUT_GAMEPAD_DPAD_LEFT)!=0;
        const bool right_now=(buttons&INPUT_GAMEPAD_DPAD_RIGHT)!=0;
        const bool x_now=(buttons&INPUT_GAMEPAD_X)!=0;
        const bool start_now=(buttons&INPUT_GAMEPAD_START)!=0;
        const bool back_now=(buttons&INPUT_GAMEPAD_BACK)!=0;
        const bool back_pressed=back_now&&!was_back;
        const bool start_pressed=start_now&&!was_start;
        const float dt=1.0f/60.0f;
        const bool menu_was_open=in_menu;
        if(start_pressed&&!in_menu){
            /* Start opens the pause menu on "Continuar". */
            in_menu=true; menu_page=MENU_MAIN; menu_choice=0;
            DO_SAVE(); /* abrir a pausa salva a jangada */
        } else if(back_pressed&&!in_menu){
            /* Back abre o inventário; o cursor começa no gancho. */
            in_menu=true; menu_page=MENU_INVENTORY; menu_choice=4;
        } else if(in_menu){
            const bool up=up_now&&!was_up, down=down_now&&!was_down;
            const bool lr=(left_now&&!was_left)||(right_now&&!was_right);
            const bool a_press=a_now&&!was_a, b_press=b_now&&!was_b;
            if(menu_page==MENU_INVENTORY){
                const bool lft=left_now&&!was_left, rgt=right_now&&!was_right;
                int col=menu_choice%INV_COLS, row=menu_choice/INV_COLS;
                if(lft&&col>0) col--;
                if(rgt&&col<INV_COLS-1) col++;
                if(up&&row>0) row--;
                if(down&&row<INV_ROWS-1) row++;
                menu_choice=row*INV_COLS+col;
                if(b_press||back_pressed||start_pressed) in_menu=false;
            } else if(menu_page==MENU_PLAY){
                if(up) menu_choice=(menu_choice+PLAY_ITEMS-1)%PLAY_ITEMS;
                if(down) menu_choice=(menu_choice+1)%PLAY_ITEMS;
                if(b_press){ menu_page=MENU_LOBBY; menu_choice=0; }
                else if(a_press){
                    if(menu_choice==0){
                        SaveData sd;
                        if(!SaveStorageExists()){ notice_kind=0; online_notice=3.0f; xsdk_log_write("raft: carregar jangada - nenhum save"); }
                        else if(!SaveGameFromDisk(&sd)){ notice_kind=1; online_notice=3.0f; xsdk_log_write("raft: carregar jangada - save invalido"); }
                        else {
                            game=sd.game; hook=(HookState){0}; time=sd.world_time;
                            camera.position.x=sd.cam_x; camera.position.z=sd.cam_z;
                            camera.yaw=sd.cam_yaw; camera.pitch=sd.cam_pitch;
                            vol_master=sd.vol_master; vol_music=sd.vol_music; vol_sfx=sd.vol_sfx;
                            invert_look_y=sd.invert_y; invert_look_x=sd.invert_x;
                            ThunderAudioSetVolume(thunder_gain(vol_master,vol_sfx));
                            autosave_clock=0.0f; in_menu=false;
                            xsdk_log_write("raft: jangada carregada");
                        }
                    }
                    else if(menu_choice==1){
                        GameInit(&game); hook=(HookState){0}; time=0.0f; autosave_clock=0.0f; in_menu=false;
                        xsdk_log_write("raft: criar jangada - nova aventura");
                    } else { menu_page=MENU_LOBBY; menu_choice=0; }
                }
            } else if(menu_page==MENU_LOBBY){
                if(up) menu_choice=(menu_choice+LOBBY_ITEMS-1)%LOBBY_ITEMS;
                if(down) menu_choice=(menu_choice+1)%LOBBY_ITEMS;
                if(a_press){
                    if(menu_choice==0){ menu_page=MENU_PLAY; menu_choice=1; online_notice=0.0f; xsdk_log_write("raft: lobby Jogar"); }
                    else if(menu_choice==1){ online_notice=3.0f; xsdk_log_write("raft: lobby Online (ainda sem multiplayer)"); }
                    else if(menu_choice==2){ settings_from=MENU_LOBBY; menu_page=MENU_SETTINGS; menu_choice=0; }
                    else break; /* Sair do jogo */
                }
            } else if(menu_page==MENU_MAIN){
                if(up) menu_choice=(menu_choice+MAIN_ITEMS-1)%MAIN_ITEMS;
                if(down) menu_choice=(menu_choice+1)%MAIN_ITEMS;
                if(start_pressed||b_press) in_menu=false;
                else if(a_press){
                    if(menu_choice==0) in_menu=false;
                    else if(menu_choice==1){settings_from=MENU_MAIN;menu_page=MENU_SETTINGS;menu_choice=0;}
                    else { DO_SAVE(); break; } /* Sair: salva antes */
                }
            } else {
                if(up) menu_choice=(menu_choice+SETTINGS_ITEMS-1)%SETTINGS_ITEMS;
                if(down) menu_choice=(menu_choice+1)%SETTINGS_ITEMS;
                /* Left/right nudges a slider by 5%; held, it repeats. */
                const int dir=(right_now?1:0)-(left_now?1:0);
                bool step=false;
                if(dir!=0){
                    hold_frames=(dir==hold_dir)?hold_frames+1:0;
                    hold_dir=dir;
                    step=(hold_frames==0)||(hold_frames>=18&&hold_frames%3==0);
                } else { hold_dir=0; hold_frames=0; }
                float *vol=(menu_choice==SET_VOL_MASTER)?&vol_master:(menu_choice==SET_VOL_MUSIC)?&vol_music:
                           (menu_choice==SET_VOL_SFX)?&vol_sfx:NULL;
                if(vol&&step){
                    float v=clampf(*vol+(float)dir*0.05f,0.0f,1.0f);
                    *vol=(float)(int)(v*20.0f+0.5f)/20.0f;
                    ThunderAudioSetVolume(thunder_gain(vol_master,vol_sfx));
                }
                if(menu_choice==SET_INVERT_Y&&(lr||a_press)){invert_look_y=!invert_look_y;xsdk_log_write("raft: settings invert camera Y=%d",(int)invert_look_y);}
                if(menu_choice==SET_INVERT_X&&(lr||a_press)){invert_look_x=!invert_look_x;xsdk_log_write("raft: settings invert camera X=%d",(int)invert_look_x);}
                const int back_choice=(settings_from==MENU_LOBBY)?2:1;
                if(menu_choice==SET_BACK&&a_press){menu_page=settings_from;menu_choice=back_choice;}
                if(b_press){menu_page=settings_from;menu_choice=back_choice;}
                else if(start_pressed&&settings_from==MENU_MAIN) in_menu=false;
            }
        }
        if(menu_was_open||in_menu){
            /* Edge state is kept current so closing the menu never fires a gameplay action. */
            was_a=a_now; was_b=b_now; was_y=y_now; was_x=x_now; was_start=start_now; was_back=back_now;
            was_up=up_now; was_down=down_now; was_left=left_now; was_right=right_now;
            if(in_menu){
                MenuView view={.active=true,.page=menu_page,.choice=menu_choice,
                    .invert_y=invert_look_y,.invert_x=invert_look_x,
                    .vol_master=vol_master,.vol_music=vol_music,.vol_sfx=vol_sfx,.pulse=ui_time,.notice=online_notice,.notice_kind=notice_kind,.hud=&game};
                uint32_t menu_address=0;
                NTSTATUS menu_status=xsdk_present_begin(&menu_address,PRESENT_TIMEOUT_MS);
                if(NT_SUCCESS(menu_status)){
                    scene_draw(scene,&camera,menu_address,width,height,time,&view);
                    xsdk_present_end();
                }
                ui_time+=dt; /* game time stays frozen while paused */
                if(online_notice>0.0f) online_notice-=dt;
                continue;
            }
        }
        was_start=start_now; was_back=back_now;
        was_up=up_now; was_down=down_now; was_left=left_now; was_right=right_now;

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
        CameraLook(&camera,(invert_look_x?-1.0f:1.0f)*stick_value(input.gamepad.thumb_rx)*1.75f*dt,
                   (invert_look_y?-1.0f:1.0f)*stick_value(input.gamepad.thumb_ry)*1.35f*dt);
        CameraMove(&camera,stick_value(input.gamepad.thumb_ly)*4.0f,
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
        const MenuView idle_menu={.active=false,.hud=&game,.toast=toast,.toast_ok=toast_ok};
        scene_draw(scene,&camera,address,width,height,time,&idle_menu);
        xsdk_present_end();
        time+=dt;
        if(toast>0.0f) toast-=dt;
        autosave_clock+=dt;
        if(autosave_clock>=60.0f) DO_SAVE(); /* autosave a cada minuto */
    }
#undef DO_SAVE
}

int main(void)
{
    xsdk_log_write("raft360: starting first-person ocean scene; lobby first (D-pad/A), Start opens the pause menu in game (D-pad navigates, A selects, B/Start continue); gameplay: left stick moves, right stick looks, A collects nearby, X casts hook to retrieve floating items, Y eats, B drinks");
    NTSTATUS status=xsdk_splash_show(SPLASH_MS);
    if(!NT_SUCCESS(status)) xsdk_log_write("raft: splash failed 0x%08X",(unsigned)status);
    status=xsdk_gpu_open();
    if(!NT_SUCCESS(status)){
        xsdk_log_write("raft: gpu_open failed 0x%08X",(unsigned)status);
        return 1;
    }
    status=xsdk_text_open();
    g_text_ok=NT_SUCCESS(status);
    if(!g_text_ok) xsdk_log_write("raft: text open failed 0x%08X; settings text unavailable",(unsigned)status);
    static Scene scene;
    memset(&scene,0,sizeof(scene));
    if(!scene_create(&scene)){
        scene_destroy(&scene);
        if(g_text_ok) xsdk_text_close();
        (void)xsdk_gpu_close();
        return 1;
    }
    uint32_t width=0,height=0;
    status=xsdk_present_open(XSDK_DISPLAY_720P,BUFFER_COUNT,SWAP_INTERVAL,&width,&height);
    if(!NT_SUCCESS(status)){
        xsdk_log_write("raft: present_open failed 0x%08X",(unsigned)status);
        scene_destroy(&scene);
        if(g_text_ok) xsdk_text_close();
        (void)xsdk_gpu_close();
        return 1;
    }
    if(!ThunderAudioInit()) xsdk_log_write("raft: XAudio2 thunder initialization failed; visuals remain active");
    run(&scene,width,height);
    ThunderAudioShutdown();
    xsdk_present_close();
    scene_destroy(&scene);
    if(g_text_ok) xsdk_text_close();
    status=xsdk_gpu_close();
    if(!NT_SUCCESS(status)) xsdk_log_write("raft: gpu_close failed 0x%08X",(unsigned)status);
    xsdk_log_write("raft360: stopped cleanly");
    return 0;
}
