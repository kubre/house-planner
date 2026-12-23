#pragma once

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "records.h"
#include "light_types.h"

constexpr int floorLimit=100000;
constexpr int spaceLimit=1000000;
constexpr int linkLimit=3000000;
constexpr double metresPerFoot = 0.3048;
constexpr double epsilon = 0.000001;

struct Point {
    double x, y;
};

constexpr Point stairSizes[]={{7.5,14},{14,7.5},{7,12},{6,10},{5.5,8},{10,6},{8,5.5},{4.5,12},{3.5,12}};

struct Rect {
    double x, y, w, h;
};

inline double right(Rect r) { return r.x + r.w; }
inline double bottom(Rect r) { return r.y + r.h; }
inline double midX(Rect r) { return r.x + r.w * .5; }
inline double midY(Rect r) { return r.y + r.h * .5; }
inline double limit(double value, double low, double high) { return fmax(low, fmin(high, value)); }
inline bool contains(Rect r, Point p) { return p.x >= r.x && p.y >= r.y && p.x <= right(r) && p.y <= bottom(r); }
inline Rect inset(Rect r, double d) { return {r.x + d, r.y + d, r.w - d*2, r.h - d*2}; }
inline double area(Rect r) { return r.w * r.h; }

enum Kind {
    Garden, Parking, Hall, Stairs, Bedroom, Kitchen, Bath, Dining,
    Office, Balcony, Utility, Passage, Custom, Terrace, Gym, Cutout, kindCount
};

inline bool deck(Kind kind) { return kind==Balcony || kind==Terrace; }
inline bool enclosed(Kind kind) { return kind!=Garden && kind!=Parking && kind!=Cutout && !deck(kind); }

struct SpaceType {
    const char *name;
    double width, depth;
    unsigned fill;
    unsigned ink;
};

extern const SpaceType types[kindCount];

enum Shape { Rectangle, Taper, Corner };
enum Side { BackSide, RightSide, FrontSide, LeftSide };
enum Surrounding { OpenLand, Road, Trees, Neighbour, surroundingsCount };

enum YardSurface { ExistingGround, ConcretePaving, PlantedGarden };
enum BoundaryType { NoFence, BoundaryWall, EntryGate };

struct Boundary {
    double roadWidth=20, houseGap=3, houseHeight=20;
    double plotMinimum=0, roadMinimum=0, houseMinimum=0;
    bool oppositeHouse=false;
    int plotNumber=0;
    bool layoutEdge=false;
    double plotDepth=0, approachWidth=0;
    bool estimatedApproach=false;
    double bendOffset=0;
    bool estimatedBend=false;
    bool estimatedMinimum=false, closedEdge=false;
    YardSurface surface=ExistingGround;
    BoundaryType fence=NoFence;
    int tankPosition=0,overhangMM=0;
};

inline bool operator==(const Boundary &a,const Boundary &b) {
    return a.roadWidth==b.roadWidth && a.houseGap==b.houseGap && a.houseHeight==b.houseHeight &&
           a.plotMinimum==b.plotMinimum && a.roadMinimum==b.roadMinimum &&
           a.houseMinimum==b.houseMinimum && a.oppositeHouse==b.oppositeHouse &&
           a.plotNumber==b.plotNumber && a.layoutEdge==b.layoutEdge && a.plotDepth==b.plotDepth &&
           a.approachWidth==b.approachWidth && a.estimatedApproach==b.estimatedApproach &&
           a.bendOffset==b.bendOffset && a.estimatedBend==b.estimatedBend &&
           a.estimatedMinimum==b.estimatedMinimum && a.closedEdge==b.closedEdge &&
           a.surface==b.surface && a.fence==b.fence && a.tankPosition==b.tankPosition && a.overhangMM==b.overhangMM;
}

struct SunStudy {
    double north=0, latitude=20;
    int day=20, minutes=840;
    bool northSet=false;
};

inline bool operator==(const SunStudy &a,const SunStudy &b) {
    return a.north==b.north && a.latitude==b.latitude && a.day==b.day && a.minutes==b.minutes && a.northSet==b.northSet;
}

enum SetbackMode { EnforceSetbacks, WarnSetbacks, IgnoreSetbacks };

enum HouseForm {Detached, SemiDetached, RowHouse, OldTown, Flat, houseFormCount};

struct Plot {
    double area, width;
    double front, back, left, right;
    Shape shape;
    double cutWidth, cutDepth;
    int corner;
    Surrounding sides[4]={OpenLand,OpenLand,Road,OpenLand};
    Side mainRoad=FrontSide;
    Boundary surroundings[4]={};
    SunStudy sun={};
    SetbackMode setbackMode=EnforceSetbacks;
    double coverLimit=0,ratioLimit=0,heightLimit=0;
    int place=0;
    HouseForm form=Detached;
};

inline bool flat(const Plot &p) {return p.form==Flat;}

inline bool samePlotGeometry(const Plot &a,const Plot &b) {
    return a.area==b.area && a.width==b.width && a.front==b.front && a.back==b.back &&
           a.left==b.left && a.right==b.right && a.shape==b.shape &&
           a.cutWidth==b.cutWidth && a.cutDepth==b.cutDepth && a.corner==b.corner;
}

inline bool hasBuildingLimits(const Plot &p) {return p.coverLimit>0 || p.ratioLimit>0 || p.heightLimit>0;}

inline bool operator==(const Plot &a,const Plot &b) {
    if (a.place!=b.place || a.form!=b.form) return false;
    if (a.coverLimit!=b.coverLimit || a.ratioLimit!=b.ratioLimit || a.heightLimit!=b.heightLimit) return false;
    if (a.setbackMode!=b.setbackMode || a.mainRoad!=b.mainRoad || !samePlotGeometry(a,b) || !(a.sun==b.sun)) return false;
    for (int i=0;i<4;++i)
        if (a.sides[i]!=b.sides[i] || !(a.surroundings[i]==b.surroundings[i])) return false;
    return true;
}

inline bool operator!=(const Plot &a,const Plot &b) { return !(a==b); }

inline bool layoutBoundary(const Plot &p,int side) {
    return p.sides[side]==OpenLand && p.surroundings[side].layoutEdge;
}

inline bool markedLand(const Plot &p,int side) {
    return layoutBoundary(p,side) || (p.sides[side]!=Road && p.surroundings[side].plotNumber);
}

inline double adjacentDepth(const Plot &p,int side) {
    const Boundary &b=p.surroundings[side];
    return p.sides[side]==OpenLand && b.plotNumber ? b.plotDepth : 0;
}

inline int approachSide(const Plot &p,int road) {
    if (p.sides[road]!=Road || p.shape!=Rectangle) return -1;
    int before=(road+3)%4,after=(road+1)%4;
    if (p.sides[before]==Road || p.sides[after]==Road || layoutBoundary(p,before)==layoutBoundary(p,after)) return -1;
    return layoutBoundary(p,before) ? after : before;
}

inline bool measuredSurroundings(const Plot &p) {
    if (p.shape!=Rectangle) return false;
    for (int i=0;i<4;++i) {
        if (adjacentDepth(p,i) || (p.surroundings[i].approachWidth && approachSide(p,i)>=0)) return true;
    }
    return false;
}

inline bool nearbyHouse(const Plot &p,int side) {
    return !flat(p) && (p.sides[side]==Neighbour || (p.sides[side]==Road && p.surroundings[side].oppositeHouse));
}

inline double neighbourDistance(const Plot &p,int side) {
    return p.surroundings[side].houseGap+(p.sides[side]==Road ? p.surroundings[side].roadWidth : 0);
}

inline double setback(const Plot &p,int side) {
    return side==BackSide ? p.back : side==RightSide ? p.right : side==FrontSide ? p.front : p.left;
}

inline double requiredSetback(const Plot &p,int side,bool includeEstimate=true) {
    const Boundary &b=p.surroundings[side];
    double distance=includeEstimate || !b.estimatedMinimum ? b.plotMinimum : 0;
    if (p.sides[side]==Road) distance=fmax(distance,b.roadMinimum-b.roadWidth*.5);
    if (nearbyHouse(p,side)) distance=fmax(distance,b.houseMinimum-neighbourDistance(p,side));
    return distance;
}

inline int minimumConflict(const Plot &p) {
    if (p.setbackMode==EnforceSetbacks)
        for (int side=0;side<4;++side)
            if (setback(p,side)+epsilon<requiredSetback(p,side,false)) return side;
    return -1;
}

inline bool shortSetback(const Plot &p,int side) {
    return p.setbackMode!=IgnoreSetbacks && setback(p,side)+epsilon<requiredSetback(p,side);
}

inline bool hasSetbacks(const Plot &p) {
    return p.front || p.back || p.left || p.right;
}

inline bool estimatedLimit(const Plot &p,int side) {
    const Boundary &b=p.surroundings[side];
    return b.estimatedMinimum && requiredSetback(p,side)<=b.plotMinimum+epsilon;
}

inline bool estimatedSetbacks(const Plot &p) {
    for (const Boundary &side:p.surroundings) if (side.estimatedMinimum) return true;
    return false;
}

inline bool closedBoundary(const Plot &p,int side) {
    return p.sides[side]!=Road && p.surroundings[side].closedEdge;
}

inline int firstShortSetback(const Plot &p) {
    for (int side=0;side<4;++side) if (shortSetback(p,side)) return side;
    return -1;
}

enum Configuration : unsigned char {
    Automatic, OneWall, CornerKitchen, Parallel, Island, ThreeWalls,
    Shower, BathTub, WetRoom, ToiletOnly,
    SingleBed, TwinBeds, DoubleBed, QueenBed, KingBed,
    Loveseat, ThreeSeat, Sectional, Conversation, Cinema,
    Breakfast, FamilyTable, LargeTable, RoundTable,
    StudyDesk, DoubleDesk, ReadingRoom, MusicStudio,
    WeightRoom, CardioRoom, YogaRoom, MixedGym,
    Lawn, Orchard, FlowerGarden, VegetableGarden, GardenPatio,
    Planters, Bistro, SunDeck, RoofGarden, OutdoorDining,
    OneCar, TwoCars, CarAndBike, Laundry, WashAndDry, Storage,
    Unfurnished, Individual, configurationCount
};
enum Toilet : unsigned char { FloorMounted, WallHung, SquatPan, Washlet, toiletCount };
enum Palette : unsigned char { Natural, Sage, Indigo, Terracotta, Walnut, Graphite, paletteCount };
enum Flooring : unsigned char { StandardFloor, LightOak, DarkOak, Limestone, Marble, Terrazzo, flooringCount };
enum Paint : unsigned char { StandardPaint, Chalk, Sand, Celadon, Mist, Rose, paintCount };

enum CabinetFront : unsigned char { SlabFront, ShakerFront, FlutedFront, Handleless, frontCount };
enum WorkSurface : unsigned char { MatchingTop, QuartzTop, GraniteTop, WoodTop, TerrazzoTop, surfaceCount };
enum WallTile : unsigned char { MatchingTile, JadeTile, MarbleTile, ClayTile, NavyTile, tileCount };
enum Hardware : unsigned char { MatchingMetal, Chrome, Brass, MattBlack, metalCount };
enum BasinType : unsigned char { Vanity, Vessel, Pedestal, basinCount };
enum MirrorShape : unsigned char { RectangularMirror, RoundMirror, ArchMirror, mirrorCount };
enum Cooktop : unsigned char { Induction, Gas, cooktopCount };
enum SinkType : unsigned char { SingleSink, TwinSink, DrainboardSink, sinkTypeCount };
enum WallStorage : unsigned char { MixedStorage, FullCabinets, OpenShelves, NoUpperUnits, storageCount };
enum FridgeFinish : unsigned char { BrushedSteel, BlackSteel, CabinetPanel, fridgeFinishCount };
enum ShowerType : unsigned char { RoundShower, RainShower, HandShower, DualShower, showerTypeCount };
enum WindowType : unsigned char { AutoWindow, SolidWall, Casement, WideWindow, TallWindow, HighWindow, windowTypeCount };
enum WindowCover : unsigned char { Uncovered, Drapes, SlattedBlind, RollerShade, windowCoverCount };

enum WallFinish : unsigned char { RoomPaint, MossPaint, OceanPaint, ClayPaint, OakSlats, LimestoneWall, wallFinishCount };
enum WallArt : unsigned char { BareWall, LandscapePrint, SunPrints, LeafPrint, WallMirror, wallArtCount };
enum CeilingLamp : unsigned char { AutoLamp, Downlights, WovenShade, GlobeCluster, LinearPendant, ceilingLampCount };
struct WindowChoice {
    WindowType type=AutoWindow;
    WindowCover cover=Uncovered;
    unsigned char position=50;
    unsigned short width=0;
    int offset=0;
    unsigned short sill=0,height=0;
};

inline bool operator==(WindowChoice a,WindowChoice b) {
    return a.type==b.type && a.cover==b.cover && a.position==b.position && a.width==b.width &&
           a.offset==b.offset && a.sill==b.sill && a.height==b.height;
}

enum Article : unsigned char {
    KitchenUnit, SideUnit, IslandUnit, Refrigerator, ToiletBowl, Basin, ShowerBase, BathBody, Drain,
    SingleFrame, DoubleFrame, QueenFrame, KingFrame, Nightstand, Wardrobe, Chest,
    SmallSofa, LargeSofa, Armchair, Chaise, CoffeeTable, EndTable, MediaUnit, WovenRug,
    DiningPair, DiningFour, DiningSix, PedestalTable, Desk, WritingTable, Bookcase, Piano,
    FloorLamp, Houseplant, LargePlant, WeightBench, DumbbellRack, Treadmill, ExerciseBike, ExerciseMat,
    ShadeTree, FruitTree, Flowers, Herbs, GardenBench, GardenChair, SunLounger, OutdoorTable,
    Brazier, WaterBowl, Washer, Dryer, Car, Motorcycle, WaterTank, TankTower, SolarPanels, SolarHeater, articleCount
};

constexpr int pieceLimit=20;
struct Placement {
    unsigned short across,along;
    Article article;
    unsigned char turn;
    Palette colour;
    unsigned widthMicrons=0,depthMicrons=0;
};

struct InteriorStyle {
    Palette palette;
    Flooring floor;
    Paint paint;
    CabinetFront front;
    WorkSurface worktop;
    WallTile tile;
    Hardware metal;
    BasinType basin;
    MirrorShape mirror;
    WallFinish feature;
};

struct Decor {
    Configuration layout;
    Toilet toilet;
    Palette palette;
    Flooring floor;
    Paint paint;
    unsigned char count=0;
    Placement pieces[pieceLimit]={};
    CabinetFront front=SlabFront;
    WorkSurface worktop=MatchingTop;
    WallTile tile=MatchingTile;
    Hardware metal=MatchingMetal;
    BasinType basin=Vanity;
    MirrorShape mirror=RectangularMirror;
    Cooktop cooktop=Induction;
    bool sinkRight=false;
    WindowChoice windows[4]={};
    WallFinish finishes[4]={};
    WallArt art[4]={};
    CeilingLamp lamp=AutoLamp;
    LightSetting lighting=NormalLight;
    SinkType sink=SingleSink;
    WallStorage storage=MixedStorage;
    ShowerType shower=RoundShower;
    FridgeFinish fridge=BrushedSteel;
    bool oven=false,ovalTub=false,rinseSpray=false;
};

inline bool operator==(const Decor &a,const Decor &b) {
    if (a.layout!=b.layout || a.toilet!=b.toilet || a.palette!=b.palette || a.floor!=b.floor || a.paint!=b.paint) return false;
    if (a.front!=b.front || a.worktop!=b.worktop || a.tile!=b.tile || a.metal!=b.metal ||
        a.basin!=b.basin || a.mirror!=b.mirror || a.cooktop!=b.cooktop || a.sinkRight!=b.sinkRight) return false;
    if (a.sink!=b.sink || a.storage!=b.storage || a.fridge!=b.fridge || a.shower!=b.shower || a.oven!=b.oven ||
        a.ovalTub!=b.ovalTub || a.rinseSpray!=b.rinseSpray) return false;
    if (a.count!=b.count || a.lamp!=b.lamp || a.lighting!=b.lighting) return false;
    for (int i=0;i<4;++i) {
        if (!(a.windows[i]==b.windows[i]) || a.finishes[i]!=b.finishes[i] || a.art[i]!=b.art[i]) return false;
    }
    for (int i=0;i<a.count;++i) {
        const Placement &u=a.pieces[i],&v=b.pieces[i];
        if (u.across!=v.across || u.along!=v.along || u.article!=v.article || u.turn!=v.turn || u.colour!=v.colour ||
            u.widthMicrons!=v.widthMicrons || u.depthMicrons!=v.depthMicrons) return false;
    }
    return true;
}

enum StairForm : unsigned char { AutomaticStair, StraightStair, LeftFlight, RightFlight };

struct Space {
    int id, floor;
    Kind kind;
    Rect bounds;
    int turns;
    char name[64];
    Decor decor={};
    bool wallFree=false;
    StairForm stair=AutomaticStair;
};

inline bool enclosed(const Space &space) { return !space.wallFree && enclosed(space.kind); }
inline bool guarded(const Space &space) { return deck(space.kind) || (space.wallFree && space.floor>0); }

enum DoorType : unsigned char { WoodFrame, OpenPassage, Archway, PocketDoor, NoPartition, doorTypeCount };

struct DoorChoice {
    DoorType type=WoodFrame;
    short position=-1;
    unsigned short width=0;
};

inline bool operator==(DoorChoice a,DoorChoice b) {
    return a.type==b.type && a.position==b.position && a.width==b.width;
}

struct Link {
    int a, b;
    bool automatic;
    DoorChoice door={};
};

inline bool operator==(const Space &a,const Space &b) {
    return a.id==b.id && a.floor==b.floor && a.kind==b.kind && a.turns==b.turns && a.wallFree==b.wallFree && a.stair==b.stair &&
           !memcmp(&a.bounds,&b.bounds,sizeof(Rect)) && !strcmp(a.name,b.name) &&
           a.decor==b.decor;
}

inline bool operator==(Link a,Link b) {
    return a.a==b.a && a.b==b.b && a.automatic==b.automatic && a.door==b.door;
}

enum GroundUse { GardenAndParking, ParkingOnly, GardenOnly, LivingRooms };
enum ArrangementMode { Manual, FitToLand, KeepPositions };
enum Finish { Ivory, Clay, Slate, Sandstone, Laurel, Charcoal, finishCount };
enum Cladding { WoodCladding, SmoothPlaster, FiredBrick, LimestoneCladding, claddingCount };
enum RoofForm { FlatRoof, GableRoof, HipRoof, SingleSlope, roofFormCount };
enum RoofCover { MatchingRoof, ZincRoof, TileRoof, CopperRoof, roofCoverCount };

struct Appearance {
    Finish finish;
    RoofForm roof;
    Cladding cladding=WoodCladding;
    RoofCover cover=MatchingRoof;
    int exteriorMM=230,partitionMM=115,columnMM=300,bayMM=3600;
};

inline bool operator==(Appearance a,Appearance b) {
    return a.finish==b.finish && a.roof==b.roof && a.cladding==b.cladding && a.cover==b.cover &&
           a.exteriorMM==b.exteriorMM && a.partitionMM==b.partitionMM && a.columnMM==b.columnMM && a.bayMM==b.bayMM;
}

struct HomeOptions {
    GroundUse ground;
    int bedrooms;
    bool dining, office, balcony, mirrored;
    int variant=0;
    int floorCount=0;
};

inline bool operator==(const HomeOptions &a,const HomeOptions &b) {
    return a.ground==b.ground && a.bedrooms==b.bedrooms && a.dining==b.dining && a.office==b.office &&
           a.balcony==b.balcony && a.mirrored==b.mirrored && a.variant==b.variant && a.floorCount==b.floorCount;
}

enum EntranceMode { AutomaticEntrance, PlacedEntrance, RemovedEntrance };
enum EntranceStyle { TimberEntrance, PaintedEntrance, GlazedEntrance, entranceStyleCount };

struct Entrance {
    EntranceMode mode=AutomaticEntrance;
    int room=0;
    Side side=FrontSide;
    int position=500, width=0;
    EntranceStyle style=TimberEntrance;
};

inline bool operator==(const Entrance &a,const Entrance &b) {
    return a.mode==b.mode && a.room==b.room && a.side==b.side && a.position==b.position &&
           a.width==b.width && a.style==b.style;
}

struct Plan {
    Plot plot;
    bool metric;
    int floors, nextId;
    Records<Space> spaces;
    Records<Link> links;
    char name[80];
    ArrangementMode mode;
    Appearance appearance;
    HomeOptions requirements;
    Entrance entrance={};
};

struct SupportColumn {
    Rect bounds;
    int top;
};

struct ColumnLayout {
    Records<SupportColumn> columns;
    Records<Rect> beams;
    int omitted=0;
    int shortened=0;
};

void supportColumns(const Plan &plan,ColumnLayout &layout);
bool samePlan(const Plan &a,const Plan &b,bool compareRequirements=true);

double depth(const Plot &p);
Rect envelope(const Plot &p);
Rect projectionBounds(const Plot &p,Rect room,double distance);
Rect layout(const Plot &p,bool inner=true);
inline Rect placementBounds(const Plot &p) {
    return p.setbackMode==EnforceSetbacks ? envelope(p) : Rect{0,0,p.width,depth(p)};
}
double buildableArea(const Plot &p);
inline double availableArea(const Plot &p) {
    return p.setbackMode==IgnoreSetbacks ? p.area : buildableArea(p);
}
int outline(const Plot &p, bool inner, Point *points);
bool onPlot(const Plot &plot, Point point, bool inner);
Point cutPoint(const Plot &p, bool inner);
Point widthHandle(const Plot &p);
Point depthHandle(const Plot &p);
bool usablePlot(const Plot &p);
bool changePlot(Plan &plan, const Plot &p);
enum BuildingLimit { WithinLimits, GroundCover, FloorArea, BuildingHeight };
struct BuildingUse {
    double cover,ratio,height;
    bool parkingFree;
};

BuildingUse buildingUse(const Plan &plan);
BuildingLimit exceededLimit(const Plan &plan);
BuildingLimit limitBroken(const Plan &plan,const Plan &before);

struct Locality {
    int code;
    const char *name,*state,*other,*note="";
};

struct PlaceRules {
    double gap[4];
    double basicRatio,ratio,cover,height;
    bool outside;
};

struct AreaCount {
    double balcony;
    bool parkingArea,parkingHeight;
    double storey;
};

enum RuleStatus { RuleMet, RuleBroken };
struct RuleCheck {
    const char *name;
    char text[64];
    const char *rule;
    RuleStatus status;
};

constexpr int ruleCheckLimit=4,placeLimit=160;
const Locality *findPlace(int code);
bool rulebook(int code);
int searchPlaces(const char *query,const Locality **found,int capacity);
int houseFormChoices(const Plot &p);
const char *rulebookTitle(const Plot &p);
void matchedName(char *text,int capacity,const char *query,const Locality &place);
AreaCount areaCount(const Plot &p);
double balconyEdge(const Plot &p,int side,int floor);
double balconyLength(const Plot &p);
double buildingLength(const Plan &plan,int floor,int side);
int sharedSide(const Plot &p);
void shareSide(Plot &p,int side);
void ruleLength(char (&text)[24],double feet,bool metric);
void shareWithNeighbour(Plan &plan);
bool houseFormAllowed(const Plot &p,HouseForm form);
bool parkingFloor(const Plan &plan,int floor);
PlaceRules placeRules(const Plan &plan);
bool followPlace(Plan &plan);
void refreshPlace(Plan &plan);
void choosePlace(Plan &plan,int code);
int ruleChecks(const Plan &plan,RuleCheck *checks);
bool ruleBroken(const Plan &plan);
struct BalconyPlacement {
    Rect room, balcony;
    double clearance, projection, recess;
    const char *error;
    bool warning;
};

BalconyPlacement balconyPlacement(const Plan &plan,const Space &room,int side,int depthMM);
bool placeBalcony(Plan &plan,int index,const BalconyPlacement &placement);
bool projectingBalcony(const Plan &plan,const Space &room,int &side,int &depthMM);
bool setbackConflict(const Plan &plan,const Space &room);
bool validProjections(const Plan &plan);
double areaInsideSetbacks(const Plot &plot,const Space &space);
bool fits(const Plan &plan, int floor, Rect rect, int except = 0, Kind kind=kindCount);
enum ConflictType {
    NoConflict, PlotCrossed, GapShort, LineCrossed, RoomOverlap, RoomNarrow, BalconyClosed, BalconyDeep, BalconyShallow,
    BalconyLong, BalconyCorner, BalconyLoose
};
struct Conflict {
    ConflictType type=NoConflict;
    int space=0,other=0;
    Kind kind=kindCount;
    Side side=FrontSide;
    double actual=0,needed=0;
    Rect bounds={};
};
Conflict boundaryConflict(const Plan &plan,const Space &space);
Conflict spaceConflict(const Plan &plan,const Space &space);
Conflict projectionConflict(const Plan &plan);
bool pullInside(Plan &plan,int index);
bool overlaps(Rect a, Rect b);
int findSpace(const Plan &plan, int id);
int addSpace(Plan &plan, int floor, Kind kind, Rect bounds);
Rect placeAt(const Plan &plan, int floor, Kind kind, Point cursor);
bool editBounds(Plan &plan, const Plan &before, int index, Rect desired, bool shareWalls,Conflict *conflict=nullptr);
bool scaleRoom(Plan &plan, const Plan &before, int index, int direction, bool shareWalls);
bool turnSpace(Plan &plan,int index);

enum PullLimit { FreeWall, SmallestRoom, LandEdge, RoomAhead, AreaLimit, FurnitureEdge, DoorEdge };
double wallLine(Rect room,int side);
bool outsideWall(const Plan &plan,int index,int side);
void wallRooms(const Plan &plan,int index,int side,bool facade,Records<int> &rooms);
PullLimit pullWall(Plan &plan,const Plan &before,const Records<int> &rooms,int side,double target);

bool withinSetbacks(const Plot &plot,Rect r);
bool canJoin(const Space &a, const Space &b);
bool joinSpaces(Plan &plan, int keep, int remove);
int divideSpace(Plan &plan, int index, bool across, Kind kind);
Rect division(Rect &first, bool across);
bool addFloor(Plan &plan, int source, bool copy);
int addRoofTerrace(Plan &plan,const char **reason=nullptr);
int roofFloor(const Plan &plan);
bool addStorey(Plan &plan,int source,bool copy);
bool needsFloorControls(const Plan &plan);
bool stairConnection(const Plan &plan, int lower);
int linkedFlight(const Plan &plan,const Space &stairs,int direction);
bool alignStairs(Plan &plan, int lower);
void removeFloor(Plan &plan, int floor);
void removeSpace(Plan &plan, int id);
bool linked(const Plan &plan, int a, int b);
int linkIndex(const Plan &plan,int a,int b);
bool toggleLink(Plan &plan, int a, int b, bool automatic=false);
void updateConnections(Plan &plan);
void starterPlan(Plan &plan);
void emptyPlan(Plan &plan);
inline bool startsOpen(const Plot &p,Kind kind) {return kind==Custom && !flat(p);}
void emptyFlat(Plan &plan);
void shareFlatWall(Plot &p,int side,bool shared);
bool flatLayout(Plan &plan,int idea);
double flatArea(const Plan &plan);
int quickAdd(Plan &plan, int floor, Kind kind, const Point *at=nullptr);
struct FloorIdea {
    const char *name;
    int bedrooms;
    bool living,dining,office,balcony;
};

constexpr int layoutCount=6;
constexpr int floorIdeaCount=9;
extern const FloorIdea floorIdeas[floorIdeaCount];
constexpr int flatIdeaCount=6;
extern const char *const flatIdeas[flatIdeaCount];
inline int floorIdeaTotal(const Plan &plan) {return flat(plan.plot) ? flatIdeaCount : floorIdeaCount;}
bool floorIdea(Plan &plan,int floor,int idea);
bool addProjectingBalcony(Plan &plan,int floor);
bool furnish(Plan &plan, int floor, int idea);
double unit(const Plan &plan);
double squareUnit(const Plan &plan);
bool carFits(Rect r);
int furnitureTurns(Kind kind, Rect r, int turns, Configuration layout=Automatic);
inline int roomTurn(const Space &room) {
    if (room.kind==Stairs && room.stair!=AutomaticStair) return room.turns;
    return furnitureTurns(room.kind,room.bounds,room.turns,room.decor.layout);
}
const char *furnitureWarning(Kind kind, Rect r);
Point minimumSize(Kind kind);
const char *furnitureWarning(const Plan &plan,const Space &room);
Rect roomExpansion(const Plan &plan,int index,Configuration layout);

struct Opening {
    Point center;
    double width;
    bool vertical;
    Side side=FrontSide;
    DoorType type=WoodFrame;
};

struct Span {
    double start,end;
};

inline void excludeSpan(Records<Span,3> &list,double a,double b) {
    for (int i=list.count-1;i>=0;--i) {
        Span s=list[i];
        if (s.end<=a || s.start>=b) continue;
        if (s.start<a) {
            list[i].end=a;
            if (s.end>b) list.append()={b,s.end};
        } else if (s.end>b) list[i].start=b;
        else {--list.count;list[i]=list[list.count];}
    }
}

struct WindowOpening {
    double start,width,sill,head,available,travel,origin,minimumSill;
    int panes;
    WindowCover cover;
    bool frosted;
};

struct DoorSpan {
    double start,end;
    DoorType type;
    int other;
};

struct RoomWall {
    Records<DoorSpan,3> doors;
    Records<Span,3> exposed,decks;
    WindowOpening window={};
    double shower=0,depth=0,partitionDepth=0;
    bool wetRoom=false;
    int adjacentRoom=-1;
    bool adjoining=false;
};

template<typename Draw>
inline void wallSections(const RoomWall &wall,double start,double end,Draw draw) {
    if (!wall.partitionDepth || !wall.exposed.count) {
        if (end>start) draw(start,end,wall.depth);
        return;
    }
    while (start<end) {
        double next=end,depth=wall.partitionDepth;
        for (int i=0;i<wall.exposed.count;++i) {
            Span span=wall.exposed[i];
            if (span.start>start) next=fmin(next,span.start);
            else if (span.end>start) {
                next=fmin(next,span.end);
                depth=wall.depth;
                break;
            }
        }
        draw(start,next,depth);
        start=next;
    }
}

int sharedWallSide(Rect room,Rect other,Span &span);
Span removedSpan(const Plan &plan,const Space &room,int side,Span shared,Span span);
double sharedLength(Rect a,Rect b);
constexpr double roofGuard=3.3;
void lowerRoofEdge(const Plan &plan,const Space &room,int side,const RoomWall &wall,Records<Span,3> &edge);
void roomWalls(const Plan &plan,const Space &room,const Opening *entry,RoomWall *walls,bool insideDoors);
void roomWindows(const Plan &plan,const Space &room,RoomWall *walls);
bool adjoiningWall(const Plot &plot,const Space &room,int side);
Span artSpace(const Plan &plan,const Space &room,int side,const RoomWall &wall);
Span artSpace(const Plan &plan,const Space &room,int side);

enum Problem { NoEntrance, NoStairs, NoDoor, SmallSpace, NoDriveway, BlockedDoor, MisplacedLanding, ShortTread, ShortSetback, OutsideSetback, OverLimit };

struct Concern {
    Problem problem;
    int floor, index, neighbor;
    Side side=FrontSide;
    double clearance=0;
    Point doorCenter={};
    Article obstacle=articleCount;
};

struct PlanReview {
    int entrance, doorCount, stairCount, count;
    Opening entry;
    Records<bool> reached;
    Records<Concern,48> concerns;
};

bool removableWall(const Plan &plan,const Space &a,const Space &b);
Opening opening(const Plan &plan,const Space &a,const Space &b,DoorChoice choice={});
bool onLanding(const Plan &plan,const Space &stairs,Opening door);
bool sameBounds(Rect a, Rect b);
void restoreAutomaticLandings(Plan &plan);
bool improveStairs(Plan &plan,const Plan &before,int index,Problem problem);
double clearDoorWidth(Opening door);
void inspectPlan(const Plan &plan, PlanReview &review,bool openGround=false);
void inspectAccess(const Plan &plan, PlanReview &review);
bool clearOpening(const Plan &plan,const Space &room,Opening door);
int blockingPiece(const Plan &plan,const Space &room,Opening &door,double *clearance=nullptr);
bool clearDoorway(Plan &plan,int index,bool checkWidth=false);
const Space *keepDoorsClear(Plan &plan,const Plan &before);
bool matchingStairs(const Space &a, const Space &b);
bool replaceLayout(Plan &plan, int floor, int idea);
bool arrangeFloor(Plan &plan, int floor, int alternative);
int otherLayouts(const Plan &plan,int floor,const Records<int> &kept,Plan *result,int most,int skip);
bool repairProblem(Plan &plan,const Concern &item);
int repairPlan(Plan &plan);
bool fitStairOpening(Plan &plan,int index,Rect target);
bool moveStairs(Plan &plan, const Plan &before, int index, Rect target);
Rect stairPosition(const Plot &plot, Rect stairs, int position);
bool swapSpaces(Plan &plan, int a, int b);
void connectNearest(Plan &plan, int id);

HomeOptions startingHome(const Plot &plot,GroundUse ground);
bool designHome(const Plan &source, HomeOptions options, Plan &result);
bool keepGroundFloor(const Plan &source, HomeOptions options, Plan &result);
bool fitRooms(Plan &plan, int floor, const Kind *additions, int added);
int fitAddition(Plan &trial, const Plan &source, int floor, Kind kind);
int frontEntry(const Plan &plan, Opening &out);
int automaticEntry(const Plan &plan,Opening &out);
int placedEntrance(const Plan &plan,const Entrance &choice,Opening &out);
Span entranceSpan(const Plan &plan,const Space &room,Side side);
int entrancePosition(const Plan &plan,const Space &room,Opening door);
bool gardenWalk(const Plan &plan,const Space &garden,Opening gate,Rect path[2]);
Rect entryPath(const Plot &plot, Opening entry);
void setSurrounding(Plot &plot, Side side, Surrounding setting);
void moveRoad(Plot &plot, Side from, Side to);
bool streetAccess(const Plan &plan,int requiredSide=-1);
Rect driveway(const Plan &plan, const Space &parking, Side *side=nullptr);
inline bool hasDriveway(const Plan &plan, const Space &parking) {
    Rect r=driveway(plan,parking);
    return r.w>0 || r.h>0;
}
void orientFurniture(Plan &plan, int floor, int id=0);
