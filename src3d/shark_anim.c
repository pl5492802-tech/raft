#include <math.h>
#include "shark_anim.h"
void SharkActorInit(SharkActor*s,Vec3 p){s->position=p;s->heading=0;s->time=0;s->speed=2.2f;s->attacking=0;}
void SharkActorUpdate(SharkActor*s,float dt,Vec3 raft){
 Vec3 d=V3Sub(raft,s->position);float dist=sqrtf(V3Dot(d,d));
 s->time+=dt;
 if(dist<12.0f)s->attacking=1;else if(dist>20.0f)s->attacking=0;
 if(dist>0.01f){
  float desired=atan2f(d.x,-d.z);
  float diff=desired-s->heading;
  while(diff>3.14159f)diff-=6.28318f;
  while(diff< -3.14159f)diff+=6.28318f;
  s->heading+=diff*fminf(1.0f,dt*1.8f);
 }
 s->position.x+=sinf(s->heading)*s->speed*(s->attacking?1.8f:1.0f)*dt;
 s->position.z-=cosf(s->heading)*s->speed*(s->attacking?1.8f:1.0f)*dt;
 s->position.y=-.8f+.12f*sinf(s->time*2.5f);
}
float SharkTailAngle(const SharkActor*s){return .48f*sinf(s->time*8.0f);}
