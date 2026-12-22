#include "trace.h"
#ifdef __SSE2__
#include <emmintrin.h>
#elif defined(__ARM_NEON)
#include <arm_neon.h>
#endif

enum RayFilter {IgnoreLeaves=1,IgnoreShaft=2,IgnoreCanopy=4,IgnoreGlass=8,IgnoreLights=16};

constexpr float sharedSurface=.0005f;

struct Hit {
    float distance,u,v;
    int face;
};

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

static bool leafOpaque(const TraceScene &s,int face,Vec p,Vec direction) {
    const TraceLeaf &leaf=s.leaves[s.faces[face].leaf-1];
    Vec d=p-Vec{leaf.center.x,leaf.center.y,leaf.center.z};
    Vec a={leaf.across.x,leaf.across.y,leaf.across.z},b={leaf.up.x,leaf.up.y,leaf.up.z};
    Vec across=cross(a,b);
    float facing=dot(across,direction);
    if (facing*facing<.07f*dot(across,across)) return false;
    int u=(int)((dot(d,a)/dot(a,a)*.5f+.5f)*foliageWidth),v=(int)((dot(d,b)/dot(b,b)*.5f+.5f)*foliageWidth);
    if ((unsigned)u>=foliageWidth || (unsigned)v>=foliageWidth) return false;
    return leaf.pattern[v*foliageWidth+u]!=0;
}

static bool cast(const TraceScene &s,const TraceTree &tree,Vec origin,Vec direction,float limit,int ignore,bool any,Hit &hit) {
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

struct Sampler {
    unsigned index,seed;
    int dimension;
};

static unsigned reverse(unsigned x) {
    x=(x>>16)|(x<<16);
    x=(x&0x00ff00ffu)<<8|(x&0xff00ff00u)>>8;
    x=(x&0x0f0f0f0fu)<<4|(x&0xf0f0f0f0u)>>4;
    x=(x&0x33333333u)<<2|(x&0xccccccccu)>>2;
    return (x&0x55555555u)<<1|(x&0xaaaaaaaau)>>1;
}

static unsigned mixed(unsigned x) {
    x^=x>>16;x*=0x7feb352du;
    x^=x>>15;x*=0x846ca68bu;
    return x^(x>>16);
}

static unsigned scramble(unsigned x,unsigned seed) {
    x=reverse(x);
    x^=x*0x3d20adeau;x+=seed;x*=(seed>>16)|1;
    x^=x*0x05526c56u;x^=x*0x53a22864u;
    return reverse(x);
}

struct Pair {
    float a,b;
};

static Pair random(Sampler &sampler) {
    unsigned seed=mixed(sampler.seed+0x9e3779b9u*(unsigned)++sampler.dimension);
    unsigned index=scramble(sampler.index,seed)&1023;
    unsigned second=0;
    for (unsigned v=1u<<31,i=index;i;i>>=1,v^=v>>1) if (i&1) second^=v;
    unsigned x=scramble(reverse(index),mixed(seed^0xa511e9b3u)),y=scramble(second,mixed(seed^0x63d83595u));
    return {(x>>8)*(1.f/16777216),(y>>8)*(1.f/16777216)};
}

static float clamped(float x) {return x<0 ? 0 : x>1 ? 1 : x;}
static float smooth(float low,float high,float x) {
    x=clamped((x-low)/(high-low));
    return x*x*(3-2*x);
}
static Vec blend(Vec a,Vec b,float f) {return a+(b-a)*f;}

static float decode(float c) {return c<=.04045f ? c/12.92f : powf((c+.055f)/1.055f,2.4f);}

static Vec linear(Color c) {
    return {decode((c>>16&255)/255.f),decode((c>>8&255)/255.f),decode((c&255)/255.f)};
}

float encode(float value) {
    if (value<=0) return 0;
    if (value>=1) return 1;
    return value<=.0031308f ? 12.92f*value : 1.055f*powf(value,1/2.4f)-.055f;
}

Vec toneMap(Vec c) {
    float x=c.x<c.y ? (c.x<c.z ? c.x : c.z) : (c.y<c.z ? c.y : c.z);
    float offset=x<.08f ? x-6.25f*x*x : .04f;
    c+=Vec{-offset,-offset,-offset};
    float peak=c.x>c.y ? (c.x>c.z ? c.x : c.z) : (c.y>c.z ? c.y : c.z);
    constexpr float start=.8f-.04f;
    if (peak<start) return c;
    float d=1-start,next=1-d*d/(peak+d-start);
    c*=next/peak;
    float g=1-1/(.25f*(peak-next)+1);
    return blend(c,{next,next,next},g);
}

static void basis(Vec n,Vec &a,Vec &b) {
    float sign=n.z<0 ? -1.f : 1.f;
    float f=-1/(sign+n.z),g=n.x*n.y*f;
    a={1+sign*n.x*n.x*f,sign*g,-sign*n.x};
    b={g,sign+n.y*n.y*f,-n.y};
}

static Vec hemisphere(Vec n,Pair r) {
    Vec a,b;
    basis(n,a,b);
    float radius=sqrtf(r.a),angle=6.2831853f*r.b;
    return a*(radius*cosf(angle))+b*(radius*sinf(angle))+n*sqrtf(1-r.a);
}

static float layered(float x,float y,int octaves) {
    float sum=0,weight=.5f;
    for (int i=0;i<octaves;++i) {
        sum+=weight*noise(x,y);
        float u=.8f*x-.6f*y;
        y=(.6f*x+.8f*y)*2.03f;x=u*2.03f;
        weight*=.5f;
    }
    return sum;
}

struct Climate {
    Vec sun,zenith,horizon,ground;
};

static const Climate climates[]={
    {{12.6f,11.5f,9.9f},{.42f,.82f,1.72f},{1.62f,1.86f,2.1f},{.62f,.62f,.5f}},
    {{8.2f,4.3f,1.8f},{.36f,.44f,.86f},{1.7f,1.06f,.68f},{.42f,.36f,.27f}},
    {{.1f,.13f,.21f},{.010f,.018f,.045f},{.030f,.044f,.085f},{.008f,.011f,.012f}}
};

static Vec skyColour(const TraceScene &s,Vec d) {
    const Climate &climate=climates[s.light];
    if (d.z<0) return climate.ground;
    float t=sqrtf(d.z);
    Vec c=blend(climate.horizon,climate.zenith,t);
    if (s.light==Night) return c;
    float g=dot(d,{s.sun.x,s.sun.y,s.sun.z});
    if (g>0) {g*=g;g*=g;c+=climate.sun*(.045f*g);}
    return c;
}

static Vec skyLight(const TraceScene &s,Vec d) {
    Vec c=skyColour(s,d);
    return s.light==Night ? c : blend(c,Vec{1.04f,1,.95f}*luminance(c),.6f);
}

static Vec skyPicture(const TraceScene &s,Vec d,bool direct) {
    const Climate &climate=climates[s.light];
    Vec sun={s.sun.x,s.sun.y,s.sun.z};
    Vec c=skyColour(s,{d.x,d.y,d.z>0 ? d.z : 0});
    float g=dot(d,sun);
    if (d.z>0) {
        float reach=1/(d.z+.11f);
        float x=d.x*reach*1.1f,y=d.y*reach*1.1f;
        float density=layered(x+7.3f,y+2.1f,direct ? 6 : 3);
        float cover=smooth(.5f,.74f,density)*smooth(.01f,.2f,d.z);
        if (cover>0) {
            float toward=layered(x+7.3f+sun.x*.22f,y+2.1f+sun.y*.22f,direct ? 5 : 2);
            float lit=clamped(.62f+2.4f*(density-toward));
            Vec white=climate.sun*(.2f*lit)+climate.horizon*.62f;
            c=blend(c,white,cover*(s.light==Night ? .5f : .86f));
        }
        if (s.light!=Night && g>0) {
            float halo=powf(g,220);
            c+=climate.sun*(.34f*halo);
            if (direct && g>.99985f) c+=climate.sun*6;
        }
        if (s.light==Night && direct) {
            float u=atan2f(d.y,d.x)*260,v=d.z*330;
            unsigned h=mixed((unsigned)(int)floorf(u)*0x6c8e9cf5u+(unsigned)(int)floorf(v)*0xba369649u);
            float a=u-floorf(u)-.5f,b=v-floorf(v)-.5f;
            if ((h&511)<3 && a*a+b*b<.1f) c+=Vec{.5f,.55f,.7f}*((h>>9&7)*.09f);
        }
    }
    float angle=atan2f(d.x,-d.y),slope=d.z/sqrtf(d.x*d.x+d.y*d.y+1e-9f);
    for (int layer=0;layer<3;++layer) {
        float a=angle+layer*1.34f;
        float ridge=(.05f+.02f*cosf(7*a)+.012f*sinf(21*a)+.004f*sinf(53*a)+.002f*cosf(137*a))*(layer==0 ? 1 : layer==1 ? .62f : .34f);
        float cover=smooth(-.0009f,.0009f,ridge-slope);
        if (!cover) continue;
        Vec tone=layer==0 ? Vec{.42f,.52f,.62f} : layer==1 ? Vec{.29f,.38f,.38f} : Vec{.19f,.26f,.19f};
        Vec haze=blend(tone*luminance(climate.horizon),climate.horizon,layer==0 ? .52f : layer==1 ? .34f : .17f);
        if (layer==2) haze*=.86f+.3f*layered(a*160,slope*420,3);
        c=blend(c,haze*.8f,cover);
    }
    if (d.z<0) c=blend(c,climate.ground,smooth(0,-.03f,d.z));
    return c;
}

static float studioKey(const TraceScene &s,Vec d) {
    const TraceCamera &c=s.camera;
    Vec left={(float)-c.cosine,(float)c.sine,0};
    float g=dot(d,normalized(left*.62f+Vec{(float)(c.sine*.28),(float)(c.cosine*.28),0}+Vec{0,0,.92f}));
    g=g>0 ? g*g : 0;
    return g*g;
}

static Vec studioLight(const TraceScene &s,Vec d) {
    float level=s.light==Daylight ? 1 : s.light==Sunset ? .5f : .055f;
    Vec tint=s.light==Daylight ? Vec{1,.985f,.96f} : s.light==Sunset ? Vec{1,.79f,.62f} : Vec{.55f,.72f,1};
    if (d.z<0) return tint*(level*.38f);
    return tint*(level*(.36f+.38f*d.z+2.35f*studioKey(s,d)));
}

static Vec surrounding(const TraceScene &s,Vec d) {
    return s.camera.perspective || (s.sun.z>0 && !s.zones.count) ? skyLight(s,d) : studioLight(s,d);
}

struct Material {
    Vec colour,glow;
    float rough,shine;
    bool metal,mirror,glass,leaf;
};

static float grain(Vec p,bool standing) {
    float along=standing ? p.z : p.y,across=standing ? p.x+p.y : p.x;
    return .6f*noise(across*46,along*.9f)+.4f*noise(across*118,along*2.1f);
}

static float groove(float value,float width,float soft) {
    float edge=fabsf(value-floorf(value)-.5f);
    return smooth(.5f-width-soft,.5f-width,edge);
}

static float relief(unsigned finish,Vec p) {
    switch (finish) {
        case BrickSurface: {
            float row=p.z/.36f,u=(p.x+p.y)/.94f+((int)floorf(row)&1)*.5f;
            float joint=fmaxf(groove(u,.008f,.02f),groove(row,.02f,.05f));
            return -.022f*joint+.004f*noise((p.x+p.y)*22,p.z*22);
        }
        case JadeSurface: case ClaySurface: case NavySurface: {
            float across=finish==JadeSurface ? .245f : finish==NavySurface ? .52f : .65f;
            float high=finish==JadeSurface ? 1.09f : across;
            float u=(p.x+p.y)/across,v=p.z/high;
            float joint=fmaxf(groove(u,.004f/across,.022f/across),groove(v,.004f/high,.022f/high));
            return -.012f*joint+.0007f*noise((p.x+p.y)*3.4f+floorf(u)*5,p.z*3.4f+floorf(v)*7);
        }
        case AshlarSurface: {
            float row=p.z*.91f,u=(p.x+p.y)*.39f+floorf(row)*.43f;
            float joint=fmaxf(groove(u,.004f,.012f),groove(row,.008f,.022f));
            return -.02f*joint+.006f*layered((p.x+p.y)*9,p.z*9,3);
        }
        case OakSurface: return .0016f*grain(p,false);
        case TimberSurface: return .0016f*grain(p,true);
        case SlatSurface: {
            float strip=(p.x+p.y)*6.35f;
            strip-=floorf(strip);
            return -.03f*(1-smooth(.2f,.3f,strip)*(1-smooth(.95f,1,strip)));
        }
        case TileRoofAlongX: case TileRoofAlongY: {
            float row=p.z*3.12f,u=(finish==TileRoofAlongX ? p.x : p.y)*1.65f;
            u=u-floorf(u)-.5f;row-=floorf(row);
            return .12f*sqrtf(fmaxf(0,.26f-u*u))+.05f*(1-row);
        }
        case ZincRoofAlongX: case ZincRoofAlongY: {
            float u=(finish==ZincRoofAlongX ? p.x : p.y)*.735f;
            return .09f*(1-smooth(.02f,.06f,fabsf(u-roundf(u))));
        }
        case FabricSurface: {
            float u=(p.x+p.z)*46,v=(p.y-p.z)*46;
            return .0022f*(noise(u,v*.35f)+noise(u*.35f,v))+.004f*noise(u*.09f,v*.09f);
        }
        case PlasterSurface: return .0012f*layered((p.x+p.y)*13,(p.z+p.x*.2f)*13,3);
        case GrassSurface: return .06f*layered(p.x*9,p.y*9,3);
        case RoadSurface: return .012f*layered(p.x*24,p.y*24,2);
        case StoneSurface: return .0012f*noise(p.x*7,p.y*7+p.z*7);
        default: return 0;
    }
}

static Vec bumped(unsigned finish,Vec p,Vec n,float footprint) {
    float step=footprint>.008f ? footprint : .008f;
    if (step>.3f) return n;
    Vec a,b;
    basis(n,a,b);
    float base=relief(finish,p);
    if (finish==PlainSurface || finish==MarbleSurface || finish==ChipSurface) return n;
    float u=(relief(finish,p+a*step)-base)/step,v=(relief(finish,p+b*step)-base)/step;
    auto limit=[](float f) {return f<-.8f ? -.8f : f>.8f ? .8f : f;};
    return normalized(n-a*limit(u)-b*limit(v));
}

static Material materialAt(const TraceScene &s,const TraceFace &face,Vec p,Vec &n,float footprint,bool detail) {
    unsigned finish=face.color>>24;
    const RoomLight *room=face.zone>0 && face.zone<=s.zones.count ? &s.zones[face.zone-1] : nullptr;
    Color c=face.color&0xffffff;
    Material m={{},{},1,0,false,false,false,false};
    if (finish==LeafSurface) {
        const TraceLeaf &leaf=s.leaves[face.leaf-1];
        Vec d=p-Vec{leaf.center.x,leaf.center.y,leaf.center.z};
        Vec a={leaf.across.x,leaf.across.y,leaf.across.z},b={leaf.up.x,leaf.up.y,leaf.up.z};
        float x=dot(d,a)/dot(a,a),y=dot(d,b)/dot(b,b);
        int u=(int)((x*.5f+.5f)*foliageWidth),v=(int)((y*.5f+.5f)*foliageWidth);
        u=u<0 ? 0 : u>=foliageWidth ? foliageWidth-1 : u;v=v<0 ? 0 : v>=foliageWidth ? foliageWidth-1 : v;
        float tone=leaf.pattern[v*foliageWidth+u]*(1/200.f);
        m.colour=linear(c)*(.34f+.66f*tone*tone);
        m.colour=blend(m.colour,Vec{1,1,1}*luminance(m.colour),.16f)*Vec{.68f,.82f,.52f};
        Vec side=unitOr(a,{1,0,0}),rise=unitOr(b,{0,0,1});
        n=unitOr(n*.55f+side*(x*.75f)+rise*(y*.65f)+Vec{0,0,.4f}+side*((tone-.6f)*.7f),n);
        m.leaf=true;
        return m;
    }
    Position at={p.x,p.y,p.z};
    if (finish && finish<SteelSurface && finish!=LightSurface && finish!=GlassSurface && finish!=MirrorSurface &&
        finish!=WindowSurface && finish!=FrostedSurface) {
        int change=footprint<.6f || finish==OakSurface ? variation(finish,at,room) : 0;
        float fade=footprint<.05f ? 1 : .05f/footprint;
        change=(int)(change*fade);
        auto part=[&](int shift) {int v=(int)(c>>shift&255)+change;return (unsigned)(v<0 ? 0 : v>255 ? 255 : v)<<shift;};
        c=part(16)|part(8)|part(0);
    }
    m.colour=linear(c)*.86f;
    m.colour=blend(m.colour,Vec{1,1,1}*luminance(m.colour),.1f);
    if (finish==GrassSurface) m.colour=blend(m.colour,Vec{1,1,1}*luminance(m.colour),.1f)*.55f;
    if (finish==RoadSurface) m.colour*=.62f;
    if (finish==BrickSurface && footprint<.2f) {
        float row=p.z/.36f,u=(p.x+p.y)/.94f+((int)floorf(row)&1)*.5f;
        float wide=footprint/.36f,joint=fmaxf(groove(u,.01f,.01f+wide*.4f),groove(row,.026f,.01f+wide));
        m.colour=blend(m.colour,{.5f,.46f,.4f},joint*.55f*(1-footprint*5));
    }
    if (detail && finish) n=bumped(finish,p,n,footprint);
    switch (finish) {
        case LightSurface:
            if (!room || room->lighting!=LightsOff) {
                float gain=!room ? 1 : room->lighting==DimLight ? .5f : room->lighting==BrightLight ? 1.5f : 1;
                m.glow=m.colour*Vec{1,.82f,.6f}*(gain*(s.light==Night ? 2.6f : 4.2f));
            }
            break;
        case GlassSurface: m.glass=true;m.shine=.04f;m.rough=0;break;
        case MirrorSurface: m.mirror=true;m.colour={.86f,.88f,.88f};break;
        case WindowSurface: {
            float along=(p.x+p.y)*3.1f;
            float fold=.5f+.5f*sinf(along*6.2831853f);
            float height=p.z-floorf(p.z*.1f)*10;
            m.shine=.2f;m.rough=0;
            if (s.light==Night) m.glow=Vec{1,.61f,.27f}*.42f*(.38f+.5f*clamped(height*.13f)+.16f*fold);
            else m.colour=Vec{.13f,.14f,.145f}+Vec{.17f,.16f,.145f}*fold;
            break;
        }
        case FrostedSurface:
            m.shine=.05f;m.rough=.35f;
            if (s.light==Night) m.glow=Vec{1,.7f,.38f}*.24f;
            break;
        case SteelSurface: m.metal=true;m.rough=.27f;m.colour=linear(c)*.92f+Vec{.04f,.04f,.04f};break;
        case EnamelSurface: m.shine=.055f;m.rough=.04f;break;
        case PolishedSurface: m.shine=.05f;m.rough=.1f;break;
        case GlazedSurface: m.shine=.055f;m.rough=.05f;break;
        case OakSurface: m.shine=.04f;m.rough=.36f;break;
        case TimberSurface: case SlatSurface: m.shine=.04f;m.rough=.42f;break;
        case MarbleSurface: m.shine=.05f;m.rough=.13f;break;
        case ChipSurface: m.shine=.045f;m.rough=.24f;break;
        case StoneSurface: m.shine=.04f;m.rough=.34f;break;
        case JadeSurface: case ClaySurface: case NavySurface: m.shine=.055f;m.rough=.12f;break;
        case ZincRoofAlongX: case ZincRoofAlongY: m.shine=.16f;m.rough=.42f;break;
        case PlainSurface: if (detail) {m.shine=.035f;m.rough=.46f;} break;
        default: break;
    }
    return m;
}

static float fresnel(float base,float cosine) {
    float f=1-clamped(cosine);
    float g=f*f;
    return base+(1-base)*g*g*f;
}

static Vec glossy(Vec view,Vec n,float rough,Pair r) {
    if (rough<.045f) return n*(2*dot(view,n))-view;
    float alpha=rough*rough;
    Vec a,b;
    basis(n,a,b);
    Vec v=normalized({alpha*dot(view,a),alpha*dot(view,b),dot(view,n)});
    float size=v.x*v.x+v.y*v.y;
    Vec t=size>1e-9f ? Vec{-v.y,v.x,0}*(1/sqrtf(size)) : Vec{1,0,0};
    Vec u=cross(v,t);
    float radius=sqrtf(r.a),angle=6.2831853f*r.b;
    float x=radius*cosf(angle),y=radius*sinf(angle),w=.5f*(1+v.z);
    y=(1-w)*sqrtf(1-x*x)+w*y;
    float rest=1-x*x-y*y;
    Vec h=t*x+u*y+v*sqrtf(rest>0 ? rest : 0);
    h=normalized({alpha*h.x,alpha*h.y,h.z>1e-5f ? h.z : 1e-5f});
    Vec facing=a*h.x+b*h.y+n*h.z;
    return facing*(2*dot(view,facing))-view;
}

static float specular(Vec view,Vec light,Vec n,float rough,float base) {
    Vec h=unitOr(view+light,n);
    float alpha=rough*rough,a2=alpha*alpha;
    float nh=clamped(dot(n,h)),nl=clamped(dot(n,light)),nv=clamped(dot(n,view));
    float d=nh*nh*(a2-1)+1;
    float distribution=a2/(3.1415927f*d*d+1e-9f);
    float visible=.5f/(nl*sqrtf(nv*nv*(1-a2)+a2)+nv*sqrtf(nl*nl*(1-a2)+a2)+1e-6f);
    return distribution*visible*fresnel(base,dot(view,h));
}

static Vec nudge(Vec p,Vec normal) {
    float size=fmaxf(fabsf(p.x),fmaxf(fabsf(p.y),fabsf(p.z)));
    return p+normal*(.0009f+size*4e-6f);
}

struct Incoming {
    Vec diffuse,shine;
};

static void addLight(Incoming &light,const Material &m,Vec view,Vec n,Vec direction,Vec power) {
    float cosine=dot(n,direction);
    if (m.leaf) cosine=cosine>0 ? .25f+.75f*cosine : .25f+.3f*-cosine;
    if (cosine<=0) return;
    light.diffuse+=power*(cosine*.31830989f);
    if (m.shine && m.rough>.09f && !m.metal) {
        float gloss=specular(view,direction,n,m.rough,m.shine);
        light.shine+=power*(cosine*gloss);
    } else if (m.metal) light.shine+=m.colour*power*(cosine*specular(view,direction,n,m.rough,.9f));
}

static Incoming directLight(const TraceScene &s,const TraceTree &tree,Vec p,Vec n,Vec geometric,Vec view,const Material &m,int zone,int ignore,bool single,Sampler &sampler) {
    Incoming light={};
    Hit hit;
    Vec origin=nudge(p,geometric);
    Pair r=random(sampler);
    const Climate &climate=climates[s.light];
    const RoomLight *room=zone>0 && zone<=s.zones.count ? &s.zones[zone-1] : nullptr;
    bool sunny=s.sun.z>0,lit=room && room->enclosed && room->lighting!=LightsOff;
    bool open=room && s.ceilings && room->enclosed && room->openingCount;
    float share=1;
    if (single && sunny+lit+open>1) {
        int count=sunny+lit+open,pick=(int)(random(sampler).a*count);
        share=count;
        if (sunny && pick--) sunny=false;
        if (lit && pick--) lit=false;
        if (open && pick--) open=false;
    }
    if (sunny) {
        Vec sun={s.sun.x,s.sun.y,s.sun.z},a,b;
        basis(sun,a,b);
        float radius=.011f*sqrtf(r.a),angle=6.2831853f*r.b;
        Vec d=normalized(sun+a*(radius*cosf(angle))+b*(radius*sinf(angle)));
        float side=dot(geometric,d);
        if (m.leaf ? true : side>0 && dot(n,d)>0) {
            Vec from=m.leaf && side<0 ? nudge(p,geometric*-1.f) : origin;
            if (!cast(s,tree,from,d,2000,(ignore&~IgnoreCanopy)|IgnoreGlass,true,hit)) addLight(light,m,view,n,d,climate.sun*share);
        }
    }
    r=random(sampler);
    Pair point=random(sampler);
    if (lit) {
        int count=room->count+1;
        float weights[24],total=0;
        if (count>24) count=24;
        constexpr float levels[]={1,.42f,1.6f,0};
        float evening=s.light==Daylight ? .5f : s.light==Sunset ? .8f : 1;
        Vec ceiling={room->x+room->width*.5f,room->y+room->depth*.5f,room->base+9.32f};
        float size=room->width*room->depth;
        float strength=26*levels[room->lighting]*evening*fminf(1.5f,fmaxf(.45f,size/150));
        auto place=[&](int i) {
            if (!i) return ceiling;
            const LightSource &lamp=s.lamps[room->firstLamp+i-1];
            return Vec{lamp.x,lamp.y,lamp.z};
        };
        auto force=[&](int i) {return i ? (s.light==Daylight ? 3.2f : 9.5f*evening)*s.lamps[room->firstLamp+i-1].power : strength;};
        for (int i=0;i<count;++i) {
            Vec d=place(i)-p;
            weights[i]=force(i)/(dot(d,d)+.6f);
            total+=weights[i];
        }
        float pick=r.a*total;
        int chosen=0;
        while (chosen<count-1 && pick>weights[chosen]) pick-=weights[chosen++];
        float chance=weights[chosen]/total;
        Vec target=place(chosen);
        float radius=(chosen ? .24f : .55f)*sqrtf(point.a),angle=6.2831853f*point.b;
        target+=Vec{radius*cosf(angle),radius*sinf(angle),chosen ? .3f*(r.b-.5f) : 0};
        Vec d=target-p;
        float square=dot(d,d),far=sqrtf(square);
        d*=1/far;
        if (dot(d,geometric)>0) {
            float power=force(chosen)/(square+.05f)/chance*share;
            if (!chosen) power*=clamped(d.z*1.1f);
            float margin=chosen ? .75f : .06f;
            if (power>0 && (far<margin || !cast(s,tree,origin,d,far-margin,ignore|IgnoreCanopy|IgnoreGlass|IgnoreLights,true,hit)))
                addLight(light,m,view,n,d,(s.light==Daylight && !chosen ? Vec{1,.88f,.74f} : Vec{1,.77f,.52f})*power);
        }
    }
    if (open) {
        r=random(sampler);point=random(sampler);
        float total=0;
        for (int i=0;i<room->openingCount;++i) total+=room->windows[i].radius*room->windows[i].halfHeight;
        float pick=r.a*total;
        int i=0;
        while (i<room->openingCount-1 && pick>room->windows[i].radius*room->windows[i].halfHeight) {
            pick-=room->windows[i].radius*room->windows[i].halfHeight;++i;
        }
        const WindowLight &w=room->windows[i];
        float along=w.center+w.radius*(2*point.a-1),height=room->base+w.centerZ+w.halfHeight*(2*point.b-1);
        Vec target=w.side==0 ? Vec{room->x+along,room->y,height} : w.side==1 ? Vec{room->x+room->width,room->y+along,height} :
                   w.side==2 ? Vec{room->x+room->width-along,room->y+room->depth,height} : Vec{room->x,room->y+room->depth-along,height};
        Vec d=target-p;
        float square=dot(d,d);
        d*=1/sqrtf(square);
        float facing=w.side==0 ? -d.y : w.side==1 ? d.x : w.side==2 ? d.y : -d.x;
        if (facing>0 && dot(d,geometric)>0 && dot(d,n)>0 && d.z>-.01f &&
            !cast(s,tree,origin,d,2000,ignore|IgnoreCanopy|IgnoreGlass|IgnoreLeaves,true,hit)) {
            Vec power=skyLight(s,d)*(share*4*total*facing/(square+.25f)*.88f);
            light.diffuse+=power*(dot(d,n)*.31830989f);
        }
    } else if (s.porch.power && !(room && room->enclosed && s.ceilings)) {
        Vec d=Vec{s.porch.x,s.porch.y,s.porch.z}-p;
        float square=dot(d,d),far=sqrtf(square);
        d*=1/far;
        if (dot(d,geometric)>0 && square<3000 && !cast(s,tree,origin,d,far>.5f ? far-.5f : 0,ignore|IgnoreLights|IgnoreGlass,true,hit))
            addLight(light,m,view,n,d,Vec{1,.68f,.36f}*(s.porch.power*9/(square+.4f)));
    }
    return light;
}

struct LightCell {
    unsigned key,count;
    float light[3];
};

static constexpr int cellCount=1<<18;
static LightCell *cells;

void clearLightCache() {
    if (!cells) cells=(LightCell *)malloc(sizeof(LightCell)*cellCount);
    if (cells) memset(cells,0,sizeof(LightCell)*cellCount);
}

static LightCell *lightCell(const TraceScene &s,Vec p,Vec n,int zone,Pair jitter) {
    if (!cells) return nullptr;
    float size=.5f;
    if (s.camera.perspective) for (float far=length(p-cameraPosition(s.camera));far>16;far*=.5f) size*=2;
    Vec a,b;
    basis(n,a,b);
    p+=a*((jitter.a-.5f)*size)+b*((jitter.b-.5f)*size)+n*.01f;
    int side=fabsf(n.x)>.7f ? n.x>0 ? 1 : 2 : fabsf(n.y)>.7f ? n.y>0 ? 3 : 4 : n.z>0 ? 5 : 6;
    unsigned key=mixed((unsigned)(int)floorf(p.x/size)*0x9e3779b1u^mixed((unsigned)(int)floorf(p.y/size)*0x85ebca77u^
        mixed((unsigned)(int)floorf(p.z/size)*0xc2b2ae3du^(unsigned)(zone*8+side)^(unsigned)(size*4096))))|1;
    for (unsigned i=0;i<8;++i) {
        LightCell &cell=cells[(key+i*0x9e37u)&(cellCount-1)];
        unsigned held=__atomic_load_n(&cell.key,__ATOMIC_RELAXED);
        if (held==key) return &cell;
        if (!held && __atomic_compare_exchange_n(&cell.key,&held,key,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED)) return &cell;
        if (held==key) return &cell;
    }
    return nullptr;
}

static void deposit(LightCell &cell,Vec light) {
    if (__atomic_load_n(&cell.count,__ATOMIC_RELAXED)>4096) return;
    const float parts[]={light.x,light.y,light.z};
    for (int i=0;i<3;++i) {
        unsigned *place=(unsigned *)(cell.light+i),held=__atomic_load_n(place,__ATOMIC_RELAXED),next;
        do {
            float value;
            memcpy(&value,&held,4);
            value+=parts[i];
            memcpy(&next,&value,4);
        } while (!__atomic_compare_exchange_n(place,&held,next,true,__ATOMIC_RELAXED,__ATOMIC_RELAXED));
    }
    __atomic_fetch_add(&cell.count,1,__ATOMIC_RELEASE);
}

static bool throughShaft(const TraceScene &s,Vec origin,Vec direction) {
    if (!s.shafts.count || direction.z>=0) return false;
    float t=((float)s.floor-origin.z)/direction.z;
    float x=origin.x+t*direction.x,y=origin.y+t*direction.y;
    for (int i=0;i<s.shafts.count;++i) {
        const Rect &r=s.shafts[i];
        if (x>r.x && y>r.y && x<r.x+r.w && y<r.y+r.h) return true;
    }
    return false;
}

static float backdrop(const TraceScene &s,const TraceTree &tree,Vec p,Sampler &sampler) {
    Hit hit;
    Vec origin=p+Vec{0,0,.002f};
    float open=0,most=0;
    bool sunny=s.sun.z>0 && !s.zones.count;
    if (sunny) {
        Pair r=random(sampler);
        Vec sun={s.sun.x,s.sun.y,s.sun.z},a,b;
        basis(sun,a,b);
        float radius=.02f*sqrtf(r.a),angle=6.2831853f*r.b;
        Vec d=normalized(sun+a*(radius*cosf(angle))+b*(radius*sinf(angle)));
        most+=.5f;
        if (!cast(s,tree,origin,d,2000,IgnoreShaft|IgnoreCanopy,true,hit)) open+=.5f;
    }
    Vec d=hemisphere({0,0,1},random(sampler));
    float sky=1;
    if (s.zones.count) sky=(.36f+.38f*d.z+2.35f*studioKey(s,d))/1.245f;
    float share=1-most;
    if (!cast(s,tree,origin,d,400,IgnoreShaft|IgnoreCanopy,true,hit)) open+=share*sky;
    else open+=share*.12f;
    return open;
}

static bool withinHome(const TraceScene &s,float x,float y,float z,float margin) {
    for (int i=0;i<s.zones.count;++i) {
        const RoomLight &r=s.zones[i];
        if (r.enclosed && x>r.x-margin && y>r.y-margin && x<r.x+r.width+margin && y<r.y+r.depth+margin &&
            z>r.base-margin && z<r.base+(float)storeyHeight) return true;
    }
    return false;
}

void findCamera(TraceScene &s) {
    s.indoors=s.ceilings && withinHome(s,(float)s.camera.x,(float)s.camera.y,(float)s.camera.z,0);
}

TraceSample samplePixel(const TraceScene &s,const TraceTree &tree,int x,int y,int index) {
    Sampler sampler={(unsigned)index,mixed((unsigned)x*0x9e3779b1u^mixed((unsigned)y+0x85ebca77u)),0};
    Pair jitter=random(sampler);
    const TraceCamera &c=s.camera;
    float u=(float)((x+jitter.a-c.offsetX)/c.scale),v=(float)((y+jitter.b-c.offsetY)/c.scale);
    Vec across={(float)c.cosine,(float)c.sine,0},origin,direction;
    if (c.perspective) {
        float along=(float)(c.run+v*c.rise);
        origin=cameraPosition(c);
        direction=normalized(across*u+Vec{(float)(along*c.sine),(float)(-along*c.cosine),(float)(c.rise-v*c.run)});
    } else {
        across.y=-across.y;
        float along=(float)(v*c.rise+300*c.run);
        origin=cameraPosition(c)+Vec{(float)(u*c.cosine+along*c.sine),(float)(along*c.cosine-u*c.sine),(float)(300*c.rise-v*c.run)};
        direction={(float)(-c.run*c.sine),(float)(-c.run*c.cosine),(float)-c.rise};
    }
    TraceSample result={};
    bool shaft=throughShaft(s,origin,direction);
    int ignore=shaft ? 0 : IgnoreShaft;
    float pixel=c.perspective ? 0 : (float)(1/c.scale);
    Vec through={1,1,1},light={};
    bool featured=false,mirrored=true,portal=false,paned=false,beyond=false;
    float travelled=0;
    struct Visit {
        LightCell *cell;
        Vec through,light;
    };
    Visit visits[8];
    int visited=0;
    auto close=[&]() {
        for (int i=0;i<visited;++i) {
            const Visit &v=visits[i];
            auto part=[](float after,float before,float scale) {return scale>1e-5f ? (after-before)/scale : 0;};
            deposit(*v.cell,{part(light.x,v.light.x,v.through.x),part(light.y,v.light.y,v.through.y),part(light.z,v.light.z,v.through.z)});
        }
    };
    int bounces=s.ceilings ? 5 : 4;
    for (int bounce=0;bounce<=bounces;++bounce) {
        Hit hit;
        bool primary=bounce==0;
        int skip=ignore|IgnoreCanopy|(mirrored ? 0 : IgnoreGlass);
        bool found=cast(s,tree,origin,direction,5000,skip,false,hit);
        if (primary && !found && !c.perspective) {
            result.background=true;
            if (shaft || direction.z>=0) {result.shade=1;return result;}
            Vec p=origin+direction*(((float)s.ground-origin.z)/direction.z);
            result.shade=backdrop(s,tree,p,sampler);
            return result;
        }
        if (!found) {
            Vec sky;
            if (mirrored) sky=c.perspective || (s.sun.z>0 && !s.zones.count) ? skyPicture(s,direction,primary) : studioLight(s,direction);
            else sky=portal ? (direction.z>0 ? Vec{} : climates[s.light].ground) : surrounding(s,direction);
            if (!featured) {
                if (primary) sky*=s.light==Night ? .3f : s.light==Sunset ? .72f : 1;
                if (s.indoors) sky*=.34f;
                if (paned && !c.perspective) {result.background=true;result.shade=1;return result;}
                result.albedo={1,1,1};result.light=light+through*sky;
                result.normal=direction*-1.f;result.place=origin+direction*100;result.sky=true;
                return result;
            }
            light+=through*sky;
            break;
        }
        const TraceFace &face=s.faces[hit.face];
        unsigned finish=face.color>>24;
        Vec p=origin+direction*hit.distance;
        travelled+=hit.distance;
        Vec a={face.a.x,face.a.y,face.a.z},b={face.b.x,face.b.y,face.b.z},d={face.c.x,face.c.y,face.c.z};
        Vec geometric=unitOr(cross(b-a,d-a),{0,0,1});
        if (dot(geometric,direction)>0) geometric*=-1.f;
        Vec n=geometric;
        if (face.curve) {
            Position rounded=roundedNormal(s.curves[face.curve-1],{p.x,p.y,p.z},{n.x,n.y,n.z});
            n={rounded.x,rounded.y,rounded.z};
        }
        float footprint=c.perspective ? travelled/(float)c.scale : pixel;
        Material m=materialAt(s,face,p,n,footprint,!featured);
        Vec view=direction*-1.f;
        if (dot(n,view)<.02f && !m.leaf) n=unitOr(n+view*(.03f-dot(n,view)),geometric);
        float facing=clamped(dot(n,view));
        if (m.glass) {
            float reflect=fresnel(.05f,facing);
            if (mirrored) {
                Vec back=direction-n*(2*dot(direction,n)),image;
                Hit seen;
                if (cast(s,tree,nudge(p,geometric),back,300,ignore|IgnoreCanopy|IgnoreGlass,false,seen))
                    image=linear(s.faces[seen.face].color&0xffffff)*(s.ceilings ? .3f : .8f);
                else image=surrounding(s,back);
                light+=through*image*reflect;
            }
            through*=Vec{.93f,.96f,.955f}*(1-reflect);
            origin=nudge(p,geometric*-1.f);
            paned=true;
            continue;
        }
        if (m.mirror) {
            through*=m.colour;
            origin=nudge(p,geometric);direction=direction-n*(2*dot(direction,n));
            continue;
        }
        if (!featured) {
            Vec albedo=m.metal ? Vec{1,1,1} : m.colour;
            constexpr float floor=.03f;
            albedo={fmaxf(albedo.x,floor),fmaxf(albedo.y,floor),fmaxf(albedo.z,floor)};
            result.albedo=through*albedo;
            light=light*Vec{1/result.albedo.x,1/result.albedo.y,1/result.albedo.z};
            result.normal=n;result.place=c.perspective ? cameraPosition(c)+(p-cameraPosition(c)) : p;
            through={1/albedo.x,1/albedo.y,1/albedo.z};
            featured=true;
            beyond=s.indoors && !withinHome(s,p.x,p.y,p.z,.9f);
        }
        if (luminance(m.glow)>0) {
            if (mirrored || finish!=LightSurface) light+=through*m.glow;
            if (finish==LightSurface) break;
        }
        int zone=face.zone;
        if (bounce && featured && !mirrored) {
            if (!m.metal) m.shine=0;
            if (!m.metal && !m.leaf && hit.distance>1) {
                LightCell *cell=lightCell(s,p,geometric,zone,random(sampler));
                if (cell) {
                    unsigned count=__atomic_load_n(&cell->count,__ATOMIC_ACQUIRE);
                    if (count>=32 && random(sampler).a<.9f) {
                        light+=through*m.colour*Vec{cell->light[0],cell->light[1],cell->light[2]}*(1.f/count);
                        break;
                    }
                    visits[visited++]={cell,through*m.colour,light};
                }
            }
        }
        Incoming direct=directLight(s,tree,p,n,geometric,view,m,zone,ignore,bounce>0 && featured,sampler);
        Vec add=direct.shine;
        if (!m.metal) add+=direct.diffuse*m.colour;
        add*=through;
        if (bounce) {
            float value=luminance(add),most=s.light==Night ? 3.f : s.ceilings ? 4.f : 9.f;
            if (value>most) add*=most/value;
        }
        light+=add;
        if (bounce==bounces) break;
        Pair choice=random(sampler),r=random(sampler);
        if (m.metal) {
            Vec next=glossy(view,n,m.rough,r);
            if (dot(next,geometric)<=0) break;
            through*=m.colour*(1-fresnel(0,facing))+Vec{1,1,1}*fresnel(0,facing);
            direction=next;mirrored=m.rough<.4f;
        } else {
            float reflect=m.shine ? fresnel(m.shine,facing)*(1-.55f*m.rough) : 0;
            float chance=reflect>0 ? fminf(.85f,fmaxf(.12f,reflect)) : 0;
            if (choice.a<chance) {
                Vec next=glossy(view,n,m.rough,r);
                if (dot(next,geometric)<=0) break;
                through*=reflect/chance;
                if (!c.perspective && finish==WindowSurface) next.z=fabsf(next.z);
                direction=next;mirrored=true;
            } else {
                through*=m.colour*((1-reflect)/(1-chance));
                direction=hemisphere(n,r);
                if (dot(direction,geometric)<=0) {
                    if (!m.leaf) break;
                    geometric*=-1.f;
                }
                mirrored=false;
            }
        }
        const RoomLight *room=zone>0 && zone<=s.zones.count ? &s.zones[zone-1] : nullptr;
        portal=s.ceilings && room && room->enclosed && room->openingCount;
        origin=nudge(p,geometric);
        if (bounce>=2) {
            float keep=fmaxf(through.x*result.albedo.x,fmaxf(through.y*result.albedo.y,through.z*result.albedo.z));
            keep=fminf(.95f,fmaxf(.15f,keep));
            if (choice.b>keep) break;
            through*=1/keep;
        }
    }
    close();
    if (beyond) light*=.22f;
    float value=luminance(light),most=s.light==Night ? 60.f : 90.f;
    if (value>most) light*=most/value;
    result.light=light;
    return result;
}
