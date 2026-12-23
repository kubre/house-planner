#include "drafting.h"

static double joinedArea(const Records<Rect> &areas) {
    Draft d;
    d.ratio=1;
    outlineAreas(d,areas,layerCount,WallFill);
    double total=0;
    for (int i=0;i<d.areas.count;++i) {
        const Point *p=d.areas[i].corners;
        total+=(p[1].x-p[0].x)*(p[2].y-p[1].y);
    }
    return total;
}

static bool wet(Kind kind) {return kind==Bath || kind==Kitchen || kind==Utility;}

Quantities measureFloor(const Plan &plan,int level) {
    constexpr double clearHeight=storeyHeight-slabDepth;
    Quantities q={};
    Opening entry={};
    int entrance=level ? 0 : frontEntry(plan,entry);
    Records<Rect> walls,slab;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.kind==Garden || s.kind==Cutout) continue;
        if (s.floor==level+1) {
            if (s.kind==Stairs && linkedFlight(plan,s,-1)>=0) {
                StairRun run=stairRun(plan,s);
                slab.append()=turnBounds(s.bounds,{0,run.nearY,run.width,run.depth-run.nearY},roomTurn(s));
            } else slab.append()=s.bounds;
        }
        if (s.floor!=level) continue;
        RoomWall sides[4];
        roomWalls(plan,s,s.id==entrance ? &entry : nullptr,sides,true);
        if (!enclosed(s)) {
            if (!guarded(s)) continue;
            q.openFloor+=area(s.bounds);
            for (const RoomWall &wall:sides) for (int j=0;j<wall.exposed.count;++j) q.railing+=wall.exposed[j].end-wall.exposed[j].start;
            continue;
        }
        bool open=s.kind==Stairs && linkedFlight(plan,s,1)>=0;
        Rect inside=clearInside(plan,s);
        double floor=area(inside);
        (s.kind==Stairs ? q.stairFloor : wet(s.kind) ? q.wetFloor : q.dryFloor)+=floor;
        if (!open) {
            slab.append()=s.bounds;
            q.ceiling+=floor;
        }
        q.insideWall+=2*(inside.w+inside.h)*clearHeight;
        for (int side=0;side<4;++side) {
            const RoomWall &wall=sides[side];
            auto pieces=[&](double start,double end,auto add) {
                wallSections(wall,start,end,[&](double a,double b,double depth) {add(turnBounds(s.bounds,{a,0,b-a,depth},side));});
            };
            auto exposed=[&](double start,double end) {
                double total=0;
                for (int j=0;j<wall.exposed.count;++j) total+=fmax(0,fmin(end,wall.exposed[j].end)-fmax(start,wall.exposed[j].start));
                return total;
            };
            auto cut=[&](double start,double end,double height) {
                pieces(start,end,[&](Rect r) {q.wallVolume-=area(r)*height;});
                q.insideWall-=(end-start)*height;
                q.outsideWall-=exposed(start,end)*height;
            };
            double length=side%2 ? s.bounds.h : s.bounds.w;
            pieces(0,length,[&](Rect r) {walls.append()=r;});
            q.outsideWall+=exposed(0,length)*storeyHeight;
            for (int j=0;j<wall.doors.count;++j)
                cut(wall.doors[j].start,wall.doors[j].end,wall.doors[j].type==NoPartition ? clearHeight : doorHead);
            const WindowOpening &w=wall.window;
            if (!w.width) continue;
            cut(w.start,w.start+w.width,w.head-w.sill);
            q.window+=w.width*(w.head-w.sill);
        }
    }
    q.wallVolume+=joinedArea(walls)*clearHeight;
    q.slab=joinedArea(slab);
    if (!level && !flat(plan.plot)) {
        Records<Rect> joined;
        double covered=0;
        for (int side=0;side<4;++side) {
            YardLayout yard;
            yardLayout(plan,side,yard);
            SiteEdge edge=siteEdge(plan.plot,side);
            for (int i=0;i<yard.walls.count;++i) {
                Rect r=yard.walls[i];
                if (plan.plot.shape!=Rectangle) {covered+=area(r);continue;}
                Point a=edge.at(r.x,r.y),b=edge.at(right(r),bottom(r));
                joined.append()={fmin(a.x,b.x),fmin(a.y,b.y),fabs(b.x-a.x),fabs(b.y-a.y)};
            }
        }
        covered+=joinedArea(joined);
        q.plotWallLength=covered/plotWallThickness;
        q.plotWallVolume=covered*plotWallHeight;
    }
    ColumnLayout layout;
    supportColumns(plan,layout);
    for (int i=0;i<layout.columns.count;++i)
        if (layout.columns[i].top>level) q.columnVolume+=area(layout.columns[i].bounds)*storeyHeight;
    return q;
}
