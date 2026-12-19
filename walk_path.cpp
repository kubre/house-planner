#include "planner.h"
#include "model.h"

struct Gap {
    double start,end;
};

static void wallObstacles(const Plan &plan,const Space &room,const Opening *entry) {
    Rect r=room.bounds;
    Records<Gap,4> sides[4];
    auto addGap=[&](Opening door) {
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
    };
    if (entry) addGap(*entry);
    for (int i=0;i<plan.links.count;++i) {
        Link link=plan.links[i];
        if (link.a!=room.id && link.b!=room.id) continue;
        int index=findSpace(plan,link.a==room.id ? link.b : link.a);
        if (index<0 || plan.spaces[index].floor!=room.floor) continue;
        addGap(opening(room,plan.spaces[index],link.door));
    }
    for (int side=0;side<4;++side) {
        double start=0,length=side%2 ? r.h : r.w;
        const Records<Gap,4> &gaps=sides[side];
        for (int j=0;j<=gaps.count;++j) {
            double end=j==gaps.count ? length : gaps[j].start;
            if (end>start) app.walk.obstacles.append()=turnBounds(r,{start,0,end-start,insideWall},side);
            if (j<gaps.count) start=fmax(start,gaps[j].end);
        }
    }
}

void prepareWalk(const Plan &plan) {
    WalkView &view=app.walk;
    view.obstacles.count=view.route.count=0;
    Opening door={};
    int entry=view.level==0 ? frontEntry(plan,door) : 0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (room.floor!=view.level) continue;
        if (enclosed(room.kind) || deck(room.kind)) wallObstacles(plan,room,room.id==entry ? &door : nullptr);
        if (room.kind==Stairs) {
            if (linkedFlight(plan,room,1)>=0 || linkedFlight(plan,room,-1)>=0) {
                StairRun run=stairRun(room);
                double end=run.folded ? 0 : run.farY;
                view.obstacles.append()=turnBounds(room.bounds,{0,end,run.width,run.nearY-end},roomTurn(room));
            }
            continue;
        }
        if (!(app.furniture || app.room.id)) continue;
        Fittings items=roomFittings(room);
        int turn=roomTurn(room);
        for (int j=0;j<items.count;++j) {
            Fitting item=items.pieces[j];
            if (!solidArticle(item.article)) continue;
            Rect r=turnBounds(room.bounds,item.bounds,turn);
            if (item.article==ShadeTree || item.article==FruitTree) r=inset(r,r.w*.448);
            view.obstacles.append()=r;
        }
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

static bool walkable(Point point) {
    const Plan &plan=walkPlan();
    if (!onPlot(plan.plot,point,false)) return false;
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
            if (length<b.distance-epsilon && length+b.remainder<stops[1].distance && clearStep(a.place,b.place)) {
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
    if (clearStep(view.position,place)) view.route.append()=place;
    else if (!findRoute(place,false) && !findRoute(place,true)) {
        notify("No clear route. Check the doors and furniture.",true);
        return;
    }
    view.destination=place;
    view.approaching=true;
    app.messageUntil=0;
}
