#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "savegame.h"
int main(void){
 SaveData a; GameInit(&a.game);
 GameTryCollect(&a.game,V3(-3.15f,1.55f,-2.05f),2.0f);
 GameUpdate(&a.game,90.0f);
 a.world_time=123.5f; a.cam_x=1.25f; a.cam_z=-0.75f; a.cam_yaw=2.0f; a.cam_pitch=-0.2f;
 a.vol_master=0.5f; a.vol_music=0.25f; a.vol_sfx=1.0f; a.invert_y=true; a.invert_x=false;
 uint8_t buf[SAVE_MAX_BYTES]; size_t n=SaveSerialize(&a,buf,sizeof buf);
 assert(n>0);
 SaveData b; assert(SaveDeserialize(buf,n,&b));
 assert(b.game.wood==a.game.wood && !b.game.pickups[0].active && b.game.pickups[1].active);
 assert(b.game.hunger==a.game.hunger && b.world_time==123.5f && b.invert_y && !b.invert_x);
 assert(b.cam_x==1.25f && b.vol_music==0.25f);
 buf[10]^=0x01; assert(!SaveDeserialize(buf,n,&b));       /* corrompido */
 buf[10]^=0x01; assert(!SaveDeserialize(buf,n-1,&b));     /* truncado */
 a.game.health=0.0f; n=SaveSerialize(&a,buf,sizeof buf);
 assert(!SaveDeserialize(buf,n,&b));                      /* jogador morto */
 assert(SaveSerialize(&a,buf,8)==0);                      /* buffer pequeno */
 puts("save test: roundtrip, CRC, truncation, dead-player and small-buffer checks OK");
 return 0;
}
