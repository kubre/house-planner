#pragma once

#include "planner.h"
#include "model.h"

struct Position {
    float x,y,z;
};

struct Triangle {
    Vertex a,b,c;
    int start,end,space,shaft;
    Color color;
    unsigned dim;
    double slope,depth;
    float change;
    Position normal;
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
    float center,radius,centerZ,transmission;
};

struct RoomLight {
    int id,floor;
    float x,y,width,depth,base;
    WindowLight windows[4];
    int firstLamp,count;
    bool enclosed;
    LightSetting lighting;
};

struct Sunlight {
    Records<float,1> depth;
    Plan source;
    LightMode light;
    int size,level;
    bool furniture;
    float x,y,z,scale,sine,cosine,rise,run;
};

struct Scene {
    Sample *samples;
    unsigned *image;
    int left,top,width,height,stride;
    int sampleCount,capacity;
    int space;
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
    Records<Triangle> triangles;
    Records<RoomLight> zones;
    Records<LightSource> lamps;
    LightMode light;
    Sunlight sun;
    bool casting;
    LightSource porch;
};

void illuminate(const Scene &scene,int start,int end);
