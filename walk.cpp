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

bool doorView(const Plan &plan,WalkView &view) {
    int i=linkIndex(plan,app.wall.first,app.wall.second);
    if (i<0) return false;
    const Space &a=plan.spaces[findSpace(plan,app.wall.first)],&b=plan.spaces[findSpace(plan,app.wall.second)];
    Opening door=opening(plan,a,b,plan.links[i].door);
    if (door.width<epsilon) return false;
    double best=0;
    const Space *rooms[]={&a,&b};
    for (const Space *room:rooms) {
        if (room->kind==Stairs) continue;
        Rect r=room->bounds;
        double distance=fmin(fmax(6.7,door.width*.81),door.vertical ? r.w-1 : r.h-1);
        if (distance<=best) continue;
        double dx=door.vertical ? (midX(r)<door.center.x ? -1 : 1) : 0;
        double dy=door.vertical ? 0 : (midY(r)<door.center.y ? -1 : 1);
        Fittings items={};
        if (app.furniture) items=roomFittings(plan,*room);
        int turn=roomTurn(*room);
        for (double d=distance;d>best && d>1;d-=.42) {
            Point point={door.center.x+d*dx,door.center.y+d*dy};
            if (!clearFloor(items,localPoint(r,point,turn),false)) continue;
            view.position=point;
            view.room=room->id;view.level=room->floor;view.height=view.level*storeyHeight+.205;
            view.bearing=view.yaw=atan2(-dx,dy);
            view.pitch=-atan2(eyeHeight-3.8,d);
            best=d;
            break;
        }
    }
    return best>0;
}

static bool standingPoint(const Space &s,Point &place,Point &aim) {
    int turn=roomTurn(s);
    double w=turn%2 ? s.bounds.h : s.bounds.w;
    double d=turn%2 ? s.bounds.w : s.bounds.h;
    Rect available=inset(localInterior(walkPlan(),s),personRadius+.035);
    if (available.w<0 || available.h<0) return false;
    bool furnished=app.furniture || app.room.id;
    Fittings set={};
    if (furnished) set=roomFittings(walkPlan(),s);
    Point preferred={fmin(w*.22,2.63),d-1.34};
    Point target={w*.53,d*.34};
    if (s.kind==Stairs || s.kind==Passage) preferred={w*.5,d-1.24};
    if (s.kind==Parking || s.kind==Garden) preferred={s.kind==Parking ? w*.1 : w*.49,d-1.03};
    if (s.kind==Bedroom) preferred={w-1.83,d-1.43};
    if (s.kind==Hall) {
        for (int i=0;i<set.count;++i) {
            const Fitting &piece=set.pieces[i];
            if (piece.article!=MediaUnit) continue;
            Rect screen=piece.bounds;
            int direction=piece.turn;
            Point eye=localPoint(screen,preferred,direction);
            Point aim=localPoint(screen,target,direction);
            ItemSize size=itemSize(piece);
            if (eye.y>size.depth || aim.y<=size.depth) continue;
            double line=eye.x+(aim.x-eye.x)*(size.depth-eye.y)/(aim.y-eye.y);
            if (line<-.45 || line>size.width+.45) continue;
            Rect start=turnBounds(screen,{size.width*.5,size.depth+1.15,0,0},direction);
            preferred={start.x,start.y};
            break;
        }
    }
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
        if (cost>=bestCost) return;
        Point here=roomPoint(s,p.x/w,p.y/d);
        if (!clearStep(here,here)) return;
        if (!enclosed(s)) {
            double facing=atan2(target.y-p.y,target.x-p.x);
            for (int side=-1;side<2;++side) {
                double x=cos(facing+side*.28),y=sin(facing+side*.28);
                if (!clearStep(here,roomPoint(s,(p.x+12*x)/w,(p.y+12*y)/d))) cost+=100;
                for (int i=0;i<set.count;++i)
                    if (intersects(set.pieces[i].bounds,p,{p.x+6*x,p.y+6*y})) cost+=100;
            }
            if (cost>=bestCost) return;
        }
        bestCost=cost;best=p;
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

static Point onStair(const Space &s,double x,double y) {
    Rect location=turnBounds(s.bounds,{x,y,0,0},roomTurn(s));
    return {location.x,location.y};
}

static Point landingPoint(const Space &s,bool above) {
    StairRun run=stairRun(walkPlan(),s);
    double y=above && !run.folded ? (run.farY+run.clear.y)*.5 : (run.nearY+bottom(run.clear))*.5;
    double x=run.clear.x+run.flight*(run.folded && (above!=run.rightFirst) ? 1.5 : .5);
    return onStair(s,x,y);
}

static bool visitRoom(const Space &s) {
    WalkView &view=app.walk;
    int previous=view.level;
    view.level=s.floor;
    prepareWalk(walkPlan());
    Point target,place;
    bool descending=s.kind==Stairs && linkedFlight(walkPlan(),s,1)<0 && linkedFlight(walkPlan(),s,-1)>=0;
    if (s.kind==Stairs) {
        StairRun run=stairRun(walkPlan(),s);
        place=landingPoint(s,descending);
        target=onStair(s,run.clear.x+run.flight*(run.folded && (descending!=run.rightFirst) ? 1.5 : .5),
                       descending && !run.folded ? run.nearY : run.farY);
    } else if (!standingPoint(s,place,target)) {
        view.level=previous;
        prepareWalk(walkPlan());
        return false;
    }
    view.room=s.id;
    view.height=storeyHeight*s.floor+.205;
    view.position=place;
    view.yaw=atan2(target.x-place.x,place.y-target.y);
    view.bearing=view.yaw;view.motion=0;view.stride=0;
    view.tilt=.68;view.zoom=view.lens=1;
    view.pitch=s.kind==Stairs ? (descending ? -.86 : -.18) : s.kind==Bath ? -atan2(3.3,hypot(target.x-place.x,target.y-place.y)) :
               s.kind==Bedroom ? -.35 : -.21;
    view.approaching=false;
    view.trip={};
    return true;
}

bool positionInRoom(const Space &room,bool reset) {
    WalkView &view=app.walk;
    view.moving=view.approaching=view.turning=view.moved=false;
    view.held=0;
    view.motion=0;
    view.trip={};
    if (!reset && room.id==view.room && view.level==room.floor && contains(room.bounds,view.position)) {
        prepareWalk(walkPlan());
        if (clearStep(view.position,view.position)) return true;
    }
    if (visitRoom(room)) return true;
    notify("No standing room. Move a piece or choose another room.",true);
    return false;
}

static void visitPlot(const Plot &plot) {
    WalkView &view=app.walk;
    bool map=!view.active || view.map;
    bool follow=view.follow;
    view={};
    view.active=true;
    view.follow=follow;
    view.map=map;
    prepareWalk(walkPlan());
    Rect area=layout(plot);
    Point aim={midX(area),midY(area)};
    view.position={aim.x,bottom(area)-fmin(area.h*.12,1.)};
    int side=plot.mainRoad;
    if (plot.sides[side]==Road) {
        SiteEdge edge=siteEdge(plot,side);
        double width=plot.surroundings[side].roadWidth;
        double distance=fmin(width-personRadius-.08,edge.length*.85);
        if (distance>0) view.position=edge.at(edge.length*.5,-distance);
    }
    view.yaw=view.bearing=atan2(aim.x-view.position.x,view.position.y-aim.y);
    view.pitch=-.19;
    view.tilt=.75;
    view.zoom=1;
    view.height=groundHeight(plot,view.position);
    app.mouse={-1,-1};
    app.messageUntil=0;
    app.dirty=true;
}

void startWalk(int level, int id) {
    const Plan &plan=walkPlan();
    if (!plan.spaces.count && !flat(plan.plot)) {visitPlot(plan.plot);return;}
    int index=findSpace(plan,id);
    if (index<0 || plan.spaces[index].floor!=level) {
        index=-1;
        double score=-1;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor!=level || s.kind==Cutout) continue;
            double priority=s.kind==Hall ? 7 : s.kind==Bedroom ? 6 : s.kind==Garden ? 5 :
                            s.kind==Kitchen || s.kind==Dining ? 4 : s.kind==Office ? 3 : s.kind==Stairs ? 1 : 2;
            if (priority>score) {score=priority;index=i;}
        }
    }
    if (index<0) {
        if (app.walk.active) return;
        if (flat(plan.plot)) {notify("Add a room before walking.",true);return;}
        index=0;
    }
    WalkView &view=app.walk;
    bool map=!view.active || view.map;
    bool placed=visitRoom(plan.spaces[index]);
    if (!placed && !id) {
        for (int i=0;i<plan.spaces.count && !placed;++i) {
            if (i!=index && plan.spaces[i].floor==level && plan.spaces[i].kind!=Cutout) placed=visitRoom(plan.spaces[i]);
        }
    }
    if (!placed) {notify("No standing room. Move a piece or choose another room.",true);return;}
    if (app.wall.first && id==app.wall.first && doorView(plan,view)) {
        view.follow=false;
        view.lens=1;
        if (!clearStep(view.position,view.position)) visitRoom(plan.spaces[index]);
    }
    view.active=true;view.moving=false;
    view.map=map;
    view.held=0;view.turning=false;view.moved=false;
    app.mouse={-1,-1};
    app.floorSample=app.homeSample={};app.lastControl={};
    app.drag=NoDrag;app.hoverSince=0;app.messageUntil=0;
    app.dirty=true;
}

void startAtEntrance() {
    const Plan &plan=walkPlan();
    if (!plan.spaces.count && !flat(plan.plot)) {visitPlot(plan.plot);return;}
    Opening door={};
    int entrance=frontEntry(plan,door);
    startWalk(0,entrance);
    WalkView &view=app.walk;
    if (!entrance && view.active) notify("No entrance. Starting inside. Use Check plan to add a door.",true);
    if (flat(plan.plot) && view.active && entrance) {
        const Point inside[]={ {0,1},{-1,0},{0,-1},{1,0} };
        Point step=inside[door.side],point={door.center.x+step.x*1.3,door.center.y+step.y*1.3};
        if (!clearStep(point,point)) return;
        view.follow=false;
        view.position=point;
        view.room=entrance;
        view.yaw=view.bearing=atan2(step.x,-step.y);
        view.pitch=-.19;
        view.lens=1;
        return;
    }
    if (!view.active || !entrance || !view.doors.count || view.doors[0].first!=entrance || view.doors[0].second) return;
    Rect path=entryPath(plan.plot,door);
    double distance=door.vertical ? path.w : path.h;
    Point inward[]={ {0,1},{-1,0},{0,-1},{1,0} };
    Point step=inward[door.side];
    double offset=distance>1.2 ? distance-.4 : -.9;
    if (plan.plot.sides[door.side]==Road && offset<6) {
        double available=distance+plan.plot.surroundings[door.side].roadWidth-personRadius-.05;
        if (available>1.2) offset=fmin(6,available);
    }
    Span lane=view.doors[0].lane;
    if (lane.start>lane.end) return;
    double across=limit(0,lane.start,lane.end);
    Point center={door.center.x+(door.vertical ? 0 : across),door.center.y+(door.vertical ? across : 0)};
    Point point={center.x-step.x*offset,center.y-step.y*offset};
    if (!onWalkSurface(plan.plot,point,0) || !clearStep(point,center)) return;
    view.follow=false;
    view.position=point;
    view.room=offset>0 ? 0 : entrance;
    view.height=groundHeight(plan.plot,point);
    view.yaw=view.bearing=atan2(step.x,-step.y);
    view.pitch=offset>0 ? -.14 : -.19;
    view.lens=1;
}

static bool walkStep(const Plan &plan, Point p) {
    WalkView &view=app.walk;
    if (!onWalkSurface(plan.plot,p,view.level) || !clearStep(view.position,p)) return false;
    int next=roomAt(plan,view.level,p);
    if (next<0 && view.level) return false;
    view.position=p;
    view.room=next<0 ? 0 : plan.spaces[next].id;
    return true;
}

static Point doorwayStep(const WalkView &view,Point step) {
    double best=1e20;
    Point result=step;
    for (int i=0;i<view.doors.count;++i) {
        const WalkDoor &link=view.doors[i];
        if (view.room!=link.first && view.room!=link.second) continue;
        const Opening &door=link.opening;
        double dx=door.center.x-view.position.x,dy=door.center.y-view.position.y;
        double forward=door.vertical ? step.x : step.y;
        double lateral=door.vertical ? step.y : step.x;
        if (fabs(forward)<epsilon || fabs(forward)<fabs(lateral)) continue;
        double sign=forward>0 ? 1 : -1;
        double distance=sign*(door.vertical ? dx : dy);
        constexpr double edge=personRadius+insideWall;
        if (distance< -edge || distance>2.35) continue;
        double offset=door.vertical ? -dy : -dx;
        double half=clearDoorWidth(door)*.5;
        Span lane=link.lane;
        if (lane.start>lane.end) continue;
        double aim=offset+distance*lateral/fabs(forward);
        if (fabs(aim)>half+.28 && (distance>edge || fabs(offset)>half+.09)) continue;
        double through=offset+(distance+edge)*lateral/fabs(forward);
        bool inside=offset>=lane.start && offset<=lane.end;
        if (inside && through>=lane.start && through<=lane.end) continue;
        double score=fabs(aim)+fabs(distance);
        if (score>=best) continue;
        best=score;
        double padding=(lane.end-lane.start)*.12;
        double target=limit(aim,lane.start+padding,lane.end-padding);
        double along=fmax(.085,distance-edge);
        double side=target-offset;
        if (inside) {
            along=fmax(.085,distance+edge);
            side=limit(through,lane.start,lane.end)-offset;
        }
        double ratio=hypot(step.x,step.y)/hypot(along,side);
        result=door.vertical ? Point{sign*along*ratio,side*ratio} : Point{side*ratio,sign*along*ratio};
    }
    return result;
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
        Point step=view.approaching ? Point{dx,dy} : doorwayStep(view,{dx,dy});
        if (walkStep(plan,{p.x+step.x,p.y+step.y})) {moved=true;continue;}
        bool x=fabs(step.x)>epsilon && walkStep(plan,{p.x+step.x,p.y});
        bool y=fabs(step.y)>epsilon && walkStep(plan,{view.position.x,p.y+step.y});
        if (!x && !y) break;
        moved=true;
    }
    if (moved) {
        if (!view.level) view.height=groundHeight(plan.plot,view.position);
        double x=view.position.x-origin.x,y=view.position.y-origin.y;
        view.stride=fmod(view.stride+hypot(x,y)*pi/2.16,2*pi);
        view.bearing=atan2(x,-y);
    }
    return moved;
}

static void faceDoorway(const Plan &plan,const Space &room) {
    WalkView &view=app.walk;
    double best=-1;
    Point aim={};
    for (int i=0;i<plan.links.count;++i) {
        Link link=plan.links[i];
        if (link.a!=room.id && link.b!=room.id) continue;
        int index=findSpace(plan,link.a==room.id ? link.b : link.a);
        if (index<0 || plan.spaces[index].floor!=room.floor) continue;
        const Space &other=plan.spaces[index];
        Opening door=opening(plan,room,other,link.door);
        if (door.width<.1) continue;
        double priority=other.kind==Hall || other.kind==Passage ? 3 : deck(other.kind) ? 2 : 1;
        if (priority<=best) continue;
        best=priority;aim=door.center;
    }
    if (best<0 && !room.floor) {
        Opening door;
        if (frontEntry(plan,door)==room.id) {best=0;aim=door.center;}
    }
    if (best>=0) view.yaw=atan2(aim.x-view.position.x,view.position.y-aim.y);
    view.pitch=-.16;
    view.bearing=view.yaw;
}

static double turnTowards(double angle,double target,double amount) {
    double delta=remainder(target-angle,2*pi);
    return angle+limit(delta,-amount,amount);
}

static bool climbStairs(double seconds) {
    WalkView &view=app.walk;
    StairTrip &trip=view.trip;
    const Plan &plan=walkPlan();
    const Space &lower=plan.spaces[trip.lower],&upper=plan.spaces[trip.upper];
    StairRun run=stairRun(plan,lower);
    double flightTime=run.risers*.31;
    double turnTime=run.folded ? fmax(.86,run.flight*.32) : 0;
    double duration=run.folded ? 2*flightTime+turnTime : flightTime;
    int direction=trip.direction;
    if (!trip.climbing) {
        trip.climbing=true;
        trip.elapsed=direction>0 ? 0 : duration;
        view.stride=0;
    }
    trip.elapsed=limit(trip.elapsed+seconds*direction,0,duration);
    double t=trip.elapsed,angle=0;
    double x=run.flight*.5,y=0,height=0;
    double start=(run.nearY+bottom(run.clear))*.5;
    double end=run.folded ? run.farY-.16 : (run.farY+run.clear.y)*.5;
    double rise=run.risers*run.rise;
    if (!run.folded || t<flightTime || t>=flightTime+turnTime) {
        bool returning=run.folded && t>=flightTime+turnTime;
        double part=(returning ? duration-t : t)/flightTime;
        double steps=part*run.risers;
        double tread=run.tread;
        double travel=run.nearY-(steps-.5)*tread;
        if (steps<1) travel=start+(run.nearY-.5*tread-start)*steps;
        if (steps>run.risers-1) travel=end+(run.farY+tread*.5-end)*(run.risers-steps);
        y=travel;
        height=rise*part;
        if (returning) {x=run.clear.w-x;height=storeyHeight-height;angle=pi;}
    } else {
        double f=(t-flightTime)/turnTime;
        double radius=fmax(.12,fmin(run.flight*.5,end-run.clear.y-personRadius-.04));
        x=run.flight-run.flight*.5*cos(pi*f);
        y=end-radius*sin(pi*f);
        height=rise;
        angle=atan2(run.flight*.5*sin(pi*f),radius*cos(pi*f));
    }
    if (run.rightFirst) {x=run.clear.w-x;angle=-angle;}
    x+=run.clear.x;
    double facing=angle+roomTurn(lower)*pi*.5+(direction<0 ? pi : 0);
    view.bearing=facing;
    if (!view.follow && !view.turning) {
        view.yaw=turnTowards(view.yaw,facing,seconds*4.8);
        view.pitch=turnTowards(view.pitch,direction>0 ? -.21 : -.83,seconds*2.7);
    }
    view.position=onStair(lower,x,y);
    view.height=lower.floor*storeyHeight+.205+height;
    view.motion=1;
    view.stride=fmod(view.stride+seconds*pi/.31,2*pi);
    app.dirty=true;
    if (direction>0 ? t>=duration : t<=0) {
        const Space &arrival=direction>0 ? upper : lower;
        view.level=arrival.floor;view.room=arrival.id;
        view.trip={};
        view.motion=0;view.moving=false;
        prepareWalk(plan);
        faceDoorway(plan,arrival);
        return false;
    }
    return true;
}

static void takeStairs(int index,int direction) {
    WalkView &view=app.walk;
    const Plan &plan=walkPlan();
    int start=linkedFlight(plan,plan.spaces[index],-direction);
    if (start<0) return;
    int lower=direction>0 ? start : index,upper=direction>0 ? index : start;
    Point approach=landingPoint(plan.spaces[lower],direction<0);
    walkToPoint(approach);
    if (!view.approaching || hypot(view.destination.x-approach.x,view.destination.y-approach.y)>.1) {
        view.approaching=false;
        notify("No path to the landing. Use the floor list to visit.",true);
        return;
    }
    view.trip={lower,upper,direction,0,false};
}

bool advanceWalk(double seconds, double forward, double across, double turn) {
    WalkView &view=app.walk;
    if (!view.active) return false;
    if (view.trip.climbing) return climbStairs(seconds);
    if (view.held==1) turn-=1;
    if (view.held==2) forward+=1;
    if (view.held==3) forward-=1;
    if (view.held==4) turn+=1;
    if (forward || across || turn) view.approaching=false;
    if (!view.approaching) view.trip={};
    double previous=view.stride;
    if (view.approaching) {
        double remaining=seconds*5.1;
        while (view.route.count && remaining>epsilon) {
            Point goal=view.route[view.route.count-1];
            double dx=goal.x-view.position.x,dy=goal.y-view.position.y;
            double distance=hypot(dx,dy);
            if (distance<=epsilon) {--view.route.count;continue;}
            double step=fmin(remaining,distance);
            if (!travel(dx*step/distance,dy*step/distance)) {view.route.count=0;break;}
            if (!view.follow && view.trip.direction) view.yaw=turnTowards(view.yaw,view.bearing,step*.89);
            remaining-=step;
            if (hypot(goal.x-view.position.x,goal.y-view.position.y)<epsilon) --view.route.count;
        }
        view.approaching=view.route.count>0;
        if (!view.approaching && view.trip.direction && hypot(view.destination.x-view.position.x,view.destination.y-view.position.y)<.05)
            return climbStairs(seconds);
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
    bool moving=forward || across || turn || view.approaching || (view.follow && view.motion>0);
    if (view.moving!=moving) {view.moving=moving;app.dirty=true;}
    return moving;
}

int connectingStair(const Plan &plan, int direction) {
    const WalkView &view=app.walk;
    if (view.trip.climbing) return -1;
    int best=-1;
    double nearest=1e30;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.kind!=Stairs || s.floor!=view.level) continue;
        int other=linkedFlight(plan,s,direction);
        if (other<0) continue;
        double distance=distanceTo(s.bounds,view.position);
        if (distance<nearest) {best=other;nearest=distance;}
    }
    return best;
}

static int doorAhead(Point &destination) {
    const WalkView &view=app.walk;
    if (view.trip.climbing || view.approaching) return -1;
    const Plan &plan=walkPlan();
    Point direction={sin(view.yaw),-cos(view.yaw)};
    double best=1e20;
    int room=-1;
    for (int i=0;i<view.doors.count;++i) {
        const WalkDoor &link=view.doors[i];
        if (link.first!=view.room && link.second!=view.room) continue;
        if (link.lane.start>link.lane.end) continue;
        const Opening &door=link.opening;
        double forward=door.vertical ? direction.x : direction.y;
        if (fabs(forward)<.38) continue;
        double sign=forward>0 ? 1 : -1;
        double x=door.center.x-view.position.x,y=door.center.y-view.position.y;
        double distance=(door.vertical ? x : y)*sign;
        if (distance<0 || distance>7.2) continue;
        double lateral=x*direction.y-y*direction.x;
        double along=x*direction.x+y*direction.y;
        if (along<-.03 || fabs(lateral)>.61*along+.84) continue;
        double score=along+fabs(lateral)*1.65;
        if (score>=best) continue;
        double center=limit(0,link.lane.start,link.lane.end);
        auto point=[&](double step) {
            return Point{door.center.x+(door.vertical ? step*sign : center),
                         door.center.y+(door.vertical ? center : step*sign)};
        };
        Point start=point(-fmin(distance,1.05));
        if (!clearStep(view.position,start)) continue;
        int other=link.first==view.room ? link.second : link.first;
        int index=other ? findSpace(plan,other) : -1;
        constexpr double steps[]={2.4,1.44,.94};
        for (double step:steps) {
            Point goal=point(step);
            if (index>=0 && !contains(plan.spaces[index].bounds,goal)) continue;
            if (!onWalkSurface(plan.plot,goal,view.level) || !clearStep(start,goal)) continue;
            best=score;
            destination=goal;
            room=other;
            break;
        }
    }
    return room;
}

bool drawDoorAction(Rect bounds) {
    Point destination;
    int room=doorAhead(destination);
    if (room<0) return false;
    const Plan &plan=walkPlan();
    int index=findSpace(plan,room);
    char title[84];
    if (index<0) snprintf(title,sizeof(title),"Go outside");
    else snprintf(title,sizeof(title),"Enter %s",spaceName(plan.spaces[index]));
    button(bounds,CrossDoor,0,ArrowIcon,title,false,true,false,"Walk through this door (Enter)");
    return true;
}

void walkCommand(Action action, int value) {
    WalkView &view=app.walk;
    if (action==CrossDoor) {
        Point destination;
        view.held=0;
        if (doorAhead(destination)>=0) walkToPoint(destination);
        return;
    }
    if (action!=WalkCamera && action!=WalkMap) view.approaching=false;
    view.held=0;view.turning=false;
    if (action==ExitWalk) {
        view.active=false;app.dirty=true;app.messageUntil=0;
        if (app.room.inside) {
            int index=findSpace(walkPlan(),app.room.id);
            app.room.inside=index>=0 && positionInRoom(walkPlan().spaces[index]);
        } else view={};
        return;
    }
    if (action==WalkStart) startWalk(view.level);
    if (action==VisitFloor) startWalk(value);
    if (action==WalkCamera) {
        view.follow=!view.follow;
        if (!view.trip.climbing) {view.motion=0;view.bearing=view.yaw;}
    }
    if (action==TakeStairs) {
        const Plan &plan=walkPlan();
        int index=connectingStair(plan,value);
        if (index>=0) takeStairs(index,value);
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
        const Plan &plan=walkPlan();
        int index=roomAt(plan,view.level,point);
        if (index>=0) {
            if (!visitRoom(plan.spaces[index])) notify("This room has no clear standing space.",true);
        } else if (!view.level && onWalkSurface(plan.plot,point,0)) walkToPoint(point);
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
    if (view.moved || view.trip.climbing) return;
    int index=findSpace(walkPlan(),modelSpace(p));
    if (index>=0 && walkPlan().spaces[index].kind==Stairs) {
        const Space &s=walkPlan().spaces[index];
        int up=linkedFlight(walkPlan(),s,1),down=linkedFlight(walkPlan(),s,-1);
        if (up>=0 || down>=0) {
            Point spot=view.follow ? walkingFloorPoint(p,view.level ? .015 : .205) : walkingTarget(p);
            Point local=localPoint(s.bounds,spot,roomTurn(s));
            StairRun run=stairRun(walkPlan(),s);
            if (local.y<run.nearY) {
                bool ascend=down<0 || (up>=0 && (run.folded ? (local.x<midX(run.clear))!=run.rightFirst : local.y>midY(run.clear)));
                takeStairs(ascend ? up : down,ascend ? 1 : -1);
                return;
            }
        }
    }
    if (view.follow) {
        walkToPoint(walkingFloorPoint(p,view.level ? .015 : .205));
        return;
    }
    walkToPoint(walkingTarget(p));
}

void drawWalkMap(const Plan &plan, Rect r) {
    WalkView &view=app.walk;
    view.mapBounds=r;
    if (!plan.spaces.count) drawPlotDistances(plan.plot,app.view.canvas);
    fill(r,graphite,4,.94);
    border(r,0xb6c9d0,1,4,.66);
    const Plot &p=plan.plot;
    double streets[4]={};
    double extent[4]={};
    RoadApproach approaches[4];
    bool outside=!view.room || (view.approaching && !onPlot(p,view.destination,false));
    for (int i=0;!view.level && !flat(p) && i<4;++i) {
        if (p.sides[i]!=Road) continue;
        double reach=6.5;
        SiteEdge edge=siteEdge(p,i);
        if (!view.room) reach=fmax(reach,-edge.local(view.position).y);
        if (view.approaching) reach=fmax(reach,-edge.local(view.destination).y);
        if (outside) approaches[i]=roadApproach(p,i);
        int side=approaches[i].side;
        if (side>=0) extent[side]=fmax(extent[side],approaches[i].length);
        if (side>=0 || !plan.spaces.count) reach=p.surroundings[i].roadWidth;
        streets[i]=fmin(p.surroundings[i].roadWidth,reach);
        extent[i]=streets[i];
    }
    double width=p.width+extent[LeftSide]+extent[RightSide];
    double height=depth(p)+extent[BackSide]+extent[FrontSide];
    double scale=fmin((r.w-26)/width,(r.h-49)/height);
    Point origin={midX(r)+(extent[LeftSide]-width*.5)*scale,midY(r)+(extent[BackSide]-height*.5)*scale-10};
    view.mapScale=scale;view.mapOrigin=origin;
    auto mapPoint=[&](Point p) {return Point{origin.x+p.x*scale,origin.y+p.y*scale};};
    for (int i=0;i<4;++i) {
        if (!streets[i]) continue;
        SiteEdge edge=siteEdge(p,i);
        double a=p.shape==Taper ? 0 : -streets[(i+3)%4];
        double b=edge.length+(p.shape==Taper ? 0 : streets[(i+1)%4]);
        const RoadApproach &approach=approaches[i];
        bool forward=approach.side==(i+1)%4;
        if (forward) b-=approach.offset;
        else a+=approach.offset;
        Point corners[]={edge.at(a,0),edge.at(b,0),edge.at(b,-streets[i]),edge.at(a,-streets[i])};
        for (Point &pt:corners) pt=mapPoint(pt);
        poly(corners,4,0x63727a);
        if (approach.side<0) continue;
        Point road[18];
        for (int j=0;j<=8;++j) {
            double distance=j==8 ? approach.length : approach.bendLength()*j/7-approach.offset;
            double x=forward ? edge.length+distance : -distance;
            double offset=approach.inset(distance);
            road[j]=mapPoint(edge.at(x,-offset));
            road[17-j]=mapPoint(edge.at(x,-streets[i]+offset));
        }
        poly(road,18,0x63727a);
    }
    Point plot[6];
    int n=outline(plan.plot,false,plot);
    for (int i=0;i<n;++i) plot[i]=mapPoint(plot[i]);
    poly(plot,n,0x475d57);
    poly(plot,n,0x9eafa7,1);
    if (!plan.spaces.count) {
        if (p.shape!=Corner) for (int i=0;i<4;++i) {
            if (!layoutBoundary(p,i)) continue;
            Point a=plot[i],b=plot[(i+1)%4];
            line(a.x,a.y,b.x,b.y,0xff8875,2);
        }
        if (hasSetbacks(p)) {
            int count=outline(p,true,plot);
            for (int i=0;i<count;++i) plot[i]=mapPoint(plot[i]);
            dash(3,2);poly(plot,count,0xffbf45,1);dash();
        }
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=view.level || s.kind==Cutout) continue;
        Rect b=s.bounds;
        Rect rect={origin.x+b.x*scale,origin.y+b.y*scale,b.w*scale,b.h*scale};
        fill(rect,s.id==view.room ? 0x56aaa9 : types[s.kind].fill);
        border(rect,graphite,1.5);
        if (rect.w>30 && rect.h>15 && s.id!=view.room)
            label(spaceName(s),midX(rect),midY(rect),10,graphite,true,.5,rect.w-5);
    }
    for (int i=0;i<view.doors.count;++i) {
        const WalkDoor &passage=view.doors[i];
        Opening door=passage.opening;
        double x=origin.x+door.center.x*scale,y=origin.y+door.center.y*scale;
        double dx=door.vertical ? 0 : door.width*.42*scale,dy=door.vertical ? door.width*.42*scale : 0;
        line(x-dx,y-dy,x+dx,y+dy,passage.second ? paper : highlight,2.5);
    }
    double x=origin.x+view.position.x*scale,y=origin.y+view.position.y*scale;
    if (view.approaching) {
        Point a={x,y};
        for (int i=view.route.count-1;i>=0;--i) {
            Point b={origin.x+view.route[i].x*scale,origin.y+view.route[i].y*scale};
            line(a.x,a.y,b.x,b.y,graphite,3.5);
            line(a.x,a.y,b.x,b.y,highlight,2);
            a=b;
        }
        circle(a.x,a.y,4.6,graphite);circle(a.x,a.y,3,highlight);
    }
    cairo_save(pen);cairo_translate(pen,x,y);cairo_rotate(pen,view.yaw);
    Point direction[]={{0,0},{-13,-20},{13,-20}};
    poly(direction,3,0x075980,0,.37);
    circle(0,0,6,paper);circle(0,0,4.5,0x007395);
    line(0,-2,0,-9,paper,2.2);cairo_restore(pen);
    const char *hint=plan.spaces.count ? (app.touch ? "Tap to visit" : "Click a room to visit it") :
                                       (app.touch ? "Tap to walk" : "Click the map to walk");
    label(hint,midX(r),bottom(r)-16,12,paper,true,.5,r.w-15);
}

const char *plotPosition(const Plot &plot,Point position) {
    if (!onPlot(plot,position,false)) return "Road";
    if (!hasSetbacks(plot)) return "On plot";
    return onPlot(plot,position,true) ? "Inside outline" : "Setback";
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
    lightButton({14,frame.y+14,92,34});
    button({112,frame.y+14,89,34},SaveView,0,CameraIcon,"Photo",false,false,true,"Save this view without controls (P)");
    int room=findSpace(plan,view.room);
    if (room>=0 && !view.trip.climbing)
        button({14,frame.y+55,111,36},EditWalkRoom,0,PencilIcon,"Edit room",false,false,true);
    double w=fmin(88,(width-643)/plan.floors);
    if (!plan.spaces.count) {
        char text[160],area[28],inside[60]={},inner[36];
        squareText(inner,sizeof(inner),buildableArea(plan.plot),plan.metric);
        number(area,sizeof(area),plan.plot.area*squareUnit(plan),3);
        if (hasSetbacks(plan.plot) && width>=1024)
            snprintf(inside,sizeof(inside),"   /   %s%s inside",estimatedSetbacks(plan.plot) ? "≈ " : "",inner);
        snprintf(text,sizeof(text),"%s   ·   %s %s%s",plan.name,area,areaUnit(),inside);
        label(text,260,23,13,paper,true,0,width-650);
    } else if (w<62 || plan.floors>7) floorNavigation({247,7,275,32},VisitFloor,view.level,plan.floors);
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
    if (app.messageUntil>now()) drawMessage(app.message,{midX(frame),frame.y+32},width-46,app.error);
    drawDoorAction({width*.5-89,height-101,178,39});
    fill({0,height-48,width,48},graphite);
    const char *place=room>=0 ? spaceName(plan.spaces[room]) : !plan.spaces.count ? plotPosition(plan.plot,view.position) :
                      onPlot(plan.plot,view.position,false) ? "Outside" : "Road";
    label(place,15,height-32,14,paper,true,0,144);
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
