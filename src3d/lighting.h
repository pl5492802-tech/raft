#ifndef LIGHTING_H
#define LIGHTING_H
#include "math3d.h"
typedef struct { Vec3 direction, color, ambient; float intensity, timeOfDay; } SunLight;
void SunLightUpdate(SunLight *sun,float timeOfDay01);
#endif
