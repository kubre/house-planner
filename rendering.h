#pragma once

#include "planner.h"
#include "model.h"

struct Position {
    float x,y,z;
};

struct RoundSurface {
    Position center,core,curvature;
    float leanX,leanY;
};

struct FoliagePlane {
    Position across,up;
    float left,bottom;
    const unsigned char *pattern;
};

struct Triangle {
    Vertex a,b,c;
    int start,end,space,shaft;
    Color color;
    unsigned dim;
    double slope,depth;
    float change;
    Position normal;
    int curve,foliage;
};

struct Sample {
    float depth;
    int face;
    Color color;
};

inline float sampleColumn(int count,int index) {
    constexpr float eight[]={.3125f,.8125f,.0625f,.5625f,.9375f,.4375f,.6875f,.1875f};
    constexpr float four[]={.375f,.875f,.125f,.625f};
    return count==8 ? eight[index] : count==4 ? four[index] : count==2 ? (index ? .25f : .75f) : .5f;
}

struct LightSource {
    float x,y,z,power;
};

struct WindowLight {
    float center,radius,centerZ,halfHeight,transmission;
    int side;
};

struct RoomLight {
    int id,floor;
    float x,y,width,depth,base;
    WindowLight windows[5];
    int openingCount,firstLamp,count;
    bool enclosed;
    LightSetting lighting;
};

struct AmbientField {
    Records<unsigned char,1> density;
    int width,height,layers;
    float scale;
};

struct Sunlight {
    Records<float,1> depth;
    AmbientField ambient;
    Plan source;
    LightMode light;
    int size,level;
    bool furniture,openEntrance;
    float x,y,z,scale,sine,cosine,rise,run;
};

enum TraceLayer { VisibleLayer, ShaftLayer, CanopyLayer };

struct TraceFace {
    Position a,b,c;
    Color color;
    int zone,curve,leaf;
    TraceLayer layer;
};

struct TraceLeaf {
    Position center,across,up;
    const unsigned char *pattern;
};

struct TraceCamera {
    double x,y,z,sine,cosine,rise,run,scale,offsetX,offsetY;
    bool perspective;
};

struct TraceScene {
    Records<TraceFace> faces;
    Records<RoundSurface> curves;
    Records<TraceLeaf> leaves;
    Records<RoomLight> zones;
    Records<LightSource> lamps;
    Records<Rect> shafts;
    TraceCamera camera;
    LightMode light;
    LightSource porch;
    Position sun;
    double ground,floor;
    int width,height;
    bool ceilings,indoors,overhead;
    int movers,ambientFloor;
    const Plan *plan;
    const AmbientField *ambient;
};

struct Scene {
    Sample *samples;
    unsigned *image;
    int left,top,width,height,stride;
    int sampleCount,capacity;
    int space;
    int horizon;
    bool editing;
    int editingZone;
    double ratioX,ratioY;
    double sine,cosine,rise,run;
    double centerX,centerY,centerZ;
    double scale,offsetX,offsetY;
    double x,y,z,u,v;
    bool perspective;
    bool following;
    bool shaft;
    double eyeX,eyeY;
    unsigned finish;
    int curve;
    Records<RoundSurface> curves;
    Records<FoliagePlane> foliage;
    Records<Triangle> triangles;
    Records<RoomLight> zones;
    Records<LightSource> lamps;
    LightMode light;
    Sunlight sun;
    bool casting;
    bool fillAmbient;
    LightSource porch;
    bool recording,furnishing,overhead;
    TraceLayer layer;
};

void prepareAmbient(AmbientField &field,double width,double depth);
void fillBlock(AmbientField &field,double x,double y,double z,double w,double d,double h);
void diffuseAmbient(AmbientField &field);
float ambientShade(const AmbientField &field,Position p,Position n);
void illuminate(const Scene &scene,int start,int end);
float floorSunlight(const Sunlight &sun,float x,float y);

Position roundedNormal(const RoundSurface &shape,Position p,Position face);
int variation(unsigned finish,Position pos,const RoomLight *room);
float noise(float x,float y);
bool traceScene(TraceScene &source,double preview);
bool liveScene(TraceScene &source,cairo_surface_t *out,Rect area);
void releaseStages();
int livePick(const TraceScene &s,double x,double y,Position &place);
bool drawTrace(cairo_surface_t *out,Rect area);
void stopTrace();
unsigned long long traceKey();
int traceVersion(bool &finished);
bool simulatesLight();
bool quickFloor(const Plan &plan,int level,cairo_surface_t *out,Rect frame,Point origin,double scale,bool rough);
bool recordFloor(const Plan &plan,int level,cairo_surface_t *out,Rect frame,Point origin,double scale);
void releaseFloorPictures();
extern int pictureSamples;
bool tracePicture(TraceScene &source,cairo_surface_t *out,Rect area,int samples);
