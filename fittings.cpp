#include "fittings.h"

const Materials materials[paletteCount]={
    {"White oak",0xc69260,0xfff9ec,0xece1cd,0x9c593d,0x574c42,0xfff9eb,0xe6e4d9},
    {"Sage",0x799987,0xfffaf3,0xcdd6ba,0x29594a,0xbf9661,0xf4f6e8,0xc1d6c7},
    {"Indigo",0x34486b,0xe4eaec,0xb2c8d8,0x2a4066,0xe2b16c,0xf1f4f5,0xc8d7e6},
    {"Clay",0xba7057,0xf6e7d3,0xe0ad8f,0x944432,0x614840,0xfff0e4,0xe6c5af},
    {"Walnut",0x835437,0xe5d4bb,0xbe9c78,0x69503f,0xd7b06c,0xfff5e5,0xd8c3ab},
    {"Charcoal",0x414b50,0xbbc6c6,0x889799,0x39464b,0xd4d6d1,0xe8eeec,0xbfcaca}
};
const unsigned paintColors[paintCount]={0,0xfdfdf8,0xefe2cb,0xc3d6c7,0xc3d6e3,0xe8c5bb};
const unsigned floorColors[flooringCount]={0,0xe3bd8e,0x995f3f,0xd4cbba,0xedece8,0xd6dad4};

unsigned wallPaint(const Space &s) {
    return s.decor.paint==StandardPaint ? materials[s.decor.palette].wall : paintColors[s.decor.paint];
}

unsigned floorMaterial(const Space &s) {
    if (s.decor.floor!=StandardFloor) return floorColors[s.decor.floor];
    if (s.kind==Parking) return 0xc9cfce;
    if (s.kind==Garden) return 0x9ec17f;
    if (s.kind==Kitchen || s.kind==Bath) return materials[s.decor.palette].tiles;
    if (s.kind==Balcony || s.kind==Utility) return 0xe1dfd3;
    return 0xedd5b0;
}

bool tiledFloor(Kind kind, Flooring floor) {
    if (floor!=StandardFloor) return floor!=LightOak && floor!=DarkOak;
    return kind==Kitchen || kind==Bath || kind==Parking || kind==Utility || kind==Balcony;
}

static constexpr Choice kitchens[]={
    {Automatic,"Auto",0,0},
    {OneWall,"Straight",6,5},
    {CornerKitchen,"L-shape",8.5,7.5},
    {Parallel,"Galley",7,8},
    {ThreeWalls,"U-shape",9.5,8},
    {Island,"Island",11.5,11}
};

static constexpr Choice bathrooms[]={
    {Automatic,"Auto",0,0},
    {Shower,"Shower",4.5,7.25},
    {BathTub,"Bathtub",6.1,7.25},
    {WetRoom,"Wet room",3.5,5},
    {ToiletOnly,"WC only",3.5,5}
};

const Choice *choices(Kind kind,int &count) {
    if (kind==Kitchen) {count=sizeof(kitchens)/sizeof(*kitchens);return kitchens;}
    if (kind==Bath) {count=sizeof(bathrooms)/sizeof(*bathrooms);return bathrooms;}
    count=0;
    return nullptr;
}

bool configurationFor(Kind kind,Configuration setting) {
    if (setting==Automatic) return true;
    int count=0;
    const Choice *options=choices(kind,count);
    for (int i=0;i<count;++i) if (options[i].configuration==setting) return true;
    return false;
}

const Choice &configurationChoice(Configuration setting) {
    if (setting==Automatic) return kitchens[0];
    if (setting<=ThreeWalls) {
        for (const Choice &c:kitchens) if (setting==c.configuration) return c;
    } else {
        for (const Choice &c:bathrooms) if (setting==c.configuration) return c;
    }
    return kitchens[0];
}

const char *configurationName(Configuration setting) { return configurationChoice(setting).name; }

bool configurationFits(Configuration layout,double width,double depth) {
    const Choice &c=configurationChoice(layout);
    return width>=c.width-epsilon && depth>=c.depth-epsilon;
}

Rect turnBounds(Rect room,Rect r,int turn) {
    switch (turn) {
        case 1: return {right(room)-bottom(r),room.y+r.x,r.h,r.w};
        case 2: return {right(room)-right(r),bottom(room)-bottom(r),r.w,r.h};
        case 3: return {room.x+r.y,bottom(room)-right(r),r.h,r.w};
        default: return {room.x+r.x,room.y+r.y,r.w,r.h};
    }
}

Point localPoint(Rect r,Point p,int turn) {
    switch (turn) {
        case 1: return {p.y-r.y,right(r)-p.x};
        case 2: return {right(r)-p.x,bottom(r)-p.y};
        case 3: return {bottom(r)-p.y,p.x-r.x};
        default: return {p.x-r.x,p.y-r.y};
    }
}

static void add(Fittings &set,Article article,Rect bounds,int turn=0) {
    set.pieces[set.count++]={article,bounds,turn};
}

static void kitchen(Fittings &set,double w,double d) {
    const double side=insideWall,depth=mm(600);
    Configuration layout=set.layout;
    if (layout==Automatic) layout=configurationFits(CornerKitchen,w,d) ? CornerKitchen : OneWall;
    set.layout=layout;
    if (!configurationFits(OneWall,w,d)) return;
    bool corner=layout==CornerKitchen || layout==ThreeWalls;
    bool left=layout==ThreeWalls;
    bool tall=!corner && w>=9.5;
    double x=side+(tall ? mm(720) : 0);
    double width=left ? w-side-x : fmin(15,w-side-x);
    if (corner) x=w-side-width;
    else if (w>width+2*side+(tall ? mm(720) : 0)) x=(w-width+(tall ? mm(720) : 0))*.5;
    add(set,KitchenUnit,{x,side,width,depth});
    if (tall) add(set,Refrigerator,{x-mm(720),side,mm(710),mm(730)});
    if (corner) {
        double length=fmin(9,d-3.25-depth-side);
        double end=side+depth;
        bool refrigerator=length>4.6;
        add(set,SideUnit,{w-side-depth,end,depth,length-(refrigerator ? mm(730) : 0)},1);
        if (refrigerator) add(set,Refrigerator,{w-side-mm(730),end+length-mm(720),mm(730),mm(710)},1);
        if (left) add(set,SideUnit,{x,end,depth,length},3);
    } else if (layout==Parallel) {
        double length=fmin(10,w-side*2-3.48);
        add(set,SideUnit,{w-side-length,d-side-depth,length,depth},2);
    } else if (layout==Island) {
        double length=fmin(mm(2400),w-side*2-6),span=mm(850);
        add(set,IslandUnit,{(w-length)/2,(d+depth-span)/2,length,span},2);
    }
}

Worktop appliances(Configuration layout,double width) {
    double left=layout==ThreeWalls ? mm(660) : mm(110);
    double right=layout==CornerKitchen || layout==ThreeWalls ? mm(660) : mm(110);
    double space=width-left-right;
    double sink=fmin(mm(780),space*.4),hob=fmin(mm(760),space*.42);
    return {{left,mm(112),sink,mm(415)},{width-right-hob,mm(62),hob,mm(480)}};
}

static void bathroom(Fittings &set,Decor decor,double w,double d) {
    if (w<3.5-epsilon || d<5-epsilon) return;
    const double side=insideWall;
    if (set.layout==Automatic) set.layout=configurationFits(Shower,w,d) ? Shower : WetRoom;
    if (set.layout==BathTub) add(set,BathBody,{side,side,mm(1700),mm(760)});
    if (set.layout==Shower) add(set,ShowerBase,{w-side-mm(900),side,mm(900),mm(900)});
    if (set.layout==WetRoom) add(set,Drain,{w-side-.87,side+.54,.38,.38});
    double bowl=decor.toilet==SquatPan ? mm(580) : mm(395);
    double length=decor.toilet==WallHung ? mm(560) : decor.toilet==SquatPan ? mm(610) : mm(700);
    double x=w-side-(w<5.15 ? 1.21 : 1.36)-bowl*.5;
    add(set,ToiletBowl,{x,d-side-length,bowl,length},2);
    if (w>=5.15 && w<7.9 && d>=9.1)
        add(set,Basin,{side,d*.49-mm(300),mm(440),mm(600)},3);
    else if (w>=5.15) add(set,Basin,{side,d-side-mm(470),fmin(mm(830),w-3.28),mm(470)},2);
    else if (set.layout==ToiletOnly || set.layout==WetRoom) add(set,Basin,{side,side,mm(440),mm(315)});
}

Fittings fittings(Kind kind,Decor decor,double width,double depth) {
    Fittings set;
    set.count=0;
    set.layout=configurationFits(decor.layout,width,depth) ? decor.layout : Automatic;
    if (kind==Kitchen) kitchen(set,width,depth);
    if (kind==Bath) bathroom(set,decor,width,depth);
    return set;
}
