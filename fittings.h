#pragma once

#include "plan.h"

constexpr double mm(double value) { return value/304.8; }
constexpr double insideWall=.17;

struct Materials {
    const char *name;
    unsigned cabinet, surface, textile, accent, hardware, wall, tiles;
};

extern const Materials materials[paletteCount];
extern const unsigned paintColors[paintCount];
extern const unsigned floorColors[flooringCount];
unsigned wallPaint(const Space &space);
unsigned floorMaterial(const Space &space);
bool tiledFloor(Kind kind, Flooring floor);

enum Article {
    KitchenUnit, SideUnit, IslandUnit, Refrigerator, ToiletBowl, Basin, ShowerBase, BathBody, Drain
};

struct Fitting {
    Article article;
    Rect bounds;
    int turn;
};

struct Fittings {
    Fitting pieces[20];
    int count;
    Configuration layout;
};

struct Worktop {
    Rect sink,hob;
};

Worktop appliances(Configuration layout,double width);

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
Fittings fittings(Kind kind,Decor decor,double width,double depth);
inline bool hasFittings(Kind kind) { return kind==Kitchen || kind==Bath; }
inline bool solidArticle(Article article) { return article!=Drain && article!=ShowerBase; }
