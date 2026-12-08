#include <math.h>
#include "math3d.h"
Vec3 V3(float x,float y,float z){Vec3 v={x,y,z};return v;}
Vec3 V3Add(Vec3 a,Vec3 b){return V3(a.x+b.x,a.y+b.y,a.z+b.z);}
Vec3 V3Sub(Vec3 a,Vec3 b){return V3(a.x-b.x,a.y-b.y,a.z-b.z);}
Vec3 V3Scale(Vec3 a,float s){return V3(a.x*s,a.y*s,a.z*s);}
float V3Dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
Vec3 V3Cross(Vec3 a,Vec3 b){return V3(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
Vec3 V3Normalize(Vec3 a){float n=sqrtf(V3Dot(a,a));return n>0.00001f?V3Scale(a,1.0f/n):V3(0,0,0);}
Mat4 M4Identity(void){Mat4 r={{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}};return r;}
Mat4 M4Perspective(float f,float aspect,float n,float z){
    Mat4 r={{0}}; float q=1.0f/tanf(f*0.5f);
    if(aspect<=0.001f)aspect=1.0f;
    r.m[0]=q/aspect;r.m[5]=q;r.m[10]=z/(n-z);
    r.m[11]=-1.0f;r.m[14]=(n*z)/(n-z);return r;
}
Mat4 M4LookAt(Vec3 eye,Vec3 target,Vec3 up){
    Vec3 f=V3Normalize(V3Sub(target,eye));
    Vec3 s=V3Normalize(V3Cross(f,up));
    Vec3 u=V3Cross(s,f); Mat4 r=M4Identity();
    r.m[0]=s.x;r.m[4]=s.y;r.m[8]=s.z;
    r.m[1]=u.x;r.m[5]=u.y;r.m[9]=u.z;
    r.m[2]=-f.x;r.m[6]=-f.y;r.m[10]=-f.z;
    r.m[12]=-V3Dot(s,eye);r.m[13]=-V3Dot(u,eye);r.m[14]=V3Dot(f,eye);
    return r;
}
Mat4 M4Multiply(Mat4 a,Mat4 b){
    Mat4 r={{0}};int row,col,k;
    for(row=0;row<4;row++)for(col=0;col<4;col++)
      for(k=0;k<4;k++)r.m[col*4+row]+=a.m[k*4+row]*b.m[col*4+k];
    return r;
}
