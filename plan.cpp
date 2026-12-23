#include "plan.h"
#include "fittings.h"
#include <stdlib.h>

const SpaceType types[kindCount] = {
    {"Garden", 14, 15, 0xd8e8c4, 0x3b643f},
    {"Parking", 10, 18, 0xe2e6e8, 0x455666},
    {"Hall", 16, 14, 0xf6e5c9, 0x80572e},
    {"Stairs", 7.5, 14, 0xeee6dc, 0x725941},
    {"Bedroom", 12, 12, 0xecdcd7, 0x874f45},
    {"Kitchen", 10, 11, 0xe0e8d9, 0x4b694e},
    {"Bath", 7, 8, 0xd5e8ed, 0x396276},
    {"Dining", 11, 10, 0xf3e7cc, 0x80572e},
    {"Office", 10, 10, 0xe4dfed, 0x624e80},
    {"Balcony", 10, 5, 0xe6e9da, 0x576848},
    {"Utility", 7, 6, 0xdce5e4, 0x455d62},
    {"Passage", 4, 10, 0xeeeae2, 0x635c4d},
    {"Other", 10, 10, 0xf0e4d7, 0x725941},
    {"Terrace", 14, 12, 0xe4e5d8, 0x576848},
    {"Home gym", 12, 12, 0xd6e6e5, 0x26575d},
    {"Cut-out", 6, 6, 0xdde1e3, 0x5c6870}
};

double unit(const Plan &plan) { return plan.metric ? metresPerFoot : 1; }
double squareUnit(const Plan &plan) { double scale = unit(plan); return scale * scale; }

bool samePlan(const Plan &a,const Plan &b,bool compareRequirements) {
    return a.floors==b.floors && a.metric==b.metric && a.mode==b.mode && a.nextId==b.nextId &&
           a.appearance==b.appearance && a.entrance==b.entrance &&
           a.plot==b.plot && !strcmp(a.name,b.name) &&
           (!compareRequirements || a.requirements==b.requirements) &&
           a.spaces==b.spaces && a.links==b.links;
}

double depth(const Plot &p) {
    double fraction = p.shape == Taper ? 1 - p.cutWidth * .5 : p.shape == Corner ? 1 - p.cutWidth * p.cutDepth : 1;
    return p.area / (p.width * fraction);
}

Rect envelope(const Plot &p) {
    return {p.left, p.back, p.width - p.left - p.right, depth(p) - p.front - p.back};
}

static double taperOffset(const Plot &p, double y) {
    double slope = p.width * p.cutWidth * .5 / depth(p);
    return (depth(p) - y) * slope;
}

static Rect taperSpan(const Plot &p, double y, bool inner=true) {
    double factor = hypot(1, taperOffset(p, 0) / depth(p));
    double x = taperOffset(p, y);
    if (!inner) return {x,y,p.width-2*x,0};
    return {x + p.left * factor, y, p.width - 2*x - (p.left + p.right)*factor, 0};
}

Point cutPoint(const Plot &p, bool inner) {
    Rect r = inner ? envelope(p) : Rect{0,0,p.width,depth(p)};
    if (p.shape==Taper) return {inner ? right(taperSpan(p,r.y)) : p.width*(1-p.cutWidth*.5),r.y};
    double w=p.width*p.cutWidth,h=depth(p)*p.cutDepth;
    return {p.corner&1 ? r.x+w : right(r)-w,p.corner&2 ? bottom(r)-h : r.y+h};
}

Rect projectionBounds(const Plot &p,Rect room,double distance) {
    double d=depth(p);
    double x=fmax(0,room.x-distance),y=fmax(0,room.y-distance);
    double end=fmin(p.width,right(room)+distance),base=fmin(d,bottom(room)+distance);
    if (p.shape==Taper && p.cutWidth>0) {
        double clearance=fmin(room.x,p.width-right(room));
        y=fmax(y,d-clearance*d/taperOffset(p,0));
        double offset=taperOffset(p,y);
        x=fmax(x,offset);
        end=fmin(end,p.width-offset);
    } else if (p.shape==Corner) {
        Point c=cutPoint(p,false);
        bool left=p.corner&1,front=p.corner&2;
        double across=left ? room.x-c.x : c.x-right(room);
        double along=front ? c.y-bottom(room) : room.y-c.y;
        if (across>=along) {
            if (left) x=fmax(x,c.x); else end=fmin(end,c.x);
        } else {
            if (front) base=fmin(base,c.y); else y=fmax(y,c.y);
        }
    }
    return {x,y,end-x,base-y};
}

Point widthHandle(const Plot &p) {
    double y=depth(p)/2;
    if (p.shape==Corner && !(p.corner&1)) y+=depth(p)*p.cutDepth*(p.corner&2 ? -.5 : .5);
    return {p.shape==Taper ? p.width*(1-p.cutWidth*.25) : p.width,y};
}

Point depthHandle(const Plot &p) {
    double x=p.width/2;
    if (p.shape==Corner && (p.corner&2)) x+=p.width*p.cutWidth*(p.corner&1 ? .5 : -.5);
    return {x,depth(p)};
}

int outline(const Plot &p, bool inner, Point *points) {
    Rect r = inner ? envelope(p) : Rect{0, 0, p.width, depth(p)};
    if (p.shape == Corner) {
        Point c = cutPoint(p,inner);
        double x = p.corner&1 ? right(r) : r.x;
        double y = p.corner&2 ? bottom(r) : r.y;
        double oppositeX = p.corner&1 ? r.x : right(r);
        double oppositeY = p.corner&2 ? r.y : bottom(r);
        points[0] = {x,y};
        points[1] = {c.x,y};
        points[2] = c;
        points[3] = {oppositeX,c.y};
        points[4] = {oppositeX,oppositeY};
        points[5] = {x,oppositeY};
        return 6;
    }
    Rect top = p.shape == Taper ? taperSpan(p,r.y,inner) : r;
    Rect base = p.shape == Taper ? taperSpan(p,bottom(r),inner) : r;
    points[0] = {top.x, r.y};
    points[1] = {right(top), r.y};
    points[2] = {right(base), bottom(r)};
    points[3] = {base.x, bottom(r)};
    return 4;
}

bool onPlot(const Plot &p, Point point, bool inner) {
    Rect r=inner ? envelope(p) : Rect{0,0,p.width,depth(p)};
    if (!contains(r,point)) return false;
    if (p.shape==Rectangle) return true;
    if (p.shape==Corner) {
        Point c=cutPoint(p,inner);
        bool cutX=p.corner&1 ? point.x<c.x : point.x>c.x;
        bool cutY=p.corner&2 ? point.y>c.y : point.y<c.y;
        return !(cutX && cutY);
    }
    Rect span=taperSpan(p,point.y,inner);
    return point.x>=span.x && point.x<=right(span);
}

double buildableArea(const Plot &p) {
    Point points[6];
    int n = outline(p, true, points);
    double sum = 0;
    for (int i = 0; i < n; ++i) {
        Point a = points[i], b = points[(i+1)%n];
        sum += a.x * b.y - b.x * a.y;
    }
    return .5 * fabs(sum);
}

Rect layout(const Plot &p,bool inner) {
    Rect r=inner ? envelope(p) : Rect{0,0,p.width,depth(p)};
    if (p.shape == Corner) {
        Point c = cutPoint(p,inner);
        Rect tall = {p.corner&1 ? c.x : r.x,r.y,r.w-p.width*p.cutWidth,r.h};
        Rect wide = {r.x,p.corner&2 ? r.y : c.y,r.w,r.h-depth(p)*p.cutDepth};
        return area(tall) > area(wide) ? tall : wide;
    }
    if (p.shape == Taper) {
        Rect span = taperSpan(p, r.y,inner);
        return {span.x, r.y, span.w, r.h};
    }
    return r;
}

bool overlaps(Rect a, Rect b) {
    return a.x < right(b)-epsilon && right(a) > b.x+epsilon && a.y < bottom(b)-epsilon && bottom(a) > b.y+epsilon;
}

static bool inside(const Plot &p,Rect rect,bool inner=true) {
    Rect r=inner ? envelope(p) : Rect{0,0,p.width,depth(p)};
    if (rect.y < r.y-epsilon || bottom(rect) > bottom(r)+epsilon) return false;
    if (p.shape == Taper) r = taperSpan(p,rect.y,inner);
    if (rect.x < r.x-epsilon || right(rect) > right(r)+epsilon) return false;
    if (p.shape == Corner) {
        Point c = cutPoint(p,inner);
        bool cutX = p.corner&1 ? rect.x < c.x-epsilon : right(rect) > c.x+epsilon;
        bool cutY = p.corner&2 ? bottom(rect) > c.y+epsilon : rect.y < c.y-epsilon;
        if (cutX && cutY) return false;
    }
    return rect.w >= 1-epsilon && rect.h >= 1-epsilon;
}

static constexpr double buildTolerance=20/304.8;

bool withinSetbacks(const Plot &plot,Rect r) {
    return inside(plot,r,false) && inside(plot,inset(r,buildTolerance));
}

double areaInsideSetbacks(const Plot &plot,const Space &space) {
    Rect r=space.bounds;
    if (plot.setbackMode==IgnoreSetbacks || space.kind!=Balcony || plot.shape!=Rectangle) return area(r);
    Rect inner=envelope(plot);
    return fmax(0,fmin(right(r),right(inner))-fmax(r.x,inner.x))*
           fmax(0,fmin(bottom(r),bottom(inner))-fmax(r.y,inner.y));
}

static double balconyClearance(const Plan &plan,int floor,int side) {
    double clearance=plan.floors*storeyHeight<mm(24000) ? mm(2000) : mm(floor==1 ? 6000 : 4500);
    const Plot &p=plan.plot;
    if (rulebook(p.place)) return fmin(balconyEdge(p,side,floor),setback(p,side));
    return fmax(clearance,requiredSetback(p,side,false));
}

static double boundaryDistance(const Plot &p,Rect r,int side) {
    return side==BackSide ? r.y : side==RightSide ? p.width-right(r) :
           side==FrontSide ? depth(p)-bottom(r) : r.x;
}

double buildingLength(const Plan &plan,int floor,int side) {
    double start=HUGE_VAL,end=-HUGE_VAL;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=floor || s.kind==Balcony || s.kind==Garden) continue;
        start=fmin(start,side%2 ? s.bounds.y : s.bounds.x);
        end=fmax(end,side%2 ? bottom(s.bounds) : right(s.bounds));
    }
    return fmax(0,end-start);
}

static int projectionSide(const Plan &plan,int floor,Rect r) {
    const Plot &p=plan.plot;
    if (floor<1 || p.shape!=Rectangle || !(r.w>=1-epsilon && r.h>=1-epsilon) || firstShortSetback(p)>=0) return -1;
    int projection=-1;
    for (int side=0;side<4;++side) {
        double gap=boundaryDistance(p,r,side);
        if (!(gap+buildTolerance>=balconyClearance(plan,floor,side))) return -1;
        if (gap+buildTolerance>=setback(p,side)) continue;
        double size=side%2 ? r.w : r.h;
        if (projection>=0 || closedBoundary(p,side) || size<mm(1000)-epsilon ||
            size>mm(2000)+epsilon || gap+size+buildTolerance<setback(p,side) ||
            (side%2 ? r.h : r.w)>balconyLength(p)*buildingLength(plan,floor,side)+epsilon) return -1;
        projection=side;
    }
    return projection;
}

bool setbackConflict(const Plan &plan,const Space &space) {
    if (withinSetbacks(plan.plot,space.bounds)) return false;
    if (space.kind!=Balcony) return true;
    int side=projectionSide(plan,space.floor,space.bounds);
    if (side<0) return true;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        Span span;
        if (room.floor==space.floor && enclosed(room) && room.kind!=Stairs &&
            sharedWallSide(room.bounds,space.bounds,span)==side && sharedLength(room.bounds,space.bounds)>=2-epsilon)
            return false;
    }
    return true;
}

bool validProjections(const Plan &plan) {
    bool enforce=plan.plot.setbackMode==EnforceSetbacks;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (enforce ? setbackConflict(plan,s) : !inside(plan.plot,s.bounds,false)) return false;
    }
    return true;
}

Conflict boundaryConflict(const Plan &plan,const Space &space) {
    const Plot &p=plan.plot;
    Rect r=space.bounds;
    Conflict result={NoConflict,space.id,0,space.kind,FrontSide,0,0,r};
    if (!(r.w>=1-epsilon && r.h>=1-epsilon)) {result.type=RoomNarrow;return result;}
    if (!inside(p,r,false)) {
        result.type=PlotCrossed;
        for (int side=0;side<4;++side) {
            double over=-boundaryDistance(p,r,side);
            if (over>result.actual) {result.actual=over;result.side=(Side)side;}
        }
        return result;
    }
    if (p.setbackMode==IgnoreSetbacks || !setbackConflict(plan,space)) return result;
    bool projecting=space.kind==Balcony && space.floor>0 && p.shape==Rectangle;
    double shortfall=buildTolerance;
    for (int side=0;side<4;++side) {
        double gap=boundaryDistance(p,r,side);
        double needed=projecting ? balconyClearance(plan,space.floor,side) : setback(p,side);
        if (needed-gap<=shortfall) continue;
        shortfall=needed-gap;
        result.type=GapShort;result.side=(Side)side;
        result.actual=fmax(0,gap);result.needed=needed;
    }
    if (result.type) return result;
    result.type=LineCrossed;
    if (!projecting || firstShortSetback(p)>=0) return result;
    int first=-1;
    for (int side=0;side<4;++side) {
        double gap=boundaryDistance(p,r,side);
        if (gap+buildTolerance>=setback(p,side)) continue;
        double size=side%2 ? r.w : r.h,length=side%2 ? r.h : r.w;
        double longest=balconyLength(p)*buildingLength(plan,space.floor,side);
        result.side=(Side)side;
        if (closedBoundary(p,side)) {result.type=BalconyClosed;return result;}
        if (size>mm(2000)+epsilon) {result.type=BalconyDeep;result.actual=size;result.needed=mm(2000);return result;}
        if (size<mm(1000)-epsilon) {result.type=BalconyShallow;result.actual=size;result.needed=mm(1000);return result;}
        if (length>longest+epsilon) {result.type=BalconyLong;result.actual=length;result.needed=longest;return result;}
        if (first>=0) {result.type=BalconyCorner;return result;}
        first=side;
    }
    result.type=BalconyLoose;
    return result;
}

Conflict projectionConflict(const Plan &plan) {
    bool enforce=plan.plot.setbackMode==EnforceSetbacks;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (enforce ? setbackConflict(plan,s) : !inside(plan.plot,s.bounds,false)) return boundaryConflict(plan,s);
    }
    return {};
}

static bool placementFits(const Plan &plan,int floor,Kind kind,Rect rect) {
    if (plan.plot.setbackMode!=EnforceSetbacks) return inside(plan.plot,rect,false);
    return withinSetbacks(plan.plot,rect) || (kind==Balcony && projectionSide(plan,floor,rect)>=0);
}

BalconyPlacement balconyPlacement(const Plan &plan,const Space &room,int side,int depthMM) {
    BalconyPlacement result={};
    const Plot &p=plan.plot;
    Rect r=room.bounds;
    if (p.shape!=Rectangle || room.floor<1 || !enclosed(room) || room.kind==Stairs ||
        side<0 || side>3 || depthMM<1000 || depthMM>2000) {
        result.error="Needs a room on a rectangular upper floor";
        return result;
    }
    bool enforce=p.setbackMode==EnforceSetbacks;
    result.clearance=balconyClearance(plan,room.floor,side);
    double clear=enforce ? result.clearance : 0;
    double gap=boundaryDistance(p,r,side);
    double size=mm(depthMM);
    result.projection=fmax(0,setback(p,side)-fmax(clear,gap-size));
    if (enforce && closedBoundary(p,side)) result.error="Closed boundary";
    else if (enforce && firstShortSetback(p)>=0) result.error="Check the plot setbacks first";
    else if (gap<clear-epsilon) result.error="Room is too close to this boundary";
    if (result.error) return result;
    double recess=size+clear-gap;
    if (recess<buildTolerance) recess=0;
    result.recess=recess;
    double length=side%2 ? r.h : r.w;
    double run=side%2 ? r.w : r.h;
    int first=(side+3)%4,last=(side+1)%4;
    double start=0,end=length,longest=plan.metric ? mm(3000) : 10,width=fmin(longest,length);
    if (p.setbackMode!=IgnoreSetbacks) {
        double from=fmax(0,balconyClearance(plan,room.floor,first)-boundaryDistance(p,r,first));
        double to=length-fmax(0,balconyClearance(plan,room.floor,last)-boundaryDistance(p,r,last));
        double allowed=fmin(fmin(longest,to-from),balconyLength(p)*buildingLength(plan,room.floor,side));
        if (enforce || allowed>=mm(1000)) {start=from;end=to;width=allowed;}
    }
    if (width<mm(1000)-epsilon) result.error="Too close to the side boundaries";
    else if (run-recess<mm(1000)) result.error="Too little room left inside";
    if (result.error) return result;
    result.room=turnBounds(r,{0,recess,length,run-recess},side);
    double step=plan.metric ? .05/metresPerFoot : .25;
    width=fmax(mm(1000),floor(width/step+epsilon)*step);
    start=limit(round((start+end-width)*.5/step)*step,start,end-width);
    result.balcony=turnBounds(r,{start,recess-size,width,size},side);
    if (p.setbackMode==WarnSetbacks) {
        result.warning=closedBoundary(p,side) || firstShortSetback(p)>=0;
        for (int i=0;i<4;++i)
            if (boundaryDistance(p,result.balcony,i)+buildTolerance<balconyClearance(plan,room.floor,i)) result.warning=true;
    }
    int opposite=(side+2)%4;
    if (enforce && boundaryDistance(p,result.balcony,opposite)+buildTolerance<balconyClearance(plan,room.floor,opposite)) {
        result.error="Too close to the opposite boundary";
        return result;
    }
    if (!fits(plan,room.floor,result.balcony,room.id,Balcony)) {
        result.error="Another room blocks this side";
        return result;
    }
    Space shorter=room;
    shorter.bounds=result.room;
    if (recess>epsilon) {
        for (int i=0;i<plan.links.count;++i) {
            const Link &link=plan.links[i];
            if (link.a!=room.id && link.b!=room.id) continue;
            int other=findSpace(plan,link.a==room.id ? link.b : link.a);
            if (other<0 || plan.spaces[other].floor!=room.floor) continue;
            const Space &adjacent=plan.spaces[other];
            if (opening(plan,room,adjacent,link.door).width && !opening(plan,shorter,adjacent,link.door).width) {
                result.error=adjacent.kind==Balcony ? "Would block the existing balcony door" : "Would block an existing doorway";
                return result;
            }
        }
        if (furnitureWarning(plan,shorter)) {
            result.error="Furniture needs more room";
            return result;
        }
    }
    Space balcony={plan.nextId,room.floor,Balcony,result.balcony,0,{}};
    if (!opening(plan,shorter,balcony).width) result.error="Too little space for a door";
    return result;
}

bool fits(const Plan &plan, int floor, Rect rect, int except, Kind kind) {
    if (!placementFits(plan,floor,kind,rect)) return false;
    for (int i = 0; i < plan.spaces.count; ++i) {
        const Space &s = plan.spaces[i];
        if (s.id != except && s.floor == floor && overlaps(rect, s.bounds)) return false;
    }
    return true;
}

static double overlapDepth(Rect a,Rect b) {
    return fmin(fmin(right(a),right(b))-fmax(a.x,b.x),fmin(bottom(a),bottom(b))-fmax(a.y,b.y));
}

Conflict spaceConflict(const Plan &plan,const Space &space) {
    if (!placementFits(plan,space.floor,space.kind,space.bounds)) return boundaryConflict(plan,space);
    Conflict result={NoConflict,space.id,0,space.kind,FrontSide,0,0,space.bounds};
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &other=plan.spaces[i];
        if (other.id==space.id || other.floor!=space.floor || !overlaps(space.bounds,other.bounds)) continue;
        double depth=overlapDepth(space.bounds,other.bounds);
        if (result.type && depth<=result.actual) continue;
        result.type=RoomOverlap;result.other=other.id;result.actual=depth;
    }
    return result;
}

static Plot keepMinimum(Plot p) {
    if (p.setbackMode==IgnoreSetbacks || !rulebook(p.place)) return p;
    p.back=fmax(p.back,p.surroundings[BackSide].plotMinimum);
    p.right=fmax(p.right,p.surroundings[RightSide].plotMinimum);
    p.front=fmax(p.front,p.surroundings[FrontSide].plotMinimum);
    p.left=fmax(p.left,p.surroundings[LeftSide].plotMinimum);
    return p;
}

bool usablePlot(const Plot &p) {
    return p.front>=0 && p.back>=0 && p.left>=0 && p.right>=0 && p.area >= 25 && p.area <= 10000000 &&
           p.width >= 3 && p.width <= 10000 && p.cutWidth >= .05 && p.cutWidth <= .8 && p.cutDepth >= .05 && p.cutDepth <= .8 &&
           p.corner>=0 && p.corner<=3 && depth(p) >= 3 && depth(p) <= 10000;
}

bool changePlot(Plan &plan, const Plot &desired) {
    if (!usablePlot(desired)) return false;
    const Plot p=keepMinimum(desired);
    if (plan.spaces.count && samePlotGeometry(plan.plot,p)) {
        Plot previous=plan.plot;
        plan.plot=p;
        if (validProjections(plan)) return true;
        plan.plot=previous;
        return false;
    }
    Rect next = layout(p);
    if (next.w < 1 || next.h < 1) return false;
    if (p.shape==Corner && (envelope(p).w-p.width*p.cutWidth<1 || envelope(p).h-depth(p)*p.cutDepth<1)) return false;
    bool enforce=p.setbackMode==EnforceSetbacks;
    if (!enforce) {
        if (plan.plot.area==p.area && plan.plot.width==p.width && plan.plot.shape==p.shape &&
            plan.plot.corner==p.corner && plan.plot.cutWidth==p.cutWidth && plan.plot.cutDepth==p.cutDepth) {
            plan.plot=p;
            return true;
        }
        next=layout(p,false);
    }
    Records<Rect> revised(plan.spaces.count);
    if (plan.plot.shape==p.shape) {
        Rect from=placementBounds(plan.plot),to=placementBounds(p);
        double sx=to.w/from.w,sy=to.h/from.h;
        bool valid=true,projected=false;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &space=plan.spaces[i];
            Rect r=space.bounds;
            Rect &target=revised[i];
            target={to.x+(r.x-from.x)*sx,to.y+(r.y-from.y)*sy,r.w*sx,r.h*sy};
            if (enforce && space.kind==Balcony && !inside(plan.plot,r)) {
                int side=projectionSide(plan,space.floor,r);
                if (side<0) return false;
                projected=true;
                if (side==LeftSide) target.x=right(target)-r.w;
                if (side==BackSide) target.y=bottom(target)-r.h;
                if (side%2) target.w=r.w;
                else target.h=r.h;
            } else if (!inside(p,target,enforce)) {valid=false;break;}
        }
        if (valid && !projected) {
            plan.plot=p;
            for (int i=0;i<plan.spaces.count;++i) plan.spaces[i].bounds=revised[i];
            return true;
        }
        if (valid) {
            Plot previous=plan.plot;
            plan.plot=p;
            for (int i=0;i<plan.spaces.count;++i) {
                Rect old=plan.spaces[i].bounds;
                plan.spaces[i].bounds=revised[i];
                revised[i]=old;
            }
            if (validProjections(plan)) return true;
            plan.plot=previous;
            for (int i=0;i<plan.spaces.count;++i) plan.spaces[i].bounds=revised[i];
            return false;
        }
    }
    Rect old = layout(plan.plot,enforce);
    for (int i = 0; i < plan.spaces.count; ++i) {
        Rect r = plan.spaces[i].bounds;
        double x=fmin(old.x,r.x), y=fmin(old.y,r.y);
        old={x,y,fmax(right(old),right(r))-x,fmax(bottom(old),bottom(r))-y};
    }
    double sx = next.w/old.w, sy = next.h/old.h;
    for (int i = 0; i < plan.spaces.count; ++i) {
        Rect r = plan.spaces[i].bounds;
        revised[i] = {next.x + (r.x-old.x)*sx, next.y + (r.y-old.y)*sy, r.w*sx, r.h*sy};
        if (!inside(p,revised[i],enforce)) return false;
    }
    plan.plot = p;
    for (int i = 0; i < plan.spaces.count; ++i) plan.spaces[i].bounds = revised[i];
    return true;
}

int findSpace(const Plan &plan, int id) {
    if (id<=0) return -1;
    if (id<=plan.spaces.count && plan.spaces[id-1].id==id) return id-1;
    for (int i = 0; i < plan.spaces.count; ++i) if (plan.spaces[i].id == id) return i;
    return -1;
}

int addSpace(Plan &plan, int floor, Kind kind, Rect bounds) {
    if (plan.spaces.count == spaceLimit || floor < 0 || floor >= plan.floors || !fits(plan,floor,bounds,0,kind)) return 0;
    Space &s = plan.spaces.append();
    s = {plan.nextId++, floor, kind, bounds, 0, {}};
    s.wallFree=startsOpen(plan.plot,kind);
    return s.id;
}

static double snapDistance(double value, bool metric) {
    double step=metric ? .1/metresPerFoot : .5;
    return round(value/step)*step;
}

static Rect footprintAt(const Plan &plan, int floor, Kind kind, Point p, bool useWidthFirst, bool turned) {
    const Plot &plot=plan.plot;
    bool enforce=plot.setbackMode==EnforceSetbacks;
    Rect e=placementBounds(plot);
    if (!contains(e,p)) return {};
    double left=e.x,top=e.y,last=right(e),base=bottom(e);
    if (plot.shape==Corner) {
        Point c=cutPoint(plot,enforce);
        bool cutX=plot.corner&1 ? p.x<c.x : p.x>c.x;
        bool cutY=plot.corner&2 ? p.y>c.y : p.y<c.y;
        if (cutX && cutY) return {};
        if (cutX || (useWidthFirst && !cutY)) {
            if (plot.corner&2) base=c.y; else top=c.y;
        } else {
            if (plot.corner&1) left=c.x; else last=c.x;
        }
    }
    if (plot.shape==Taper) {
        double slope=taperOffset(plot,0)/depth(plot);
        Rect span=taperSpan(plot,top,enforce);
        double shift=fmax(0.,fmax(span.x-p.x,p.x-right(span)));
        top+=shift/slope;
        if (top>p.y+epsilon) return {};
    }
    double width=turned ? types[kind].depth : types[kind].width;
    double height=turned ? types[kind].width : types[kind].depth;
    Rect r={p.x,p.y,0,0};
    for (int pass=0;pass<2;++pass) {
        bool horizontal=useWidthFirst==(pass==0);
        if (horizontal && plot.shape==Taper) {
            Rect span=taperSpan(plot,r.y,enforce);
            left=span.x;
            last=right(span);
        }
        if (!horizontal && plot.shape==Taper && r.w>0) {
            Rect span=taperSpan(plot,top,enforce);
            double shift=fmax(0.,fmax(span.x-r.x,right(r)-right(span)));
            top+=shift/(taperOffset(plot,0)/depth(plot));
        }
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor!=floor) continue;
            Rect other=s.bounds;
            if (horizontal) {
                if (r.y>=bottom(other)-epsilon || bottom(r)<=other.y+epsilon) continue;
                if (p.x>=right(other)) left=fmax(left,right(other));
                else if (p.x<=other.x) last=fmin(last,other.x);
                else return {};
            } else {
                if (r.x>=right(other)-epsilon || right(r)<=other.x+epsilon) continue;
                if (p.y>=bottom(other)) top=fmax(top,bottom(other));
                else if (p.y<=other.y) base=fmin(base,other.y);
                else return {};
            }
        }
        if (horizontal) {
            r.w=fmin(width,last-left);
            r.x=limit(snapDistance(p.x-r.w/2,plan.metric),left,last-r.w);
        } else {
            r.h=fmin(height,base-top);
            r.y=limit(snapDistance(p.y-r.h/2,plan.metric),top,base-r.h);
        }
    }
    return contains(inset(r,-epsilon),p) && fits(plan,floor,r) ? r : Rect{};
}

bool carFits(Rect r) {
    return fmin(r.w,r.h)>=8-epsilon && fmax(r.w,r.h)>=15-epsilon;
}

Point minimumSize(Kind kind) {
    switch (kind) {
        case Parking: return {8,15};
        case Bedroom: return {7,8};
        case Kitchen: return {5,6};
        case Bath: return {3.5,5};
        case Hall: return {8,10};
        case Dining: return {6,7};
        case Stairs: return {3,8};
        case Office: return {5,6};
        case Gym: return {5,7};
        case Utility: return {3,5};
        default: return {};
    }
}

const char *furnitureWarning(Kind kind, Rect r) {
    Point least=minimumSize(kind);
    if (fmin(r.w,r.h)>=least.x-epsilon && fmax(r.w,r.h)>=least.y-epsilon) return nullptr;
    switch (kind) {
        case Parking: return "Car won't fit";
        case Bedroom: return "Bed won't fit";
        case Kitchen: return "Too small for counters";
        case Bath: return "Too small for fixtures";
        case Hall: return "Too small for sofa";
        case Dining: return "Table won't fit";
        case Stairs: return "Too small for stairs";
        case Office: return "Desk won't fit";
        case Gym: return "Too small for a mat";
        case Utility: return "Too small for appliances";
        default: return nullptr;
    }
}

const char *furnitureWarning(const Plan &plan,const Space &room) {
    if (room.decor.layout==Unfurnished) return nullptr;
    if (room.decor.layout==Individual) return furnitureFits(plan,room) ? nullptr : "The furniture does not fit";
    if (room.decor.count && !furnitureFits(plan,room)) return "The furniture does not fit";
    if (plan.mode==FitToLand && (room.kind==Kitchen || room.kind==Bath || room.kind==Bedroom ||
        room.kind==Dining || room.kind==Hall || room.kind==Office) && !roomFittings(plan,room).count)
        return "Too small for the furniture";
    if (room.decor.layout!=Automatic)
        return configurationFits(room.decor.layout,room.bounds) ? nullptr : "The furniture does not fit";
    return furnitureWarning(room.kind,room.bounds);
}

int furnitureTurns(Kind kind, Rect r, int turns, Configuration layout) {
    if (layout!=Automatic) {
        double w=turns%2 ? r.h : r.w,d=turns%2 ? r.w : r.h;
        if (configurationFits(layout,w,d)) return turns;
        if (configurationFits(layout,d,w)) return (turns+1)%4;
    }
    if (kind==Stairs && (turns%2 ? r.w : r.h)<8 && (turns%2 ? r.h : r.w)>=8) return (turns+1)%4;
    if (kind==Parking && carFits(r) && (turns%2 ? r.w : r.h)<15-epsilon) return (turns+1)%4;
    if (kind==Bedroom && (turns%2 ? r.w : r.h)<8 && (turns%2 ? r.h : r.w)>=8) return (turns+1)%4;
    if (kind==Gym && (turns%2 ? r.w : r.h)<7 && (turns%2 ? r.h : r.w)>=7) return (turns+1)%4;
    if (kind==Office && (turns%2 ? r.w : r.h)<6 && (turns%2 ? r.h : r.w)>=6) return (turns+1)%4;
    if (kind==Kitchen) {
        double w=turns%2 ? r.h : r.w,d=turns%2 ? r.w : r.h;
        if ((w<9.5 && d>=9.5) || (w<6-epsilon && d>=6-epsilon)) return (turns+1)%4;
    }
    if (kind==Bath) {
        double h=turns%2 ? r.w : r.h,w=turns%2 ? r.h : r.w;
        if ((h<6 && w>=6) || (h<5-epsilon && w>=5-epsilon)) return (turns+1)%4;
    }
    if (kind==Utility && (turns%2 ? r.h : r.w)<5.25 && (turns%2 ? r.w : r.h)>=5.25) return (turns+1)%4;
    if (kind==Hall && (turns%2 ? r.w : r.h)<10 && (turns%2 ? r.h : r.w)>=10) return (turns+1)%4;
    return turns;
}

static Rect footprint(const Plan &plan, int floor, Kind kind, Point cursor) {
    Rect best={};
    for (int i=0;i<(kind==Parking ? 4 : 2);++i) {
        Rect r=footprintAt(plan,floor,kind,cursor,i%2,i>1);
        if (kind==Parking && carFits(best)!=carFits(r)) {
            if (carFits(r)) best=r;
        } else if (area(r)>area(best)) best=r;
        if (kind==Parking && i==1 && best.h>=15-epsilon && best.w>=8-epsilon) break;
        if (area(best)>=types[kind].width*types[kind].depth-epsilon) break;
    }
    return best;
}

Rect placeAt(const Plan &plan, int floor, Kind kind, Point cursor) {
    Rect r=footprint(plan,floor,kind,cursor);
    if (floor || (kind!=Parking && kind!=Garden) || plan.spaces.count>1 || !r.w) return r;
    Rect site=layout(plan.plot);
    if (site.h<8 || !contains(site,cursor)) return r;
    double carWidth=site.h>=15 ? 8 : 15;
    double stairs=site.h>=12 ? 3.5 : 5.5;
    double other=kind==Garden ? carWidth : 4;
    if (site.w<carWidth+4+stairs) return r;
    double left=site.x,last=right(site);
    if (plan.spaces.count) {
        const Space &first=plan.spaces[0];
        if (first.floor || first.kind!=(kind==Parking ? Garden : Parking)) return r;
        if (cursor.x<=first.bounds.x) {
            last=first.bounds.x;
            if (right(site)-right(first.bounds)>=stairs-epsilon) return r;
        } else if (cursor.x>=right(first.bounds)) {
            left=right(first.bounds);
            if (first.bounds.x-site.x>=stairs-epsilon) return r;
        } else return r;
    }
    double best=1e9;
    Rect chosen=r;
    auto reserve=[&](double start, double end) {
        if (cursor.x<start || cursor.x>end || end-start<(kind==Garden ? 4 : carWidth)-epsilon) return;
        Rect next=r;
        next.w=fmin(r.w,end-start);
        next.x=limit(r.x,start,end-next.w);
        if (!contains(inset(next,-epsilon),cursor) || furnitureWarning(kind,next) || !fits(plan,0,next)) return;
        double cost=fabs(midX(next)-midX(r))+(r.w-next.w)*1.5;
        if (cost<best) {best=cost;chosen=next;}
    };
    if (plan.spaces.count) {
        reserve(left+stairs,last);
        reserve(left,last-stairs);
    } else {
        reserve(left+stairs+other,last);
        reserve(left,last-stairs-other);
        reserve(left+stairs,last-other);
        reserve(left+other,last-stairs);
    }
    return chosen;
}

static bool touches(double a, double b) { return fabs(a-b)<epsilon; }

bool sameBounds(Rect a, Rect b) {
    return touches(a.x,b.x) && touches(a.y,b.y) && touches(a.w,b.w) && touches(a.h,b.h);
}

static void shiftWall(const Plan &before, Rect *bounds, int index, bool vertical, double position, double target, bool share) {
    if (touches(position,target)) return;
    Records<int> queue(before.spaces.count);
    queue[0]=index;
    int count=1;
    Records<bool> adjusted;
    adjusted.clear(before.spaces.count);
    adjusted[index]=true;
    for (int k=0;k<count;++k) {
        const Space &s=before.spaces[queue[k]];
        Rect r=s.bounds;
        bool start=touches(vertical ? r.x : r.y,position);
        Rect &changed=bounds[queue[k]];
        if (vertical && start) {changed.w=right(changed)-target;changed.x=target;}
        else if (vertical) changed.w=target-changed.x;
        else if (start) {changed.h=bottom(changed)-target;changed.y=target;}
        else changed.h=target-changed.y;
        if (!share && s.kind!=Stairs) continue;
        for (int j=0;j<before.spaces.count;++j) {
            if (adjusted[j]) continue;
            const Space &other=before.spaces[j];
            Rect n=other.bounds;
            if (s.floor==other.floor) {
                if (!share) continue;
                double opposite=vertical ? (start ? right(n) : n.x) : (start ? bottom(n) : n.y);
                if (!touches(opposite,position)) continue;
                double common=vertical ? fmin(bottom(r),bottom(n))-fmax(r.y,n.y) :
                                         fmin(right(r),right(n))-fmax(r.x,n.x);
                if (common<=epsilon) continue;
            } else if (s.kind!=Stairs || other.kind!=Stairs || abs(s.floor-other.floor)!=1 ||
                       !sameBounds(r,n) || !linked(before,s.id,other.id)) continue;
            adjusted[j]=true;
            queue[count++]=j;
        }
    }
}

bool editBounds(Plan &plan, const Plan &before, int index, Rect desired, bool shareWalls,Conflict *conflict) {
    if (index<0 || index>=before.spaces.count) return false;
    auto allowed=[&](const Space &space,Rect rect) {
        return placementFits(before,space.floor,space.kind,rect);
    };
    auto refuse=[&](int i,Rect bounds) {
        if (!conflict) return false;
        Space space=before.spaces[i];
        space.bounds=bounds;
        *conflict=boundaryConflict(before,space);
        return false;
    };
    if (!allowed(before.spaces[index],desired)) return refuse(index,desired);
    Records<Rect> next(before.spaces.count);
    for (int i=0;i<before.spaces.count;++i) next[i]=before.spaces[i].bounds;
    Rect original=before.spaces[index].bounds;
    if (!shareWalls && before.spaces[index].kind!=Stairs) next[index]=desired;
    else {
        shiftWall(before,next.data,index,true,original.x,desired.x,shareWalls);
        shiftWall(before,next.data,index,true,right(original),right(desired),shareWalls);
        shiftWall(before,next.data,index,false,original.y,desired.y,shareWalls);
        shiftWall(before,next.data,index,false,bottom(original),bottom(desired),shareWalls);
    }
    for (int i=0;i<before.spaces.count;++i) {
        const Space &s=before.spaces[i];
        if (sameBounds(next[i],s.bounds)) continue;
        if (!allowed(s,next[i])) return refuse(i,next[i]);
        for (int j=0;j<before.spaces.count;++j) {
            if (i==j || s.floor!=before.spaces[j].floor || !overlaps(next[i],next[j])) continue;
            if (conflict) {
                int first=j==index ? j : i,second=j==index ? i : j;
                *conflict={RoomOverlap,before.spaces[first].id,before.spaces[second].id,before.spaces[first].kind,FrontSide,
                           overlapDepth(next[i],next[j]),0,next[first]};
            }
            return false;
        }
    }
    for (int i=0;i<before.spaces.count;++i) plan.spaces[i].bounds=next[i];
    return true;
}

bool outsideWall(const Plan &plan,int index,int side) {
    const Space &room=plan.spaces[index];
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &other=plan.spaces[i];
        Span span;
        if (i!=index && other.floor==room.floor && other.kind!=Balcony && sharedWallSide(room.bounds,other.bounds,span)==side) return false;
    }
    return true;
}

double wallLine(Rect r,int side) {
    return side==BackSide ? r.y : side==RightSide ? right(r) : side==FrontSide ? bottom(r) : r.x;
}

void wallRooms(const Plan &plan,int index,int side,bool facade,Records<int> &rooms) {
    rooms.count=0;
    rooms.append()=index;
    if (!facade || !outsideWall(plan,index,side)) return;
    for (int k=0;k<rooms.count;++k) {
        const Space &room=plan.spaces[rooms[k]];
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &other=plan.spaces[i];
            if (abs(other.floor-room.floor)>1 || other.kind==Garden || other.kind==Balcony ||
                !touches(wallLine(other.bounds,side),wallLine(room.bounds,side))) continue;
            bool known=false;
            for (int j=0;j<rooms.count && !known;++j) known=rooms[j]==i;
            Rect a=room.bounds,b=other.bounds;
            double common=side%2 ? fmin(bottom(a),bottom(b))-fmax(a.y,b.y) : fmin(right(a),right(b))-fmax(a.x,b.x);
            if (known || common<(other.floor==room.floor ? -epsilon : epsilon) || !outsideWall(plan,i,side)) continue;
            rooms.append()=i;
        }
    }
}

static double shortestSide(const Space &room,bool vertical,bool grabbed) {
    Rect r=room.bounds;
    double length=vertical ? r.w : r.h,across=vertical ? r.h : r.w;
    if (room.kind==Stairs && !grabbed) return length;
    Point least=minimumSize(room.kind);
    double wanted=least.x ? (across>=least.y-epsilon ? least.x : least.y)+(enclosed(room) ? 2*insideWall : 0) : room.kind==Passage ? 3 : 2;
    return fmin(length,wanted);
}

void removeSpace(Plan &plan, int id) {
    int index = findSpace(plan, id);
    if (index < 0) return;
    if (plan.entrance.room==id) plan.entrance={};
    --plan.spaces.count;
    memmove(plan.spaces.data+index, plan.spaces.data+index+1, sizeof(Space)*(plan.spaces.count-index));
    for (int i = plan.links.count-1; i >= 0; --i) {
        Link link = plan.links[i];
        if (link.a == id || link.b == id) plan.links[i] = plan.links[--plan.links.count];
    }
}

int linkIndex(const Plan &plan, int a, int b) {
    for (int i = 0; i < plan.links.count; ++i) {
        Link link = plan.links[i];
        if ((link.a == a && link.b == b) || (link.a == b && link.b == a)) return i;
    }
    return -1;
}

bool linked(const Plan &plan, int a, int b) { return linkIndex(plan, a, b) >= 0; }

bool toggleLink(Plan &plan, int a, int b, bool automatic) {
    int index = linkIndex(plan, a, b);
    if (index >= 0) {
        plan.links[index] = plan.links[--plan.links.count];
        return true;
    }
    int first=findSpace(plan,a),second=findSpace(plan,b);
    if (plan.links.count == linkLimit || a == b || first<0 || second<0 ||
        plan.spaces[first].kind==Cutout || plan.spaces[second].kind==Cutout) return false;
    plan.links.append() = {a,b,automatic};
    return true;
}

void starterPlan(Plan &plan) {
    plan = {};
    plan.plot = {2400,60,6,4,4,4,Rectangle,.3,.35,0};
    plan.floors = 2;
    plan.nextId = 1;
    snprintf(plan.name,sizeof(plan.name),"My home");
    int garden = addSpace(plan,0,Garden,{4,4,16,30});
    int hall = addSpace(plan,0,Hall,{20,4,21,18});
    int stairs = addSpace(plan,0,Stairs,{34,22,7,12});
    int parking = addSpace(plan,0,Parking,{41,14,15,20});
    int kitchen = addSpace(plan,0,Kitchen,{41,4,15,10});
    int bed = addSpace(plan,1,Bedroom,{4,4,16,18});
    int lounge = addSpace(plan,1,Hall,{20,4,21,18});
    int upper = addSpace(plan,1,Stairs,{34,22,7,12});
    int second = addSpace(plan,1,Bedroom,{41,4,15,18});
    int bath = addSpace(plan,1,Bath,{41,22,9,12});
    int balcony = addSpace(plan,1,Balcony,{4,22,30,8});
    toggleLink(plan,garden,hall);
    toggleLink(plan,hall,kitchen);
    toggleLink(plan,hall,stairs);
    toggleLink(plan,stairs,parking);
    toggleLink(plan,stairs,upper);
    toggleLink(plan,upper,lounge);
    toggleLink(plan,lounge,bed);
    toggleLink(plan,lounge,second);
    toggleLink(plan,lounge,balcony);
    toggleLink(plan,second,bath);
}

bool addFloor(Plan &plan, int source, bool copy) {
    if (plan.floors>=floorLimit || source<0 || source>=plan.floors) return false;
    Plan next=plan;
    int floor=plan.floors;
    ++next.floors;
    int firstId=next.nextId;
    Records<int> newIds;
    newIds.clear(plan.spaces.count);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=source || (!copy && s.kind!=Stairs)) continue;
        if (next.spaces.count==spaceLimit) return false;
        Space &created=next.spaces.append();
        created=s;
        created.floor=floor;
        newIds[i]=created.id=next.nextId++;
        if (s.kind!=Stairs) continue;
        int lower=source==floor-1 ? s.id : 0;
        if (!lower) {
            for (int j=0;j<plan.spaces.count;++j) {
                const Space &candidate=plan.spaces[j];
                if (matchingStairs(created,candidate)) {lower=candidate.id;created.turns=candidate.turns;created.stair=candidate.stair;break;}
            }
        }
        if (lower && !toggleLink(next,lower,created.id)) return false;
    }
    if (copy && next.nextId>firstId) {
        for (int i=0;i<plan.links.count;++i) {
            int a=newIds[findSpace(plan,plan.links[i].a)],b=newIds[findSpace(plan,plan.links[i].b)];
            if (a && b) {
                if (!toggleLink(next,a,b,plan.links[i].automatic)) return false;
                next.links[next.links.count-1].door=plan.links[i].door;
            }
        }
    }
    plan=next;
    return true;
}

bool matchingStairs(const Space &a, const Space &b) {
    return a.kind==Stairs && b.kind==Stairs && abs(a.floor-b.floor)==1 && sameBounds(a.bounds,b.bounds);
}

bool needsFloorControls(const Plan &plan) {
    if (plan.floors>4) return true;
    if (plan.mode!=Manual) return false;
    int beds=0;
    bool occupied=false;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.kind==Terrace || (s.kind==Bedroom && ++beds>4)) return true;
        if (s.floor==plan.floors-1 && s.kind!=Stairs) occupied=true;
    }
    return !occupied && plan.floors>2;
}

int roofFloor(const Plan &plan) {
    int top=plan.floors-1;
    if (top<1) return -1;
    double open=0,rooms=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=top) continue;
        if (s.kind==Terrace) open+=area(s.bounds);
        else if (s.kind!=Stairs) rooms+=area(s.bounds);
    }
    return open>rooms ? top : -1;
}

bool addStorey(Plan &plan,int source,bool copy) {
    int roof=roofFloor(plan);
    if (roof<0) return addFloor(plan,source,copy);
    Plan next=plan;
    for (int i=next.spaces.count-1;i>=0;--i)
        if (next.spaces[i].floor==roof) removeSpace(next,next.spaces[i].id);
    --next.floors;
    if (!addFloor(next,copy && source<roof ? source : roof-1,copy) || next.floors>=floorLimit) return false;
    ++next.floors;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=roof) continue;
        if (next.spaces.count==spaceLimit) return false;
        Space &raised=next.spaces.append();
        raised=s;
        ++raised.floor;
        for (int j=0;j<next.spaces.count-1;++j)
            if (matchingStairs(next.spaces[j],raised) && !toggleLink(next,next.spaces[j].id,raised.id)) return false;
    }
    for (int i=0;i<plan.links.count;++i) {
        const Link &link=plan.links[i];
        if (plan.spaces[findSpace(plan,link.a)].floor!=roof || plan.spaces[findSpace(plan,link.b)].floor!=roof) continue;
        if (next.links.count==linkLimit) return false;
        next.links.append()=link;
    }
    plan=next;
    return true;
}

static int floorConcerns(const Plan &plan,int floor) {
    PlanReview review;
    inspectPlan(plan,review);
    int count=0;
    for (int i=0;i<review.count;++i) count+=review.concerns[i].floor==floor;
    return count;
}

int addRoofTerrace(Plan &plan,const char **reason) {
    int floor=plan.floors;
    const char *ignored;
    const char *&cause=reason ? *reason : ignored;
    cause="The house already has the most floors the app can hold.";
    Plan next=plan;
    if (!addFloor(next,floor-1,false)) return 0;
    cause="No clear space for stairs up to the roof. Make room for them on the floor below.";
    if (!stairConnection(next,floor-1) && !alignStairs(next,floor-1)) return 0;
    cause="Add rooms on the top floor first. The roof sits on them.";
    int first=next.spaces.count;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=floor-1 || !enclosed(s) || s.kind==Stairs) continue;
        int id=addSpace(next,floor,Terrace,s.bounds);
        if (!id) return 0;
        next.spaces[findSpace(next,id)].decor.layout=Unfurnished;
    }
    if (first==next.spaces.count) return 0;
    for (int i=first;i<next.spaces.count;++i) {
        for (int j=i+1;j<next.spaces.count;++j) {
            const Space &a=next.spaces[i],&b=next.spaces[j];
            if (!canJoin(a,b)) continue;
            joinSpaces(next,a.id,b.id);
            i=first-1;
            break;
        }
    }
    int largest=first;
    for (int i=first;i<next.spaces.count;++i) {
        const Space &a=next.spaces[i];
        if (area(a.bounds)>area(next.spaces[largest].bounds)) largest=i;
        for (int j=plan.spaces.count;j<i;++j) {
            const Space &b=next.spaces[j];
            if (b.floor==floor && opening(next,a,b).width && !toggleLink(next,a.id,b.id,true)) return 0;
        }
    }
    Plan covered=next;
    for (int i=0;i<covered.spaces.count;++i)
        if (covered.spaces[i].floor==floor && covered.spaces[i].kind==Stairs) covered.spaces[i].wallFree=false;
    if (floorConcerns(covered,floor)<=floorConcerns(next,floor)) next=covered;
    next.appearance.roof=FlatRoof;
    next.mode=Manual;
    plan=next;
    return plan.spaces[largest].id;
}

bool stairConnection(const Plan &plan, int lower) {
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &a=plan.spaces[i];
        if (a.floor!=lower || a.kind!=Stairs) continue;
        for (int j=0;j<plan.spaces.count;++j) {
            const Space &b=plan.spaces[j];
            if (b.floor==lower+1 && matchingStairs(a,b) && linked(plan,a.id,b.id)) return true;
        }
    }
    return false;
}

static bool addStairPair(Plan &plan, int lower, Rect r, bool outdoorEntry, int first=0, int second=0) {
    if (plan.spaces.count+(!first)+(!second)>spaceLimit || plan.links.count==linkLimit) return false;
    if ((!first && !fits(plan,lower,r)) || (!second && !fits(plan,lower+1,r))) return false;
    int existing=first ? first : second;
    int turn=existing ? plan.spaces[findSpace(plan,existing)].turns : 0;
    if (!first) {
        Space &stairs=plan.spaces.append();
        first=plan.nextId;
        stairs={first,lower,Stairs,r,turn,{}};
        if (outdoorEntry && !streetAccess(plan)) {
            --plan.spaces.count;
            return false;
        }
        ++plan.nextId;
    }
    if (!second) {
        second=plan.nextId++;
        plan.spaces.append()={second,lower+1,Stairs,r,turn,{}};
    }
    if (existing) {
        const Space &original=plan.spaces[findSpace(plan,existing)];
        Space &other=plan.spaces[findSpace(plan,first==existing ? second : first)];
        other.turns=original.turns;
        other.stair=original.stair;
    }
    if (!linked(plan,first,second)) toggleLink(plan,first,second);
    connectNearest(plan,first);
    connectNearest(plan,second);
    return true;
}

bool alignStairs(Plan &plan, int lower) {
    if (lower<0 || lower+1>=plan.floors) return false;
    bool existing=false;
    bool outdoorEntry=lower==0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (!s.floor && enclosed(s)) outdoorEntry=false;
        if (s.kind!=Stairs || (s.floor!=lower && s.floor!=lower+1)) continue;
        existing=true;
        int other=0;
        for (int j=0;j<plan.spaces.count;++j) {
            const Space &t=plan.spaces[j];
            if (t.kind==Stairs && t.floor==lower+(s.floor==lower) && sameBounds(s.bounds,t.bounds)) {other=t.id;break;}
        }
        if (addStairPair(plan,lower,s.bounds,false,s.floor==lower ? s.id : other,s.floor==lower ? other : s.id)) return true;
    }
    if (existing) return false;
    Rect site=layout(plan.plot);
    auto place=[&](Rect stairs) { return addStairPair(plan,lower,stairs,outdoorEntry); };
    for (Point size:stairSizes) {
        double w=size.x,h=size.y;
        if (site.w<w || site.h<h) continue;
        for (int i=-1;i<plan.spaces.count;++i) {
            if (i>=0 && plan.spaces[i].floor!=lower && plan.spaces[i].floor!=lower+1) continue;
            Rect r=i<0 ? site : plan.spaces[i].bounds;
            double x=i<0 ? right(r)-w : right(r),left=i<0 ? r.x : r.x-w;
            double y=i<0 ? r.y : r.y-h,base=i<0 ? bottom(r)-h : bottom(r);
            if (place({x,site.y,w,h}) || place({left,site.y,w,h}) ||
                place({x,bottom(site)-h,w,h}) || place({left,bottom(site)-h,w,h})) return true;
            if (i>=0 && (place({right(site)-w,y,w,h}) || place({site.x,y,w,h}) ||
                place({right(site)-w,base,w,h}) || place({site.x,base,w,h}))) return true;
        }
    }
    return false;
}

void removeFloor(Plan &plan, int floor) {
    if (plan.floors<=1 || floor<0 || floor>=plan.floors) return;
    for (int i=plan.spaces.count-1;i>=0;--i) {
        Space &s=plan.spaces[i];
        if (s.floor==floor) removeSpace(plan,s.id);
        else if (s.floor>floor) --s.floor;
    }
    --plan.floors;
    if (floor>0 && floor<plan.floors) {
        for (int i=0;i<plan.spaces.count;++i) {
            if (plan.spaces[i].floor==floor && plan.spaces[i].kind==Stairs) connectNearest(plan,plan.spaces[i].id);
        }
    }
}

void emptyPlan(Plan &plan) {
    plan={};
    plan.plot={2400,40,0,0,0,0,Rectangle,.33,.38,0};
    plan.floors=1;
    plan.nextId=1;
    snprintf(plan.name,sizeof(plan.name),"My home");
}

void shareFlatWall(Plot &p,int side,bool shared) {
    if (p.sides[side]==Road) return;
    p.sides[side]=shared ? Neighbour : OpenLand;
    p.surroundings[side].closedEdge=shared;
    p.surroundings[side].houseGap=shared ? 0 : Boundary{}.houseGap;
}

void emptyFlat(Plan &plan) {
    emptyPlan(plan);
    plan.plot.form=Flat;
    plan.plot.area=900;
    plan.plot.width=30;
    plan.plot.setbackMode=IgnoreSetbacks;
    plan.requirements.ground=LivingRooms;
    shareFlatWall(plan.plot,LeftSide,true);
    snprintf(plan.name,sizeof(plan.name),"My flat");
}

double sharedLength(Rect a, Rect b) {
    if (touches(a.x,right(b)) || touches(right(a),b.x)) return fmax(0,fmin(bottom(a),bottom(b))-fmax(a.y,b.y));
    if (touches(a.y,bottom(b)) || touches(bottom(a),b.y)) return fmax(0,fmin(right(a),right(b))-fmax(a.x,b.x));
    return 0;
}

static bool keepsAccess(const Plan &plan, const Plan &before, int index) {
    const Space &selected=before.spaces[index];
    bool ground=false;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        Rect old=before.spaces[i].bounds;
        if (sameBounds(old,s.bounds)) continue;
        if (s.floor!=selected.floor && selected.kind!=Stairs) return false;
        if (furnitureWarning(plan,s) && (!furnitureWarning(before,before.spaces[i]) || area(s.bounds)<area(old))) return false;
        if (!s.floor) ground=true;
    }
    for (int i=0;i<plan.links.count;++i) {
        const Link &link=plan.links[i];
        int a=findSpace(plan,link.a),b=findSpace(plan,link.b);
        if (plan.spaces[a].floor==plan.spaces[b].floor &&
            sharedLength(plan.spaces[a].bounds,plan.spaces[b].bounds)<2-epsilon &&
            sharedLength(before.spaces[a].bounds,before.spaces[b].bounds)>=2-epsilon) return false;
    }
    if (ground) {
        Opening entry;
        if (!frontEntry(plan,entry) && frontEntry(before,entry)) return false;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.kind==Parking && !s.floor && !hasDriveway(plan,s) && hasDriveway(before,before.spaces[i])) return false;
        }
    }
    return true;
}

bool pullInside(Plan &plan,int index) {
    Plan next=plan;
    for (int step=0;step<4;++step) {
        const Space &space=next.spaces[index];
        Conflict conflict=boundaryConflict(next,space);
        if (!conflict.type) {plan=next;return true;}
        Rect r=space.bounds;
        double cut=conflict.type==GapShort ? conflict.needed-conflict.actual :
                   conflict.type==PlotCrossed ? conflict.actual :
                   conflict.type==BalconyDeep ? conflict.actual-conflict.needed : 0;
        double trim=conflict.type==BalconyLong ? conflict.actual-conflict.needed : 0;
        if (cut<=0 && trim<=0) return false;
        int side=conflict.side;
        double smallest=space.kind==Balcony ? mm(1000) : fmax(1,minimumSize(space.kind).x);
        double spare=(side%2 ? r.w : r.h)-smallest;
        if (cut>spare+buildTolerance) return false;
        cut=fmin(cut,fmax(0,spare));
        if (side%2) {r.w-=cut;r.y+=trim*.5;r.h-=trim;if (side==LeftSide) r.x+=cut;}
        else {r.h-=cut;r.x+=trim*.5;r.w-=trim;if (side==BackSide) r.y+=cut;}
        Plan before=next;
        if (!editBounds(next,before,index,r,true) && !editBounds(next,before,index,r,false)) return false;
    }
    return false;
}

bool projectingBalcony(const Plan &plan,const Space &room,int &side,int &depthMM) {
    const int metres[]={1500,1250,1000},feet[]={1448,1219,1067};
    for (int i=0;i<4;++i) for (int j=0;j<3;++j) {
        int facing=(plan.plot.mainRoad+i)%4,size=plan.metric ? metres[j] : feet[j];
        BalconyPlacement placement=balconyPlacement(plan,room,facing,size);
        if (placement.error || placement.warning || placement.recess>epsilon) continue;
        side=facing;depthMM=size;
        return true;
    }
    return false;
}

bool placeBalcony(Plan &plan,int index,const BalconyPlacement &placement) {
    if (placement.error || index<0 || index>=plan.spaces.count) return false;
    Plan next=plan;
    int id=next.spaces[index].id,floor=next.spaces[index].floor;
    if (!editBounds(next,plan,index,placement.room,false) || !keepsAccess(next,plan,index)) return false;
    int balcony=addSpace(next,floor,Balcony,placement.balcony);
    if (!balcony || !toggleLink(next,id,balcony) || !validProjections(next)) return false;
    Opening door=opening(next,next.spaces[index],next.spaces[next.spaces.count-1]);
    if (!door.width) return false;
    if (!clearOpening(next,next.spaces[index],door)) {
        orientFurniture(next,floor,id);
        if (!clearOpening(next,next.spaces[index],door) && !clearDoorway(next,index,true)) return false;
    }
    plan=next;
    return true;
}

Rect roomExpansion(const Plan &plan,int index,Configuration setting) {
    const Choice &choice=configurationChoice(setting);
    Rect r=plan.spaces[index].bounds;
    Rect best={};
    double cost=1e30;
    Plan trial=plan;
    trial.spaces[index].decor.layout=setting;
    trial.spaces[index].decor.count=0;
    const double anchors[]={0,1,.5};
    for (int turn=0;turn<2;++turn) {
        double dw=fmax(0,(turn ? choice.depth : choice.width)-r.w);
        double dh=fmax(0,(turn ? choice.width : choice.depth)-r.h);
        if (dw<epsilon && dh<epsilon) return r;
        for (double x:anchors) {
            if (x && dw<epsilon) break;
            for (double y:anchors) {
                if (y && dh<epsilon) break;
                Rect target={r.x-x*dw,r.y-y*dh,r.w+dw,r.h+dh};
                if (!editBounds(trial,plan,index,target,true) || !keepsAccess(trial,plan,index)) continue;
                double change=area(target)-area(r);
                for (int i=0;i<plan.spaces.count;++i) {
                    if (i==index) continue;
                    const Space &other=plan.spaces[i];
                    Rect next=trial.spaces[i].bounds;
                    if (sameBounds(other.bounds,next)) continue;
                    if (other.kind==Stairs) {change=1e30;break;}
                    change+=10+fabs(area(other.bounds)-area(next));
                }
                if (change<cost) {cost=change;best=target;}
            }
        }
    }
    return best;
}

bool scaleRoom(Plan &plan, const Plan &before, int index, int direction, bool shareWalls) {
    Rect r=before.spaces[index].bounds;
    for (double step=.12;step>=.03;step*=.5) {
        double dx=r.w*direction*step,dy=r.h*direction*step;
        Rect choices[]={{r.x,r.y,r.w+dx,r.h},{r.x-dx,r.y,r.w+dx,r.h},
                        {r.x,r.y,r.w,r.h+dy},{r.x,r.y-dy,r.w,r.h+dy}};
        for (Rect next:choices) {
            if (!editBounds(plan,before,index,next,shareWalls)) continue;
            if (keepsAccess(plan,before,index)) return true;
        }
    }
    for (int i=0;i<before.spaces.count;++i) plan.spaces[i].bounds=before.spaces[i].bounds;
    return false;
}

static Rect remainder(Rect space,Rect taken,Rect freed) {
    if (!overlaps(space,taken)) return space;
    const Rect parts[]={{space.x,space.y,taken.x-space.x,space.h},
                        {right(taken),space.y,right(space)-right(taken),space.h},
                        {space.x,space.y,space.w,taken.y-space.y},
                        {space.x,bottom(taken),space.w,bottom(space)-bottom(taken)}};
    Rect best={};
    for (Rect part:parts) {
        if (part.w<4 || part.h<4) continue;
        double x=fmin(part.x,freed.x),y=fmin(part.y,freed.y);
        Rect joined={x,y,fmax(right(part),right(freed))-x,fmax(bottom(part),bottom(freed))-y};
        if (area(freed)>epsilon && fabs(area(joined)-area(part)-area(freed))<epsilon) part=joined;
        if (area(part)>area(best)) best=part;
    }
    return best;
}

void connectNearest(Plan &plan, int id) {
    if (!id) return;
    const Space &a=plan.spaces[findSpace(plan,id)];
    int best=0;
    double score=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &b=plan.spaces[i];
        if (b.id==a.id) continue;
        if (b.floor!=a.floor) {
            if (matchingStairs(a,b) && !linked(plan,id,b.id)) toggleLink(plan,id,b.id);
            continue;
        }
        double length=sharedLength(a.bounds,b.bounds);
        if (length<2 || b.kind==Cutout) continue;
        double value=length+(b.kind==Hall || b.kind==Passage ? 100 : 0);
        if (b.kind==Bath || b.kind==Bedroom) value*=.1;
        if (b.kind==Bath && a.kind!=Bedroom) continue;
        if (value>score) {score=value;best=b.id;}
    }
    if (best && !linked(plan,id,best)) toggleLink(plan,id,best,true);
}

void updateConnections(Plan &plan) {
    if (plan.entrance.mode==PlacedEntrance && findSpace(plan,plan.entrance.room)<0) plan.entrance={};
    for (int i=plan.links.count-1;i>=0;--i) {
        const Link &link=plan.links[i];
        if (!link.automatic) continue;
        const Space &a=plan.spaces[findSpace(plan,link.a)];
        const Space &b=plan.spaces[findSpace(plan,link.b)];
        if (a.floor==b.floor && sharedLength(a.bounds,b.bounds)<2-epsilon)
            plan.links[i]=plan.links[--plan.links.count];
    }
}

static bool reshapeAlone(Plan &plan,const Plan &before,int index,Rect target) {
    const Space &room=before.spaces[index];
    if (!placementFits(before,room.floor,room.kind,target)) return false;
    Rect old=room.bounds;
    Rect freed=target.x>old.x+epsilon ? Rect{old.x,old.y,target.x-old.x,old.h} :
               right(target)<right(old)-epsilon ? Rect{right(target),old.y,right(old)-right(target),old.h} :
               target.y>old.y+epsilon ? Rect{old.x,old.y,old.w,target.y-old.y} :
               Rect{old.x,bottom(target),old.w,fmax(0,bottom(old)-bottom(target))};
    plan.spaces[index].bounds=target;
    for (int i=0;i<before.spaces.count;++i) {
        const Space &s=before.spaces[i];
        if (i==index || s.floor!=room.floor || !overlaps(s.bounds,target)) continue;
        if (enclosed(s) || s.kind==Parking || s.kind==Cutout) return false;
        Rect rest=remainder(s.bounds,target,freed);
        if (!rest.w || !placementFits(before,s.floor,s.kind,rest)) return false;
        plan.spaces[i].bounds=rest;
        freed={};
    }
    return true;
}

static bool addsProblems(const Plan &plan,const Plan &before,bool blockedDoors) {
    PlanReview now,then;
    inspectPlan(plan,now);
    inspectPlan(before,then);
    if (now.count>then.count || !blockedDoors) return now.count>then.count;
    inspectAccess(plan,now);
    inspectAccess(before,then);
    return now.count>then.count;
}

static bool keepsEveryDoor(Plan &plan,const Plan &before) {
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (!sameBounds(s.bounds,before.spaces[i].bounds) && furnitureWarning(plan,s) &&
            !furnitureWarning(before,before.spaces[i])) return false;
    }
    updateConnections(plan);
    for (int i=0;i<before.links.count;++i) {
        const Link &link=before.links[i];
        if (linked(plan,link.a,link.b)) continue;
        connectNearest(plan,link.a);
        connectNearest(plan,link.b);
    }
    return !addsProblems(plan,before,true);
}

PullLimit pullWall(Plan &plan,const Plan &before,const Records<int> &rooms,int side,double target) {
    bool vertical=side%2;
    double position=wallLine(before.spaces[rooms[0]].bounds,side);
    bool forward=target>position;
    Records<Rect> next(before.spaces.count);
    for (int i=0;i<before.spaces.count;++i) next[i]=before.spaces[i].bounds;
    for (int i=0;i<rooms.count;++i) shiftWall(before,next.data,rooms[i],vertical,position,target,true);
    for (int pass=0,changed=1;changed && pass<=before.spaces.count;++pass) {
        changed=0;
        for (int i=0;i<before.spaces.count;++i) {
            const Space &room=before.spaces[i];
            Rect old=room.bounds,now=next[i];
            double length=vertical ? now.w : now.h,original=vertical ? old.w : old.h;
            int ahead=vertical ? (forward ? RightSide : LeftSide) : (forward ? FrontSide : BackSide);
            double behind=wallLine(old,(ahead+2)%4);
            bool moved=!touches(wallLine(now,(ahead+2)%4),behind);
            double least=shortestSide(room,vertical,touches(behind,position));
            bool balcony=room.kind==Balcony && outsideWall(before,i,ahead) && moved;
            if (balcony ? touches(length,original) : length>=least-epsilon) continue;
            if (!moved) return SmallestRoom;
            if (!balcony && outsideWall(before,i,ahead)) return SmallestRoom;
            double edge=wallLine(now,(ahead+2)%4)+(forward ? 1 : -1)*(balcony ? original : least);
            shiftWall(before,next.data,i,vertical,wallLine(old,ahead),edge,true);
            ++changed;
        }
    }
    for (int i=0;i<before.spaces.count;++i) {
        const Space &room=before.spaces[i];
        if (sameBounds(next[i],room.bounds)) continue;
        if (next[i].w<1-epsilon || next[i].h<1-epsilon) return SmallestRoom;
        if (!placementFits(before,room.floor,room.kind,next[i])) return LandEdge;
        for (int j=0;j<before.spaces.count;++j)
            if (i!=j && room.floor==before.spaces[j].floor && overlaps(next[i],next[j])) return RoomAhead;
    }
    plan=before;
    for (int i=0;i<before.spaces.count;++i) plan.spaces[i].bounds=next[i];
    if (!validProjections(plan) && validProjections(before)) return LandEdge;
    if (limitBroken(plan,before)) return AreaLimit;
    for (int i=0;i<before.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (sameBounds(room.bounds,before.spaces[i].bounds)) continue;
        if (room.kind==Stairs) {
            StairRun now=stairRun(plan,room),old=stairRun(before,before.spaces[i]);
            if (now.tread<fmin(old.tread,mm(250))-epsilon || now.flight<fmin(old.flight,mm(750))-epsilon) return SmallestRoom;
        }
        if (roomFittings(before,before.spaces[i]).count && !roomFittings(plan,room).count) return SmallestRoom;
        if (!furnitureWarning(plan,room) || furnitureWarning(before,before.spaces[i])) continue;
        Space &fitted=plan.spaces[i];
        if (room.decor.layout==Individual) refitFurniture(plan,i);
        else fitted.decor.layout=Automatic;
        if (furnitureWarning(plan,fitted)) return FurnitureEdge;
    }
    for (int i=0;i<before.links.count;++i) {
        const Link &link=before.links[i];
        const Space &a=plan.spaces[findSpace(plan,link.a)],&b=plan.spaces[findSpace(plan,link.b)];
        if (a.floor==b.floor && sharedLength(a.bounds,b.bounds)<2-epsilon && linked(plan,link.a,link.b)) toggleLink(plan,link.a,link.b);
    }
    for (int i=0;i<before.links.count;++i) {
        const Link &link=before.links[i];
        if (linked(plan,link.a,link.b)) continue;
        connectNearest(plan,link.a);
        connectNearest(plan,link.b);
    }
    if (addsProblems(plan,before,false)) return DoorEdge;
    return FreeWall;
}

bool turnSpace(Plan &plan,int index) {
    const Plan before=plan;
    const Space &room=before.spaces[index];
    Rect r=room.bounds;
    int turned=(roomTurn(room)+1)%4;
    bool car=room.kind==Parking,warned=furnitureWarning(before,room);
    const Choice &cars=configurationChoice(room.decor.layout==Automatic || !car ? OneCar : room.decor.layout);
    double narrow=car ? fmax(cars.width,fmin(10,fmin(r.w,r.h))) : 0,deep=car ? limit(fmax(r.w,r.h),cars.depth,18) : 0;
    bool tall=car ? turned%2==0 : r.w>r.h;
    const double sizes[]={1,.9,.8,.7,.6,.5,.4},anchors[]={0,1,.5};
    for (int pass=0;pass<3;++pass) for (double size:sizes) {
        double across=car ? fmax(cars.width,narrow*size) : fmin(r.w,r.h);
        double along=car ? fmax(cars.depth,deep*size) : fmax(across,fmax(r.w,r.h)*size);
        if (!car && ((size<.7 && room.kind!=Passage) || along<across+.4*fabs(r.w-r.h))) break;
        double w=tall ? across : along,h=tall ? along : across;
        for (int share=0;share<2;++share) for (double x:anchors) for (double y:anchors) {
            Rect target={r.x+(r.w-w)*x,r.y+(r.h-h)*(1-y),w,h};
            plan=before;
            if (!(share ? editBounds(plan,before,index,target,true) : reshapeAlone(plan,before,index,target))) continue;
            bool crossed=false;
            for (int i=0;i<plan.spaces.count;++i)
                if (withinSetbacks(before.plot,before.spaces[i].bounds) && !withinSetbacks(plan.plot,plan.spaces[i].bounds)) crossed=true;
            if (crossed) continue;
            Space &next=plan.spaces[index];
            next.turns=furnitureTurns(room.kind,target,turned,room.decor.layout);
            if (!warned && furnitureWarning(plan,next)) continue;
            if (pass==2) {
                if (keepsEveryDoor(plan,before)) return true;
                continue;
            }
            if (!keepsAccess(plan,before,index)) continue;
            if (!addsProblems(plan,before,!pass)) return true;
            if (pass || !movableRoom(room.kind) || room.decor.count || room.decor.layout==Individual) continue;
            next.turns=furnitureTurns(room.kind,target,(turned+2)%4,room.decor.layout);
            if ((warned || !furnitureWarning(plan,next)) && !addsProblems(plan,before,true)) return true;
        }
    }
    plan=before;
    return false;
}

static double doorwayPreference(const Plan &plan, int floor, Kind kind, Rect room) {
    double best=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=floor || s.kind==Cutout || (s.kind==Bath && kind!=Bedroom)) continue;
        double length=sharedLength(s.bounds,room);
        if (length<2) continue;
        double value=3+fmin(5,length)*.06;
        if (s.kind==Passage || s.kind==Hall) value+=.8;
        if (s.kind==Stairs && kind==Hall) value+=1;
        if (s.kind==Bedroom || s.kind==Bath) value-=.8;
        best=fmax(best,value);
    }
    return best;
}

static Rect leaveStairSpace(const Plan &plan, Kind kind, Rect candidate) {
    const Space *first=nullptr;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor) continue;
        if (first || s.kind!=(kind==Parking ? Garden : Parking)) return candidate;
        first=&s;
    }
    if (!first || candidate.w<epsilon) return candidate;
    Rect site=layout(plan.plot),existing=first->bounds;
    if (site.h<8 || fmax(existing.h,candidate.h)+12<=site.h) return candidate;
    bool left=touches(existing.x,site.x);
    if (!left && !touches(right(existing),right(site))) return candidate;
    double width=site.w-existing.w;
    if (width-candidate.w>=7) return candidate;
    double minimum=kind==Parking ? (site.h>=15 ? 8 : 15) : 4;
    double stair=width-minimum>=5.5 ? limit(width-candidate.w,5.5,7) :
                 site.h>=12 ? fmin(4.5,width-minimum) : 0;
    if (stair<3.5 || width-stair<minimum-epsilon) return candidate;
    Rect next=candidate;
    next.w=fmin(next.w,width-stair);
    next.x=left ? right(existing) : existing.x-next.w;
    if (furnitureWarning(kind,next) || !fits(plan,0,next)) return candidate;
    return next;
}

static Rect roomPosition(const Plan &plan, int floor, Kind kind) {
    Rect site=layout(plan.plot);
    const SpaceType &type=types[kind];
    double fx=.5,fy=.5;
    switch (kind) {
        case Garden: case Bedroom: case Office: fx=0;fy=0;break;
        case Parking: fx=1;fy=1;break;
        case Stairs: fx=.64;fy=1;break;
        case Hall: if (!floor) fy=1;break;
        case Kitchen: fx=1;fy=0;break;
        case Bath: fx=1;break;
        case Balcony: fx=.15;fy=1;break;
        case Dining: fx=.7;fy=0;break;
        default: break;
    }
    Opening entry={};
    Rect path={};
    if (!floor && frontEntry(plan,entry)) path=entryPath(plan.plot,entry);
    bool indoor=kind!=Garden && kind!=Parking && kind!=Cutout;
    Rect chosen={};
    double best=-1e6;
    auto consider=[&](Point point) {
        Rect r=footprint(plan,floor,kind,point);
        if (r.w<2.5 || r.h<2.5) return;
        double ratio=area(r)/(type.width*type.depth);
        double distance=hypot((midX(r)-site.x)/site.w-fx,(midY(r)-site.y)/site.h-fy);
        double score=ratio*2-distance*.65;
        if (indoor) score+=doorwayPreference(plan,floor,kind,r);
        if (furnitureWarning(kind,r)) score-=5;
        if (path.w && overlaps(r,path)) score-=6;
        if (!floor && (kind==Hall || kind==Parking) && touches(bottom(r),bottom(site))) score+=1;
        if (score>best) {chosen=r;best=score;}
    };
    consider({site.x+site.w*fx,site.y+site.h*fy});
    if (indoor) {
        for (int i=0;i<plan.spaces.count;++i) {
            if (plan.spaces[i].floor!=floor) continue;
            Rect b=plan.spaces[i].bounds;
            const double fractions[]={.5,.1,.9};
            for (double fraction:fractions) {
                double x=b.x+b.w*fraction,y=b.y+b.h*fraction;
                consider({b.x,y});consider({right(b),y});
                consider({x,b.y});consider({x,bottom(b)});
            }
        }
    }
    if (area(chosen)<type.width*type.depth-epsilon || best<0) {
        Rect bounds=envelope(plan.plot);
        for (int i=0;i<49;++i)
            consider({bounds.x+bounds.w*(i%7)/6.,bounds.y+bounds.h*(i/7)/6.});
    }
    if (!floor && !indoor) return leaveStairSpace(plan,kind,chosen);
    return chosen;
}

static bool firstRoomAbove(const Plan &plan, int floor) {
    bool below=false;
    for (int i=0;i<plan.spaces.count;++i) {
        if (plan.spaces[i].floor==floor) return false;
        if (plan.spaces[i].floor==floor-1) below=true;
    }
    return below;
}

static int placeRoom(Plan &plan, int floor, Kind kind, const Point *at) {
    if (plan.spaces.count==spaceLimit || floor<0 || floor>=plan.floors) return 0;
    const SpaceType &type=types[kind];
    Rect chosen=at ? placeAt(plan,floor,kind,*at) : roomPosition(plan,floor,kind);
    bool cramped=area(chosen)<type.width*type.depth*.24 || furnitureWarning(kind,chosen);
    if (!at && plan.spaces.count && kind!=Garden && kind!=Parking && kind!=Stairs && kind!=Cutout) {
        Opening entry;
        bool blocked=!floor && frontEntry(plan,entry) && overlaps(chosen,entryPath(plan.plot,entry));
        if (cramped || blocked || !doorwayPreference(plan,floor,kind,chosen)) {
            int id=plan.nextId;
            if (fitRooms(plan,floor,&kind,1)) return id;
        }
    }
    if (!at && cramped) {
        int split=-1;
        bool across=false;
        double best=0;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor!=floor || s.kind==Stairs || s.kind==Parking || s.kind==Passage || s.kind==Cutout) continue;
            for (int direction=0;direction<2;++direction) {
                Rect r=s.bounds;
                Rect candidate=division(r,direction);
                if (fmin(r.w,r.h)<2.5 || furnitureWarning(s.kind,r) || furnitureWarning(kind,candidate)) continue;
                double score=area(r)*fmin(r.w,r.h)/fmax(r.w,r.h);
                if (score>best) {best=score;split=i;across=direction;}
            }
        }
        if (split>=0) return divideSpace(plan,split,across,kind);
    }
    int id=addSpace(plan,floor,kind,chosen);
    connectNearest(plan,id);
    return id;
}

double flatArea(const Plan &plan) {
    double total=plan.plot.area;
    for (int i=0;i<plan.spaces.count;++i) if (plan.spaces[i].kind==Cutout) total-=area(plan.spaces[i].bounds);
    return total;
}

int quickAdd(Plan &plan, int floor, Kind kind, const Point *at) {
    if (!at && plan.plot.setbackMode==WarnSetbacks) {
        plan.plot.setbackMode=EnforceSetbacks;
        int id=quickAdd(plan,floor,kind);
        plan.plot.setbackMode=WarnSetbacks;
        if (id) return id;
    }
    if (!at && kind==Cutout) {
        double w=types[kind].width,h=types[kind].depth;
        for (int i=0;i<4;++i) {
            Rect corner={i%2 ? 0 : plan.plot.width-w,i<2 ? 0 : depth(plan.plot)-h,w,h};
            if (fits(plan,floor,corner,0,kind)) return addSpace(plan,floor,kind,corner);
        }
    }
    if (!at && kind==Balcony && addProjectingBalcony(plan,floor)) return plan.spaces[plan.spaces.count-1].id;
    if (floor<=0 || kind==Stairs || !firstRoomAbove(plan,floor)) return placeRoom(plan,floor,kind,at);
    if (!at) {
        Plan next=plan;
        if (alignStairs(next,floor-1)) {
            int id=placeRoom(next,floor,kind,nullptr);
            if (id) {plan=next;return id;}
        }
    }
    int id=placeRoom(plan,floor,kind,at);
    if (id) alignStairs(plan,floor-1);
    return id;
}

static bool groundLayout(Plan &plan, int floor, Rect r, Rect stairs) {
    double width=r.w-stairs.w;
    double below=r.h-stairs.h;
    Rect parking={},garden=r;
    if (below>=15 && r.w>=14) {
        double drive=r.w>=37 ? 19 : fmin(r.w-4,10.5);
        drive=fmax(drive,stairs.w);
        parking={right(r)-drive,bottom(stairs),drive,below};
        garden.w-=drive;
        if (drive-stairs.w>=2.7) addSpace(plan,floor,Passage,{parking.x,r.y,drive-stairs.w,stairs.h});
    } else {
        double drive=r.h>=15 ? 9.5 : 17;
        drive=fmin(drive,width-4);
        parking={stairs.x-drive,r.y,drive,r.h};
        garden.w-=stairs.w+drive;
        if (below>=2.5) addSpace(plan,floor,Passage,{stairs.x,bottom(stairs),stairs.w,below});
    }
    if (!carFits(parking) || garden.w<3.5) return false;
    return addSpace(plan,floor,Garden,garden) && addSpace(plan,floor,Parking,parking);
}

static bool livingLayout(Plan &plan, int floor, Rect r, Rect stairs) {
    double available=r.w-stairs.w,below=r.h-stairs.h;
    Rect hall=r,kitchen=r,dining={};
    if (below>=8) {
        double strip=fmax(stairs.w,fmin(r.w*.4,15));
        if (strip-stairs.w<3) strip=stairs.w;
        hall.w-=strip;
        kitchen={right(r)-strip,bottom(stairs),strip,below};
        if (strip-stairs.w>=3) addSpace(plan,floor,Passage,{kitchen.x,r.y,strip-stairs.w,stairs.h});
        if (below>=16 && strip>=8) {
            double d=fmin(12,below*.48);
            dining={kitchen.x,kitchen.y,strip,d};
            kitchen.y+=d;kitchen.h-=d;
        } else if (hall.w>=10 && hall.h>=24) {
            double d=fmin(12,hall.h*.38);
            dining={hall.x,bottom(hall)-d,hall.w,d};hall.h-=d;
        }
    } else {
        kitchen.w=fmin(12,available*.34);
        hall.x=right(kitchen);hall.w=available-kitchen.w;
        if (available>=25) {
            dining={hall.x,r.y,fmin(11,available*.28),r.h};
            hall.x+=dining.w;hall.w-=dining.w;
        }
        if (below>=2.5) addSpace(plan,floor,Passage,{stairs.x,bottom(stairs),stairs.w,below});
    }
    if (hall.w<7 || kitchen.w<5 || !addSpace(plan,floor,Hall,hall) || !addSpace(plan,floor,Kitchen,kitchen)) return false;
    return dining.w==0 || addSpace(plan,floor,Dining,dining);
}

static bool bedroomLayout(Plan &plan, int floor, Rect r, Rect stairs) {
    double available=r.w-stairs.w,below=r.h-stairs.h;
    Rect a={},b={},landing={},bath={};
    if (available>=16 && r.h>=11) {
        double bathWidth=below<5.5 && available>=23 ? fmin(7,available*.23) : 0;
        double width=(available-bathWidth)/2;
        double hallDepth=fmin(4,r.h*.27);
        a={r.x,r.y,width,r.h-hallDepth};
        b={right(a)+bathWidth,r.y,width,a.h};
        landing={r.x,bottom(a),available,hallDepth};
        if (bathWidth>0) bath={right(a),r.y,bathWidth,a.h};
        else if (below>=5.5) bath={stairs.x,bottom(stairs),stairs.w,below};
        if (below>=5.5 && available>19) {
            a.w-=1.75;b.w-=1.75;b.x-=1.75;
            if (!addSpace(plan,floor,Passage,{right(b),r.y,3.5,a.h})) return false;
        }
    } else if (available>=7.5 && r.h>=17) {
        a={r.x,r.y,available,r.h*.5};
        b={r.x,bottom(a),available,r.h*.5};
        if (below>3) {
            landing={stairs.x,bottom(stairs),stairs.w,below};
            if (below>12) {
                bath={stairs.x,bottom(r)-7,stairs.w,7};
                landing.h-=7;
            }
        }
    } else return false;
    if (!addSpace(plan,floor,Bedroom,a) || !addSpace(plan,floor,Bedroom,b)) return false;
    if (landing.w>0 && !addSpace(plan,floor,Passage,landing)) return false;
    if (bath.w>0 && !addSpace(plan,floor,Bath,bath)) return false;
    return true;
}

static bool fillFloor(Plan &plan, int floor, int idea) {
    if (idea<0 || idea>3 || floor<0 || floor>=plan.floors) return false;
    Plan next=plan;
    Rect site=layout(plan.plot);
    double w=site.w,h=site.h;
    if (w<13 || h<8) return false;
    int stairs=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=floor) continue;
        if (s.kind!=Stairs || stairs) return false;
        stairs=s.id;
    }
    double sw=fmin(7,w*.34);
    double sh=h<14 ? h : fmin(12,h*.59);
    if (idea==0 && h>=25) sh=fmin(sh,h-15);
    Rect stairRect={right(site)-sw,site.y,sw,sh};
    if (stairs) {
        stairRect=plan.spaces[findSpace(plan,stairs)].bounds;
        if (floor && (idea==1 || idea==3)) {
            const Kind rooms[]={Hall,Kitchen,Bedroom,Bath};
            if (fitRooms(plan,floor,rooms,idea==1 ? 2 : 4)) return true;
        } else if (floor && idea==2) {
            const Kind rooms[]={Passage,Bedroom,Bedroom,Bath};
            if (fitRooms(plan,floor,rooms,4) || fitRooms(plan,floor,rooms,3)) return true;
        }
        if (!touches(right(stairRect),right(site)) || !touches(stairRect.y,site.y)) {
            const Kind choices[][4]={{Parking,Garden,kindCount,kindCount},{Hall,Kitchen,kindCount,kindCount},
                                     {Bedroom,Bedroom,Bath,kindCount},{Hall,Kitchen,Bedroom,Bath}};
            for (Kind kind:choices[idea]) {
                if (kind==kindCount) break;
                if (!quickAdd(next,floor,kind)) return false;
            }
            arrangeFloor(next,floor,0);
            for (int i=plan.spaces.count;i<next.spaces.count;++i) {
                if (next.spaces[i].kind==Parking && !carFits(next.spaces[i].bounds)) return false;
            }
            updateConnections(next);
            plan=next;return true;
        }
    } else stairs=addSpace(next,floor,Stairs,stairRect);
    if (!stairs) return false;
    if (idea==3) {
        Kind rooms[]={Hall,Kitchen,Bedroom,Bath};
        for (Kind room:rooms) if (!quickAdd(next,floor,room)) return false;
        if (!arrangeFloor(next,floor,0)) return false;
        updateConnections(next);
        plan=next;
        return true;
    }
    bool valid=idea==0 ? groundLayout(next,floor,site,stairRect) :
               idea==1 ? livingLayout(next,floor,site,stairRect) : bedroomLayout(next,floor,site,stairRect);
    if (!valid) return false;
    for (int i=plan.spaces.count;i<next.spaces.count;++i) connectNearest(next,next.spaces[i].id);
    connectNearest(next,stairs);
    orientFurniture(next,floor);
    plan=next;
    return true;
}

bool furnish(Plan &plan, int floor, int idea) {
    if (flat(plan.plot)) return flatLayout(plan,idea);
    if (floorIdea(plan,floor,idea)) return true;
    if (floor>0 && firstRoomAbove(plan,floor)) {
        Plan next=plan;
        if (alignStairs(next,floor-1)) {
            if (!fillFloor(next,floor,idea)) return false;
            plan=next;
            return true;
        }
    }
    return fillFloor(plan,floor,idea);
}

bool replaceLayout(Plan &plan, int floor, int idea) {
    Plan before=plan;
    for (int i=plan.spaces.count-1;i>=0;--i) {
        const Space &s=plan.spaces[i];
        if (s.floor==floor && s.kind!=Stairs && s.kind!=Cutout) removeSpace(plan,s.id);
    }
    if (furnish(plan,floor,idea)) return true;
    plan=before;
    return false;
}

bool canJoin(const Space &a, const Space &b) {
    if (a.floor!=b.floor || (a.kind==Cutout)!=(b.kind==Cutout) || a.kind==Stairs || b.kind==Stairs || sharedLength(a.bounds,b.bounds)<epsilon) return false;
    Rect x=a.bounds,y=b.bounds;
    return (touches(x.x,y.x) && touches(x.w,y.w)) || (touches(x.y,y.y) && touches(x.h,y.h));
}

bool joinSpaces(Plan &plan, int keep, int remove) {
    int first=findSpace(plan,keep),second=findSpace(plan,remove);
    if (first<0 || second<0 || !canJoin(plan.spaces[first],plan.spaces[second])) return false;
    Rect a=plan.spaces[first].bounds,b=plan.spaces[second].bounds;
    double x=fmin(a.x,b.x),y=fmin(a.y,b.y);
    plan.spaces[first].bounds={x,y,fmax(right(a),right(b))-x,fmax(bottom(a),bottom(b))-y};
    for (int i=0;i<plan.links.count;++i) {
        Link &link=plan.links[i];
        if (link.a!=remove && link.b!=remove) continue;
        int other=link.a==remove ? link.b : link.a;
        if (other==keep || linked(plan,keep,other)) continue;
        if (link.a==remove) link.a=keep;
        else link.b=keep;
    }
    removeSpace(plan,remove);
    return true;
}

Rect division(Rect &first, bool across) {
    if (across) first.h*=.5;
    else first.w*=.5;
    Rect second=first;
    if (across) second.y=bottom(first);
    else second.x=right(first);
    return second;
}

int divideSpace(Plan &plan, int index, bool across, Kind kind) {
    if (index<0 || index>=plan.spaces.count || plan.spaces.count>=spaceLimit || plan.links.count>=linkLimit) return 0;
    plan.spaces.reserve(plan.spaces.count+1);
    Space &first=plan.spaces[index];
    if (first.kind==Stairs) return 0;
    Rect old=first.bounds;
    Rect second=division(first.bounds,across);
    int id=addSpace(plan,first.floor,kind,second);
    if (!id) {first.bounds=old;return 0;}
    for (int i=0;i<plan.links.count;++i) {
        Link &link=plan.links[i];
        if (link.a!=first.id && link.b!=first.id) continue;
        const Space &other=plan.spaces[findSpace(plan,link.a==first.id ? link.b : link.a)];
        if (other.floor!=first.floor || sharedLength(first.bounds,other.bounds)>=2 ||
            sharedLength(second,other.bounds)<2) continue;
        if (link.a==first.id) link.a=id;
        else link.b=id;
    }
    if (sharedLength(first.bounds,second)>=2) toggleLink(plan,first.id,id,true);
    connectNearest(plan,id);
    return id;
}
