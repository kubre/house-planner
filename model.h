#pragma once

#include "drawing.h"
#include "fittings.h"

struct Vertex {
    double x,y,z;
};

enum SurfaceFinish : unsigned {
    PlainSurface, OakSurface, StoneSurface, ChipSurface, FabricSurface, TimberSurface,
    LightSurface, GlassSurface, GrassSurface, MarbleSurface, BrickSurface, JadeSurface, ClaySurface, NavySurface, MirrorSurface, AshlarSurface, TileRoofAlongX, TileRoofAlongY, ZincRoofAlongX, ZincRoofAlongY, SlatSurface,
    WindowSurface, FrostedSurface, SteelSurface, PolishedSurface, GlazedSurface, EnamelSurface, LeafSurface, PlasterSurface, RoadSurface
};
void surfaceFinish(SurfaceFinish finish);
void panel(Vertex a,Vertex b,Vertex c,Vertex d,Color material);
void parkedCar(double width,double length);
void wallTiles(double x,double y,double z,double w,double h,const Decor &decor);
void mirrorPanel(double x,double y,double z,double w,double h,MirrorShape shape,Color material);
void pointLight(double x,double y,double z,double power);
void entranceLight(double x,double y,double z);
void block(double x, double y, double z, double w, double d, double h, Color material, double radius=0);
void cushion(double x,double y,double z,double w,double d,double h,Vertex radius,double lean,Color material);
void ellipsoid(double x, double y, double z, double rx, double ry, double rz, Color material, int sides=10);
void cylinder(double x, double y, double z, double radius, double height, Color material);
void ovalRim(double x,double y,double z,double rx,double ry,double width,double height,Color material);
void recessedBowl(Rect opening,double rim,double depth,double radius,Color material);
bool showWallFixtures();
bool inFrontOfWalker(Rect bounds,double top);
void shadow(double x, double y, double z, double w, double d, double strength=.18);
void treeShadow(double x, double y, double radius);
struct WallFittings {
    Span kitchenWindow={};
    int wetSide=-1;
    double shower=0;
};

void furnishModel(const Plan &plan,const Space &room,double height,WallFittings wall={});
void modelTree(double x,double y,double radius,int variant,bool distant=false);
void modelPlant(double x,double y,double z,double size);
void plantingBed(double x,double y,double z,double width,double depth,bool flowers);
constexpr int foliageWidth=192;
const unsigned char *foliagePattern(int variant);
void foliage(Vertex center,Vertex across,Vertex up,Color material,int variant);
void furnishingModel(Article article,const Materials &style,ItemSize size);
void identifyFurniture(int index,double width,double depth);
void rod(double x,double y,double z,double endX,double endY,double endZ,double radius,Color material);
void drawPerson(double stride,double motion);
Point walkingFloorPoint(Point click,double level);
Point walkingTarget(Point click);
void drawPlotDistances(const Plot &plot,Rect frame);
void profile(double x,double y,double z,double width,double depth,double upperX,double upperY,
             double upperZ,double upperWidth,double upperDepth,Color material);
void drawStairFlight(StairRun run,bool ascending);
void drawStairLanding(StairRun run,bool guard);
void stairNotes(char *out,int size,const StairRun &run,bool metric);
constexpr double personHeight=68./12;
constexpr double eyeHeight=personHeight-4.5/12;
inline double interiorFocalLength(double width,double height) {
    return fmax(width*.53,fmin(height*.785,fmax(width*.82,height*.55)));
}
constexpr Color wallColors[finishCount]={0xfff8e9,0xe49a72,0x849aa2,0xd3bb97,0x8e9d83,0x494f56};
constexpr Color roofColors[finishCount]={0x566b72,0x914b37,0x354b57,0x7e4a3e,0x465451,0x303640};
constexpr Color coverColors[roofCoverCount]={0,0x384958,0xae5940,0x55877a};
inline Color roofColor(Appearance style) {
    return style.cover==MatchingRoof ? roofColors[style.finish] : coverColors[style.cover];
}
void modelOrigin(Rect bounds, int turn, double height);
void openingPlanes(const Space &room,int side,const RoomWall &wall,const Opening *entry,double height,bool outside,double face=0);
void terraceRail(const Plan &plan,const Space &room,double height);
void drawColumns(const Plan &plan,int level,double z,bool cutaway);
double sceneColumnHeight(Rect bounds,double z);
void exteriorRoom(const Plan &plan,const Space &room,int highest,const Opening *entry,bool open);
void exteriorOpeningTrim(const RoomWall &wall,double clearance);
inline double wallClearance(Rect room,Rect limits,int side) {
    return side==BackSide ? room.y-limits.y : side==RightSide ? right(limits)-right(room) :
           side==FrontSide ? bottom(limits)-bottom(room) : room.x-limits.x;
}
enum WallView { FullWall, CutPartition, CutOutsideWall };
void interiorWall(double start,double length,double height,const WindowOpening *window,const Space &room,WallView view,WallFinish finish,double depth);
void archLintel(double start,double width,double lintel,double height,Color paint);
void entranceLeaf(double start,double width,double height,EntranceStyle style,bool inside,bool clear,double clearance=1.33);
void doorFrame(double start,double width,Color paint,DoorType type,double height,double depth);
void roomDetails(const Space &room,bool upward,bool cutaway=false);
