#include <string.h>
#include "gameplay.h"

void GameInit(GameState *g)
{
    static const Vec3 positions[GAME_PICKUP_COUNT] = {
        {-3.15f,0.00f,-2.05f},{-1.25f,0.00f,-3.18f},{1.15f,0.00f,-3.22f},{3.18f,0.00f,-1.75f},
        {-3.20f,0.00f,-0.15f},{3.20f,0.00f,0.35f},{-3.18f,0.00f,1.45f},{-1.05f,0.00f,3.18f},
        {1.20f,0.00f,3.20f},{3.22f,0.00f,1.85f},{-3.22f,0.00f,2.55f},{0.10f,0.00f,-3.45f}
    };
    static const PickupVisual visuals[GAME_PICKUP_COUNT] = {
        PICKUP_CRATE,PICKUP_BARREL,PICKUP_PLANKS,PICKUP_CRATE,
        PICKUP_BARREL,PICKUP_PLANKS,PICKUP_CRATE,PICKUP_BARREL,
        PICKUP_PLANKS,PICKUP_CRATE,PICKUP_JERRYCAN,PICKUP_LEAF_BUNDLE
    };
    memset(g,0,sizeof(*g));
    g->hunger=100.0f; g->thirst=100.0f; g->health=100.0f;
    for(uint32_t i=0;i<GAME_PICKUP_COUNT;i++){
        g->pickups[i].position=positions[i];
        g->pickups[i].visual=visuals[i];
        g->pickups[i].type=(visuals[i]==PICKUP_JERRYCAN)?RESOURCE_PLASTIC:
                           (visuals[i]==PICKUP_LEAF_BUNDLE)?RESOURCE_LEAF:RESOURCE_WOOD;
        g->pickups[i].active=true;
    }
}

void GameUpdate(GameState *g,float dt)
{
    if(dt<0.0f) return;
    g->survival_clock+=dt;
    g->status_clock+=dt;
    /* A full hunger/thirst cycle lasts about 12 minutes. */
    g->hunger-=dt*(100.0f/720.0f);
    g->thirst-=dt*(100.0f/540.0f);
    if(g->hunger<0.0f) g->hunger=0.0f;
    if(g->thirst<0.0f) g->thirst=0.0f;
    if(g->hunger<=0.0f || g->thirst<=0.0f){
        g->health-=dt*3.0f;
        if(g->health<0.0f) g->health=0.0f;
    }
}

int GameTryCollect(GameState *g,Vec3 player,float reach)
{
    int nearest=-1;
    float best=reach*reach;
    for(uint32_t i=0;i<GAME_PICKUP_COUNT;i++){
        if(!g->pickups[i].active) continue;
        Vec3 d=V3Sub(g->pickups[i].position,player);
        float distance=V3Dot(d,d);
        if(distance<=best){ best=distance; nearest=(int)i; }
    }
    if(nearest<0) return -1;
    Pickup *p=&g->pickups[nearest];
    p->active=false;
    switch(p->type){
        case RESOURCE_WOOD: g->wood+=2; break;
        case RESOURCE_PLASTIC: g->plastic+=1; break;
        case RESOURCE_LEAF: g->leaves+=1; break;
        default: break;
    }
    return (int)p->type;
}

bool GameEat(GameState *g)
{
    if(g->leaves==0 || g->hunger>=100.0f) return false;
    g->leaves--; g->hunger+=35.0f;
    if(g->hunger>100.0f) g->hunger=100.0f;
    return true;
}

bool GameDrink(GameState *g)
{
    if(g->plastic==0 || g->thirst>=100.0f) return false;
    g->plastic--; g->thirst+=40.0f;
    if(g->thirst>100.0f) g->thirst=100.0f;
    return true;
}

bool GameIsAlive(const GameState *g){ return g->health>0.0f; }
