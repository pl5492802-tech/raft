#include <math.h>
#include <string.h>
#include "savegame.h"

#define SAVE_MAGIC 0x52465433u /* "RFT3" */
#define SAVE_VERSION 1u

typedef struct { uint8_t *p; size_t n, cap; bool ok; } Wr;
typedef struct { const uint8_t *p; size_t n, i; bool ok; } Rd;

static void w8(Wr *w,uint8_t v){ if(w->n<w->cap) w->p[w->n++]=v; else w->ok=false; }
static void w32(Wr *w,uint32_t v){ w8(w,(uint8_t)(v>>24)); w8(w,(uint8_t)(v>>16)); w8(w,(uint8_t)(v>>8)); w8(w,(uint8_t)v); }
static void wf(Wr *w,float f){ uint32_t u; memcpy(&u,&f,4); w32(w,u); }
static uint8_t r8(Rd *r){ if(r->i<r->n) return r->p[r->i++]; r->ok=false; return 0; }
static uint32_t r32(Rd *r){ uint32_t v=(uint32_t)r8(r)<<24; v|=(uint32_t)r8(r)<<16; v|=(uint32_t)r8(r)<<8; v|=r8(r); return v; }
static float rf(Rd *r){ uint32_t u=r32(r); float f; memcpy(&f,&u,4); return f; }

static uint32_t crc32(const uint8_t *d,size_t n)
{
    uint32_t c=0xFFFFFFFFu;
    for(size_t i=0;i<n;i++){
        c^=d[i];
        for(int k=0;k<8;k++) c=(c>>1)^(0xEDB88320u&(0u-(c&1u)));
    }
    return ~c;
}

size_t SaveSerialize(const SaveData *s,uint8_t *out,size_t cap)
{
    Wr w={out,0,cap,true};
    w32(&w,SAVE_MAGIC); w32(&w,SAVE_VERSION);
    const GameState *g=&s->game;
    w32(&w,g->wood); w32(&w,g->plastic); w32(&w,g->leaves);
    wf(&w,g->hunger); wf(&w,g->thirst); wf(&w,g->health);
    wf(&w,g->survival_clock); wf(&w,g->status_clock);
    for(uint32_t i=0;i<GAME_PICKUP_COUNT;i++) w8(&w,g->pickups[i].active?1:0);
    wf(&w,s->world_time);
    wf(&w,s->cam_x); wf(&w,s->cam_z); wf(&w,s->cam_yaw); wf(&w,s->cam_pitch);
    wf(&w,s->vol_master); wf(&w,s->vol_music); wf(&w,s->vol_sfx);
    w8(&w,s->invert_y?1:0); w8(&w,s->invert_x?1:0);
    if(!w.ok) return 0;
    w32(&w,crc32(out,w.n));
    return w.ok?w.n:0;
}

static bool in_range(float v,float lo,float hi){ return isfinite(v)&&v>=lo&&v<=hi; }

bool SaveDeserialize(const uint8_t *in,size_t len,SaveData *s)
{
    if(len<12) return false;
    uint32_t stored=((uint32_t)in[len-4]<<24)|((uint32_t)in[len-3]<<16)|((uint32_t)in[len-2]<<8)|in[len-1];
    if(crc32(in,len-4)!=stored) return false;
    Rd r={in,len-4,0,true};
    if(r32(&r)!=SAVE_MAGIC || r32(&r)!=SAVE_VERSION) return false;
    SaveData t; GameInit(&t.game);
    GameState *g=&t.game;
    g->wood=r32(&r); g->plastic=r32(&r); g->leaves=r32(&r);
    g->hunger=rf(&r); g->thirst=rf(&r); g->health=rf(&r);
    g->survival_clock=rf(&r); g->status_clock=rf(&r);
    for(uint32_t i=0;i<GAME_PICKUP_COUNT;i++) g->pickups[i].active=r8(&r)!=0;
    t.world_time=rf(&r);
    t.cam_x=rf(&r); t.cam_z=rf(&r); t.cam_yaw=rf(&r); t.cam_pitch=rf(&r);
    t.vol_master=rf(&r); t.vol_music=rf(&r); t.vol_sfx=rf(&r);
    t.invert_y=r8(&r)!=0; t.invert_x=r8(&r)!=0;
    if(!r.ok || r.i!=r.n) return false;
    if(!in_range(g->hunger,0,100)||!in_range(g->thirst,0,100)) return false;
    if(!in_range(g->health,0.001f,100)) return false; /* save de jogador morto é recusado */
    if(!in_range(g->survival_clock,0,1e7f)||!in_range(g->status_clock,0,1e7f)) return false;
    if(!in_range(t.world_time,0,1e7f)) return false;
    if(!in_range(t.cam_x,-2.35f,2.35f)||!in_range(t.cam_z,-2.35f,2.35f)) return false;
    if(!in_range(t.cam_yaw,-1e4f,1e4f)||!in_range(t.cam_pitch,-1.6f,1.6f)) return false;
    if(!in_range(t.vol_master,0,1)||!in_range(t.vol_music,0,1)||!in_range(t.vol_sfx,0,1)) return false;
    if(g->wood>1000000u||g->plastic>1000000u||g->leaves>1000000u) return false;
    *s=t;
    return true;
}
