#pragma once

#include "planner.h"
#include "model.h"

struct Vertex {
    double x,y,z;
};

struct Sample {
    float depth;
    int space;
};

struct LightSource {
    float x,y,z,power;
};

struct WindowLight {
    float center,radius,sill,head,transmission,pane;
};

struct RoomLight {
    int id;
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
    int size;
    float x,y,z,scale,sine,cosine,rise,run;
};

struct Scene {
    Sample *samples;
    unsigned *image;
    int left,top,width,height,stride;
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
    Vertex aperture[4];
    double eyeX,eyeY;
    unsigned finish;
    Records<RoomLight> zones;
    Records<LightSource> lamps;
    LightMode light;
    Sunlight sun;
    bool casting;
    LightSource porch;
};

void illuminate(const Scene &scene);
