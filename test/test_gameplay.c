#include <assert.h>
#include <stdio.h>
#include "gameplay.h"
int main(void){
 GameState g; GameInit(&g);
 assert(g.hunger==100.0f && g.thirst==100.0f && g.health==100.0f);
 int type=GameTryCollect(&g,V3(-3.15f,1.55f,-2.05f),2.0f);
 assert(type==RESOURCE_WOOD && g.wood==2);
 assert(GameTryCollect(&g,V3(-3.15f,1.55f,-2.05f),2.0f)==-1);
 type=GameTryCollect(&g,V3(-3.22f,1.55f,2.55f),2.0f);
 assert(type==RESOURCE_PLASTIC && g.plastic==1);
 type=GameTryCollect(&g,V3(0.10f,1.55f,-3.45f),2.0f);
 assert(type==RESOURCE_LEAF && g.leaves==1);
 GameUpdate(&g,60.0f);
 assert(g.hunger<100.0f && g.thirst<100.0f);
 float old_hunger=g.hunger, old_thirst=g.thirst;
 assert(GameEat(&g) && g.hunger>old_hunger && g.leaves==0);
 assert(GameDrink(&g) && g.thirst>old_thirst && g.plastic==0);
 puts("gameplay test: collection, inventory, hunger, thirst, eating and drinking OK");
 return 0;
}
