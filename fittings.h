#pragma once

#include "plan.h"

constexpr double mm(double value) { return value/304.8; }
constexpr double insideWall=mm(57.5);
constexpr double personRadius=mm(230);
constexpr double storeyHeight=10;
constexpr double plotWallHeight=mm(1450),plotWallThickness=mm(150);

struct StairRun {
    bool folded;
    int risers;
    double width,depth,flight,nearY,farY,tread,rise;
    bool rightFirst;
    Rect clear;
};

inline StairRun stairRun(double w,double d,StairForm form=AutomaticStair,Rect clear={}) {
    bool folded=form==AutomaticStair ? w>=5.5 && d>=7.5 : form!=StraightStair;
    int count=folded ? 9 : 17;
    if (!clear.w) clear=inset({0,0,w,d},insideWall);
    double minimum=folded ? limit(clear.w*.5,mm(780),mm(860)) : mm(860);
    double landing=limit((clear.h-mm(250)*(count-1))*.5,minimum,mm(950));
    double nearY=bottom(clear)-fmin(clear.h*.34,landing);
    double farY=clear.y+fmin(clear.h*.30,landing);
    double tread=fmax(.01,nearY-farY)/(count-1);
    return {folded,count,w,d,folded ? clear.w*.5 : clear.w,nearY,farY,tread,
            storeyHeight/(folded ? 2*count : count),form==RightFlight,clear};
}

inline StairRun stairRun(const Space &s) {
    Rect r=s.bounds;
    return roomTurn(s)%2 ? stairRun(r.h,r.w,s.stair) : stairRun(r.w,r.h,s.stair);
}

StairRun stairRun(const Plan &plan,const Space &s);

struct Materials {
    const char *name;
    unsigned cabinet, surface, textile, accent, hardware, wall, tiles;
};

extern const Materials materials[paletteCount];
extern const char *const styleNames[paletteCount];
InteriorStyle roomStyle(const Decor &decor);
InteriorStyle styleChoice(Kind kind,Palette palette);
void applyStyle(Decor &decor,Kind kind,InteriorStyle style);
void styleRoom(Space &room,Palette palette);
void styleHome(Plan &plan,Palette palette);
void matchHomeStyle(Plan &plan,int id);
extern const unsigned paintColors[paintCount];
extern const unsigned floorColors[flooringCount];
unsigned worktopColor(WorkSurface surface,Palette palette);
unsigned tileColor(WallTile tile,Palette palette);
unsigned hardwareColor(Hardware metal,Palette palette);
unsigned wallPaint(const Space &space);
unsigned wallColor(const Space &space,WallFinish finish);
unsigned floorMaterial(const Space &space);
bool tiledFloor(Kind kind, Flooring floor);

enum Collection : unsigned char { Sleeping, Seating, DiningRoom, Work, Accents, Fitness, Plants, Patio, Appliances, Vehicles, Rooftop, collectionCount };

struct Product {
    const char *name;
    double width,depth;
    Collection group;
};

const Product &product(Article article);
const char *articleName(Article article);
struct ItemSize {
    double width,depth;
};

inline ItemSize standardSize(Article type) {
    const Product &p=product(type);
    return {p.width,p.depth};
}

struct SizeLimits {
    ItemSize minimum,maximum;
    bool accepts(ItemSize size) const {
        return maximum.width>0 && size.width>=minimum.width-epsilon && size.width<=maximum.width+epsilon &&
               size.depth>=minimum.depth-epsilon && size.depth<=maximum.depth+epsilon;
    }
};

SizeLimits sizeLimits(Article type);
void productPlan(Article article,const Materials &materials,ItemSize size);

struct Fitting {
    Article article;
    Rect bounds;
    int turn;
    Palette colour=paletteCount;
};

inline ItemSize itemSize(const Fitting &piece) {
    Rect r=piece.bounds;
    return piece.turn%2 ? ItemSize{r.h,r.w} : ItemSize{r.w,r.h};
}

struct Fittings {
    Fitting pieces[pieceLimit];
    int count;
    Configuration layout;
    bool restored=false;
    Rect clear={};
};

inline bool movableFixture(Article article) {
    return article==IslandUnit || article==Refrigerator || article==ToiletBowl || article==Basin ||
           article==ShowerBase || article==BathBody;
}

Placement placement(const Fitting &piece,Rect clear);
Rect placedBounds(const Placement &p,double width,double depth,double w,double d);
bool positionFixture(Decor &style,const Fittings &set,int index,Point target,double w,double d);
void arrangeFurniture(Fittings &set,Kind kind,double width,double depth);
void individualFittings(Fittings &set,const Decor &decor,double w,double d);
void storeFurniture(Decor &decor,const Fittings &set,double w,double d);
bool furnitureFits(const Plan &plan,const Space &room);
bool refitFurniture(Plan &plan,int index);
bool fitsFurniture(const Fittings &set,int index,Rect bounds,double width,double depth);
int overlappedPiece(const Fittings &set,int index,Rect bounds);
bool placeFurniture(Fittings &set,int index,Article article,int turn,Point center,double w,double d,bool findSpace,const Rect *avoid=nullptr,ItemSize size={});

struct Clearance {
    double gap,axis;
};

struct WallFaces {
    double depth[4];
};

WallFaces wallFaces(const Plan &plan,const Space &room);
void wallSpans(const Plan &plan,const Space &room,const Opening *entry,RoomWall *walls,bool insideDoors);
void fitWindows(const Space &room,RoomWall *walls,const Fittings &furniture);
Rect clearInside(const Plan &plan,const Space &room);
Rect localInterior(const Plan &plan,const Space &room);
void clearances(const Space &s,const Fittings &set,int index,Clearance *output);

struct Worktop {
    Rect sink,hob;
};

Worktop appliances(Configuration layout,double width,const Decor &decor);
Rect sinkBowl(Rect sink,SinkType type,bool rightSide,int index);

struct Choice {
    Configuration configuration;
    const char *name;
    double width,depth;
};

const Choice *choices(Kind kind, int &count);
const Choice &configurationChoice(Configuration setting);
bool configurationFits(Configuration layout, double width, double depth);
inline bool configurationFits(Configuration layout,Rect room) {
    return configurationFits(layout,room.w,room.h) || configurationFits(layout,room.h,room.w);
}
bool configurationFor(Kind kind,Configuration setting);
const char *configurationName(Configuration setting);
Rect turnBounds(Rect room,Rect piece,int turn);
Point localPoint(Rect room,Point point,int turn);
Fittings fittings(Kind kind,const Decor &decor,double width,double depth);
Fittings roomFittings(const Plan &plan,const Space &s,const Decor *original=nullptr);
struct RoomUse {
    char text[64];
    bool good;
};

RoomUse roomUse(const Plan &plan,const Space &room);
inline bool hasFittings(Kind kind) { return kind==Kitchen || kind==Bath; }
inline CeilingLamp ceilingLamp(const Space &space) {
    if (space.decor.lamp!=AutoLamp) return space.decor.lamp;
    return space.kind==Dining || space.kind==Hall ? WovenShade : Downlights;
}
inline bool movableRoom(Kind kind) { return kind!=Stairs && !hasFittings(kind); }
inline bool solidArticle(Article article) {
    return article!=Drain && article!=ShowerBase && article!=WovenRug && article!=ExerciseMat;
}
