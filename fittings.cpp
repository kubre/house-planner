#include "fittings.h"

const Materials materials[paletteCount]={
    {"White oak",0xc69260,0xfff9ec,0xece1cd,0x9c593d,0x574c42,0xfff9eb,0xe6e4d9},
    {"Sage",0x799987,0xfffaf3,0xcdd6ba,0x29594a,0xbf9661,0xf4f6e8,0xc1d6c7},
    {"Indigo",0x34486b,0xe4eaec,0xb2c8d8,0x2a4066,0xe2b16c,0xf1f4f5,0xc8d7e6},
    {"Clay",0xba7057,0xf6e7d3,0xe0ad8f,0x944432,0x614840,0xfff0e4,0xe6c5af},
    {"Walnut",0x835437,0xe5d4bb,0xbe9c78,0x69503f,0xd7b06c,0xfff5e5,0xd8c3ab},
    {"Charcoal",0x414b50,0xbbc6c6,0x889799,0x39464b,0xd4d6d1,0xe8eeec,0xbfcaca}
};
const char *const styleNames[paletteCount]={"Pale oak","Sage & brass","Deep blue","Terracotta","Walnut","Graphite"};

InteriorStyle roomStyle(const Decor &d) {
    WallFinish feature=RoomPaint;
    for (WallFinish finish:d.finishes) if (!feature) feature=finish;
    return {d.palette,d.floor,d.paint,d.front,d.worktop,d.tile,d.metal,d.basin,d.mirror,feature};
}

InteriorStyle styleChoice(Kind kind,Palette palette) {
    constexpr InteriorStyle styles[paletteCount]={
        {Natural,LightOak,Chalk,SlabFront,QuartzTop,MarbleTile,Chrome,Vanity,RoundMirror,OakSlats},
        {Sage,LightOak,Sand,ShakerFront,QuartzTop,JadeTile,Brass,Vessel,ArchMirror,MossPaint},
        {Indigo,DarkOak,Mist,FlutedFront,QuartzTop,MarbleTile,Brass,Vanity,RoundMirror,OceanPaint},
        {Terracotta,Terrazzo,Rose,Handleless,TerrazzoTop,ClayTile,MattBlack,Pedestal,ArchMirror,ClayPaint},
        {Walnut,DarkOak,Sand,FlutedFront,GraniteTop,NavyTile,Brass,Vessel,RectangularMirror,OakSlats},
        {Graphite,Limestone,Chalk,Handleless,WoodTop,MatchingTile,MattBlack,Vanity,RectangularMirror,LimestoneWall}
    };
    InteriorStyle style=styles[palette];
    if (kind==Bath || kind==Utility) {
        constexpr Flooring floors[]={Limestone,Marble,Terrazzo,Limestone,Marble,Terrazzo};
        style.floor=floors[palette];
        if (palette==Indigo) style.tile=NavyTile;
    }
    return style;
}

void applyStyle(Decor &d,Kind kind,InteriorStyle style) {
    d.palette=style.palette;
    d.floor=style.floor;
    d.paint=style.paint;
    for (WallFinish &finish:d.finishes) if (finish && style.feature) finish=style.feature;
    if (!hasFittings(kind)) return;
    d.worktop=style.worktop;
    d.tile=style.tile;
    d.metal=style.metal;
    if (kind==Kitchen) d.front=style.front;
    else {d.basin=style.basin;d.mirror=style.mirror;}
}

void styleRoom(Space &room,Palette palette) {
    applyStyle(room.decor,room.kind,styleChoice(room.kind,palette));
    for (int i=0;i<room.decor.count;++i) room.decor.pieces[i].colour=paletteCount;
}

void styleHome(Plan &plan,Palette palette) {
    for (int i=0;i<plan.spaces.count;++i) {
        Space &room=plan.spaces[i];
        if (enclosed(room.kind) && room.kind!=Stairs) styleRoom(room,palette);
    }
}

void matchHomeStyle(Plan &plan,int id) {
    int index=findSpace(plan,id);
    if (index<0 || !enclosed(plan.spaces[index].kind) || plan.spaces[index].kind==Stairs) return;
    Space &room=plan.spaces[index];
    double uses[paletteCount]={};
    int common=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &other=plan.spaces[i];
        if (i==index || !enclosed(other.kind) || other.kind==Stairs || !other.decor.floor) continue;
        uses[other.decor.palette]+=other.kind==room.kind ? spaceLimit : 1;
        if (uses[other.decor.palette]>uses[common]) common=other.decor.palette;
    }
    if (uses[common]) styleRoom(room,(Palette)common);
}

const unsigned paintColors[paintCount]={0,0xfdfdf8,0xefe2cb,0xc3d6c7,0xc3d6e3,0xe8c5bb};
const unsigned floorColors[flooringCount]={0,0xe3bd8e,0x995f3f,0xd4cbba,0xedece8,0xd6dad4};

unsigned worktopColor(WorkSurface surface,Palette palette) {
    constexpr unsigned colors[]={0,0xfffdf6,0x364146,0xc68c55,0xe1d4c3};
    return surface==MatchingTop ? materials[palette].surface : colors[surface];
}

unsigned tileColor(WallTile tile,Palette palette) {
    constexpr unsigned colors[]={0,0x387b6e,0xe9e8e3,0xbc674b,0x294a65};
    return tile==MatchingTile ? materials[palette].tiles : colors[tile];
}

unsigned hardwareColor(Hardware metal,Palette palette) {
    constexpr unsigned colors[]={0,0xc7d3d3,0xd9a354,0x273033};
    return metal==MatchingMetal ? materials[palette].hardware : colors[metal];
}

unsigned wallPaint(const Space &s) {
    return s.decor.paint==StandardPaint ? materials[s.decor.palette].wall : paintColors[s.decor.paint];
}

unsigned wallColor(const Space &space,WallFinish finish) {
    constexpr unsigned colors[]={0,0x597565,0x365972,0xc37558,0xbf895c,0xe3d4bd};
    return finish==RoomPaint ? wallPaint(space) : colors[finish];
}

unsigned floorMaterial(const Space &s) {
    if (s.decor.floor!=StandardFloor) return floorColors[s.decor.floor];
    if (s.kind==Parking) return 0xc9cfce;
    if (s.kind==Garden) return 0x9ec17f;
    if (s.kind==Kitchen || s.kind==Bath) return materials[s.decor.palette].tiles;
    if (deck(s.kind) || s.kind==Utility) return 0xe1dfd3;
    return 0xedd5b0;
}

bool tiledFloor(Kind kind, Flooring floor) {
    if (floor!=StandardFloor) return floor!=LightOak && floor!=DarkOak;
    return kind==Kitchen || kind==Bath || kind==Parking || kind==Utility || deck(kind);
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

static constexpr Choice beds[]={
    {Automatic,"Auto",0,0},{SingleBed,"Single",5.25,8},{TwinBeds,"Twin",9.5,9.5},
    {DoubleBed,"Double",7,8},{QueenBed,"Queen",9,9.5},{KingBed,"King",10,10}
};
static constexpr Choice seating[]={
    {Automatic,"Auto",0,0},{Loveseat,"Two seats",8,10},{ThreeSeat,"Sofa",10,11},
    {Sectional,"Lounge",12,12},{Conversation,"Salon",12,14},{Cinema,"Cinema",13,15}
};
static constexpr Choice meals[]={
    {Automatic,"Auto",0,0},{Breakfast,"Two seats",5,6},{FamilyTable,"Four seats",7,7},
    {LargeTable,"Six seats",9,8},{RoundTable,"Round",8.25,8}
};
static constexpr Choice studies[]={
    {Automatic,"Auto",0,0},{StudyDesk,"Desk",5,6},{DoubleDesk,"Two desks",10,7},
    {ReadingRoom,"Library",7,7},{MusicStudio,"Piano",7,7}
};
static constexpr Choice workouts[]={
    {Automatic,"Auto",0,0},{WeightRoom,"Weights",8,9},{CardioRoom,"Cardio",8,11},
    {YogaRoom,"Yoga",5,7},{MixedGym,"Full gym",12,13}
};
static constexpr Choice gardens[]={
    {Automatic,"Auto",0,0},{Lawn,"Lawn",0,0},{Orchard,"Orchard",9,10},
    {FlowerGarden,"Flowers",6,7},{VegetableGarden,"Kitchen plot",7.5,9},{GardenPatio,"Patio",10,11}
};
static constexpr Choice terraces[]={
    {Automatic,"Auto",0,0},{Planters,"Planters",3,3},{Bistro,"Bistro",6,7},
    {SunDeck,"Sun deck",8,9},{RoofGarden,"Garden",8,8},{OutdoorDining,"Dining",9,8}
};
static constexpr Choice parking[]={
    {Automatic,"Auto",0,0},{OneCar,"One car",8,15},{TwoCars,"Two cars",18,15},
    {CarAndBike,"Car + bike",12,15},{Unfurnished,"Empty",0,0}
};
static constexpr Choice utility[]={
    {Automatic,"Auto",0,0},{Laundry,"Washer",3,5},{WashAndDry,"Wash + dry",5,5},
    {Storage,"Storage",5,4},{Unfurnished,"Empty",0,0}
};

template<int n>
static const Choice *list(const Choice (&items)[n],int &count) {
    count=n;
    return items;
}

const Choice *choices(Kind kind,int &count) {
    switch (kind) {
        case Kitchen: return list(kitchens,count);
        case Bath: return list(bathrooms,count);
        case Bedroom: return list(beds,count);
        case Hall: return list(seating,count);
        case Dining: return list(meals,count);
        case Office: return list(studies,count);
        case Gym: return list(workouts,count);
        case Garden: return list(gardens,count);
        case Balcony: case Terrace: return list(terraces,count);
        case Parking: return list(parking,count);
        case Utility: return list(utility,count);
        default: count=0;return nullptr;
    }
}

bool configurationFor(Kind kind,Configuration setting) {
    if (setting==Automatic) return true;
    if (setting==Unfurnished || setting==Individual) return movableRoom(kind);
    int count=0;
    const Choice *options=choices(kind,count);
    for (int i=1;i<count;++i) if (options[i].configuration==setting) return true;
    return false;
}

const Choice &configurationChoice(Configuration setting) {
    if (setting==Automatic) return kitchens[0];
    if (setting<=ThreeWalls) {
        for (const Choice &c:kitchens) if (setting==c.configuration) return c;
    }
    if (setting<=ToiletOnly) return bathrooms[setting-Shower+1];
    if (setting<=KingBed) return beds[setting-SingleBed+1];
    if (setting<=Cinema) return seating[setting-Loveseat+1];
    if (setting<=RoundTable) return meals[setting-Breakfast+1];
    if (setting<=MusicStudio) return studies[setting-StudyDesk+1];
    if (setting<=MixedGym) return workouts[setting-WeightRoom+1];
    if (setting<=GardenPatio) return gardens[setting-Lawn+1];
    if (setting<=OutdoorDining) return terraces[setting-Planters+1];
    if (setting<=CarAndBike) return parking[setting-OneCar+1];
    if (setting<=Unfurnished) return utility[setting-Laundry+1];
    static constexpr Choice individual={Individual,"Custom",0,0};
    if (setting==Individual) return individual;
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

Worktop appliances(Configuration layout,double width,const Decor &decor) {
    bool sinkRight=decor.sinkRight;
    double left=layout==ThreeWalls ? mm(660) : mm(110);
    double right=layout==CornerKitchen || layout==ThreeWalls ? mm(660) : mm(110);
    double space=width-left-right;
    double sink=fmin(mm(780),space*.4),hob=fmin(mm(760),space*.42);
    if (decor.sink!=SingleSink) {
        sink=fmin(mm(780),space-mm(760));
        hob=fmin(mm(760),space-sink-mm(160));
    }
    double end=width-right;
    return {{sinkRight ? end-sink : left,mm(112),sink,mm(415)},{sinkRight ? left : end-hob,mm(62),hob,mm(480)}};
}

Rect sinkBowl(Rect sink,SinkType type,bool rightSide,int index) {
    Rect bowl=inset(sink,mm(22));
    if (type==SingleSink) return bowl;
    double available=bowl.w-mm(26);
    bowl.w=available*(type==TwinSink ? .5 : .61);
    if (index || (type==DrainboardSink && rightSide)) bowl.x=right(sink)-mm(22)-bowl.w;
    return bowl;
}

static void bathroom(Fittings &set,const Decor &decor,double w,double d) {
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
    else if (set.layout==Shower && w<2*side+mm(1360)) add(set,Basin,{side,d-side-mm(315),mm(440),mm(315)},2);
    else add(set,Basin,{side,side,mm(440),mm(315)});
}

static bool applyPositions(Fittings &set,const Decor &decor,double w,double d) {
    bool basinPlaced=false;
    for (int i=0;i<decor.count;++i) {
        const Placement &p=decor.pieces[i];
        if (p.article==Basin) basinPlaced=true;
        int index=0;
        while (index<set.count && set.pieces[index].article!=p.article) ++index;
        if (index==set.count) return false;
        Fitting &piece=set.pieces[index];
        Rect r=piece.bounds;
        bool swap=piece.turn%2!=p.turn%2;
        piece.bounds=placedBounds(p,swap ? r.h : r.w,swap ? r.w : r.h,w,d);
        piece.turn=p.turn;
    }
    if (!basinPlaced && set.layout==Shower && w<5.15) {
        int last=set.count-1;
        Fitting &basin=set.pieces[last];
        if (!fitsFurniture(set,last,basin.bounds,w,d)) {
            basin.turn=2-basin.turn;
            basin.bounds.y=basin.turn ? d-insideWall-basin.bounds.h : insideWall;
            if (!fitsFurniture(set,last,basin.bounds,w,d)) --set.count;
        }
    }
    for (int i=0;i<set.count;++i)
        if (!fitsFurniture(set,i,set.pieces[i].bounds,w,d)) return false;
    return true;
}

bool positionFixture(Decor &style,const Fittings &set,int index,Point target,double w,double d) {
    Fitting source=set.pieces[index];
    Rect old=source.bounds;
    bool island=source.article==IslandUnit;
    double dx=midX(old)-target.x,dy=midY(old)-target.y;
    double closest=dx*dx+dy*dy;
    Fitting chosen={};
    double gap=fmax(mm(8),fmax(w,d)/32768.);
    for (int k=0;k<(island ? 1 : 4);++k) {
        int turn=(source.turn+k)%4;
        double span=k%2 ? old.h : old.w,length=k%2 ? old.w : old.h;
        Rect clear=set.clear;
        if (span>clear.w || length>clear.h) continue;
        bool side=turn%2;
        double margin=source.article==ToiletBowl ? fmax(0,mm(375)-(side ? length : span)*.5) : 0;
        double xEdge=side ? 0 : margin,yEdge=side ? margin : 0;
        double x=limit(target.x-span*.5,clear.x+xEdge,right(clear)-xEdge-span);
        double y=limit(target.y-length*.5,clear.y+yEdge,bottom(clear)-yEdge-length);
        if (!island) {
            if (side) x=turn==1 ? right(clear)-span : clear.x;
            else y=turn==2 ? bottom(clear)-length : clear.y;
        }
        auto consider=[&](double a,double b) {
            double ex=a+span*.5-target.x,ey=b+length*.5-target.y;
            double distance=ex*ex+ey*ey;
            Rect candidate={a,b,span,length};
            if (distance>=closest-epsilon || !fitsFurniture(set,index,candidate,w,d)) return;
            chosen={source.article,candidate,turn};
            closest=distance;
        };
        consider(x,y);
        for (int i=0;i<set.count;++i) {
            if (i==index) continue;
            Rect r=set.pieces[i].bounds;
            if (!side || island) {
                consider(r.x-span-gap,y);
                consider(right(r)+gap,y);
            }
            if (side || island) {
                consider(x,r.y-length-gap);
                consider(x,bottom(r)+gap);
            }
        }
    }
    if (chosen.bounds.w<=0) return false;
    int slot=0;
    while (slot<style.count && style.pieces[slot].article!=source.article) ++slot;
    if (slot==pieceLimit) return false;
    if (slot==style.count) ++style.count;
    Placement &p=style.pieces[slot];
    p=placement(chosen,set.clear);
    if (!island) {
        if (p.turn%2) p.across=p.turn==1 ? 65535 : 0;
        else p.along=p.turn==2 ? 65535 : 0;
    }
    return true;
}

Fittings fittings(Kind kind,const Decor &decor,double width,double depth) {
    Fittings set;
    set.count=0;
    set.clear=inset({0,0,width,depth},insideWall);
    set.layout=configurationFits(decor.layout,width,depth) ? decor.layout : Automatic;
    if (set.layout==Individual) individualFittings(set,decor,width,depth);
    else if (hasFittings(kind)) {
        if (kind==Kitchen) kitchen(set,width,depth);
        else bathroom(set,decor,width,depth);
        if (decor.count && !applyPositions(set,decor,width,depth)) {
            set.count=0;
            set.restored=true;
            if (kind==Kitchen) kitchen(set,width,depth);
            else bathroom(set,decor,width,depth);
        }
    } else if (kind!=Stairs && set.layout!=Unfurnished) arrangeFurniture(set,kind,width,depth);
    return set;
}

WallFaces wallFaces(const Plan &plan,const Space &room) {
    WallFaces faces={};
    if (!enclosed(room)) {
        if (deck(room.kind)) for (double &d:faces.depth) d=insideWall;
        return faces;
    }
    Rect r=room.bounds;
    double shared[4]={};
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &other=plan.spaces[i];
        if (room.floor!=other.floor || room.id==other.id || !enclosed(other)) continue;
        Span span;
        int side=sharedWallSide(r,other.bounds,span);
        if (side<0) continue;
        double length=side%2 ? r.h : r.w;
        shared[side]+=fmin(length,span.end)-fmax(0,span.start);
    }
    for (int side=0;side<4;++side) {
        double length=side%2 ? r.h : r.w;
        faces.depth[side]=mm(shared[side]>=length-epsilon ? plan.appearance.partitionMM*.5 : plan.appearance.exteriorMM);
    }
    return faces;
}

Rect clearInside(const Plan &plan,const Space &room) {
    WallFaces walls=wallFaces(plan,room);
    Rect r=room.bounds;
    return {r.x+walls.depth[LeftSide],r.y+walls.depth[BackSide],
            fmax(0,r.w-walls.depth[LeftSide]-walls.depth[RightSide]),
            fmax(0,r.h-walls.depth[BackSide]-walls.depth[FrontSide])};
}

Rect localInterior(const Plan &plan,const Space &room) {
    Rect r=clearInside(plan,room);
    int turn=roomTurn(room);
    Point p=localPoint(room.bounds,{midX(r),midY(r)},turn);
    double w=turn%2 ? r.h : r.w,d=turn%2 ? r.w : r.h;
    return {p.x-w*.5,p.y-d*.5,w,d};
}

Fittings roomFittings(const Plan &plan,const Space &s,const Decor *original) {
    Rect clear=localInterior(plan,s);
    if (!enclosed(s) && !deck(s.kind)) clear=inset(clear,insideWall);
    Rect frame=inset(clear,-insideWall);
    Fittings set=fittings(s.kind,original ? *original : s.decor,frame.w,frame.h);
    set.clear=clear;
    for (int i=0;i<set.count;++i) {
        set.pieces[i].bounds.x+=frame.x;
        set.pieces[i].bounds.y+=frame.y;
    }
    return set;
}

void clearances(const Space &s,const Fittings &set,int index,Clearance *out) {
    int turn=roomTurn(s);
    Rect r=turnBounds(s.bounds,set.pieces[index].bounds,turn);
    Rect inside=enclosed(s) || deck(s.kind) ? turnBounds(s.bounds,set.clear,turn) : s.bounds;
    out[BackSide]={r.y-inside.y,midX(r)};
    out[FrontSide]={bottom(inside)-bottom(r),midX(r)};
    out[LeftSide]={r.x-inside.x,midY(r)};
    out[RightSide]={right(inside)-right(r),midY(r)};
    for (int i=0;i<set.count;++i) {
        const Fitting &piece=set.pieces[i];
        if (i==index || piece.article==WovenRug || piece.article==ExerciseMat || piece.article==Drain) continue;
        Rect b=turnBounds(s.bounds,piece.bounds,turn);
        double start=fmax(b.x,r.x),end=fmin(right(b),right(r));
        if (end-start>epsilon) {
            double axis=(start+end)*.5;
            if (bottom(b)<=r.y+epsilon && r.y-bottom(b)<out[BackSide].gap) out[BackSide]={r.y-bottom(b),axis};
            if (b.y>=bottom(r)-epsilon && b.y-bottom(r)<out[FrontSide].gap) out[FrontSide]={b.y-bottom(r),axis};
        }
        start=fmax(b.y,r.y);end=fmin(bottom(b),bottom(r));
        if (end-start<=epsilon) continue;
        double axis=(start+end)*.5;
        if (right(b)<=r.x+epsilon && r.x-right(b)<out[LeftSide].gap) out[LeftSide]={r.x-right(b),axis};
        if (b.x>=right(r)-epsilon && b.x-right(r)<out[RightSide].gap) out[RightSide]={b.x-right(r),axis};
    }
    for (int i=0;i<4;++i) out[i].gap=fmax(0,out[i].gap);
}
