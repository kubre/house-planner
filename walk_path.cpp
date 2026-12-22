#include "planner.h"
#include "model.h"

struct Gap {
    double start,end;
};

static void wallObstacles(const Plan &plan,const Space &room) {
    RoomWall walls[4];
    if (!deck(room.kind)) wallSpans(plan,room,nullptr,walls,false);
    Rect r=room.bounds;
    Records<Gap,4> sides[4];
    auto addGap=[&](const WalkDoor &passage) {
        const Opening &door=passage.opening;
        if (!door.width) return;
        int side=door.vertical ? (door.center.x<midX(r) ? LeftSide : RightSide) :
                                 (door.center.y<midY(r) ? BackSide : FrontSide);
        Point p=localPoint(r,door.center,side);
        double half=clearDoorWidth(door)*.5;
        Records<Gap,4> &gaps=sides[side];
        int index=gaps.count;
        gaps.append();
        while (index && gaps[index-1].start>p.x-half) {
            gaps[index]=gaps[index-1];
            --index;
        }
        gaps[index]={p.x-half,p.x+half};
        if (door.type==NoPartition) {
            Span shared;
            const Space &other=plan.spaces[findSpace(plan,passage.first==room.id ? passage.second : passage.first)];
            sharedWallSide(r,other.bounds,shared);
            Span open=removedSpan(plan,room,side,shared,{p.x-half,p.x+half});
            gaps[index]={open.start,open.end};
        }
    };
    for (int i=0;i<app.walk.doors.count;++i) {
        const WalkDoor &door=app.walk.doors[i];
        if (door.first==room.id || door.second==room.id) addGap(door);
    }
    for (int side=0;side<4;++side) {
        double start=0,length=side%2 ? r.h : r.w;
        const Records<Gap,4> &gaps=sides[side];
        for (int j=0;j<=gaps.count;++j) {
            double end=j==gaps.count ? length : gaps[j].start;
            if (deck(room.kind)) {
                if (end>start) app.walk.obstacles.append()=turnBounds(r,{start,0,end-start,insideWall},side);
            } else wallSections(walls[side],start,end,[&](double a,double b,double depth) {
                app.walk.obstacles.append()=turnBounds(r,{a,0,b-a,depth},side);
            });
            if (j<gaps.count) start=fmax(start,gaps[j].end);
        }
    }
}

static Span clearLane(const Opening &door,const Records<Rect> &obstacles) {
    double half=clearDoorWidth(door)*.5-personRadius;
    Span span={-half,half};
    if (half<0) return span;
    double across=door.vertical ? door.center.y : door.center.x;
    double along=door.vertical ? door.center.x : door.center.y;
    constexpr double reach=insideWall+personRadius;
    for (int i=0;i<obstacles.count;++i) {
        Rect r=obstacles[i];
        double x=(door.vertical ? r.y : r.x)-across;
        double end=x+(door.vertical ? r.h : r.w);
        if (x>=span.end+personRadius || end<=span.start-personRadius) continue;
        double y=(door.vertical ? r.x : r.y)-along;
        double far=y+(door.vertical ? r.w : r.h);
        double gap=fmax(0,fmax(y,-far)-reach);
        if (gap>=personRadius) continue;
        double margin=sqrt(personRadius*personRadius-gap*gap);
        if (x>=0) span.end=fmin(span.end,x-margin);
        else span.start=fmax(span.start,end+margin);
    }
    double buffer=fmin(.065,fmax(0,(span.end-span.start)*.25));
    return {span.start+buffer,span.end-buffer};
}

void prepareWalk(const Plan &plan) {
    WalkView &view=app.walk;
    view.obstacles.count=view.route.count=view.doors.count=0;
    Opening door={};
    int entry=view.level==0 ? frontEntry(plan,door) : 0;
    if (entry && !flat(plan.plot)) view.doors.append()={door,entry,0};
    for (int i=0;i<plan.links.count;++i) {
        const Link &link=plan.links[i];
        int a=findSpace(plan,link.a);
        if (a<0 || plan.spaces[a].floor!=view.level) continue;
        int b=findSpace(plan,link.b);
        if (b<0 || plan.spaces[b].floor!=view.level) continue;
        Opening gap=opening(plan,plan.spaces[a],plan.spaces[b],link.door);
        if (gap.width) view.doors.append()={gap,link.a,link.b};
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (room.floor!=view.level) continue;
        if (room.kind==Cutout) {view.obstacles.append()=room.bounds;continue;}
        if (room.wallFree && room.floor) {
            RoomWall sides[4];
            roomWalls(plan,room,nullptr,sides,false);
            for (int side=0;side<4;++side) {
                const RoomWall &wall=sides[side];
                if (wall.adjoining) {
                    double length=side%2 ? room.bounds.h : room.bounds.w;
                    view.obstacles.append()=turnBounds(room.bounds,{0,0,length,insideWall},side);
                }
                for (int j=0;j<wall.exposed.count;++j) {
                    Span span=wall.exposed[j];
                    view.obstacles.append()=turnBounds(room.bounds,{span.start,0,span.end-span.start,insideWall},side);
                }
            }
        } else if (enclosed(room) || deck(room.kind)) wallObstacles(plan,room);
        if (room.kind==Stairs) {
            StairRun run=stairRun(plan,room);
            double end=run.folded ? 0 : run.farY;
            view.obstacles.append()=turnBounds(room.bounds,{0,end,run.width,run.nearY-end},roomTurn(room));
            continue;
        }
        if (!(app.furniture || app.room.id)) continue;
        Fittings items=roomFittings(plan,room);
        int turn=roomTurn(room);
        for (int j=0;j<items.count;++j) {
            Fitting item=items.pieces[j];
            if (!solidArticle(item.article)) continue;
            Rect r=turnBounds(room.bounds,item.bounds,turn);
            if (item.article==ShadeTree || item.article==FruitTree) r=inset(r,r.w*.448);
            view.obstacles.append()=r;
        }
    }
    if (!view.level) for (int side=0;side<4;++side) {
        if (!plan.plot.surroundings[side].fence) continue;
        YardLayout yard;
        yardLayout(plan,side,yard);
        SiteEdge edge=siteEdge(plan.plot,side);
        for (int i=0;i<yard.walls.count;++i) {
            Rect wall=yard.walls[i];
            int count=edge.along.x && edge.along.y ? (int)ceil(wall.w/.32) : 1;
            for (int j=0;j<count;++j) {
                Point c=edge.at(wall.x+(j+.5)*wall.w/count,midY(wall));
                double w=fabs(edge.along.x)*wall.w/count+fabs(edge.along.y)*wall.h;
                double d=fabs(edge.along.y)*wall.w/count+fabs(edge.along.x)*wall.h;
                view.obstacles.append()={c.x-w*.5,c.y-d*.5,w,d};
            }
        }
    }
    if (view.level+1<plan.floors) {
        ColumnLayout layout;
        supportColumns(plan,layout);
        for (int i=0;i<layout.columns.count;++i) {
            const SupportColumn &column=layout.columns[i];
            if (view.level<column.top) view.obstacles.append()=column.bounds;
        }
    }
    for (int i=0;i<view.doors.count;++i) {
        WalkDoor &passage=view.doors[i];
        passage.lane=clearLane(passage.opening,view.obstacles);
    }
}

static double lengthSquared(Point p) { return p.x*p.x+p.y*p.y; }

static bool intersects(Rect r,Point a,Point b) {
    constexpr double radius=personRadius-epsilon;
    double left=r.x-radius,top=r.y-radius,last=right(r)+radius,base=bottom(r)+radius;
    if ((a.x<=left && b.x<=left) || (a.x>=last && b.x>=last) ||
        (a.y<=top && b.y<=top) || (a.y>=base && b.y>=base)) return false;
    Point d={b.x-a.x,b.y-a.y};
    double square=lengthSquared(d);
    double limitDistance=radius*radius;
    auto close=[&](Point p) {
        return lengthSquared({p.x-limit(p.x,r.x,right(r)),p.y-limit(p.y,r.y,bottom(r))})<limitDistance;
    };
    if (close(a) || close(b)) return true;
    if (!square) return false;
    double offset=(a.x-midX(r))*d.y-(a.y-midY(r))*d.x;
    double extent=(fabs(d.x)*r.h+fabs(d.y)*r.w)*.5;
    if (fabs(offset)<=extent && fmax(a.x,b.x)>=r.x && fmin(a.x,b.x)<=right(r) &&
        fmax(a.y,b.y)>=r.y && fmin(a.y,b.y)<=bottom(r)) return true;
    if (fabs(offset)>extent+radius*sqrt(square)) return false;
    for (int i=0;i<4;++i) {
        double x=(i&1 ? right(r) : r.x)-a.x,y=(i&2 ? bottom(r) : r.y)-a.y;
        double along=x*d.x+y*d.y;
        if (along<=0 || along>=square) continue;
        double normal=x*d.y-y*d.x;
        if (normal*normal<limitDistance*square) return true;
    }
    return false;
}

bool clearStep(Point from,Point to) {
    const Records<Rect> &obstacles=app.walk.obstacles;
    for (int i=0;i<obstacles.count;++i)
        if (intersects(obstacles[i],from,to)) return false;
    const Plot &p=walkPlan().plot;
    if (p.shape==Corner) {
        Point c=cutPoint(p,false);
        double dx=to.x-from.x,dy=to.y-from.y;
        if (dx && dy) {
            double t=(c.x-from.x)/dx;
            double y=from.y+t*dy;
            if (t>epsilon && t<1-epsilon && (p.corner&2 ? y>c.y+epsilon : y<c.y-epsilon)) return false;
        }
    }
    return true;
}

static double roadDepth(const Plot &plot,Point point) {
    for (int side=0;side<4;++side) {
        if (plot.sides[side]!=Road) continue;
        SiteEdge edge=siteEdge(plot,side);
        Point local=edge.local(point);
        if (local.y>epsilon || -local.y>plot.surroundings[side].roadWidth-personRadius) continue;
        if (local.x<0 || local.x>edge.length) {
            int across=(side+(local.x<0 ? 3 : 1))%4;
            double distance=fmax(-local.x,local.x-edge.length);
            if (plot.sides[across]!=Road) {
                RoadApproach approach=roadApproach(plot,side);
                if (approach.side!=across || distance>approach.length-personRadius) continue;
                double inset=approach.inset(distance);
                if (-local.y<inset+personRadius || -local.y>plot.surroundings[side].roadWidth-inset-personRadius) continue;
                return -local.y-inset;
            }
            if (plot.shape==Taper || distance>plot.surroundings[across].roadWidth-personRadius) continue;
        } else if (plot.surroundings[side].bendOffset) {
            RoadApproach approach=roadApproach(plot,side);
            double along=approach.side==(side+1)%4 ? local.x-edge.length : -local.x;
            if (along>-approach.offset) {
                double inset=approach.inset(along);
                if (-local.y>plot.surroundings[side].roadWidth-inset-personRadius) continue;
                return fmax(0,-local.y-inset);
            }
        }
        return -local.y;
    }
    return -1;
}

bool onWalkSurface(const Plot &plot,Point point,int level) {
    return onPlot(plot,point,false) || (!level && !flat(plot) && roadDepth(plot,point)>=0);
}

double groundHeight(const Plot &plot,Point point) {
    const WalkView &view=app.walk;
    if (view.room) return .205;
    if (view.doors.count && !view.doors[0].second) {
        const Opening &entry=view.doors[0].opening;
        Point p=entry.center;
        double distance=entry.vertical ? fabs(point.x-p.x) : fabs(point.y-p.y);
        double across=entry.vertical ? fabs(point.y-p.y) : fabs(point.x-p.x);
        if (distance<.65 && across<entry.width*.5) return .205-.145*distance/.65;
    }
    if (onPlot(plot,point,false)) return .06;
    return .06-.15*limit((roadDepth(plot,point)-.65)/.7,0,1);
}

static bool walkable(Point point) {
    const Plan &plan=walkPlan();
    if (!onWalkSurface(plan.plot,point,app.walk.level)) return false;
    if (app.walk.level) {
        bool inside=false;
        for (int i=0;i<plan.spaces.count && !inside;++i) {
            const Space &s=plan.spaces[i];
            inside=s.floor==app.walk.level && contains(s.bounds,point);
        }
        if (!inside) return false;
    }
    return clearStep(point,point);
}

struct Stop {
    Point place;
    double distance,remainder;
    int previous;
    bool done;
};

static double distance(Point a,Point b) { return hypot(a.x-b.x,a.y-b.y); }

static bool beyondCorner(const Plot &plot,Point p) {
    return (p.x<0 || p.x>plot.width) && (p.y<0 || p.y>depth(plot));
}

static bool clearRoute(const Plot &plot,Point from,Point to) {
    if (!clearStep(from,to)) return false;
    if (app.walk.level || plot.shape!=Rectangle || (!beyondCorner(plot,from) && !beyondCorner(plot,to))) return true;
    for (int i=0;i<4;++i) {
        RoadApproach approach=roadApproach(plot,i);
        if (approach.side<0) continue;
        SiteEdge edge=siteEdge(plot,i);
        bool forward=approach.side==(i+1)%4;
        auto local=[&](Point p) {
            Point q=edge.local(p);
            return Point{forward ? q.x-edge.length : -q.x,-q.y};
        };
        Point a=local(from),b=local(to);
        if (a.x>b.x) {Point temp=a;a=b;b=temp;}
        if (b.x<=epsilon || (a.y<=epsilon && b.y<=epsilon)) continue;
        double width=plot.surroundings[i].roadWidth;
        if (a.x<0) a.y+=(b.y-a.y)*(-a.x)/(b.x-a.x);
        double margin=personRadius+approach.inset(b.x);
        if (a.y<margin-epsilon || a.y>width-margin+epsilon || b.y<margin-epsilon || b.y>width-margin+epsilon)
            return false;
    }
    return true;
}

static bool findRoute(Point goal,bool rounded) {
    WalkView &view=app.walk;
    Records<Stop> stops;
    stops.append()={view.position,0,distance(view.position,goal),-1,false};
    stops.append()={goal,1e30,0,-1,false};
    auto add=[&](Point p) {
        if (walkable(p)) stops.append()={p,1e30,distance(p,goal),-1,false};
    };
    const Plot &plot=walkPlan().plot;
    if (plot.shape==Corner) add(cutPoint(plot,false));
    if (!view.level && plot.shape==Rectangle && (beyondCorner(plot,view.position) || beyondCorner(plot,goal))) {
        for (int i=0;i<4;++i) {
            RoadApproach approach=roadApproach(plot,i);
            if (approach.side<0) continue;
            SiteEdge edge=siteEdge(plot,i);
            double end=approach.side==(i+1)%4 ? edge.length : 0;
            double middle=plot.surroundings[i].roadWidth*.5;
            add(edge.at(end,-middle));
            if (approach.width*.5>personRadius+.1)
                add(edge.at(end,-approach.transition*.5-personRadius-.08));
        }
    }
    for (int i=0;i<view.obstacles.count;++i) {
        Rect r=view.obstacles[i];
        for (int j=0;j<4;++j) {
            double x=j&1 ? right(r) : r.x,y=j&2 ? bottom(r) : r.y;
            double dx=(j&1 ? 1 : -1)*(personRadius+.014);
            double dy=(j&2 ? 1 : -1)*(personRadius+.014);
            add({x+dx,y+dy});
            if (rounded) {
                add({x+dx,y+dy*.27});
                add({x+dx*.74,y+dy*.74});
                add({x+dx*.27,y+dy});
            }
        }
    }
    int current=0;
    while (current>=0) {
        Stop &a=stops[current];
        if (current==1) {
            for (int i=1;i>0;i=stops[i].previous) view.route.append()=stops[i].place;
            return true;
        }
        a.done=true;
        int next=-1;
        double estimate=1e30;
        for (int i=1;i<stops.count;++i) {
            Stop &b=stops[i];
            if (b.done) continue;
            double length=a.distance+distance(a.place,b.place);
            if (length<b.distance-epsilon && length+b.remainder<stops[1].distance && clearRoute(plot,a.place,b.place)) {
                b.previous=current;
                b.distance=length;
            }
            if (b.distance+b.remainder<estimate) {estimate=b.distance+b.remainder;next=i;}
        }
        current=next;
    }
    return false;
}

void walkToPoint(Point place) {
    WalkView &view=app.walk;
    view.route.count=0;
    view.trip={};
    view.approaching=false;
    app.dirty=true;
    if (!walkable(place)) {
        Point nearest={};
        double best=3.6;
        auto check=[&](Point p) {
            double d=distance(place,p);
            if (d<best && walkable(p)) {best=d;nearest=p;}
        };
        for (int i=0;i<view.obstacles.count;++i) {
            Rect r=inset(view.obstacles[i],-personRadius-.035);
            if (!contains(inset(r,-best),place)) continue;
            double x=limit(place.x,r.x,right(r)),y=limit(place.y,r.y,bottom(r));
            check({x,r.y});check({x,bottom(r)});check({r.x,y});check({right(r),y});
        }
        if (best>=3.6) {notify("Choose a clear spot on this floor.",true);return;}
        place=nearest;
    }
    if (clearRoute(walkPlan().plot,view.position,place)) view.route.append()=place;
    else if (!findRoute(place,false) && !findRoute(place,true)) {
        notify("No clear route. Check the doors and furniture.",true);
        return;
    }
    view.destination=place;
    view.approaching=true;
    app.messageUntil=0;
}
