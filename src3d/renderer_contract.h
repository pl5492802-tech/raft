#ifndef RENDERER_CONTRACT_H
#define RENDERER_CONTRACT_H
#include "math3d.h"
/* Implement these adapters with the Direct3D 9/XDK device in the actual XDK project.
   These declarations intentionally avoid pretending an XDK device exists here. */
typedef struct Renderer3D Renderer3D;
int Renderer3DInit(Renderer3D **out,int width,int height);
void Renderer3DBegin(Renderer3D *r,Mat4 view,Mat4 projection);
void Renderer3DDrawOBJ(Renderer3D *r,const char *objPath,const char *mtlPath,
                       Mat4 world,unsigned int tint);
void Renderer3DEnd(Renderer3D *r);
void Renderer3DShutdown(Renderer3D *r);
#endif
