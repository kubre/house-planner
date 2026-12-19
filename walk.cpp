#include "planner.h"
#include "model.h"
#include "fittings.h"

const Plan &walkPlan() {
    return app.menu==HouseIdeas ? proposedHome : app.plan;
}

static int roomAt(const Plan &plan, int level, Point p) {
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor==level && contains(s.bounds,p)) return i;
    }
    return -1;
}

static Point roomPoint(const Space &s, double u, double v) {
    Rect r=s.bounds;
    int turn=roomTurn(s);
    if (turn==1) return {r.x+(1-v)*r.w,r.y+u*r.h};
    if (turn==2) return {r.x+(1-u)*r.w,r.y+(1-v)*r.h};
    if (turn==3) return {r.x+v*r.w,r.y+(1-u)*r.h};
    return {r.x+u*r.w,r.y+v*r.h};
}

static double distanceTo(Rect r,Point p) {
    double x=fmax(0,fmax(r.x-p.x,p.x-right(r)));
    double y=fmax(0,fmax(r.y-p.y,p.y-bottom(r)));
    return x*x+y*y;
}

static bool clearFloor(const Fittings &set,Point point,bool entering) {
    for (int i=0;i<set.count;++i) {
        const Fitting &item=set.pieces[i];
        if (!solidArticle(item.article)) continue;
        Rect r=item.bounds;
        if (entering && contains(inset(r,-personRadius),point)) return false;
        if (item.article==ShadeTree || item.article==FruitTree) r=inset(r,r.w*.448);
        if (distanceTo(r,point)<personRadius*personRadius) return false;
    }
    return true;
}

static bool standingPoint(const Space &s,Point &place,Point &aim) {
    int turn=roomTurn(s);
    double w=turn%2 ? s.bounds.h : s.bounds.w;
    double d=turn%2 ? s.bounds.w : s.bounds.h;
    Rect available=inset({0,0,w,d},personRadius+insideWall+.035);
    if (available.w<0 || available.h<0) return false;
    bool furnished=app.furniture || app.room.id;
    Fittings set={};
    if (furnished) set=fittings(s.kind,s.decor,w,d);
    Point preferred={fmin(w*.22,2.63),d-1.34};
    Point target={w*.53,d*.34};
    if (s.kind==Stairs || s.kind==Passage) preferred={w*.5,d-1.24};
    if (s.kind==Parking || s.kind==Garden) preferred={w*.49,d-1.03};
    if (s.kind==Bedroom) preferred={w-1.83,d-1.43};
    if (s.kind==Office || s.kind==Gym) target={w*.5,fmin(3.9,d*.31)};
    if (s.kind==Kitchen) {
        preferred={w*.48,d-(set.layout==Parallel ? 3.14 : 1)};
        target={w*.5,1.38};
    } else if (s.kind==Bath) {
        double side=set.layout==Shower ? 1.03 : w*.4;
        if (w<5.15 && set.layout!=Shower) side=w-1;
        preferred={side,set.layout==BathTub ? mm(760)+1.1 : 1.06};
        target={w*.56,d-1.21};
    }
    preferred={limit(preferred.x,available.x,right(available)),limit(preferred.y,available.y,bottom(available))};
    Point best={};
    double bestCost=1e30;
    auto consider=[&](Point p,bool entering) {
        if (!clearFloor(set,p,entering)) return;
        double dx=p.x-preferred.x,dy=p.y-preferred.y;
        double cost=dx*dx+dy*dy;
        double distance=hypot(p.x-target.x,p.y-target.y);
        if (distance<3.3) cost+=6*(3.3-distance);
        if (cost<bestCost) {bestCost=cost;best=p;}
    };
    consider(preferred,true);
    if (bestCost>epsilon) {
        for (int mode=0;mode<2 && bestCost>1e29;++mode) {
            for (int i=0;i<=12;++i) for (int j=0;j<=12;++j)
                consider({available.x+available.w*i/12,available.y+available.h*j/12},!mode);
            for (int i=0;i<set.count;++i) {
                Rect r=inset(set.pieces[i].bounds,-personRadius-.012);
                double x=limit(preferred.x,r.x,right(r)),y=limit(preferred.y,r.y,bottom(r));
                Point candidates[]={{x,r.y},{x,bottom(r)},{r.x,y},{right(r),y}};
                for (Point point:candidates) if (contains(available,point)) consider(point,!mode);
            }
        }
    }
    if (bestCost>1e29) return false;
    place=roomPoint(s,best.x/w,best.y/d);
    aim=roomPoint(s,target.x/w,target.y/d);
    return true;
}

static bool visitRoom(const Space &s) {
    Point target,place;
    if (!standingPoint(s,place,target)) return false;
    WalkView &view=app.walk;
    view.level=s.floor;view.room=s.id;
    view.height=storeyHeight*s.floor+.205;
    view.position=place;
    view.yaw=atan2(target.x-place.x,place.y-target.y);
    view.bearing=view.yaw;view.motion=0;view.stride=0;
    view.tilt=.68;view.zoom=1;
    view.pitch=s.kind==Stairs ? .11 : s.kind==Bath ? -atan2(3.3,hypot(target.x-place.x,target.y-place.y)) :
               s.kind==Bedroom ? -.35 : -.21;
    view.approaching=false;
    return true;
}

void startWalk(int level, int id) {
    const Plan &plan=walkPlan();
    if (!plan.spaces.count) {notify("Place a room to start a walk.",true);return;}
    int index=findSpace(plan,id);
    if (index<0 || plan.spaces[index].floor!=level) {
        index=-1;
        double score=-1;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor!=level) continue;
            double priority=s.kind==Hall ? 7 : s.kind==Bedroom ? 6 : s.kind==Garden ? 5 :
                            s.kind==Kitchen || s.kind==Dining ? 4 : s.kind==Office ? 3 : s.kind==Stairs ? 1 : 2;
            if (priority>score) {score=priority;index=i;}
        }
    }
    if (index<0) {
        if (app.walk.active) return;
        index=0;
    }
    WalkView &view=app.walk;
    bool map=!view.active || view.map;
    bool placed=visitRoom(plan.spaces[index]);
    if (!placed && !id) {
        for (int i=0;i<plan.spaces.count && !placed;++i) {
            if (i!=index && plan.spaces[i].floor==level) placed=visitRoom(plan.spaces[i]);
        }
    }
    if (!placed) {notify("No standing room. Move a piece or choose another room.",true);return;}
    view.active=true;
    view.map=map;
    view.held=0;view.turning=false;view.moved=false;
    app.mouse={-1,-1};
    app.floorSample=app.homeSample={};app.lastControl={};
    app.drag=NoDrag;app.hoverSince=0;app.messageUntil=0;
    app.dirty=true;
}

static bool nearDoor(Opening door, Point p) {
    if (door.width<.01) return false;
    double dx=fabs(door.center.x-p.x),dy=fabs(door.center.y-p.y);
    double along=door.vertical ? dy : dx;
    double across=door.vertical ? dx : dy;
    double shoulder=fmax(0,across-insideWall);
    double jamb=door.width*.5-.055-along;
    return across<=insideWall+personRadius+epsilon && jamb>=0 && jamb*jamb+shoulder*shoulder>=personRadius*personRadius;
}

static bool walkStep(const Plan &plan, Point p) {
    WalkView &view=app.walk;
    if (!onPlot(plan.plot,p,false)) return false;
    int from=findSpace(plan,view.room);
    int next=roomAt(plan,view.level,p);
    if (next<0 && view.level) return false;
    if (next!=from) {
        bool outside=from<0 || !enclosed(plan.spaces[from].kind);
        bool lawn=next<0 || !enclosed(plan.spaces[next].kind);
        if (!outside || !lawn) {
            if (from>=0 && next>=0) {
                const Space &a=plan.spaces[from],&b=plan.spaces[next];
                if (!linked(plan,a.id,b.id) || !nearDoor(opening(a,b),p)) return false;
            } else {
                Opening entry={};
                int room=from<0 ? next : from;
                if (frontEntry(plan,entry)!=plan.spaces[room].id || !nearDoor(entry,p)) return false;
            }
        }
    }
    if (next>=0 && (app.furniture || app.room.id)) {
        const Space &room=plan.spaces[next];
        if (room.kind!=Stairs && !clearFloor(roomFittings(room),localPoint(room.bounds,p,roomTurn(room)),false)) return false;
    }
    if (next>=0 && enclosed(plan.spaces[next].kind)) {
        const Space &s=plan.spaces[next];
        Rect r=s.bounds;
        if (!contains(inset(r,insideWall+personRadius),p)) {
            bool pass=false;
            for (int i=0;i<plan.links.count && !pass;++i) {
                Link link=plan.links[i];
                if (link.a!=s.id && link.b!=s.id) continue;
                const Space &other=plan.spaces[findSpace(plan,link.a==s.id ? link.b : link.a)];
                if (other.floor==s.floor && nearDoor(opening(s,other),p)) pass=true;
            }
            if (!pass && !view.level) {
                Opening entry={};
                pass=frontEntry(plan,entry)==s.id && nearDoor(entry,p);
            }
            if (!pass) return false;
        }
    }
    view.position=p;
    view.room=next<0 ? 0 : plan.spaces[next].id;
    return true;
}

static bool travel(double dx, double dy) {
    const Plan &plan=walkPlan();
    WalkView &view=app.walk;
    double distance=hypot(dx,dy);
    if (distance<epsilon) return false;
    int steps=(int)ceil(distance/.11);
    dx/=steps;dy/=steps;
    bool moved=false;
    Point origin=view.position;
    for (int i=0;i<steps;++i) {
        Point p=view.position;
        if (walkStep(plan,{p.x+dx,p.y+dy})) {moved=true;continue;}
        bool x=fabs(dx)>epsilon && walkStep(plan,{p.x+dx,p.y});
        bool y=fabs(dy)>epsilon && walkStep(plan,{view.position.x,p.y+dy});
        if (!x && !y) break;
        moved=true;
    }
    if (moved) {
        double x=view.position.x-origin.x,y=view.position.y-origin.y;
        view.stride=fmod(view.stride+hypot(x,y)*pi/2.16,2*pi);
        view.bearing=atan2(x,-y);
    }
    return moved;
}

bool advanceWalk(double seconds, double forward, double across, double turn) {
    WalkView &view=app.walk;
    if (!view.active) return false;
    if (view.held==1) turn-=1;
    if (view.held==2) forward+=1;
    if (view.held==3) forward-=1;
    if (view.held==4) turn+=1;
    if (forward || across || turn) view.approaching=false;
    double previous=view.stride;
    if (view.approaching) {
        double dx=view.destination.x-view.position.x,dy=view.destination.y-view.position.y;
        double distance=hypot(dx,dy),step=seconds*5.1;
        if (distance<.1 || !travel(dx*fmin(1,step/distance),dy*fmin(1,step/distance))) view.approaching=false;
        app.dirty=true;
    } else if (forward || across || turn) {
        view.yaw+=turn*seconds*1.85;
        double step=seconds*4.7/fmax(1,hypot(forward,across));
        bool moved=travel((sin(view.yaw)*forward+cos(view.yaw)*across)*step,
                          (-cos(view.yaw)*forward+sin(view.yaw)*across)*step);
        if (turn || moved) app.dirty=true;
    }
    if (view.follow) {
        double before=view.motion;
        view.motion=limit(view.motion+(view.stride!=previous ? 8 : -7)*seconds,0,1);
        if (before!=view.motion) app.dirty=true;
    }
    return forward || across || turn || view.approaching || (view.follow && view.motion>0);
}

int connectingStair(const Plan &plan, int direction) {
    const WalkView &view=app.walk;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.kind!=Stairs || s.floor!=view.level) continue;
        for (int j=0;j<plan.spaces.count;++j) {
            const Space &t=plan.spaces[j];
            if (t.floor==s.floor+direction && matchingStairs(s,t) && linked(plan,s.id,t.id)) return j;
        }
    }
    return -1;
}

void walkCommand(Action action, int value) {
    WalkView &view=app.walk;
    view.approaching=false;
    view.held=0;view.turning=false;
    if (action==ExitWalk) {
        view={};app.dirty=true;app.messageUntil=0;
        return;
    }
    if (action==WalkStart) startWalk(view.level);
    if (action==VisitFloor) startWalk(value);
    if (action==WalkCamera) {
        view.follow=!view.follow;
        view.motion=0;
        view.bearing=view.yaw;
    }
    if (action==TakeStairs) {
        const Plan &plan=walkPlan();
        int index=connectingStair(plan,value);
        if (index>=0) {
            visitRoom(plan.spaces[index]);
            view.yaw+=pi;
            view.bearing=view.yaw;
            view.pitch=-.12;
        }
    }
    if (action==WalkMap) view.map=!view.map;
    if (action==WalkControl) {view.pressed=now();view.held=value;}
    app.dirty=true;
}

void pressWalk(Point p) {
    WalkView &view=app.walk;
    app.mouse=p;
    Target t=hit(p);
    if (t.action) {execute(t.action,t.value);return;}
    view.approaching=false;
    if (view.map && contains(view.mapBounds,p)) {
        Point point={(p.x-view.mapOrigin.x)/view.mapScale,(p.y-view.mapOrigin.y)/view.mapScale};
        int index=roomAt(walkPlan(),view.level,point);
        if (index>=0 && !visitRoom(walkPlan().spaces[index])) notify("This room has no clear standing space.",true);
        app.dirty=true;
        return;
    }
    if (!contains(app.view.canvas,p)) return;
    view.turning=true;view.moved=false;
    view.start=p;view.angle={view.yaw,view.follow ? view.tilt : view.pitch};
}

void lookAround(Point p) {
    WalkView &view=app.walk;
    if (view.turning) {
        double dx=p.x-view.start.x,dy=p.y-view.start.y;
        if (!view.moved && hypot(dx,dy)<3) return;
        view.moved=true;
        view.yaw=view.angle.x+dx*.0055;
        if (view.follow) view.tilt=limit(view.angle.y+dy*.004,.28,1.35);
        else view.pitch=limit(view.angle.y-dy*.004,-1.18,1.12);
        app.dirty=true;
    } else if (hit(p).action!=hit(app.mouse).action || hit(p).value!=hit(app.mouse).value) app.dirty=true;
    app.mouse=p;
}

void releaseWalk(Point p) {
    WalkView &view=app.walk;
    if (view.held && now()-view.pressed<130) advanceWalk(.135,0,0,0);
    view.held=0;
    if (!view.turning) return;
    lookAround(p);view.turning=false;
    if (view.moved) return;
    if (view.follow) {
        view.destination=walkingFloorPoint(p,view.level ? .015 : .205);
        view.approaching=true;
        return;
    }
    Rect frame=app.view.canvas;
    double focal=fmax(frame.w*.53,frame.h*.785);
    double along=focal*cos(view.pitch)-(p.y-midY(frame))*sin(view.pitch);
    double down=(p.y-midY(frame))*cos(view.pitch)-focal*sin(view.pitch);
    double across=p.x-midX(frame);
    double distance=down>.01 ? limit(eyeHeight/down,.6/focal,35/focal) : 4/focal;
    view.destination={view.position.x+distance*(along*sin(view.yaw)+across*cos(view.yaw)),
                      view.position.y+distance*(across*sin(view.yaw)-along*cos(view.yaw))};
    view.approaching=true;
    app.dirty=true;
}

void drawWalkMap(const Plan &plan, Rect r) {
    WalkView &view=app.walk;
    view.mapBounds=r;
    fill(r,graphite,4,.94);
    border(r,0xb6c9d0,1,4,.66);
    double scale=fmin((r.w-26)/plan.plot.width,(r.h-49)/depth(plan.plot));
    Point origin={midX(r)-plan.plot.width*scale*.5,midY(r)-depth(plan.plot)*scale*.5-10};
    view.mapScale=scale;view.mapOrigin=origin;
    Point plot[6];
    int n=outline(plan.plot,false,plot);
    for (int i=0;i<n;++i) plot[i]={origin.x+plot[i].x*scale,origin.y+plot[i].y*scale};
    poly(plot,n,0x475d57);
    poly(plot,n,0x9eafa7,1);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=view.level) continue;
        Rect b=s.bounds;
        Rect rect={origin.x+b.x*scale,origin.y+b.y*scale,b.w*scale,b.h*scale};
        fill(rect,s.id==view.room ? 0x56aaa9 : types[s.kind].fill);
        border(rect,graphite,1.5);
        if (rect.w>30 && rect.h>15 && s.id!=view.room)
            label(spaceName(s),midX(rect),midY(rect),10,graphite,true,.5,rect.w-5);
    }
    for (int i=0;i<plan.links.count;++i) {
        Link link=plan.links[i];
        const Space &a=plan.spaces[findSpace(plan,link.a)],&b=plan.spaces[findSpace(plan,link.b)];
        if (a.floor!=view.level || b.floor!=view.level) continue;
        Opening door=opening(a,b);
        if (door.width<.01) continue;
        double x=origin.x+door.center.x*scale,y=origin.y+door.center.y*scale;
        double dx=door.vertical ? 0 : door.width*.42*scale,dy=door.vertical ? door.width*.42*scale : 0;
        line(x-dx,y-dy,x+dx,y+dy,paper,2.5);
    }
    double x=origin.x+view.position.x*scale,y=origin.y+view.position.y*scale;
    cairo_save(pen);cairo_translate(pen,x,y);cairo_rotate(pen,view.yaw);
    Point direction[]={{0,0},{-13,-20},{13,-20}};
    poly(direction,3,0x075980,0,.37);
    circle(0,0,6,paper);circle(0,0,4.5,0x007395);
    line(0,-2,0,-9,paper,2.2);cairo_restore(pen);
    label(app.touch ? "Tap to visit" : "Click a room to visit it",midX(r),bottom(r)-16,12,paper,true,.5,r.w-15);
}

void drawWalk(double width, double height) {
    const Plan &plan=walkPlan();
    WalkView &view=app.walk;
    Rect frame={0,46,width,height-94};
    app.view.canvas=frame;
    if (!drawInteriorView(plan,frame)) {
        label("Cannot draw this view. Try a smaller window.",midX(frame),midY(frame),16,ink,true,.5);
    }
    commandBar(width,"Walk");
    int room=findSpace(plan,view.room);
    double w=fmin(88,(width-643)/plan.floors);
    if (w<62 || plan.floors>7) floorNavigation({247,7,275,32},VisitFloor,view.level,plan.floors);
    else for (int i=0;i<plan.floors;++i) {
        Rect item={247+i*w,7,w-3,32};
        bool active=i==view.level;
        if (active || contains(item,app.mouse)) fill(item,active ? 0x3d555e : 0x2e404b,2);
        label(levelName(i),midX(item),23,12.5,active ? highlight : paper,true,.5,w-8);
        target(item,VisitFloor,i);
    }
    commandButton({width-375,7,88,32},WalkCamera,view.follow ? EyeIcon : CubeIcon,view.follow ? "Eyes" : "Person",view.follow);
    commandButton({width-284,7,78,32},WalkMap,PlotIcon,"Map",view.map);
    commandButton({width-201,7,80,32},WalkStart,FitIcon,"Reset");
    commandButton({width-117,8,105,30},ExitWalk,CloseIcon,"Exit walk",false,true);
    if (view.map) {
        double side=limit(width*.163,172,248);
        drawWalkMap(plan,{width-side-18,frame.y+17,side,side+19});
    }
    if (app.messageUntil>now()) {
        double length=fmin(width-46,textWidth(app.message,13,true)+28);
        fill({midX(frame)-length*.5,frame.y+13,length,36},warning,4,.95);
        label(app.message,midX(frame),frame.y+31,13,paper,true,.5,length-13);
    }
    fill({0,height-48,width,48},graphite);
    label(room>=0 ? spaceName(plan.spaces[room]) : "Outside",15,height-32,14,paper,true,0,144);
    label(plan.metric ? "1.73 m person" : "5′8″ person",15,height-14,12,0xc1ced7);
    const char *buttons[]={"Turn left","Forward","Back","Turn right"};
    for (int i=0;i<4;++i) {
        Rect r={162.+i*83,height-40,79,32};
        fill(r,view.held==i+1 ? pine : contains(r,app.mouse) ? 0x455e70 : 0x344652,3);
        label(buttons[i],midX(r),midY(r),12.5,paper,true,.5,r.w-6);
        target(r,WalkControl,i+1);
    }
    double end=width-12;
    for (int direction=-1;direction<=1;direction+=2) {
        if (view.level+direction<0 || view.level+direction>=plan.floors || connectingStair(plan,direction)<0) continue;
        end-=110;
        button({end,height-40,104,32},TakeStairs,direction,StairIcon,direction>0 ? "Go up" : "Go down",false,true);
    }
    label("Drag to look   /   Click to walk   /   WASD or arrows",(end+495)/2,height-24,12.5,edge,false,.5,end-519);
}
