#pragma once

#include "plan.h"

constexpr double mm(double value) { return value/304.8; }
constexpr double insideWall=.17;
constexpr double personRadius=mm(230);
constexpr double storeyHeight=10;

struct StairRun {
    bool folded;
    int risers;
    double width,depth,flight,nearY,farY,tread,rise;
};

inline StairRun stairRun(double w,double d) {
    bool folded=w>=5.5 && d>=7.5;
    int count=folded ? 9 : 17;
    double nearY=d-insideWall-fmin(d*.34,limit(d*.225,2.66,3));
    double farY=folded ? insideWall+fmin(d*.28,limit(d*.21,2.05,3)) : d-nearY;
    double tread=fmax(.01,nearY-farY)/(count-1);
    return {folded,count,w,d,folded ? w*.5 : w,nearY,farY,tread,storeyHeight/(folded ? 2*count : count)};
}

inline StairRun stairRun(const Space &s) {
    Rect r=s.bounds;
    return roomTurn(s)%2 ? stairRun(r.h,r.w) : stairRun(r.w,r.h);
}

struct Materials {
    const char *name;
    unsigned cabinet, surface, textile, accent, hardware, wall, tiles;
};

extern const Materials materials[paletteCount];
extern const char *const styleNames[paletteCount];
InteriorStyle roomStyle(const Decor &decor);
InteriorStyle styleChoice(Kind kind,Palette palette);
void applyStyle(Decor &decor,Kind kind,InteriorStyle style);
extern const unsigned paintColors[paintCount];
extern const unsigned floorColors[flooringCount];
unsigned worktopColor(WorkSurface surface,Palette palette);
unsigned tileColor(WallTile tile,Palette palette);
unsigned hardwareColor(Hardware metal,Palette palette);
unsigned wallPaint(const Space &space);
unsigned wallColor(const Space &space,WallFinish finish);
unsigned floorMaterial(const Space &space);
bool tiledFloor(Kind kind, Flooring floor);

enum Collection : unsigned char { Sleeping, Seating, DiningRoom, Work, Accents, Fitness, Plants, Patio, Appliances, Vehicles, collectionCount };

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
};

inline bool movableFixture(Article article) {
    return article==IslandUnit || article==Refrigerator || article==ToiletBowl || article==Basin ||
           article==ShowerBase || article==BathBody;
}

Placement placement(const Fitting &piece,double w,double d);
Rect placedBounds(const Placement &p,double width,double depth,double w,double d);
bool positionFixture(Decor &style,const Fittings &set,int index,Point target,double w,double d);
void arrangeFurniture(Fittings &set,Kind kind,double width,double depth);
void individualFittings(Fittings &set,const Decor &decor,double w,double d);
void storeFurniture(Decor &decor,const Fittings &set,double w,double d);
bool furnitureFits(const Space &room);
bool fitsFurniture(const Fittings &set,int index,Rect bounds,double width,double depth);
bool placeFurniture(Fittings &set,int index,Article article,int turn,Point center,double w,double d,bool findSpace,const Rect *avoid=nullptr,ItemSize size={});

struct Clearance {
    double gap,axis;
};

inline Rect clearInside(const Space &s) {
    return enclosed(s.kind) || deck(s.kind) ? inset(s.bounds,insideWall) : s.bounds;
}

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
inline Fittings roomFittings(const Space &s) {
    int turn=roomTurn(s);
    double w=turn%2 ? s.bounds.h : s.bounds.w;
    double d=turn%2 ? s.bounds.w : s.bounds.h;
    return fittings(s.kind,s.decor,w,d);
}
inline bool hasFittings(Kind kind) { return kind==Kitchen || kind==Bath; }
inline bool movableRoom(Kind kind) { return kind!=Stairs && !hasFittings(kind); }
inline bool solidArticle(Article article) {
    return article!=Drain && article!=ShowerBase && article!=WovenRug && article!=ExerciseMat;
}
