#include "planner.h"
#include "fittings.h"

struct ColumnLimit {
    Rect bounds;
    int floor;
};

static void keepOpen(Records<ColumnLimit> &clear,Opening door,int floor) {
    if (!door.width) return;
    double width=door.width+mm(180),depth=mm(1300);
    double w=door.vertical ? depth : width,h=door.vertical ? width : depth;
    clear.append()={{door.center.x-w*.5,door.center.y-h*.5,w,h},floor};
}

struct ColumnLine {
    bool vertical;
    double axis;
    Span span;
    int top;
};

static void clearColumnLines(Rect axes,int floor,int top,const Records<ColumnLimit> &clear,Records<ColumnLine> &lines) {
    if (axes.w<0 || axes.h<0) return;
    for (int side=0;side<4;++side) {
        bool vertical=side%2;
        double axis=side==BackSide ? axes.y : side==FrontSide ? bottom(axes) : side==LeftSide ? axes.x : right(axes);
        int first=lines.count;
        Span span=vertical ? Span{axes.y,bottom(axes)} : Span{axes.x,right(axes)};
        lines.append()={vertical,axis,span,top};
        for (int i=0;i<clear.count && lines.count>first;++i) {
            Rect r=clear[i].bounds;
            double low=vertical ? r.x : r.y,high=vertical ? right(r) : bottom(r);
            if (axis<=low+epsilon || axis>=high-epsilon) continue;
            double a=vertical ? r.y : r.x,b=vertical ? bottom(r) : right(r);
            for (int j=lines.count-1;j>=first;--j) {
                ColumnLine run=lines[j];
                if (run.top<=clear[i].floor || run.span.end<=a || run.span.start>=b) continue;
                if (clear[i].floor>=floor && clear[i].floor>0) {
                    lines[j].span={fmax(a,run.span.start),fmin(b,run.span.end)};
                    lines[j].top=clear[i].floor;
                } else lines[j]=lines[--lines.count];
                if (run.span.start<a) lines.append()={vertical,axis,{run.span.start,a},run.top};
                if (run.span.end>b) lines.append()={vertical,axis,{b,run.span.end},run.top};
            }
        }
    }
}

static int supportedFloor(const Plan &plan,Point p,int top,const Records<Rect> *axes=nullptr,Rect post={}) {
    int highest=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor>top || s.kind==Garden) continue;
        if (axes && s.floor<top && s.kind!=Parking && overlaps(s.bounds,post)) {
            Rect a=(*axes)[i];
            if (fabs(p.x-a.x)>epsilon && fabs(p.x-right(a))>epsilon &&
                fabs(p.y-a.y)>epsilon && fabs(p.y-bottom(a))>epsilon) return 0;
        }
        if (s.floor>highest && s.kind!=Balcony && contains(inset(s.bounds,-epsilon),p))
            highest=s.floor;
    }
    return highest;
}

void supportColumns(const Plan &plan,ColumnLayout &layout) {
    layout.columns.count=0;
    layout.omitted=layout.shortened=0;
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
    Records<ColumnLimit> clear;
    Records<Rect> axes(plan.spaces.count);
    double radius=size*.5;
    Opening entry={};
    int entrance=frontEntry(plan,entry);
    if (entrance) {
        keepOpen(clear,entry,0);
        Rect path=entryPath(plan.plot,entry);
        if (path.w>epsilon && path.h>epsilon) clear.append()={path,0};
        const Space &room=plan.spaces[findSpace(plan,entrance)];
        Rect walk[2];
        if (room.kind==Garden && gardenWalk(plan,room,entry,walk)) {
            for (Rect r:walk) clear.append()={r,0};
        }
    }
    for (int i=0;i<plan.links.count;++i) {
        const Link &link=plan.links[i];
        const Space &a=plan.spaces[findSpace(plan,link.a)];
        if (a.floor>=top) continue;
        const Space &b=plan.spaces[findSpace(plan,link.b)];
        if (a.floor==b.floor) keepOpen(clear,opening(plan,a,b,link.door),a.floor);
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        axes[i]=inset(s.bounds,radius);
        if (s.kind==Stairs) clear.append()={s.bounds,0};
        if (s.floor>=top && (s.kind==Stairs || !enclosed(s))) continue;
        RoomWall walls[4];
        if (enclosed(s)) {
            wallSpans(plan,s,s.id==entrance ? &entry : nullptr,walls,false);
            double offset[4];
            for (int side=0;side<4;++side) {
                offset[side]=walls[side].adjacentRoom>=0 && !walls[side].exposed.count ? 0 : radius;
            }
            axes[i]={s.bounds.x+offset[LeftSide],s.bounds.y+offset[BackSide],
                     s.bounds.w-offset[LeftSide]-offset[RightSide],s.bounds.h-offset[BackSide]-offset[FrontSide]};
        }
        if (s.floor>=top) continue;
        Fittings items=roomFittings(plan,s);
        if (s.kind==Passage) clear.append()={enclosed(s) ? turnBounds(s.bounds,items.clear,roomTurn(s)) : s.bounds,s.floor};
        if (enclosed(s)) {
            fitWindows(s,walls,items);
            for (int side=0;side<4;++side) {
                const WindowOpening &w=walls[side].window;
                if (!w.width) continue;
                Rect window={w.start-mm(50),-mm(50),w.width+mm(100),walls[side].depth+mm(50)};
                clear.append()={turnBounds(s.bounds,window,side),s.floor};
            }
        }
        for (int j=0;j<items.count;++j) {
            const Fitting &item=items.pieces[j];
            if (!solidArticle(item.article)) continue;
            Rect piece=turnBounds(s.bounds,item.bounds,roomTurn(s));
            if (!s.floor && item.article==Car) {
                Side road;
                Rect path=driveway(plan,s,&road);
                if (path.w || path.h) {
                    if (road==FrontSide) piece.h=bottom(path)-piece.y;
                    if (road==BackSide) {piece.h=bottom(piece)-path.y;piece.y=path.y;}
                    if (road==RightSide) piece.w=right(path)-piece.x;
                    if (road==LeftSide) {piece.w=right(piece)-path.x;piece.x=path.x;}
                }
            }
            clear.append()={inset(piece,item.article==Car ? -mm(150) : -mm(30)),s.floor};
        }
    }
    for (int i=0;i<clear.count;++i) clear[i].bounds=inset(clear[i].bounds,-radius);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor<top && s.kind!=Parking && s.kind!=Garden && s.kind!=Stairs)
            clear.append()={axes[i],s.floor};
    }
    Records<ColumnLine> lines;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.kind!=Stairs && (enclosed(s) || (s.floor && s.kind!=Garden && s.kind!=Balcony)))
            clearColumnLines(axes[i],s.floor,top,clear,lines);
    }
    for (int j=0;j<=ny;++j) for (int i=0;i<=nx;++i) {
        Point grid={plate.x+radius+i*dx,plate.y+radius+j*dy};
        int requested=supportedFloor(plan,grid,top);
        if (!requested) continue;
        SupportColumn best={};
        double nearest=HUGE_VAL;
        for (int k=0;k<lines.count;++k) {
            const ColumnLine &line=lines[k];
            if (line.top<best.top) continue;
            double along=limit(line.vertical ? grid.y : grid.x,line.span.start,line.span.end);
            Point p=line.vertical ? Point{line.axis,along} : Point{along,line.axis};
            double x=p.x-grid.x,y=p.y-grid.y;
            if (fabs(x)>dx*.5+epsilon || fabs(y)>dy*.5+epsilon) continue;
            double distance=x*x+y*y;
            if (line.top==best.top && distance>=nearest) continue;
            Rect r={p.x-radius,p.y-radius,size,size};
            if (r.x<plate.x-epsilon || r.y<plate.y-epsilon || right(r)>right(plate)+epsilon || bottom(r)>bottom(plate)+epsilon) continue;
            int highest=supportedFloor(plan,p,line.top,&axes,r);
            if (!highest || highest<best.top || (highest==best.top && distance>=nearest)) continue;
            if (!onPlot(plan.plot,{r.x+epsilon,r.y+epsilon},true) ||
                !onPlot(plan.plot,{right(r)-epsilon,r.y+epsilon},true) ||
                !onPlot(plan.plot,{r.x+epsilon,bottom(r)-epsilon},true) ||
                !onPlot(plan.plot,{right(r)-epsilon,bottom(r)-epsilon},true)) continue;
            bool free=true;
            for (int n=0;n<layout.columns.count;++n) {
                Rect placed=layout.columns[n].bounds;
                if (fabs(midX(placed)-p.x)<fmax(size,dx*.5)-epsilon && fabs(midY(placed)-p.y)<fmax(size,dy*.5)-epsilon) {
                    free=false;
                    break;
                }
            }
            if (!free) continue;
            best={r,highest};
            nearest=distance;
            if (nearest<epsilon*epsilon && highest==requested) break;
        }
        if (best.top) {
            layout.columns.append()=best;
            if (best.top<requested) ++layout.shortened;
        } else ++layout.omitted;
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
