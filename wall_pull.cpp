#include "planner.h"
#include "fittings.h"

static Plan &pulledPlan() {return app.menu==HouseIdeas ? proposedHome : app.plan;}

static bool canPull() {
    return app.model && app.modelView!=FloorStack && !app.room.id && !app.sitePanel && !app.walk.active && !app.confirmation &&
           !app.ruler.active && !app.roof.item && (app.menu==HouseIdeas ? app.ideaValid : !app.menu);
}

static bool gripAt(Point mouse,WallGrip &grip) {
    Point location;
    double height;
    int id=modelSurface(mouse,location,height);
    const Plan &plan=walkPlan();
    int index=findSpace(plan,id);
    if (index<0) return false;
    const Space &room=plan.spaces[index];
    if (enclosed(room) && height<.15) return false;
    double nearest=enclosed(room) ? .3 : .55;
    int side=-1;
    for (int i=0;i<4;++i) {
        Point p=localPoint(room.bounds,location,i);
        if (fabs(p.y)>nearest || p.x<-epsilon || p.x>(i%2 ? room.bounds.h : room.bounds.w)+epsilon) continue;
        side=i;nearest=fabs(p.y);
    }
    if (side<0 || (exteriorView(app.modelView) && !outsideWall(plan,index,side))) return false;
    grip={};
    grip.room=room.id;
    grip.side=(Side)side;
    grip.point=location;
    grip.z=height;
    return true;
}

bool findGrip(Point mouse,WallGrip &grip) {
    grip={};
    if (!canPull() || !contains(app.view.canvas,mouse) || hit(mouse).action) return false;
    if (findOpeningGrip(mouse,grip)) return true;
    grip={};
    double reach=app.touch ? 13 : 4;
    const Point around[]={{0,0},{0,-reach},{0,reach},{-reach,0},{reach,0}};
    for (Point shift:around)
        if (gripAt({mouse.x+shift.x,mouse.y+shift.y},grip)) return true;
    return false;
}

static double gridStep(const Plan &plan) {return plan.metric ? .1/metresPerFoot : .5;}

bool beginPull(Point mouse) {
    WallGrip grip;
    if (!findGrip(mouse,grip)) return false;
    app.before=walkPlan();
    if (grip.opening.room) {
        if (!beginOpeningPull(grip)) return false;
    } else {
        double z=grip.z;
        Point near=grip.point,far=near,a,b;
        (grip.side%2 ? far.x : far.y)+=1;
        if (!modelPoint(near,z,a) || !modelPoint(far,z,b)) return false;
        grip.axis={b.x-a.x,b.y-a.y};
        grip.origin=grip.position=grip.wanted=wallLine(app.before.spaces[findSpace(app.before,grip.room)].bounds,grip.side);
    }
    app.grip=grip;
    app.start=mouse;
    app.moved=app.blocked=false;
    app.messageUntil=0;
    app.holdFrame=true;
    app.drag=PullWall;
    return true;
}

static bool alignWall(double &target,double reach) {
    const Plan &plan=app.before;
    bool vertical=app.grip.side%2;
    double best=reach,chosen=target;
    for (int i=-1;i<plan.spaces.count;++i) {
        Rect r=i<0 ? placementBounds(plan.plot) : plan.spaces[i].bounds;
        const double lines[]={vertical ? r.x : r.y,vertical ? right(r) : bottom(r)};
        for (double line:lines) {
            double distance=fabs(line-target);
            if (distance<best) {best=distance;chosen=line;}
        }
    }
    target=chosen;
    return best<reach;
}

void dragGrip(Point delta) {
    WallGrip &grip=app.grip;
    if (grip.opening.room) {dragOpening(delta);return;}
    const Plan &before=app.before;
    Plan &plan=pulledPlan();
    Point axis=grip.axis;
    double length=hypot(axis.x,axis.y),least=modelScale()*.35;
    if (length<epsilon) axis={0,least};
    else if (length<least) axis={axis.x*least/length,axis.y*least/length};
    double step=gridStep(before);
    double raw=grip.origin+(delta.x*axis.x+delta.y*axis.y)/(axis.x*axis.x+axis.y*axis.y);
    double wanted=raw;
    bool aligned=alignWall(wanted,fmin(.45,9/hypot(axis.x,axis.y)));
    if (!aligned) wanted=round(raw/step)*step;
    if (fabs(wanted-grip.wanted)<epsilon) return;
    double direction=wanted<grip.origin ? -1 : 1;
    grip.wanted=wanted;
    if (grip.limit && (wanted-grip.refused)*direction>=0 && (grip.refused-grip.origin)*direction>0) return;
    int index=findSpace(before,grip.room);
    Records<int> rooms;
    wallRooms(before,index,grip.side,exteriorView(app.modelView),rooms);
    double reached=wanted,refused=wanted;
    PullLimit limit=fabs(wanted-grip.origin)<epsilon ? FreeWall : pullWall(plan,before,rooms,grip.side,wanted),first=limit;
    if (limit) {
        int steps=(int)ceil(fabs(wanted-grip.origin)/step)-1;
        for (;steps>0 && limit;--steps) {
            reached=grip.origin+direction*steps*step;
            limit=pullWall(plan,before,rooms,grip.side,reached);
            if (limit) {refused=reached;first=limit;}
        }
        if (limit) reached=grip.origin;
        for (int i=0;i<26;++i) {
            double middle=(reached+refused)*.5;
            PullLimit next=pullWall(plan,before,rooms,grip.side,middle);
            if (next) {refused=middle;first=next;}
            else reached=middle;
        }
        if (fabs(reached-grip.origin)>epsilon) pullWall(plan,before,rooms,grip.side,reached);
    }
    if (fabs(reached-grip.origin)<=1e-4) {plan=before;reached=grip.origin;}
    if ((first && !grip.limit) || (aligned && !grip.aligned)) app.sound=StepSound;
    grip.limit=first;
    grip.refused=refused;
    grip.aligned=aligned;
    grip.position=reached;
}

void gripArrows(Point middle,Point direction,Color tint) {
    double dx=direction.x,dy=direction.y,length=hypot(dx,dy);
    if (length<1) {dx=0;dy=length=1;}
    dx/=length;dy/=length;
    double reach=app.touch ? 25 : 19;
    for (int sign=-1;sign<=1;sign+=2) {
        Point tip={middle.x+dx*reach*sign,middle.y+dy*reach*sign};
        Point wing={tip.x-dx*8*sign,tip.y-dy*8*sign};
        Point arrow[3]={tip,{wing.x-dy*6,wing.y+dx*6},{wing.x+dy*6,wing.y-dx*6}};
        line(middle.x,middle.y,wing.x,wing.y,graphite,5,.8);
        poly(arrow,3,graphite,3.4,.8);
        line(middle.x,middle.y,wing.x,wing.y,paper,2.6);
        poly(arrow,3,paper,0);
    }
    circle(middle.x,middle.y,5,graphite,.8);
    circle(middle.x,middle.y,3.6,tint);
}

void gripLabel(Point at,const char *text,bool limited) {
    double font=app.touch ? 15 : 14,w=textWidth(text,font,true)+20,h=font+13;
    fill({at.x-w*.5,at.y-h*.5,w,h},limited ? warning : graphite,h*.5,.94);
    label(text,at.x,at.y,font,paper,true,.5);
}

static void gripMeasure(const Plan &plan,const Space &room,int side,Point at,double z,const char *reason) {
    double size=side%2 ? room.bounds.w : room.bounds.h;
    double inward=fmin(size*.5,3.4);
    (side%2 ? at.x : at.y)+=side==BackSide || side==LeftSide ? inward : -inward;
    Point p;
    if (!modelPoint(at,z,p)) return;
    if (app.touch) p.y-=52;
    char text[80],distance[40];
    shortDistance(distance,sizeof(distance),size,plan.metric);
    snprintf(text,sizeof(text),reason ? "%s  ·  %s" : "%s",distance,reason);
    gripLabel(p,text,app.grip.limit);
}

void drawGrip() {
    const WallGrip &grip=app.grip;
    bool pulling=app.drag==PullWall;
    if (!grip.room || (!pulling && !canPull()) || (app.drag!=NoDrag && !pulling) || app.exporting) return;
    if (grip.opening.room) {drawOpeningGrip();return;}
    const Plan &plan=walkPlan();
    int index=findSpace(plan,grip.room);
    if (index<0) return;
    bool facade=exteriorView(app.modelView);
    Records<int> rooms;
    wallRooms(plan,index,grip.side,facade,rooms);
    cairo_save(pen);
    clip(app.view.canvas);
    Color tint=grip.limit && pulling ? 0xff9954 : highlight;
    for (int i=0;i<rooms.count;++i) {
        const Space &room=plan.spaces[rooms[i]];
        double base,top;
        wallHeight(room,grip.side,base,top);
        Rect r=room.bounds;
        double line=wallLine(r,grip.side);
        Point a=grip.side%2 ? Point{line,r.y} : Point{r.x,line},b=grip.side%2 ? Point{line,bottom(r)} : Point{right(r),line};
        Point corners[4];
        if (!modelPoint(a,base,corners[0]) || !modelPoint(b,base,corners[1]) ||
            !modelPoint(b,top,corners[2]) || !modelPoint(a,top,corners[3])) continue;
        poly(corners,4,tint,0,pulling ? .34 : .24);
        poly(corners,4,tint,pulling ? 2.6 : 1.8,.95);
    }
    const Space &room=plan.spaces[index];
    bool vertical=grip.side%2;
    Point center=grip.point;
    (vertical ? center.x : center.y)=wallLine(room.bounds,grip.side);
    Point middle,ahead;
    double base,top;
    wallHeight(room,grip.side,base,top);
    double z=limit(grip.z,base,top);
    Point next=center;
    (vertical ? next.x : next.y)+=1;
    if (modelPoint(center,z,middle) && modelPoint(next,z,ahead)) gripArrows(middle,{ahead.x-middle.x,ahead.y-middle.y},tint);
    if (pulling) {
        const char *reasons[]={nullptr,"Smallest size",plan.plot.setbackMode==EnforceSetbacks ? "Building line" : "Edge of the land","Next room","Most area allowed","Furniture","Doorway"};
        const char *reason=reasons[grip.limit];
        bool shrinks=(grip.wanted-grip.origin)*(grip.side==RightSide || grip.side==FrontSide ? 1 : -1)<0;
        gripMeasure(plan,room,grip.side,center,z,shrinks || grip.limit!=SmallestRoom ? reason : nullptr);
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &other=plan.spaces[i];
            Span span;
            double along=localPoint(room.bounds,center,grip.side).x;
            if (i==index || other.floor!=room.floor || sharedWallSide(room.bounds,other.bounds,span)!=grip.side ||
                along<span.start || along>span.end) continue;
            gripMeasure(plan,other,(grip.side+2)%4,center,z,!shrinks && grip.limit==SmallestRoom ? reason : nullptr);
            break;
        }
    }
    cairo_restore(pen);
}
