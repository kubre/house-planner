#pragma once

#include "trace.h"

enum RayFilter {IgnoreLeaves=1,IgnoreShaft=2,IgnoreCanopy=4,IgnoreGlass=8,IgnoreLights=16};

struct Hit {
    float distance,u,v;
    int face;
};

struct Pair {
    float a,b;
};

struct Sampler {
    unsigned index,seed;
    int dimension;
};

struct Climate {
    Vec sun,zenith,horizon,ground;
};

struct Material {
    Vec colour,glow;
    float rough,shine;
    bool metal,mirror,glass,leaf;
};

struct Incoming {
    Vec diffuse,shine;
};

struct ProbeGrid {
    Vec start,step;
    int wide,deep,high,first,count;
};

struct Probe {
    Vec light[6];
    float reach[6],sky,weight;
};

struct LightStage {
    unsigned long long content,lighting;
    Plan plan;
    TraceTree tree,moving;
    Records<ProbeGrid,1> grids;
    Records<Probe,1> probes,next;
    int used,progress;
};

enum LightSelection {EveryLight,OneLight,RoomLights};

inline float clamped(float x) {return x<0 ? 0 : x>1 ? 1 : x;}

const Climate &climateOf(const TraceScene &s);
bool cast(const TraceScene &s,const TraceTree &tree,Vec origin,Vec direction,float limit,int ignore,bool any,Hit &hit);
Vec linear(Color c);
Vec skyPicture(const TraceScene &s,Vec d,bool direct);
Vec studioLight(const TraceScene &s,Vec d);
float studioShare(const TraceScene &s,Vec d);
Vec surrounding(const TraceScene &s,Vec d);
Material materialAt(const TraceScene &s,const TraceFace &face,Vec p,Vec &n,float footprint,bool detail);
float fresnel(float base,float cosine);
float specular(Vec view,Vec light,Vec n,float rough,float base);
Vec nudge(Vec p,Vec normal);
Incoming directLight(const TraceScene &s,const TraceTree &tree,Vec p,Vec n,Vec geometric,Vec view,const Material &m,int zone,int ignore,LightSelection selection,Sampler &sampler);
bool throughShaft(const TraceScene &s,Vec origin,Vec direction);
bool withinHome(const TraceScene &s,float x,float y,float z,float margin);
LightStage &lightStage(const TraceScene &s,unsigned long long content,unsigned long long lighting,int least,void (*share)(int,int,void (*)(int,int)));
TraceSample livePixel(const TraceScene &s,const LightStage &stage,float x,float y);
void cameraRay(const TraceCamera &c,float x,float y,Vec &origin,Vec &direction);
