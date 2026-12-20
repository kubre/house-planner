#include "planner.h"
#include "fittings.h"

static void keepOpen(Records<Rect> &clear,Opening door) {
    if (!door.width) return;
    double width=door.width+mm(180),depth=mm(1300);
    double w=door.vertical ? depth : width,h=door.vertical ? width : depth;
    clear.append()={door.center.x-w*.5,door.center.y-h*.5,w,h};
}

void supportColumns(const Plan &plan,ColumnLayout &layout) {
    layout.columns.count=0;
    layout.omitted=0;
    if (plan.floors<2) return;
    Rect plate={};
    int top=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (!s.floor || s.kind==Balcony || s.kind==Garden) continue;
        if (s.floor>top) top=s.floor;
        Rect r=s.bounds;
        if (!plate.w) plate=r;
        else {
            double x=fmin(r.x,plate.x),y=fmin(r.y,plate.y);
            plate={x,y,fmax(right(r),right(plate))-x,fmax(bottom(r),bottom(plate))-y};
        }
    }
    if (!top) return;
    double size=mm(plan.appearance.columnMM),pitch=mm(plan.appearance.bayMM);
    if (plate.w<size || plate.h<size) {layout.omitted=1;return;}
    int nx=(int)ceil((plate.w-size)/pitch),ny=(int)ceil((plate.h-size)/pitch);
    double dx=nx ? (plate.w-size)/nx : 0,dy=ny ? (plate.h-size)/ny : 0;
    Records<Rect> clear;
    Opening entry={};
    if (frontEntry(plan,entry)) keepOpen(clear,entry);
    for (int i=0;i<plan.links.count;++i) {
        const Link &link=plan.links[i];
        const Space &a=plan.spaces[findSpace(plan,link.a)];
        if (a.floor>=top) continue;
        const Space &b=plan.spaces[findSpace(plan,link.b)];
        if (a.floor==b.floor) keepOpen(clear,opening(plan,a,b,link.door));
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.kind==Stairs) {clear.append()=s.bounds;continue;}
        if (s.floor>=top) continue;
        if (enclosed(s)) {
            RoomWall walls[4];
            roomWindows(plan,s,walls);
            for (int side=0;side<4;++side) {
                const WindowOpening &w=walls[side].window;
                if (w.width) clear.append()=turnBounds(s.bounds,{w.start,0,w.width,walls[side].depth},side);
            }
        }
        Fittings items=roomFittings(plan,s);
        for (int j=0;j<items.count;++j) {
            const Fitting &item=items.pieces[j];
            if (!solidArticle(item.article)) continue;
            Rect piece=turnBounds(s.bounds,item.bounds,roomTurn(s));
            if (!s.floor && item.article==Car) {
                Side road;
                Rect path=driveway(plan,s,&road);
                if (path.w && path.h) {
                    if (road==FrontSide) piece.h=bottom(s.bounds)-piece.y;
                    if (road==BackSide) {piece.h=bottom(piece)-s.bounds.y;piece.y=s.bounds.y;}
                    if (road==RightSide) piece.w=right(s.bounds)-piece.x;
                    if (road==LeftSide) {piece.w=right(piece)-s.bounds.x;piece.x=s.bounds.x;}
                }
            }
            clear.append()=inset(piece,item.article==Car ? -mm(150) : -mm(30));
        }
    }
    const Point offsets[]={{0,0},{1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,1},{1,-1},{-1,-1},
                           {2,0},{-2,0},{0,2},{0,-2},{2,2},{-2,2},{2,-2},{-2,-2},
                           {3,0},{-3,0},{0,3},{0,-3},{3,1},{-3,1},{3,-1},{-3,-1},{1,3},{-1,3},{1,-3},{-1,-3}};
    for (int j=0;j<=ny;++j) for (int i=0;i<=nx;++i) {
        Rect nominal={plate.x+i*dx,plate.y+j*dy,size,size};
        bool covered=false,placed=false;
        for (Point offset:offsets) {
            Rect r=nominal;
            r.x+=offset.x*fmin(mm(400),dx*.14);
            r.y+=offset.y*fmin(mm(400),dy*.14);
            if (r.x<plate.x-epsilon || r.y<plate.y-epsilon || right(r)>right(plate)+epsilon || bottom(r)>bottom(plate)+epsilon) continue;
            int highest=0;
            for (int k=0;k<plan.spaces.count;++k) {
                const Space &s=plan.spaces[k];
                if (s.floor<=highest || s.kind==Balcony || s.kind==Garden) continue;
                if (contains(inset(s.bounds,-epsilon),{midX(r),midY(r)})) highest=s.floor;
            }
            if (!highest) {
                if (!covered) break;
                continue;
            }
            covered=true;
            if (!onPlot(plan.plot,{r.x+epsilon,r.y+epsilon},true) ||
                !onPlot(plan.plot,{right(r)-epsilon,r.y+epsilon},true) ||
                !onPlot(plan.plot,{r.x+epsilon,bottom(r)-epsilon},true) ||
                !onPlot(plan.plot,{right(r)-epsilon,bottom(r)-epsilon},true)) continue;
            bool free=true;
            for (int k=0;k<clear.count;++k) if (overlaps(clear[k],r)) {free=false;break;}
            if (!free) continue;
            for (int k=0;k<layout.columns.count;++k) if (overlaps(layout.columns[k].bounds,r)) {free=false;break;}
            if (!free) continue;
            layout.columns.append()={r,highest};
            placed=true;
            break;
        }
        if (covered && !placed) ++layout.omitted;
    }
}

static Span yardSpan(const Plot &p,int side,double depth) {
    SiteEdge edge=siteEdge(p,side);
    Span span={0,edge.length};
    if (p.shape==Corner) {
        Point cut=cutPoint(p,false);
        bool missing=side==BackSide ? !(p.corner&2) : side==RightSide ? !(p.corner&1) :
                     side==FrontSide ? p.corner&2 : p.corner&1;
        if (missing) {
            double x=edge.local(cut).x;
            bool start=side==BackSide ? p.corner&1 : side==RightSide ? !(p.corner&2) :
                       side==FrontSide ? !(p.corner&1) : p.corner&2;
            if (start) span.start=x;
            else span.end=x;
        }
    } else if (p.shape==Taper) {
        for (int i=0;i<4;++i) {
            if (i==side) continue;
            SiteEdge other=siteEdge(p,i);
            double a=other.local(edge.at(0,depth)).y,b=other.local(edge.at(edge.length,depth)).y;
            if (a<-epsilon && b<-epsilon) return {};
            if (a<-epsilon) span.start=fmax(span.start,edge.length*a/(a-b));
            if (b<-epsilon) span.end=fmin(span.end,edge.length*a/(a-b));
        }
    }
    return span;
}

void yardLayout(const Plan &plan,int side,YardLayout &yard) {
    const Plot &p=plan.plot;
    const Boundary &b=p.surroundings[side];
    double gap=setback(p,side);
    SiteEdge edge=siteEdge(p,side);
    Span span=yardSpan(p,side,gap);
    Rect strip={span.start,0,span.end-span.start,gap};
    if (side%2) {
        double first=side==RightSide ? p.back : p.front;
        double last=side==RightSide ? p.front : p.back;
        double scale=fabs(edge.along.y);
        double start=fmax(span.start,first/scale);
        double end=fmin(span.end,edge.length-(last+gap*edge.along.x)/scale);
        strip={start,0,end-start,gap};
    }
    if (strip.w>epsilon && gap>epsilon) {
        if (b.surface!=ExistingGround) yard.strip=strip;
        if (b.tankPosition && gap>=mm(1500) && strip.w>=mm(2100)) {
            double x=strip.x+mm(150)+(strip.w-mm(2100))*(b.tankPosition-1)*.5;
            yard.tank={x,(gap-mm(1200))*.5,mm(1800),mm(1200)};
        }
        if (b.overhangMM && !(p.shape==Taper && side%2)) {
            double extent=fmin(gap,mm(b.overhangMM));
            for (int i=0;i<plan.spaces.count;++i) {
                const Space &s=plan.spaces[i];
                if (s.floor || !enclosed(s)) continue;
                Point center=edge.local({midX(s.bounds),midY(s.bounds)});
                double width=side%2 ? s.bounds.h : s.bounds.w;
                double d=side%2 ? s.bounds.w : s.bounds.h;
                if (fabs(center.y-d*.5-gap)>epsilon) continue;
                double x=fmax(center.x-width*.5,strip.x);
                double end=fmin(center.x+width*.5,right(strip));
                if (end>x) yard.shades.append()={x,gap-extent,end-x,extent};
            }
        }
    }
    if (!b.fence || gap<mm(150)) return;
    span=yardSpan(p,side,mm(150));
    auto gate=[&](Rect path) {
        double x=side==RightSide ? path.y : side==LeftSide ? depth(p)-bottom(path) :
                 side==BackSide ? path.x-edge.origin.x : p.width-right(path);
        double width=side%2 ? path.h : path.w;
        double scale=side%2 ? fabs(edge.along.y) : 1;
        double a=fmax(span.start,x/scale-mm(140)),z=fmin(span.end,(x+width)/scale+mm(140));
        if (z<=a) return;
        int i=yard.gates.count;
        yard.gates.append();
        while (i && yard.gates[i-1].x>a) {
            yard.gates[i]=yard.gates[i-1];
            --i;
        }
        yard.gates[i]={a,0,z-a,mm(150)};
    };
    Opening entrance={};
    if (frontEntry(plan,entrance) && entrance.side==side) gate(entryPath(p,entrance));
    for (int i=0;i<plan.spaces.count;++i) {
        Side road;
        Rect path=driveway(plan,plan.spaces[i],&road);
        if (path.w && path.h && road==side) gate(path);
    }
    if (!yard.gates.count && b.fence==EntryGate) {
        double w=fmin(mm(3200),(span.end-span.start)*.7);
        yard.gates.append()={(span.start+span.end-w)*.5,0,w,mm(150)};
    }
    double start=span.start;
    for (int i=0;i<=yard.gates.count;++i) {
        double end=i<yard.gates.count ? yard.gates[i].x : span.end;
        if (end-start>mm(100)) yard.walls.append()={start,0,end-start,mm(150)};
        if (i<yard.gates.count) start=fmax(start,right(yard.gates[i]));
    }
}
