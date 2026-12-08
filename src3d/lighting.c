#include <math.h>
#include "lighting.h"
void SunLightUpdate(SunLight *s,float t) {
    if(!s)return;
    t-=floorf(t);s->timeOfDay=t;
    float angle=t*6.28318530718f-1.57079632679f;
    float h=sinf(angle);
    s->direction=V3Normalize(V3(cosf(angle),-h,.25f));
    float day=h>0?h:0;
    float warm=1.0f-day;
    s->intensity=.12f+.95f*day;
    s->color=V3(1.0f,.68f+.30f*day,.42f+.52f*day);
    s->ambient=V3(.025f+.12f*day,.04f+.16f*day,.09f+.20f*day);
    if(h<-.15f) s->color=V3(.34f,.43f,.68f);
    s->color=V3Scale(s->color,.55f+.45f*day+.15f*warm);
}
