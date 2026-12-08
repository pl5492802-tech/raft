#ifndef SHARK_ANIM_H
#define SHARK_ANIM_H
#include "math3d.h"
typedef struct { Vec3 position; float heading,time,speed; int attacking; } SharkActor;
void SharkActorInit(SharkActor *s,Vec3 p);
void SharkActorUpdate(SharkActor *s,float dt,Vec3 raftPosition);
float SharkTailAngle(const SharkActor *s);
#endif
