#ifndef CAMERA_H
#define CAMERA_H
#include "math3d.h"
typedef struct { Vec3 position; float yaw,pitch,roll,wavePitch,fov,aspect,nearZ,farZ; } Camera3D;
void CameraInit(Camera3D *c,Vec3 position,float aspect);
void CameraMove(Camera3D *c,float forward,float right,float up,float dt);
void CameraLook(Camera3D *c,float yawDelta,float pitchDelta);
Vec3 CameraForward(const Camera3D *c);
Mat4 CameraView(const Camera3D *c);
Mat4 CameraProjection(const Camera3D *c);
#endif
