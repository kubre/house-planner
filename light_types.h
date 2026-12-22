#pragma once

#ifdef __METAL_VERSION__
#define LOCAL thread
#define SHARED device
#define TABLE constant
#else
#define LOCAL
#define SHARED
#define TABLE static constexpr
#endif

enum SurfaceFinish : unsigned {
    PlainSurface, OakSurface, StoneSurface, ChipSurface, FabricSurface, TimberSurface,
    LightSurface, GlassSurface, GrassSurface, MarbleSurface, BrickSurface, JadeSurface, ClaySurface, NavySurface, MirrorSurface, AshlarSurface, TileRoofAlongX, TileRoofAlongY, ZincRoofAlongX, ZincRoofAlongY, SlatSurface,
    WindowSurface, FrostedSurface, SteelSurface, PolishedSurface, GlazedSurface, EnamelSurface, LeafSurface, PlasterSurface, RoadSurface
};

enum LightSetting : unsigned char { NormalLight, DimLight, BrightLight, LightsOff, lightSettingCount };
enum LightMode { Daylight, Sunset, Night, lightCount };

TABLE int foliageWidth=192;

struct Position {
    float x,y,z;
};

struct RoundSurface {
    Position center,core,curvature;
    float leanX,leanY;
};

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

enum TraceLayer { VisibleLayer, ShaftLayer, CanopyLayer };

struct TraceFace {
    Position a,b,c;
    unsigned color;
    int zone,curve,leaf;
    TraceLayer layer;
};

struct TraceLeaf {
    Position center,across,up;
    int pattern;
};

struct TraceShaft {
    float x,y,width,depth;
};
