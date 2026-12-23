#include "planner.h"
#include "fittings.h"

struct ColumnLimit {
    Rect bounds;
    int floor;
    bool movable=false;
};

static void keepOpen(Records<ColumnLimit> &clear,Opening door,int floor) {
    if (!door.width) return;
    double width=door.width+mm(180),depth=mm(1300);
    double w=door.vertical ? depth : width,h=door.vertical ? width : depth;
    clear.append()={{door.center.x-w*.5,door.center.y-h*.5,w,h},floor};
}

static bool supportedRoom(const Space &s) {
    return s.floor>0 && s.kind!=Balcony && s.kind!=Garden;
}

static int supportedFloor(const Plan &plan,Point p) {
    int highest=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (supportedRoom(s) && s.floor>highest && contains(inset(s.bounds,-epsilon),p)) highest=s.floor;
    }
    return highest;
}

static bool underBuilding(const Plan &plan,Rect post) {
    Rect r=inset(post,mm(20));
    return supportedFloor(plan,{r.x,r.y}) && supportedFloor(plan,{right(r),r.y}) &&
           supportedFloor(plan,{r.x,bottom(r)}) && supportedFloor(plan,{right(r),bottom(r)});
}

static void frameLines(const Plan &plan,bool vertical,double low,double high,double reach,Records<double> &lines) {
    double at=low,shortest=mm(1500);
    lines.append()=low;
    while (high-at>reach+epsilon) {
        int parts=(int)ceil((high-at)/reach-epsilon);
        double target=at+(high-at)/parts,next=target,nearest=reach*.4;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (!supportedRoom(s)) continue;
            const double edges[]={vertical ? s.bounds.x : s.bounds.y,vertical ? right(s.bounds) : bottom(s.bounds)};
            for (double edge:edges) {
                if (edge<at+shortest || edge>at+reach+epsilon || high-edge<shortest) continue;
                if (fabs(edge-target)<nearest) {next=edge;nearest=fabs(edge-target);}
            }
        }
        lines.append()=next;
        at=next;
    }
    lines.append()=high;
}

static void keepFrameClear(const Plan &plan,int top,Records<ColumnLimit> &clear) {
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
        const Space &b=plan.spaces[findSpace(plan,link.b)];
        if (a.floor<top && a.floor==b.floor) keepOpen(clear,opening(plan,a,b,link.door),a.floor);
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor>=top) continue;
        if (s.kind==Stairs) {
            StairRun run=stairRun(plan,s);
            Rect steps={run.clear.x,run.farY,run.clear.w,run.nearY-run.farY};
            clear.append()={turnBounds(s.bounds,inset(steps,mm(40)),roomTurn(s)),s.floor};
            continue;
        }
        Fittings items=roomFittings(plan,s);
        if (s.kind==Passage) {
            double edge=limit((fmin(s.bounds.w,s.bounds.h)-mm(900))*.5,0,mm(450));
            clear.append()={enclosed(s) ? turnBounds(s.bounds,items.clear,roomTurn(s)) : inset(s.bounds,edge),s.floor};
        }
        if (enclosed(s)) {
            RoomWall walls[4];
            wallSpans(plan,s,s.id==entrance ? &entry : nullptr,walls,false);
            fitWindows(s,walls,items);
            for (int side=0;side<4;++side) {
                const WindowOpening &w=walls[side].window;
                if (!w.width) continue;
                Rect window={w.start-mm(50),-mm(450),w.width+mm(100),walls[side].depth+mm(450)};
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
            clear.append()={inset(piece,item.article==Car ? -mm(100) : -mm(30)),s.floor,item.article!=Car && !enclosed(s)};
        }
    }
}

static bool besideMovable(const Records<ColumnLimit> &clear,Rect post) {
    for (int i=0;i<clear.count;++i)
        if (clear[i].movable && !clear[i].floor && overlaps(clear[i].bounds,post)) return true;
    return false;
}

static bool postBlocked(const Plan &plan,const Records<ColumnLimit> &clear,Rect post,double size,int floor) {
    for (int i=0;i<clear.count;++i)
        if (clear[i].floor==floor && !(clear[i].movable && !floor) && overlaps(clear[i].bounds,post)) return true;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=floor || !enclosed(s) || !overlaps(s.bounds,post)) continue;
        double reach=fmin(fmin(right(post)-s.bounds.x,right(s.bounds)-post.x),
                          fmin(bottom(post)-s.bounds.y,bottom(s.bounds)-post.y));
        if (reach>size+epsilon) return true;
    }
    return false;
}

static bool insidePlot(const Plot &plot,Rect post) {
    Rect r=inset(post,epsilon);
    return onPlot(plot,{r.x,r.y},true) && onPlot(plot,{right(r),r.y},true) &&
           onPlot(plot,{r.x,bottom(r)},true) && onPlot(plot,{right(r),bottom(r)},true);
}

static bool placeColumn(const Plan &plan,const Records<ColumnLimit> &clear,Point node,bool sideWall,double size,double shift,ColumnLayout &layout) {
    int requested=0;
    for (int i=0;i<4;++i) requested=(int)fmax(requested,supportedFloor(plan,{node.x+(i%2 ? .1 : -.1),node.y+(i/2 ? .1 : -.1)}));
    if (!requested) return true;
    double length=size*(1+.25*fmin(requested,3));
    SupportColumn best={};
    double lowest=HUGE_VAL;
    for (int turn=0;turn<3;++turn) {
        bool deep=(turn==1)!=sideWall;
        double w=turn==2 || deep ? size : length,h=turn<2 && deep ? length : size;
        double xs[96],ys[96];
        int columns=0,rows=0;
        auto candidates=[&](double *values,int &count,double at,double extent,bool vertical) {
            for (int i=-1;i<=1;++i) values[count++]=at+i*extent*.5;
            for (double step=.5;step<=shift;step+=.5) {values[count++]=at-step;values[count++]=at+step;}
            for (int i=0;i<layout.columns.count && count<96;++i) {
                double line=vertical ? midX(layout.columns[i].bounds) : midY(layout.columns[i].bounds);
                if (fabs(line-at)<=shift) values[count++]=line;
            }
            for (int i=0;i<plan.spaces.count;++i) {
                const Space &s=plan.spaces[i];
                if (s.floor || !enclosed(s)) continue;
                const double edges[]={vertical ? s.bounds.x : s.bounds.y,vertical ? right(s.bounds) : bottom(s.bounds)};
                for (double edge:edges) for (int side=-1;side<=1;++side)
                    if (count<96 && fabs(edge+side*extent*.5-at)<=shift) values[count++]=edge+side*extent*.5;
            }
        };
        candidates(xs,columns,node.x,w,true);
        candidates(ys,rows,node.y,h,false);
        double newLine[2][96];
        for (int axis=0;axis<2;++axis) for (int i=0;i<(axis ? rows : columns);++i) {
            double nearest=HUGE_VAL;
            for (int j=0;j<layout.columns.count;++j) {
                const Rect &r=layout.columns[j].bounds;
                nearest=fmin(nearest,fabs((axis ? midY(r)-ys[i] : midX(r)-xs[i])));
            }
            newLine[axis][i]=nearest>epsilon && nearest<shift ? .65 : 0;
        }
        for (int j=0;j<rows;++j) for (int i=0;i<columns;++i) {
            double x=fmax(0,fabs(xs[i]-node.x)-w*.5),y=fmax(0,fabs(ys[j]-node.y)-h*.5);
            double cost=x+y+fmin(x,y)*3+(fabs(xs[i]-node.x)+fabs(ys[j]-node.y))*.05+turn*.6+newLine[0][i]+newLine[1][j];
            if (cost>=lowest) continue;
            Rect post={xs[i]-w*.5,ys[j]-h*.5,w,h};
            if (!underBuilding(plan,post) || !insidePlot(plan.plot,post) || postBlocked(plan,clear,post,size,0)) continue;
            int top=1,above=supportedFloor(plan,{midX(post),midY(post)});
            while (top<above && !postBlocked(plan,clear,post,size,top)) ++top;
            cost+=(requested-top)*2.4+(besideMovable(clear,post) ? 2.5 : 0);
            if (cost>=lowest) continue;
            bool crowded=false;
            for (int n=0;n<layout.columns.count && !crowded;++n)
                crowded=overlaps(inset(layout.columns[n].bounds,-mm(900)),post);
            if (crowded) continue;
            best={post,top};
            lowest=cost;
        }
    }
    if (!best.top) return false;
    layout.columns.append()=best;
    if (best.top<requested) ++layout.shortened;
    return true;
}

static void addBeams(const Plan &plan,bool vertical,double axis,ColumnLayout &layout) {
    double width=mm(230);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=1 || !supportedRoom(s)) continue;
        double low=vertical ? s.bounds.x : s.bounds.y,high=vertical ? right(s.bounds) : bottom(s.bounds);
        if (axis<low-epsilon || axis>high-epsilon) continue;
        double at=limit(axis-width*.5,low,high-width);
        Records<Span,3> spans;
        spans.append()=vertical ? Span{s.bounds.y,bottom(s.bounds)} : Span{s.bounds.x,right(s.bounds)};
        for (int j=0;j<plan.spaces.count;++j) {
            const Space &below=plan.spaces[j];
            if (below.floor || (!enclosed(below) && below.kind!=Stairs)) continue;
            Rect r=below.bounds;
            if (below.kind==Stairs) {
                StairRun run=stairRun(plan,below);
                r=turnBounds(r,inset({run.clear.x,run.clear.y,run.clear.w,run.nearY-run.clear.y},mm(230)),roomTurn(below));
            }
            if (at+width<=(vertical ? r.x : r.y)+epsilon || at>=(vertical ? right(r) : bottom(r))-epsilon) continue;
            excludeSpan(spans,vertical ? r.y : r.x,vertical ? bottom(r) : right(r));
        }
        for (int j=0;j<spans.count;++j) {
            double length=spans[j].end-spans[j].start;
            if (length>epsilon) layout.beams.append()=vertical ? Rect{at,spans[j].start,width,length} : Rect{spans[j].start,at,length,width};
        }
    }
}

void supportColumns(const Plan &plan,ColumnLayout &layout) {
    layout.columns.count=layout.beams.count=0;
    layout.omitted=layout.shortened=0;
    if (plan.floors<2) return;
    Rect plate={};
    int top=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (!supportedRoom(s)) continue;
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
    Records<ColumnLimit> clear;
    keepFrameClear(plan,top,clear);
    Records<double> across,along;
    frameLines(plan,true,plate.x,right(plate),pitch*1.25,across);
    frameLines(plan,false,plate.y,bottom(plate),pitch*1.25,along);
    for (int pass=0;pass<2;++pass) for (int j=0;j<along.count;++j) for (int i=0;i<across.count;++i) {
        bool side=!i || i==across.count-1,front=!j || j==along.count-1;
        if ((side && front)!=!pass) continue;
        if (!placeColumn(plan,clear,{across[i],along[j]},side && !front,size,pass ? pitch*.45 : pitch*.6,layout)) ++layout.omitted;
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (!supportedRoom(s)) continue;
        for (int corner=0;corner<4;++corner) {
            Point p={corner%2 ? right(s.bounds) : s.bounds.x,corner/2 ? bottom(s.bounds) : s.bounds.y};
            int covered=0;
            for (int k=0;k<4;++k) covered+=supportedFloor(plan,{p.x+(k%2 ? .1 : -.1),p.y+(k/2 ? .1 : -.1)})>0;
            if (covered!=1) continue;
            bool held=false;
            for (int k=0;k<layout.columns.count && !held;++k) {
                Rect r=layout.columns[k].bounds;
                held=fabs(midX(r)-p.x)+fabs(midY(r)-p.y)<pitch*.5;
            }
            if (!held && !placeColumn(plan,clear,p,false,size,pitch*.45,layout)) ++layout.omitted;
        }
    }
    for (int i=0;i<across.count;++i) addBeams(plan,true,across[i]-(i==across.count-1 ? mm(115) : 0),layout);
    for (int i=0;i<along.count;++i) addBeams(plan,false,along[i]-(i==along.count-1 ? mm(115) : 0),layout);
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
    if (!b.fence) return;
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
    Records<Span,3> clear;
    clear.append()=span;
    for (int i=0;i<yard.gates.count;++i) excludeSpan(clear,yard.gates[i].x,right(yard.gates[i]));
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor || (!enclosed(s) && s.kind!=Stairs)) continue;
        Point center=edge.local({midX(s.bounds),midY(s.bounds)});
        double width=side%2 ? s.bounds.h : s.bounds.w,d=side%2 ? s.bounds.w : s.bounds.h;
        if (center.y-d*.5<mm(150)-epsilon) excludeSpan(clear,center.x-width*.5,center.x+width*.5);
    }
    for (int i=0;i<clear.count;++i)
        if (clear[i].end-clear[i].start>mm(100)) yard.walls.append()={clear[i].start,0,clear[i].end-clear[i].start,plotWallThickness};
}
