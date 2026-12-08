#include "obj_loader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct { Vec3 *p; size_t n, cap; } PosArray;
typedef struct { float *uv; size_t n, cap; } UvArray;
typedef struct { Vec3 *n; size_t count, cap; } NormArray;

static int grow(void **ptr, size_t *cap, size_t need, size_t itemSize) {
    if (need <= *cap) return 1;
    size_t next = *cap ? *cap : 64;
    while (next < need) {
        if (next > ((size_t)-1) / 2) return 0;
        next *= 2;
    }
    void *p = realloc(*ptr, next * itemSize);
    if (!p) return 0;
    *ptr = p; *cap = next; return 1;
}
static int parse_index(const char *s, int *p, int *uv, int *n) {
    *p = *uv = *n = 0;
    char *end;
    long a = strtol(s, &end, 10);
    if (end == s || a == 0) return 0;
    *p = (int)a;
    if (*end == '/') {
        const char *q = end + 1;
        if (*q != '/') {
            long b = strtol(q, &end, 10);
            if (end == q) return 0;
            *uv = (int)b;
        } else end = (char *)q;
        if (*end == '/') {
            q = end + 1;
            long c = strtol(q, &end, 10);
            if (end == q || c == 0) return 0;
            *n = (int)c;
        }
    }
    return 1;
}
static int resolve(int i, size_t count, size_t *out) {
    long v = i > 0 ? (long)i - 1 : (long)count + i;
    if (v < 0 || (size_t)v >= count) return 0;
    *out = (size_t)v; return 1;
}
static Vec3 face_normal(Vec3 a, Vec3 b, Vec3 c) {
    return V3Normalize(V3Cross(V3Sub(b,a), V3Sub(c,a)));
}
void ObjMeshDestroy(ObjMesh *m) {
    if (!m) return;
    free(m->vertices); memset(m, 0, sizeof(*m));
}
int ObjMeshLoad(const char *path, ObjMesh *out) {
    FILE *f; char line[4096];
    PosArray p={0}; UvArray uv={0}; NormArray no={0};
    ObjVertex *verts=NULL; size_t vn=0,vc=0;
    if (!path || !out) return 0;
    memset(out,0,sizeof(*out));
    f=fopen(path,"r"); if(!f) return 0;
    while (fgets(line,sizeof(line),f)) {
        char *s=line; while(*s==' '||*s=='\t')s++;
        if (s[0]=='v' && s[1]==' ') {
            Vec3 v; if(sscanf(s+2,"%f %f %f",&v.x,&v.y,&v.z)==3) {
                if(!grow((void**)&p.p,&p.cap,p.n+1,sizeof(Vec3))) goto fail;
                p.p[p.n++]=v;
            }
        } else if (s[0]=='v' && s[1]=='t') {
            float a,b; if(sscanf(s+2,"%f %f",&a,&b)>=2) {
                if(!grow((void**)&uv.uv,&uv.cap,(uv.n+1)*2,sizeof(float))) goto fail;
                uv.uv[uv.n*2]=a; uv.uv[uv.n*2+1]=b; uv.n++;
            }
        } else if (s[0]=='v' && s[1]=='n') {
            Vec3 v; if(sscanf(s+2,"%f %f %f",&v.x,&v.y,&v.z)==3) {
                if(!grow((void**)&no.n,&no.cap,no.count+1,sizeof(Vec3))) goto fail;
                no.n[no.count++]=V3Normalize(v);
            }
        } else if (s[0]=='f' && (s[1]==' '||s[1]=='\t')) {
            size_t faceStart=vn, faceCount=0;
            char *tok=strtok(s+1," \t\r\n");
            ObjVertex *face=NULL; size_t fc=0, fcap=0;
            while(tok) {
                int pi,ti,ni; size_t ip,it,in; ObjVertex v;
                if(!parse_index(tok,&pi,&ti,&ni) || !resolve(pi,p.n,&ip)) { free(face); goto fail; }
                v.position=p.p[ip]; v.u=v.v=0; v.normal=V3(0,0,0);
                if(ti && resolve(ti,uv.n,&it)) { v.u=uv.uv[it*2]; v.v=uv.uv[it*2+1]; }
                if(ni && resolve(ni,no.count,&in)) v.normal=no.n[in];
                if(!grow((void**)&face,&fcap,fc+1,sizeof(ObjVertex))) { free(face); goto fail; }
                face[fc++]=v; tok=strtok(NULL," \t\r\n");
            }
            if(fc<3) { free(face); continue; }
            for(size_t k=1;k+1<fc;k++) {
                ObjVertex tri[3]={face[0],face[k],face[k+1]};
                Vec3 fn=face_normal(tri[0].position,tri[1].position,tri[2].position);
                for(int j=0;j<3;j++) {
                    if(V3Dot(tri[j].normal,tri[j].normal)<0.0001f) tri[j].normal=fn;
                    if(!grow((void**)&verts,&vc,vn+1,sizeof(ObjVertex))) { free(face); goto fail; }
                    verts[vn++]=tri[j];
                }
                faceCount++;
            }
            free(face); (void)faceStart; (void)faceCount;
        }
    }
    fclose(f); free(p.p); free(uv.uv); free(no.n);
    if(vn==0) { free(verts); return 0; }
    out->vertices=verts; out->vertexCount=vn; out->triangleCount=vn/3; return 1;
fail:
    fclose(f); free(p.p); free(uv.uv); free(no.n); free(verts); return 0;
}
