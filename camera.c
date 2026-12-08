#include <math.h>
#include "camera.h"
void CameraInit(Camera3D*c,Vec3 p,float a){c->position=p;c->yaw=0;c->pitch=0;c->roll=0;c->wavePitch=0;c->fov=1.04719755f;c->aspect=a;c->nearZ=.1f;c->farZ=600.0f;}
Vec3 CameraForward(const Camera3D*c){float pitch=c->pitch+c->wavePitch;float cp=cosf(pitch);return V3(sinf(c->yaw)*cp,sinf(pitch),-cosf(c->yaw)*cp);}
void CameraMove(Camera3D*c,float f,float r,float u,float dt){
 Vec3 fw=CameraForward(c);Vec3 right=V3Normalize(V3Cross(fw,V3(0,1,0)));
 c->position=V3Add(c->position,V3Scale(fw,f*dt));
 c->position=V3Add(c->position,V3Scale(right,r*dt));
 c->position.y+=u*dt;
}
void CameraLook(Camera3D*c,float yd,float pd){c->yaw+=yd;c->pitch+=pd;if(c->pitch>1.35f)c->pitch=1.35f;if(c->pitch< -1.35f)c->pitch=-1.35f;}
Mat4 CameraView(const Camera3D*c){
 Vec3 forward=CameraForward(c);
 Vec3 right=V3Normalize(V3Cross(forward,V3(0,1,0)));
 Vec3 up=V3Normalize(V3Cross(right,forward));
 float cr=cosf(c->roll),sr=sinf(c->roll);
 Vec3 rolledUp=V3Add(V3Scale(up,cr),V3Scale(right,sr));
 return M4LookAt(c->position,V3Add(c->position,forward),rolledUp);
}
Mat4 CameraProjection(const Camera3D*c){return M4Perspective(c->fov,c->aspect,c->nearZ,c->farZ);}
