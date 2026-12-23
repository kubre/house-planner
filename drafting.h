#pragma once

#include "planner.h"
#include "fittings.h"

enum Layer : unsigned char {
    WallLayer, WallFill, SiteFill, OutlineLayer, DetailLayer, DoorLayer, WindowLayer, StairLayer, FixtureLayer,
    HiddenLayer, DimensionLayer, TextLayer, LandLayer, SetbackLayer, GroundLayer, SectionLayer, GridLayer, layerCount
};

struct DraftLine {Point a,b;Layer layer;};
struct DraftArc {Point center;double radius,start,end;Layer layer;};
struct DraftArea {Point corners[4];Layer layer;};
struct DraftNote {
    Point at;
    double size;
    float align;
    bool vertical,bold,masked;
    Layer layer;
    char text[72];
};

struct Draft {
    double ratio;
    Records<DraftLine> lines;
    Records<DraftArc> arcs;
    Records<DraftArea> areas;
    Records<DraftNote> notes;
};

constexpr double pageUnit=pageWidthMillimetres/1500;
inline double onPaper(const Draft &d,double millimetres) {return millimetres*d.ratio/304.8;}
void stroke(Draft &d,Point a,Point b,Layer layer);
void box(Draft &d,Rect r,Layer layer);
void solidArea(Draft &d,Point a,Point b,Point c,Point e,Layer layer);
void capitals(char *text);
void mirrorDraft(Draft &d,double length);
void roundMark(Draft &d,Point center,double radius,Layer layer);
void arc(Draft &d,Point center,Point from,Point to,Layer layer);
void note(Draft &d,Point at,const char *text,double size,double align=.5,bool bold=false,bool vertical=false,bool masked=false);
double noteWidth(const Draft &d,const char *text,double size,bool bold);
void outlineAreas(Draft &d,const Records<Rect> &areas,Layer edge,Layer inside);
void sortPoints(Records<double> &points);
void dimensions(Draft &d,Records<double> points,bool vertical,double at,double from,bool metric);
Rect draftExtent(const Draft &d);
void drawDraft(const Draft &d,Point origin);
void beginExchange(FILE *file);
double addExchange(FILE *file,const Draft &d,double left);
void endExchange(FILE *file);

struct OpeningType {
    bool window,sliding,entrance,outside;
    DoorType form;
    int width,height,sill,count;
};

struct Quantities {
    double wallVolume,insideWall,outsideWall,ceiling,dryFloor,wetFloor,stairFloor,openFloor,window,railing,slab,columnVolume,plotWallLength,plotWallVolume;
};

constexpr double doorHead=7.35,slabDepth=.42;
Quantities measureFloor(const Plan &plan,int level);
struct ColumnType {int width,length,top,count;};
void columnTypes(const ColumnLayout &layout,Records<ColumnType> &types);
void columnDraft(Draft &d,const Plan &plan,const ColumnLayout &layout);
void openingTypes(const Plan &plan,Records<OpeningType> &types);
void openingTag(char (&text)[14],const Records<OpeningType> &types,int index);
void floorDraft(Draft &d,const Plan &plan,int level,const Records<OpeningType> &types);
void sectionDraft(Draft &d,const Plan &plan,int index);
void elevationDraft(Draft &d,const Plan &plan,int side);
void siteDraft(Draft &d,const Plan &plan);
void drawingTitle(Draft &d,const char *name);
void namePage(const char *title,const char *detail);
void finishPage();
Rect builtExtent(const Plan &plan);
int drawingSheets(int page);

struct PrintState {View view;int level;Step step;FileType exporting;Action menu;};
PrintState beginPrint(FileType type);
void endPrint(const PrintState &state);
void printDocument();
bool writeCad(FILE *file);
