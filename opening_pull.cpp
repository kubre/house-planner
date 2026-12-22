#include "planner.h"
#include "fittings.h"

constexpr double frameMargin=.13;

static Records<Span> alignedEdges;
static Records<double> alignedHeights;

static bool window(OpeningPick pick) {return !pick.entrance && !pick.other;}

static double wallOrigin(const Space &room,int side) {return side%2 ? room.bounds.y : room.bounds.x;}

static double along(Point a,Point direction) {
    return (a.x*direction.x+a.y*direction.y)/(direction.x*direction.x+direction.y*direction.y);
}

bool findOpeningGrip(Point mouse,WallGrip &grip) {
    OpeningPick pick=modelOpening(mouse);
    if (!pick.room || (pick.other && exteriorView(app.modelView))) return false;
    const OpeningPlane *plane=visibleOpening(pick);
    Point corners[4];
    if (!plane || !openingCorners(*plane,frameMargin,corners)) return false;
    Point across={corners[3].x-corners[2].x,corners[3].y-corners[2].y},up={corners[0].x-corners[2].x,corners[0].y-corners[2].y};
    double width=hypot(across.x,across.y),height=hypot(up.x,up.y);
    double low=plane->start+frameMargin,high=plane->end-frameMargin;
    if (width<12 || high-low<epsilon) return false;
    grip={};
    grip.room=pick.room;
    grip.side=pick.side;
    grip.opening=pick;
    grip.axis={across.x/(high-low),across.y/(high-low)};
    grip.travel=AlongWall;
    Point from={mouse.x-corners[2].x,mouse.y-corners[2].y};
    double cross=across.x*up.y-across.y*up.x;
    bool upright=window(pick) && !plane->cut && height>12 && fabs(cross)>width*height*.2;
    double u=upright ? (from.x*up.y-from.y*up.x)/cross : along(from,across);
    double reach=app.touch ? 20 : 9;
    if (!pick.other) {
        double edge=fmin(.25,reach/width);
        grip.edge=u<edge ? LowEnd : u>1-edge ? HighEnd : WholeOpening;
    }
    if (!upright) return true;
    grip.rise={up.x/(plane->top-plane->bottom-2*frameMargin),up.y/(plane->top-plane->bottom-2*frameMargin)};
    if (grip.edge) return true;
    double v=(across.x*from.y-across.y*from.x)/cross,edge=fmin(.25,reach/height);
    const Plan &plan=walkPlan();
    const Space &room=plan.spaces[findSpace(plan,pick.room)];
    RoomWall walls[4];
    roomWindows(plan,room,walls);
    const WindowOpening &opening=walls[pick.side].window;
    bool whole=plane->top-plane->bottom-2*frameMargin>opening.head-opening.sill-.05;
    grip.edge=v<edge ? SillEdge : whole && v>1-edge ? HeadEdge : WholeOpening;
    grip.travel=!whole ? AlongWall : grip.edge ? UpWall : AnyTravel;
    if (!whole) grip.edge=WholeOpening;
    return true;
}

void findAlignments(const Plan &plan,OpeningPick pick) {
    alignedEdges.count=alignedHeights.count=0;
    Opening entry={};
    int entrance=frontEntry(plan,entry);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (!enclosed(room)) continue;
        if (room.id==entrance && entry.side==pick.side && !pick.entrance) {
            double center=entry.vertical ? entry.center.y : entry.center.x;
            alignedEdges.append()={center-entry.width*.5,center+entry.width*.5};
        }
        if (room.id==pick.room && window(pick)) continue;
        RoomWall walls[4];
        roomWindows(plan,room,walls);
        const WindowOpening &opening=walls[pick.side].window;
        if (!opening.width) continue;
        double low=pick.side>=FrontSide ? (pick.side%2 ? room.bounds.h : room.bounds.w)-opening.start-opening.width : opening.start;
        low+=wallOrigin(room,pick.side);
        alignedEdges.append()={low,low+opening.width};
        alignedHeights.append()=opening.sill;
        alignedHeights.append()=opening.head;
    }
}

bool beginOpeningPull(WallGrip &grip) {
    const Plan &plan=walkPlan();
    OpeningPick pick=grip.opening;
    if (hypot(grip.axis.x,grip.axis.y)<1.5) return false;
    const Space &room=plan.spaces[findSpace(plan,pick.room)];
    if (pick.other) {
        const Space &other=plan.spaces[findSpace(plan,pick.other)];
        Span span;
        if (sharedWallSide(room.bounds,other.bounds,span)!=pick.side) return false;
        app.handle=linkIndex(plan,room.id,other.id);
        if (app.handle<0) return false;
        Rect a=room.bounds,b=other.bounds;
        Point start={fmax(a.x,b.x),fmax(a.y,b.y)},end={fmin(right(a),right(b)),fmin(bottom(a),bottom(b))};
        app.wall={room.id,other.id,0,start,end};
        return true;
    }
    if (!openingShift(plan,pick,app.opening)) return false;
    app.opening.edge=grip.edge==LowEnd ? -1 : grip.edge==HighEnd ? 1 : 0;
    app.opening.aligned=false;
    findAlignments(plan,pick);
    if (window(pick)) {
        RoomWall walls[4];
        roomWindows(plan,room,walls);
        grip.sill=walls[pick.side].window.sill;
        grip.head=walls[pick.side].window.head;
    }
    return true;
}

static bool alignTo(double &value,double target,double &nearest) {
    double distance=fabs(value-target);
    if (distance>=nearest) return false;
    nearest=distance;
    value=target;
    return true;
}

static double smallStep() {return app.before.metric ? mm(50) : 1./6;}

void slideOpening(Plan &plan,double distance,double pixels) {
    OpeningShift &slide=app.opening;
    const OpeningPick &pick=slide.pick;
    const Space &room=app.before.spaces[findSpace(app.before,pick.room)];
    double origin=wallOrigin(room,pick.side)+slide.origin,low=origin+slide.start,step=smallStep();
    double nearest=fmin(.4,8/pixels),line=0;
    double start=slide.start,travel=slide.travel,width=slide.width;
    bool aligned=false;
    if (slide.edge) {
        int end=slide.edge;
        double from=end<0 ? low : low+width,raw=from+distance,wanted=raw;
        for (int i=0;i<alignedEdges.count;++i) {
            const double lines[]={alignedEdges[i].start,alignedEdges[i].end};
            for (double at:lines) {
                double value=raw;
                if (alignTo(value,at,nearest)) {wanted=line=at;aligned=true;}
            }
        }
        if (!aligned) wanted=from+end*(round((width+end*distance)/step)*step-width);
        stretchOpening(slide,end,wanted-from,start,travel,width);
        aligned=aligned && fabs((end<0 ? origin+start : origin+start+width)-line)<mm(2);
    } else {
        if (travel<epsilon) {
            app.blocked=true;
            snprintf(app.refusal,sizeof(app.refusal),"The %s fills this wall. Make it narrower to slide it.",pick.entrance ? "door" : "window");
            return;
        }
        Rect inside=clearInside(app.before,room);
        double corner=pick.side%2 ? inside.y : inside.x,length=pick.side%2 ? inside.h : inside.w,raw=low+distance,wanted=raw;
        auto offer=[&](double offset,double at) {
            double value=raw+offset;
            if (alignTo(value,at,nearest)) {wanted=at-offset;line=at;aligned=true;}
        };
        offer(width*.5,corner+length*.5);
        for (int i=0;i<alignedEdges.count;++i) {
            Span other=alignedEdges[i];
            offer(width*.5,(other.start+other.end)*.5);
            offer(0,other.start);
            offer(width,other.end);
        }
        if (!aligned) wanted=corner+round((raw-corner)/step)*step;
        start=limit(wanted-origin,0,travel);
        aligned=aligned && fabs(origin+start-wanted)<mm(2);
    }
    placeOpening(plan,start,travel,width);
    if (aligned && !slide.aligned) app.sound=StepSound;
    slide.aligned=aligned;
    slide.line=line;
}

static void moveUp(Plan &plan,double distance) {
    WallGrip &grip=app.grip;
    const Space &room=app.before.spaces[findSpace(app.before,grip.room)];
    RoomWall walls[4];
    roomWindows(app.before,room,walls);
    double least=walls[grip.side].window.minimumSill,most=mm(2700),smallest=mm(300),height=grip.head-grip.sill,step=smallStep();
    double raw=(grip.edge==HeadEdge ? grip.head : grip.sill)+distance,wanted=round(raw/step)*step,line=0;
    double nearest=fmin(.3,8/hypot(grip.rise.x,grip.rise.y));
    bool aligned=false;
    for (int i=0;i<alignedHeights.count;++i) {
        double value=raw;
        if (alignTo(value,alignedHeights[i],nearest)) {wanted=line=alignedHeights[i];aligned=true;}
        value=raw+height;
        if (!grip.edge && alignTo(value,alignedHeights[i],nearest)) {line=alignedHeights[i];wanted=line-height;aligned=true;}
    }
    double sill=grip.sill,head=grip.head;
    if (grip.edge==HeadEdge) head=limit(wanted,sill+smallest,fmax(most,head));
    else sill=limit(wanted,least,fmax(least,grip.edge ? head-smallest : most-height));
    if (!grip.edge) head=sill+height;
    WindowChoice &choice=plan.spaces[findSpace(plan,grip.room)].decor.windows[grip.side];
    choice=room.decor.windows[grip.side];
    if (fabs(sill-grip.sill)>epsilon || fabs(head-grip.head)>epsilon) {
        choice.sill=(unsigned short)round(sill*304.8);
        choice.height=(unsigned short)round((head-sill)*304.8);
    }
    aligned=aligned && fabs((grip.edge==HeadEdge ? head : sill)-wanted)<mm(2);
    if (aligned && !grip.aligned) app.sound=StepSound;
    grip.aligned=aligned;
    grip.position=line;
}

static void moveDoor(double distance) {
    Plan &plan=app.menu==HouseIdeas ? proposedHome : app.plan;
    DoorChoice &choice=plan.links[app.handle].door;
    const DoorChoice previous=choice;
    slideDoor(distance);
    const Space &a=plan.spaces[findSpace(plan,app.wall.first)],&b=plan.spaces[findSpace(plan,app.wall.second)];
    const Space *stairs=a.kind==Stairs ? &a : b.kind==Stairs ? &b : nullptr;
    Opening door=opening(plan,a,b,choice);
    app.blocked=stairs && (!door.width || !onLanding(plan,*stairs,door));
    if (!app.blocked) return;
    choice=previous;
    snprintf(app.refusal,sizeof(app.refusal),"Keep this door on the landing.");
}

void dragOpening(Point delta) {
    WallGrip &grip=app.grip;
    if (grip.opening.other) {moveDoor(along(delta,grip.axis));return;}
    if (grip.travel==AnyTravel) {
        double sideways=fabs(along(delta,grip.axis))*hypot(grip.axis.x,grip.axis.y);
        double upward=fabs(along(delta,grip.rise))*hypot(grip.rise.x,grip.rise.y);
        if (fmax(sideways,upward)<6) return;
        grip.travel=upward>1.3*sideways ? UpWall : AlongWall;
    }
    Plan &plan=app.menu==HouseIdeas ? proposedHome : app.plan;
    if (grip.travel==UpWall) moveUp(plan,along(delta,grip.rise));
    else slideOpening(plan,along(delta,grip.axis),hypot(grip.axis.x,grip.axis.y));
}

static bool shownPoint(Point at,double z,Point &point) {
    if (app.model && !app.room.flat) return modelPoint(at,z,point);
    point=screen(at);
    return true;
}

static void guideLine(Point a,Point b) {
    line(a.x,a.y,b.x,b.y,graphite,3.6,.6);
    dash(7,5);
    line(a.x,a.y,b.x,b.y,highlight,2);
    dash();
}

static void gapLabel(Point from,Point to,double z) {
    double length=hypot(to.x-from.x,to.y-from.y);
    Point a,b;
    if (length<.25 || !shownPoint(from,z,a) || !shownPoint(to,z,b)) return;
    line(a.x,a.y,b.x,b.y,graphite,4,.75);
    line(a.x,a.y,b.x,b.y,paper,2);
    if (hypot(b.x-a.x,b.y-a.y)<(app.touch ? 84 : 62)) return;
    char text[40];
    shortDistance(text,sizeof(text),length,walkPlan().metric);
    gripLabel({(a.x+b.x)*.5,(a.y+b.y)*.5},text,false);
}

static void drawPlacement(OpeningPick pick) {
    const Plan &plan=walkPlan();
    const Space &room=plan.spaces[findSpace(plan,pick.room)];
    bool model=app.model && !app.room.flat,vertical=pick.side%2;
    double low,width;
    if (pick.other) {
        Opening door=opening(plan,room,plan.spaces[findSpace(plan,pick.other)],plan.links[app.handle].door);
        if (!door.width) return;
        width=door.width;
        low=(vertical ? door.center.y : door.center.x)-width*.5;
    } else {
        OpeningShift now={};
        if (!openingShift(plan,pick,now)) return;
        width=now.width;
        low=wallOrigin(room,pick.side)+now.origin+now.start;
    }
    double high=low+width;
    double coordinate=wallLine(room.bounds,pick.side),z=0;
    if (model) {
        const OpeningPlane *plane=visibleOpening(pick);
        if (!plane) return;
        coordinate=plane->coordinate;
        z=plane->cut ? plane->top-frameMargin : (plane->bottom+plane->top)*.5;
    }
    auto at=[&](double u) {return vertical ? Point{coordinate,u} : Point{u,coordinate};};
    Rect inside=clearInside(plan,room);
    double from=vertical ? inside.y : inside.x,to=from+(vertical ? inside.h : inside.w);
    cairo_save(pen);
    clip(app.view.canvas);
    if (!pick.other && app.opening.aligned) {
        Point a,b;
        bool seen=true;
        double u=app.opening.line;
        if (model) {
            double base,top;
            wallHeight(room,pick.side,base,top);
            seen=modelPoint(at(u),base,a) && modelPoint(at(u),top,b);
        } else {
            double across=vertical ? plan.plot.width : depth(plan.plot);
            a=screen(vertical ? Point{0,u} : Point{u,0});
            b=screen(vertical ? Point{across,u} : Point{u,across});
        }
        if (seen) guideLine(a,b);
    }
    gapLabel(at(from),at(low),z);
    gapLabel(at(high),at(to),z);
    Point middle;
    if (shownPoint(at((low+high)*.5),z,middle)) {
        char size[40],text[48];
        shortDistance(size,sizeof(size),width,plan.metric);
        snprintf(text,sizeof(text),"%s wide",size);
        Point ends[2];
        shownPoint(at(low),z,ends[0]);
        shownPoint(at(high),z,ends[1]);
        double lift=app.touch ? 46 : 26;
        bool upright=fabs(ends[1].x-ends[0].x)<fabs(ends[1].y-ends[0].y);
        Point place=upright ? Point{middle.x,fmin(ends[0].y,ends[1].y)-lift} : Point{middle.x,middle.y-lift};
        gripLabel(place,app.blocked ? app.refusal : text,app.blocked);
    }
    cairo_restore(pen);
}

void drawOpeningDrag() {
    if (!app.moved || (app.drag!=MoveOpening && app.drag!=MoveDoor)) return;
    if (app.drag==MoveOpening) {drawPlacement(app.opening.pick);return;}
    const Plan &plan=walkPlan();
    const Space &a=plan.spaces[findSpace(plan,app.wall.first)],&b=plan.spaces[findSpace(plan,app.wall.second)];
    Span shared;
    drawPlacement({a.id,(Side)sharedWallSide(a.bounds,b.bounds,shared),false,b.id});
}

void drawOpeningGrip() {
    const WallGrip &grip=app.grip;
    bool pulling=app.drag==PullWall;
    const Plan &plan=walkPlan();
    int index=findSpace(plan,grip.room);
    const OpeningPlane *plane=visibleOpening(grip.opening);
    Point corners[4];
    if (index<0 || !plane || !openingCorners(*plane,frameMargin,corners)) return;
    const Space &room=plan.spaces[index];
    cairo_save(pen);
    clip(app.view.canvas);
    Color tint=app.blocked ? 0xff9954 : highlight;
    Point outline[]={corners[0],corners[1],corners[3],corners[2]};
    poly(outline,4,tint,0,pulling ? .2 : .26);
    poly(outline,4,graphite,4.4,.7);
    poly(outline,4,tint,2.4);
    const int ends[5][2]={{0,3},{0,2},{1,3},{2,3},{0,1}};
    Point first=corners[ends[grip.edge][0]],second=corners[ends[grip.edge][1]];
    Point middle={(first.x+second.x)*.5,(first.y+second.y)*.5};
    if (grip.edge) line(first.x,first.y,second.x,second.y,paper,4);
    if (grip.travel!=UpWall) gripArrows(middle,grip.axis,tint);
    if (grip.travel!=AlongWall) gripArrows(middle,grip.rise,tint);
    cairo_restore(pen);
    if (!pulling || !app.moved) return;
    if (grip.travel==AlongWall) {drawPlacement(grip.opening);return;}
    if (grip.travel!=UpWall) return;
    RoomWall walls[4];
    roomWindows(plan,room,walls);
    const WindowOpening &opening=walls[grip.side].window;
    cairo_save(pen);
    clip(app.view.canvas);
    Rect r=room.bounds;
    double z=plane->bottom+.11+grip.position-opening.sill,from=wallOrigin(room,grip.side),to=from+(grip.side%2 ? r.h : r.w);
    auto at=[&](double u) {return grip.side%2 ? Point{plane->coordinate,u} : Point{u,plane->coordinate};};
    Point a,b;
    if (grip.aligned && modelPoint(at(from),z,a) && modelPoint(at(to),z,b)) guideLine(a,b);
    char text[112],size[40],sill[40];
    shortDistance(sill,sizeof(sill),opening.sill,plan.metric);
    shortDistance(size,sizeof(size),opening.head-opening.sill,plan.metric);
    snprintf(text,sizeof(text),"%s high  ·  %s from floor",size,sill);
    double highest=fmin(fmin(corners[0].y,corners[1].y),fmin(corners[2].y,corners[3].y));
    gripLabel({(corners[0].x+corners[1].x)*.5,highest-(app.touch ? 46 : 26)},text,app.blocked);
    cairo_restore(pen);
}
