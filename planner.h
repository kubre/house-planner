#pragma once

#include "drawing.h"

enum Action {
    None, PlotTab, SpacesTab, SetFeet, SetMetres, ShapeChoice, EditField, ChangeFloor,
    NewFloor, AddSpace, PickSpace, Remove, Rotate, StartLink, SelectTool, HandTool,
    ZoomIn, ZoomOut, Fit, Undo, Redo, Export, ToggleFurniture, ClearFloor, StartOver,
    ToggleGrid, ShowPlan, ShowModel, Duplicate, RemoveLink, SaveCopy, OpenPlan,
    DeleteFloor, CopyFloor, Rename, ShowMenu, Cancel, Confirm, TurnModel, ToggleLevels,
    PickCorner, ShareWalls, SwitchUnits, ToggleBelow, OpenSpaceTab,
    ChooseProportions, ChooseArea, AdjustProportions, ChooseGap, NudgeGap, DragGap,
    MatchGaps, QuickAdd, ChangeSize, FurnishFloor, OtherLayout, MoreLayouts, KeepRoom, DrawSpace, ChangeKind, Arrange, Swap,
    BrowsePlans, SelectPlan, BlankPlan, VersionPage, ExportFile,
    HouseIdeas, GroundChoice, BedroomChoice, ToggleExtra, FlipHome, PreviewFloor, UseHome,
    AddHere, ToggleDoor, JoinRooms, SplitRoom, ChangeDivision, CloseSelection, Dismiss, FitToPlot,
    ChooseSetbackMode, BalconyPanel, BalconySide, BalconyDepth, AddBalcony, FloorActions, NorthDial, RoomActions, PlacePerson, EditPartition, FollowLink, AddStairs, StartHome, ChooseLayout,
    CheckPlan, ReviewConcern, ApplyRepair, ReviewFloor, EditRoom, ShowConcern, FixConcern, FixAll,
    ComparePlan, CompareFloor, ShowExterior, ShowStreet, ChooseFinish, ChooseRoof, ChooseCladding, ChooseRoofCover,
    SelectEdge, AdjustEdge, LeaveSpace, SetEdgeGap, ChooseRoomType, EditTrialLand,
    FloorOptions, SetFloorCount, PreviewExterior, MoreSpaces, PositionStairs, ToggleSizes, SelectStairs,
    EnterWalk, ExitWalk, VisitFloor, WalkControl, WalkMap, TakeStairs, WalkStart, CrossDoor,
    EditRoads, SelectBoundary, SelectSetback, SetMainRoad, SetSurrounding, ShiftRoad, FaceStreet,
    SelectSiteTab, AdjustSite, SetHouseFloors, ToggleOpposite, ToggleLayoutEdge, ToggleClosedEdge, JoinNeighbour, ApplyMinimum, SetSolarTime,
    SetStudyDay, SetNorth, SetHemisphere, SetYardSurface, SetFence, SetTank, AdjustOverhang, ChooseSunView,
    TouchPage, TouchKey, TouchBack, ChooseTouchRoom, SizeBasis, TouchFloor, TouchView,
    FurnishRoom, LeaveRoom, RoomPlan, RoomModel, RoomCategory, ChooseConfiguration,
    ChooseToilet, ChoosePalette, ChooseFlooring, ChoosePaint, NextRoom, EnlargeRoom,
    BrowseFloors, FloorPage, CloseFloors, RoofTerrace,
    AddFurniture, SelectCollection, ShowCollections, PlaceFurniture, SwapFurniture, TurnFurniture,
    CopyFurniture, RemoveFurniture, FinishFurniture, ClearFurniture, CloseCatalogue, DeselectFurniture,
    ShowItemSize, AdjustItemSize, ItemHandle,
    ClearDoorway, WalkCamera, ChangeLight, ToggleWalls,
    ChooseFront, ChooseWorktop, ChooseTile, ChooseMetal, ChooseBasin, ChooseMirror, ChooseCooktop, ChooseSinkSide, ResetFittings,
    Measure, InspectSize, MeasureDistance, SnapMeasure, FocusMeasure, CloseMeasure,
    RoomInside, EditWalkRoom, EditWindows, WindowSide, ChooseWindow, ChooseCover, WindowPosition, WindowWidth, AdjustWindowHeight, AdjustWindowSill, ShowOpeningSize,
    PickWindow, PickEntrance, OpeningHandle, PickDoorway, AddDoorway, EditEntrance, EntrancePosition, EntranceWidth, ChooseEntrance, RemoveEntrance, RestoreEntrance, RoomOutside,
    DoorPosition, DoorWidth, DoorForm, DoorHandle, ChooseRoomStyle, MatchRoomStyle, RestoreRoomStyle,
    ChooseInterior, InteriorFloor, ChooseSink, ChooseStorage, ChooseOven, ChooseFridge, ChooseShower, ChooseTub, ChooseSpray,
    DecorSide, ChooseWallFinish, ChooseWallArt, ChooseLamp, SetLighting, SaveView,
    PlanDetails, DetailsTab, DetailsFloor, RoomPage, DetailsPlan, DetailsModel, DetailsWalk,
    ChooseStairForm, TurnStairs, AdjustConstruction, ResetConstruction,
    NudgeLimit, ShowLimits, StyleRoom, StyleHome, ToggleSound,
    BrowsePlaces, PlacePage, SelectPlace, ChooseHouseForm, ShareSide,
    BlankFlat, FlatEntrance, FlatWall,
    PlaceRoofItem, TurnRoofItem, CopyRoofItem, RemoveRoofItem, ResizeRoofItem, CoverStairs,
    ViewDrawings, ShowSheet, ChooseExterior, ExteriorColours, TogglePlotWall
};

enum Step { Land, Rooms, Margins };
enum FileType { NoFile, Picture, Document, Editable, ModelImage, ViewImage, CadDrawing, CoverImage };
void drawCover();
bool collectingSheets();
enum LayoutChange { SameLayout, StairsAdded, ChangedLayout };
enum ModelView { FloorCutaway, FloorStack, HouseExterior, StreetView };
inline bool exteriorView(ModelView view) {return view==HouseExterior || view==StreetView;}
enum SiteTab { SidesTab, DimensionsTab, SetbacksTab, YardTab, SunTab, DirectionTab };
enum DetailsSection { SiteDetails, RoomDetails, ConstructionDetails, DesignGuide };

enum Field {
    NoField, Area, Width, Depth, Front, Back, Left, Right, CutWidth, CutDepth,
    SpaceWidth, SpaceDepth, Name, ProjectName, PlaceSearch, Size, CoverLimit, RatioLimit, HeightLimit, ItemWidth, ItemDepth,
    OpeningWidth, WindowHeight, WindowSill,
    SiteSetback, RoadWidth, ApproachWidth, BendOffset, AdjacentDepth, NeighbourHeight, NeighbourGap, PlotMinimum, RoadMinimum, HouseMinimum,
    TrueNorth, Latitude, StudyDay, SolarTime, PlotNumber
};

inline bool lengthField(Field field) {
    return field==HeightLimit || (field>=Width && field<=Right) || field==SpaceWidth || field==SpaceDepth ||
           (field>=ItemWidth && field<=HouseMinimum);
}

enum Drag {
    NoDrag, TurnNorth, ScalePerson, Pan, Move, Resize, PlotWidth, PlotDepth, ChangeNotch, Place, Orbit,
    Proportions, SetGap, FromPalette, PickOnLand, MoveRoad, MoveBend, MoveFurniture, MeasureLine, MoveDoor, MoveOpening, MoveRoofItem, PullWall
};

struct Target {
    Rect r;
    Action action;
    int value;
    const char *tip;
};

struct View {
    Rect canvas;
    double scale;
    Point origin;
};

struct Wall {
    int first, second, edge;
    Point start, end;
};

struct StairTrip {
    int lower,upper,direction;
    double elapsed;
    bool climbing;
};

struct WalkDoor {
    Opening opening;
    int first,second;
    Span lane={};
};

struct WalkView {
    bool active, map, turning, moved, approaching;
    bool follow,moving;
    int level, room, held;
    Point position, start, angle, destination;
    double yaw, pitch, height;
    double bearing,stride,motion,tilt,zoom;
    double lens=1;
    Rect mapBounds;
    double mapScale;
    Point mapOrigin;
    unsigned long long pressed;
    StairTrip trip;
    Records<Rect> obstacles;
    Records<WalkDoor> doors;
    Records<Point> route;
};

enum RoomTab { ArrangementTab, ColourTab, FinishTab, FittingTab, SurfaceTab, StyleTab, EquipmentTab, DecorTab };

struct OpeningPick {
    int room;
    Side side;
    bool entrance;
    int other=0;
};

struct OpeningShift {
    OpeningPick pick;
    Point axis;
    double start,travel,width,origin,line;
    int edge;
    bool aligned;
};

struct OpeningPlane {
    OpeningPick pick;
    double coordinate,start,end,bottom,top;
    bool cut;
};

enum GripEdge {WholeOpening, LowEnd, HighEnd, SillEdge, HeadEdge};
enum GripTravel {AnyTravel, AlongWall, UpWall};

struct WallGrip {
    OpeningPick opening;
    GripEdge edge;
    GripTravel travel;
    Point rise;
    double sill,head;
    int room;
    Side side;
    Point point;
    double z;
    Point axis;
    double origin,position,wanted,refused;
    PullLimit limit;
    bool aligned;
};

struct RoomEditor {
    int id,category;
    bool flat;
    double savedAngle,savedTilt,savedZoom;
    Point savedOffset;
    ModelView savedView;
    Configuration proposal=Automatic;
    Rect expansion={};
    int item=0,collection=0,originalTurn=0;
    Point center={};
    bool catalogue=false,collections=false,swap=false;
    Decor original={};
    int obstruction=-1;
    Opening obstructedDoor={};
    bool inside=false,savedModel=false,resume=false;
    int windowSide=-1,decorSide=0;
    InteriorStyle initialStyle={};
    WallFinish initialWalls[4]={};
    bool stylePictures=false,sizing=false;
    bool entrance=false,outside=false;
    double openingShiftY=0;
    int wallRoom=0;
};

struct RulerView {
    bool active, tape, pan;
    bool snap=true;
    int level;
    int room=-1, item=-1;
    Opening door;
    WindowOpening window;
    Point points[2];
    int ends;
    Rect focus;
    double zoom=1;
    Point offset;
};

struct SheetView {
    int page=0;
    double zoom=1,scroll=0;
    Point offset;
};

struct RoofView {
    int room=0,item=0,heldRoom=0,heldItem=0;
};

enum Sound { NoSound, StepSound, PlaceSound, DoneSound, StopSound };

struct HomeProgress {
    int done,total;
    const char *text;
    Action action;
    int value;
};

struct Editor {
    Plan plan;
    Plan before;
    int level, selected, linkSource;
    Step step;
    bool hand, grid, furniture, model, sharedWalls, below, matchGaps, showSizes;
    bool floorActions, roomActions, northOpen;
    int balconyRoom, balconySide, balconyDepth;
    bool exteriorColours;
    BalconyPlacement balconyPreview;
    Point northCenter;
    double northAngle;
    bool anchored, drawing, replacing, dividing, across, insideSizes;
    Wall wall;
    int dropTarget;
    Point anchor;
    Rect slider;
    int lastAdded;
    int alternative,swapSource;
    int layoutChoice;
    double panelScrollLimit;
    double zoom;
    Point offset, mouse;
    View view, initialView;
    Records<Target,160> targets;
    int targetCount;
    Drag drag;
    OpeningShift opening;
    WallGrip grip;
    Rect modelFrame;
    bool holdFrame;
    Point start, initialOffset;
    int handle, dragLevel;
    Field activeEdge;
    Point edgeAnchor;
    bool moved, blocked, refit;
    Conflict conflict;
    char refusal[180];
    bool hasPreview;
    Rect ghost;
    Kind placing;
    Field field;
    char input[80];
    bool replace;
    char message[220];
    bool error;
    unsigned long long messageUntil;
    unsigned long long hoverSince;
    bool dirty, saved, kept, draftUnavailable;
    int panelHeight;
    double scroll;
    FileType exporting;
    Action menu;
    bool openRequested;
    Action confirmation;
    HomeOptions options;
    int ideaLevel, ideaSelected, alternativeCount, activeLayout, repairLayout;
    bool ideaValid, ideaSwap, upperLayouts, trialLand, floorOptions, addingRoom;
    bool individualFloors;
    LayoutChange groundChange;
    int sampleGround;
    bool sampleFits;
    Target floorSample, homeSample;
    int sampleLevel;
    Rect lastControl;
    int sampleSpace;
    bool sampleMovesRooms, sampleAddsStairs;
    double ideaZoom;
    Point ideaOffset;
    double azimuth,elevation,modelZoom;
    Point modelOffset,initialAngle;
    ModelView modelView;
    LightMode light;
    PlanReview review;
    int concern;
    int comparedPlan, comparisonFloor;
    DetailsSection detailsSection;
    bool detailsInside;
    int detailsFloor,roomPage;
    WalkView walk;
    bool sitePanel;
    Side siteSide;
    double bendPosition;
    SiteTab siteTab;
    bool touch;
    RoomEditor room;
    RulerView ruler;
    RoofView roof;
    SheetView sheets;
    Action floorPicker;
    int floorPage,interiorFloor;
    bool interactive,silent,limits;
    Sound sound;
    char placeQuery[80];
    double placeTop;
};

extern Editor app;
extern Plan proposedHome;
constexpr const char *layoutNames[layoutCount]={"Grove","Hearth","Loft","Harbour","Meadow","Ridge"};
extern Plan layouts[layoutCount];
bool canUndo();
bool canRedo();
extern char saveDirectory[1024];
const char *levelName(int level,const Plan &plan=app.plan);
void floorTitle(char *text,int size,int level,const Plan &plan=app.plan);
bool roofShown();
bool roofPieceSelected();
bool roofStairsCovered();
int largestTerrace();
bool editRoof(Action action,int value);
bool pressRoofItem(Point p);
void dragRoofItem(Point travel);
void drawRoofSelection();
void roofTiles(Rect r,int columns,double gap);
double roofItemControls(double x,double y,double w,double height);
const char *lengthUnit();
const char *areaUnit();
const char *spaceName(const Space &s);
Point screen(Point p);
Point world(Point p, View view);
Rect screenRect(Rect r);
Target hit(Point p);
void target(Rect r, Action action, int value=0, const char *tip=nullptr);
void button(Rect r, Action action, int value, Icon glyph, const char *title,
            bool active=false, bool solid=false, bool framed=false, const char *tip=nullptr);
void commandBar(double width, const char *mode);
void lightButton(Rect area);
void exteriorChoices(Rect panel,Appearance style);
void commandButton(Rect r, Action action, Icon glyph, const char *title, bool active=false, bool primary=false, const char *tip=nullptr);
void render(int width, int height);
void drawPlan();
const Plan &movingPlan(const Plan &plan,int level,bool preview);
bool roomsMoving();
bool tracing();
bool floorPictureFading();
bool homePicturesWaiting();
bool floorPictureWaiting();
void retireTrace();
extern void (*exportProgress)(double);
void startGraphics();
void drawRoomUse(const Plan &plan,int level,bool preview);
HomeProgress homeProgress();
void drawProgress(Rect r);
constexpr int soundRate=44100;
int soundSamples(Sound sound,float *samples,int capacity);
void limitText(char *text,int size,const Plan &plan,BuildingLimit limit,bool proposed);
void conflictText(char *text,int size,const Plan &plan,const Conflict &conflict,bool proposed);
void concernText(char *text,int size,const Plan &plan,const Concern &issue);
const char *repairName(const Plan &plan,const Concern &issue);
const PlanReview &liveReview();
void drawMessage(const char *text,Point center,double width,bool error);
void drawConflict(const Plan &plan,const Conflict &conflict);
void drawProblems(const Plan &plan,int level);
void drawRefusal();
void drawConcernStatus(Rect r);
bool fieldProblem(char *text,int size);
void doorControls(Rect panel,const Plan &plan,const Space &a,const Space &b,int link);
void drawRoomEditor(double width,double height);
void prepareStylePictures(const Plan &plan,const Space &room);
void drawStylePicture(Rect r,int index);
constexpr int homeStyleCount=6;
static_assert(homeStyleCount==paletteCount);
struct ExteriorStyle {const char *name;Finish finish;RoofForm roof;Cladding cladding;RoofCover cover;};
extern const ExteriorStyle exteriorStyles[homeStyleCount];
bool furnishedFloor(const Plan &plan,int level);
void drawHomePicture(Rect r,int index);
bool plotWalled(const Plot &plot);
void exteriorStyleTiles(Rect panel,int columns,Appearance style);
void interiorStyleTiles(Rect panel,int columns,const Plan &plan);
void measureAction(Action action);
void pressMeasure(Point p,int button);
void moveMeasure(Point p);
void releaseMeasure(Point p);
void drawRuler(double width,double height);
void drawMeasurePlan(const Plan &plan,int level);
void drawShower(const Space &room,const RoomWall *walls,double scale,bool edit);
void drawWindowMarks(Rect bounds,double scale,const RoomWall *walls,int selected=-1,int room=0);
void openingHandles(Point first,Point last);
void entranceTarget(Opening door,double scale,int room);
void drawFurniturePanel(Rect panel,const Space &room,bool compact);
void editFurniture(Space &room,Action action,int value);
bool resizeItem(Field field,double length,int step=0);
void itemLengthField(Rect r,Field field,double value);
void pickFixture(Point point);
bool selectFurniture(Point point,int handle=0);
void dragFurniture(Point point);
void releaseFurniture(bool cancel);
void setDecor(Space &room,const Decor &decor);
void checkClearance();
Point modelDistance(Point change);
void floorNavigation(Rect r,Action action,int level,int floors,bool selected=true);
void setbackModes(Rect r);
double wrappedText(const char *text,double x,double y,double w,double size,Color c);
double houseForms(double x,double y,double w);
void sharedWall(Rect r);
void stairMap(Rect map,const Plan &plan,const Space &stairs);
void sizeText(char *text,int size,double width,double depth);
void squareText(char *text,int size,double squareFeet,bool metric);
void placeMenu(double width,double height);
double buildingLimits(double x,double y,double w);
void balconyControls(Rect r);
void drawFloorPicker(double width,double height);
bool handleFloorPicker(Action action,int value);
const char *furnishingTitle(Kind kind);
void drawReview(double width, double height, double panel, double left);
void drawPlanDetails(double width,double height);
void stairControls(Rect area,const Space &room);
void detailsAction(Action action,int value);
void markDoors(const Concern *issue);
bool drawModel(const Plan &plan, int level, ModelView mode, bool miniature=false);
bool quickModel(const Plan &plan,int level,ModelView mode);
bool drawInteriorView(const Plan &plan, Rect frame);
bool interiorScene(const Plan &plan,Rect frame,const WalkView &view);
const Plan &walkPlan();
void startAtEntrance();
void startWalk(int level, int id=0);
bool positionInRoom(const Space &room,bool reset=false);
void walkCommand(Action action, int value=0);
void prepareWalk(const Plan &plan);
bool onWalkSurface(const Plot &plot,Point point,int level);
double groundHeight(const Plot &plot,Point point);
bool intersects(Rect r,Point a,Point b);
bool clearStep(Point from,Point to);
void walkToPoint(Point place);
void pressWalk(Point p);
void lookAround(Point p);
void releaseWalk(Point p);
bool advanceWalk(double seconds, double forward, double across, double turn);
void drawWalk(double width, double height);
bool doorView(const Plan &plan,WalkView &view);
void drawWalkMap(const Plan &plan, Rect frame);
const char *plotPosition(const Plot &plot,Point position);
bool drawDoorAction(Rect bounds);
int connectingStair(const Plan &plan, int direction);
const Plan &houseExample(HomeOptions options);
bool drawHouseExample(Rect frame);
bool drawDesignPicture(int index,Rect frame);
bool drawComparedHome(int side,const Plan &plan,Rect frame);
void releaseModel();
int modelSpace(Point mouse);
int modelSurface(Point mouse,Point &location,double &z);
int wallSurface(Point mouse,Point &location);
bool modelPoint(Point at,double z,Point &point);
double modelScale();
void wallHeight(const Space &room,int side,double &base,double &top);
const OpeningPlane *visibleOpening(OpeningPick pick);
bool openingCorners(const OpeningPlane &plane,double inset,Point (&corners)[4]);
bool openingShift(const Plan &plan,OpeningPick pick,OpeningShift &slide);
void stretchOpening(const OpeningShift &slide,int end,double change,double &start,double &travel,double &width);
void placeOpening(Plan &plan,double start,double travel,double width);
void slideDoor(double distance);
bool findGrip(Point mouse,WallGrip &grip);
bool findOpeningGrip(Point mouse,WallGrip &grip);
bool beginOpeningPull(WallGrip &grip);
void dragOpening(Point delta);
void drawOpeningGrip();
void drawOpeningDrag();
void findAlignments(const Plan &plan,OpeningPick pick);
void slideOpening(Plan &plan,double distance,double pixels);
void gripArrows(Point middle,Point direction,Color tint);
void gripLabel(Point at,const char *text,bool limited);
bool beginPull(Point mouse);
void dragGrip(Point delta);
void drawGrip();
OpeningPick modelOpening(Point mouse);
bool selectedOpening(OpeningPick pick);
void markOpening();
void markDoorPosition(const Space &room,Opening door,int other);
void drawFloorContents(const Plan &plan, int level, bool preview, bool pictured=false);
void drawStairArrow(const Plan &plan,const Space &room,Rect r,double scale);
bool drawFloorPicture(const Plan &plan,int level);
void drawComparisonFloor(const Plan &plan, int level, Rect frame, double scale);
void miniature(const Plan &plan,Rect frame,int level=-1,bool close=false);
const Plan &floorPreview(int idea);
const Plan &otherLayout(int index);
double otherLayouts(Rect r,int columns);
void moreLayouts();
void keepRoom(int id);
void releaseRooms();
bool layoutsShown();
void drawKeptRooms(const Plan &plan);
int fittingFloorIdeas(int *ideas);
void floorIdeaTile(Rect tile,int idea);
void drawLand(Rect bounds);
void drawSurroundings(Rect bounds, Plot plot, bool land);
void drawSitePanel(Rect panel, const Plan &plan);
void drawPlotSummary(Rect area);
void setbackLabel(char *text,int size,const Plot &plot,int side);
bool drawSiteDiagram(Rect area);
void drawSetbackDistances(Rect plot,bool land);
void siteLength(char *out,int size,double feet);
void drawSiteTools(Rect panel,const Plan &plan);
void drawCompass(Rect view,const Plot &p);
inline constexpr const char *sideNames[]={"Back","Right","Front","Left"};
void drawSetbackLimit(const Plot &p,Side side);
void setbackReport(char *text,int size,const Plot &p,Side side);
void drawSunOnPlan(const Plan &plan,int level);
double sunlitFloor(const Space &room);
const char *siteFieldName(Field field);
struct SunPosition {
    double azimuth,elevation;
    Point towards;
};

struct SiteEdge {
    Point origin, along;
    double length;
    Point at(double x,double y) const {
        return {origin.x+x*along.x-y*along.y,origin.y+x*along.y+y*along.x};
    }
    Point local(Point p) const {
        double x=p.x-origin.x,y=p.y-origin.y;
        return {x*along.x+y*along.y,y*along.x-x*along.y};
    }
};

SiteEdge siteEdge(const Plot &plot,int side);
struct YardLayout {
    Rect strip={},tank={};
    Records<Rect,3> walls;
    Records<Rect,2> gates;
    Records<Rect,3> shades;
};

void yardLayout(const Plan &plan,int side,YardLayout &yard);
void drawYard(const Plan &plan,int level);
void drawTanks(const Plan &plan);
struct RoadApproach {
    int side=-1;
    double width=0, length=0, transition=0, offset=0;
    double bendLength() const {return offset+transition*.5;}
    double inset(double distance) const {
        if (!transition) return 0;
        double t=limit((distance+offset)/bendLength(),0,1);
        return transition*.5*t*t*(3-2*t);
    }
};
RoadApproach roadApproach(const Plot &plot,int road);
Rect houseFootprint(const Plot &plot,int side,double length);
SunPosition sunPosition(const SunStudy &study,bool evening=false);
void studyDate(char *text,int size,int day);
int studyMonth(int day,int step);
int studyDayOfMonth(int day);
int monthLength(int day);
Side nearestSide(const Plot &plot, Point p);
void drawGapHandles(const Plot &plot);
void drawFlatHandles();
void drawEdgeHandle(Point p, int side, bool hover);
bool showGroundChoices();
double planCenterY(Rect canvas);
void groundOption(Rect r, GroundUse use, bool start=false);
void drawSiteTree(double x, double y, double radius, int variant);
Point gapPosition(const Plot &plot, Field field);
double gapValue(const Plot &plot, Field field);
double aspectPosition(const Plot &plot);
int landHandle(Point mouse);
Field marginAt(const Plot &plot, Point mouse);
Field plotSide(const Plot &plot, int edge);
void drawPanel(double x, double y, double width, double height);
void notify(const char *message, bool error=false);
void initialize(bool load);
void startPan(Point p);
void press(Point p, int button);
void move(Point p);
void release(Point p);
int resizeHandle(Rect rect, Point p);
Wall wallAt(Point mouse);
Wall sharedWall(Point mouse);
int yardSide(Point mouse);
int spaceAt(Point mouse);
void previewPlacement();
void previewFloorEdit();
const Plan &displayedHome();
int displayedFloor();
void zoomAt(Point p, double factor);
Rect roomMeasurement(const Space &room);
void sizeBasisButton(Rect r);
bool parseLength(const char *text,bool metric,double &feet);
void setInput(const char *text);
bool finishField();
void execute(Action action, int value=0);
void cancelEdit();
bool savePlan(const char *file, const Plan &plan);
bool loadPlan(const char *file, Plan &plan);
bool writePlan(FILE *out, const Plan &plan);
bool readPlan(FILE *in, Plan &plan);
bool saveSession();
void resumeSession();
void autosave();
void exportName(char *name,int size,FileType type);
const char *fileExtension(FileType type);
void sheetAction(Action action,int value);
void drawSheets(double width,double height);
void moveSheet(Point p);
void releaseSheet(Point p);
bool exportDrawing(const char *path, FileType type);
bool writeDrawing(FILE *file, FileType type);
bool openDesign(const Plan &plan);
void saveVersion();
constexpr int pageSize=6;
struct SavedDesign {
    Plan plan;
    char date[48];
};
extern SavedDesign designs[pageSize];
extern int designPage, designCount;
extern bool showingExamples, showingHistory;
void readExamples();
void readDesigns(int page);
bool keepDesign(const Plan &plan=app.plan,const char *directory=saveDirectory);
unsigned long long now();
