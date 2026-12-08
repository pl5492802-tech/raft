#ifndef MATH3D_H
#define MATH3D_H
typedef struct { float x,y,z; } Vec3;
typedef struct { float x,y,z,w; } Vec4;
typedef struct { float m[16]; } Mat4;
Vec3 V3(float x,float y,float z);
Vec3 V3Add(Vec3 a,Vec3 b);
Vec3 V3Sub(Vec3 a,Vec3 b);
Vec3 V3Scale(Vec3 a,float s);
float V3Dot(Vec3 a,Vec3 b);
Vec3 V3Cross(Vec3 a,Vec3 b);
Vec3 V3Normalize(Vec3 a);
Mat4 M4Identity(void);
Mat4 M4Perspective(float fovYRadians,float aspect,float nearZ,float farZ);
Mat4 M4LookAt(Vec3 eye,Vec3 target,Vec3 up);
Mat4 M4Multiply(Mat4 a,Mat4 b);
#endif
