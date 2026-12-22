#pragma once

#include "rendering.h"

struct Vec {
    float x,y,z;
};

inline Vec operator+(Vec a,Vec b) {return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vec operator-(Vec a,Vec b) {return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Vec operator*(Vec a,Vec b) {return {a.x*b.x,a.y*b.y,a.z*b.z};}
inline Vec operator*(Vec a,float f) {return {a.x*f,a.y*f,a.z*f};}
inline void operator+=(Vec &a,Vec b) {a=a+b;}
inline void operator*=(Vec &a,Vec b) {a=a*b;}
inline void operator*=(Vec &a,float f) {a=a*f;}
inline float dot(Vec a,Vec b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec cross(Vec a,Vec b) {return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float length(Vec a) {return sqrtf(dot(a,a));}
inline Vec normalized(Vec a) {return a*(1/length(a));}
inline Vec unitOr(Vec a,Vec other) {
    float size=dot(a,a);
    return size>1e-12f ? a*(1/sqrtf(size)) : other;
}
inline float luminance(Vec a) {return .2126f*a.x+.7152f*a.y+.0722f*a.z;}
inline Vec cameraPosition(const TraceCamera &c) {return {(float)c.x,(float)c.y,(float)c.z};}

typedef float Lanes __attribute__((vector_size(16)));
typedef int LaneMask __attribute__((vector_size(16)));

struct TraceNode {
    Lanes low[3],high[3];
    int child[4];
};

struct TracePack {
    Lanes origin[3],across[3],up[3];
    int face[4];
};

struct TraceTree {
    Records<TraceNode,1> nodes;
    Records<TracePack,1> packs;
    Records<unsigned char,1> kinds;
};

struct TraceSample {
    Vec light,albedo,normal,place;
    float shade;
    bool background,sky;
};

void clearLightCache();
void findCamera(TraceScene &scene);
void buildTree(const TraceScene &scene,TraceTree &tree,int first,int count);
TraceSample samplePixel(const TraceScene &scene,const TraceTree &tree,int x,int y,int index);
Vec toneMap(Vec c);
float encode(float value);
