#include "trace_rays.h"
#ifdef __SSE2__
#include <emmintrin.h>
#elif defined(__ARM_NEON)
#include <arm_neon.h>
#endif

constexpr float sharedSurface=.0005f;

static Lanes all(float f) {Lanes v={f,f,f,f};return v;}
#ifdef __SSE2__
static Lanes least(Lanes a,Lanes b) {return (Lanes)_mm_min_ps((__m128)a,(__m128)b);}
static Lanes most(Lanes a,Lanes b) {return (Lanes)_mm_max_ps((__m128)a,(__m128)b);}
#elif defined(__ARM_NEON)
static Lanes least(Lanes a,Lanes b) {return (Lanes)vminq_f32((float32x4_t)a,(float32x4_t)b);}
static Lanes most(Lanes a,Lanes b) {return (Lanes)vmaxq_f32((float32x4_t)a,(float32x4_t)b);}
#else
static Lanes least(Lanes a,Lanes b) {return a<b ? a : b;}
static Lanes most(Lanes a,Lanes b) {return a>b ? a : b;}
#endif

static int bits(LaneMask mask) {
#ifdef __SSE2__
    return _mm_movemask_ps((__m128)mask);
#elif defined(__ARM_NEON)
    static const LaneMask weights={1,2,4,8};
    LaneMask part=mask&weights;
    return part[0]|part[1]|part[2]|part[3];
#else
    return (mask[0]&1)|(mask[1]&2)|(mask[2]&4)|(mask[3]&8);
#endif
}

static bool castTree(const TraceView &s,const TraceTree &tree,Vec origin,Vec direction,float limit,int ignore,bool any,Hit &hit) {
    auto safe=[](float f) {return fabsf(f)<1e-9f ? (f<0 ? -1e9f : 1e9f) : 1/f;};
    float inverse[]={safe(direction.x),safe(direction.y),safe(direction.z)};
    float start[]={origin.x,origin.y,origin.z};
    int stack[96],top=0,node=0;
    float near[96],reach=limit;
    hit.distance=limit;hit.face=-1;
    Lanes ox=all(origin.x),oy=all(origin.y),oz=all(origin.z);
    Lanes dx=all(direction.x),dy=all(direction.y),dz=all(direction.z);
    for (;;) {
        if (node>=0) {
            const TraceNode &n=tree.nodes[node];
            Lanes enter=all(0),leave=all(reach);
            for (int a=0;a<3;++a) {
                Lanes o=all(start[a]),i=all(inverse[a]);
                Lanes low=(n.low[a]-o)*i,high=(n.high[a]-o)*i;
                bool back=inverse[a]<0;
                enter=most(enter,back ? high : low);
                leave=least(leave,back ? low : high);
            }
            int found=bits(enter<=leave*all(1.0000004f));
            int order[4],count=0;
            for (int i=0;i<4;++i) if (found>>i&1 && n.child[i]) {
                int at=count++;
                while (at && enter[order[at-1]]<enter[i]) {order[at]=order[at-1];--at;}
                order[at]=i;
            }
            for (int i=0;i<count;++i) {stack[top]=n.child[order[i]];near[top++]=enter[order[i]];}
        } else {
            const TracePack &p=tree.packs[-node-1];
            Lanes px=dy*p.up[2]-dz*p.up[1],py=dz*p.up[0]-dx*p.up[2],pz=dx*p.up[1]-dy*p.up[0];
            Lanes scale=all(1)/(p.across[0]*px+p.across[1]*py+p.across[2]*pz);
            Lanes tx=ox-p.origin[0],ty=oy-p.origin[1],tz=oz-p.origin[2];
            Lanes u=(tx*px+ty*py+tz*pz)*scale;
            Lanes qx=ty*p.across[2]-tz*p.across[1],qy=tz*p.across[0]-tx*p.across[2],qz=tx*p.across[1]-ty*p.across[0];
            Lanes v=(dx*qx+dy*qy+dz*qz)*scale;
            Lanes t=(p.up[0]*qx+p.up[1]*qy+p.up[2]*qz)*scale;
            int found=bits((u>=all(-1e-6f))&(v>=all(-1e-6f))&(u+v<=all(1.000001f))&(t>all(0))&(t<all(reach)));
            for (int i=0;found;++i,found>>=1) {
                if (!(found&1) || p.face[i]<0 || t[i]>=reach) continue;
                if (hit.face>=0 && t[i]>hit.distance-sharedSurface && p.face[i]<hit.face) continue;
                int kind=tree.kinds[p.face[i]];
                if (kind) {
                    if (kind&ignore) continue;
                    if (kind&1 && !leafOpaque(s,p.face[i],origin+direction*t[i],direction)) continue;
                }
                hit={t[i],u[i],v[i],p.face[i]};
                if (any) return true;
                reach=fminf(limit,t[i]+sharedSurface);
            }
        }
        for (;;) {
            if (!top) return hit.face>=0;
            node=stack[--top];
            if (near[top]<reach) break;
        }
    }
}

bool cast(const TraceView &s,const TraceWorld &w,Vec origin,Vec direction,float limit,int ignore,bool any,Hit &hit) {
    bool found=castTree(s,*w.fixed,origin,direction,limit,ignore,any,hit);
    if ((found && any) || !w.moving || !w.moving->nodes.count) return found;
    Hit other;
    if (!castTree(s,*w.moving,origin,direction,found ? hit.distance : limit,ignore,any,other)) return found;
    hit=other;
    return true;
}

static LightCell *cells;

void clearLightCache() {
    if (!cells) cells=(LightCell *)malloc(sizeof(LightCell)*cellCount);
    if (!cells) abort();
    memset(cells,0,sizeof(LightCell)*cellCount);
}

TraceView viewOf(const TraceScene &s) {
    const TraceCamera &c=s.camera;
    TraceView v={};
    v.faces={s.faces.data,s.faces.count};v.curves={s.curves.data,s.curves.count};v.leaves={s.leaves.data,s.leaves.count};
    v.zones={s.zones.data,s.zones.count};v.lamps={s.lamps.data,s.lamps.count};v.shafts={s.shafts.data,s.shafts.count};
    for (int i=3;i>=0;--i) v.patterns=foliagePattern(i);
    v.cells=cells;
    v.camera={(float)c.x,(float)c.y,(float)c.z,(float)c.sine,(float)c.cosine,(float)c.rise,(float)c.run,(float)c.scale,(float)c.offsetX,(float)c.offsetY,c.perspective};
    v.light=s.light;v.porch=s.porch;v.sun=s.sun;
    v.ground=(float)s.ground;v.floor=(float)s.floor;
    v.width=s.width;v.height=s.height;
    if (s.ambient && s.ambient->density.count) {
        const AmbientField &a=*s.ambient;
        v.density=a.density.data;v.ambientScale=a.scale;
        v.ambientWidth=a.width;v.ambientHeight=a.height;v.ambientLayers=a.layers;
    }
    v.ambientFloor=s.ambientFloor;
    v.ceilings=s.ceilings;v.overhead=s.overhead;
    v.indoors=s.ceilings && withinHome(v,v.camera.x,v.camera.y,v.camera.z,0);
    return v;
}
