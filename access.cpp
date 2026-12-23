#include "plan.h"
#include "fittings.h"

static double intrusion(Rect a, Rect b) {
    return fmax(0,fmin(right(a),right(b))-fmax(a.x,b.x))*fmax(0,fmin(bottom(a),bottom(b))-fmax(a.y,b.y));
}

bool onLanding(const Plan &plan,const Space &stairs,Opening door) {
    int turn=roomTurn(stairs);
    StairRun run=stairRun(plan,stairs);
    double y=localPoint(stairs.bounds,door.center,turn).y;
    double clearance=door.vertical!=bool(turn%2) ? fmax(personRadius,door.width*.5+.075) : personRadius;
    return y>=run.nearY+clearance-epsilon || (!run.folded && stairs.floor && y<=run.farY-clearance+epsilon);
}

bool removableWall(const Plan &plan,const Space &a,const Space &b) {
    return enclosed(a) && enclosed(b) && opening(plan,a,b,{NoPartition}).type==NoPartition;
}

static double obstruction(const Plan &plan,const Space &room, Opening door) {
    if (room.kind==Stairs) return onLanding(plan,room,door) ? 0 : 10000;
    if (room.kind==Passage || room.kind==Custom) return 0;
    Rect r=room.bounds;
    int turn=roomTurn(room);
    Point point=localPoint(r,door.center,turn);
    double x=point.x,y=point.y;
    bool vertical=door.vertical!=bool(turn%2);
    double width=door.width+.18;
    Rect clear=vertical ? Rect{x-2,y-width/2,4,width} : Rect{x-width/2,y-2,width,4};
    constexpr double half=personRadius+.025;
    constexpr double distance=1.1+half;
    Rect route=vertical ? Rect{x-distance,y-half,2*distance,2*half} : Rect{x-half,y-distance,2*half,2*distance};
    Fittings set=roomFittings(plan,room);
    double overlap=0;
    for (int i=0;i<set.count;++i) {
        const Fitting &item=set.pieces[i];
        if (!solidArticle(item.article) && item.article!=ShowerBase) continue;
        overlap+=intrusion(clear,item.bounds);
        if (solidArticle(item.article) && overlaps(route,item.bounds)) overlap+=70;
        if (item.article==Refrigerator || item.article==Wardrobe) {
            Rect approach=vertical ? Rect{x-5,y-width/2,10,width} : Rect{x-width/2,y-5,width,10};
            overlap+=intrusion(approach,item.bounds)*.6;
        }
    }
    return overlap;
}

double clearDoorWidth(Opening door) {
    return fmax(0,door.width-(door.type==NoPartition || door.type==OpenPassage || door.type==Archway ? 0 : .11));
}

Opening opening(const Plan &plan,const Space &a,const Space &b,DoorChoice choice) {
    double x=fmax(a.bounds.x,b.bounds.x),y=fmax(a.bounds.y,b.bounds.y);
    double w=fmin(right(a.bounds),right(b.bounds))-x,h=fmin(bottom(a.bounds),bottom(b.bounds))-y;
    bool vertical=fabs(w)<epsilon;
    if ((vertical ? h : w)<2-epsilon || (!vertical && fabs(h)>epsilon)) return {};
    Rect left=clearInside(plan,a),rightRoom=clearInside(plan,b);
    double first=vertical ? fmax(left.y,rightRoom.y) : fmax(left.x,rightRoom.x);
    double last=vertical ? fmin(bottom(left),bottom(rightRoom)) : fmin(right(left),right(rightRoom));
    if (last-first<mm(600)-epsilon) return {};
    if (choice.type==NoPartition) {
        const Space *stairs=a.kind==Stairs ? &a : b.kind==Stairs ? &b : nullptr;
        double center=(first+last)*.5;
        Opening open={{vertical ? x : center,vertical ? center : y},last-first,vertical,FrontSide,NoPartition};
        if (!stairs || (vertical==bool(roomTurn(*stairs)%2) && onLanding(plan,*stairs,open))) return open;
        choice.type=OpenPassage;
    }
    double length=vertical ? h : w,width=fmin(3,length*.72);
    if (choice.width) width=fmin(choice.width/3048.,length-.4);
    width=fmin(width,last-first);
    double margin=width*.5+fmin(.36,(length-width)*.5);
    const Space *stairs=a.kind==Stairs ? &a : b.kind==Stairs ? &b : nullptr;
    double origin=vertical ? y : x;
    if (stairs && vertical!=bool(roomTurn(*stairs)%2)) {
        StairRun run=stairRun(plan,*stairs);
        int turn=roomTurn(*stairs);
        double start=localPoint(stairs->bounds,{x,y},turn).y;
        bool forward=turn==0 || turn==3;
        double near=origin+(run.nearY-start)*(forward ? 1 : -1);
        double far=origin+(run.farY-start)*(forward ? 1 : -1);
        double nearWidth=forward ? last-fmax(first,near+.075) : fmin(last,near-.075)-first;
        double farWidth=forward ? fmin(last,far-.075)-first : last-fmax(first,far+.075);
        bool upper=!run.folded && stairs->floor && farWidth>=(choice.width ? width : mm(600))-epsilon;
        if (!choice.width) width=fmin(width,upper ? farWidth : nearWidth);
        if (width<mm(600)-epsilon) return {};
        if (choice.position<0) {
            if (upper) {
                if (forward) last=fmin(last,far-.075);
                else first=fmax(first,far+.075);
            } else {
                if (forward) first=fmax(first,near+.075);
                else last=fmin(last,near-.075);
            }
            if (last-first<width-epsilon) return {};
        }
        margin=width*.5+fmin(.2,(length-width)*.5);
    }
    double low=fmax(margin,first-origin+width*.5);
    double high=fmin(length-margin,last-origin-width*.5);
    if (high<low) {
        low=first-origin+width*.5;
        high=last-origin-width*.5;
    }
    if (choice.position>=0) {
        double t=low+(high-low)*choice.position*.001;
        Opening placed={{x+(vertical ? 0 : t),y+(vertical ? t : 0)},width,vertical,FrontSide,choice.type};
        return stairs && !onLanding(plan,*stairs,placed) ? Opening{} : placed;
    }
    double locations[]={vertical ? high : low,(high+low)*.5,vertical ? low : high,
                        low+.25*(high-low),low+.75*(high-low)};
    Opening best={};
    double cost=1e9;
    for (double t:locations) {
        Opening trial={{x+(vertical ? 0 : t),y+(vertical ? t : 0)},width,vertical,FrontSide,choice.type};
        double value=obstruction(plan,a,trial)+obstruction(plan,b,trial);
        if (value<cost) {cost=value;best=trial;}
        if (cost<epsilon) break;
    }
    if (stairs && !onLanding(plan,*stairs,best)) return {};
    return best;
}

void setSurrounding(Plot &plot, Side side, Surrounding setting) {
    plot.sides[side]=setting;
    if (plot.sides[plot.mainRoad]==Road) return;
    for (int i=0;i<4;++i) {
        if (plot.sides[i]!=Road) continue;
        plot.mainRoad=(Side)i;
        return;
    }
}

void moveRoad(Plot &plot, Side from, Side to) {
    if (from==to || plot.sides[from]!=Road) return;
    if (plot.sides[to]!=Road) {
        Boundary &source=plot.surroundings[from],&target=plot.surroundings[to];
        auto exchange=[](auto &a,auto &b){auto saved=a;a=b;b=saved;};
        exchange(source,target);
        exchange(source.plotMinimum,target.plotMinimum);
        exchange(source.estimatedMinimum,target.estimatedMinimum);
        exchange(source.closedEdge,target.closedEdge);
        exchange(source.surface,target.surface);
        exchange(source.fence,target.fence);
        exchange(source.tankPosition,target.tankPosition);
        exchange(source.overhangMM,target.overhangMM);
    }
    plot.sides[from]=plot.sides[to]==Road ? OpenLand : plot.sides[to];
    plot.sides[to]=Road;
    if (plot.mainRoad==from) plot.mainRoad=to;
}

Rect entryPath(const Plot &plot, Opening entry) {
    Point p=entry.center;
    double w=entry.width;
    double d=depth(plot);
    if (entry.side==BackSide) return {p.x-w/2,0,w,p.y};
    if (entry.side==FrontSide) return {p.x-w/2,p.y,w,fmax(0,d-p.y)};
    double inset=plot.shape==Taper ? plot.width*plot.cutWidth*.5*(1-p.y/d) : 0;
    if (entry.side==LeftSide) return {inset,p.y-w/2,fmax(0,p.x-inset),w};
    return {p.x,p.y-w/2,fmax(0,plot.width-inset-p.x),w};
}

static bool clearToRoad(const Plan &plan, Rect path, Side side) {
    if (path.h<epsilon || path.w<epsilon) return true;
    if (plan.plot.shape==Corner) {
        Rect r=inset(path,epsilon);
        if (!onPlot(plan.plot,{r.x,r.y},false) || !onPlot(plan.plot,{right(r),r.y},false) ||
            !onPlot(plan.plot,{right(r),bottom(r)},false) || !onPlot(plan.plot,{r.x,bottom(r)},false)) return false;
    }
    double gap=side==BackSide ? plan.plot.back : side==RightSide ? plan.plot.right :
               side==FrontSide ? plan.plot.front : plan.plot.left;
    if ((side%2 ? path.w : path.h)<=gap+epsilon) return true;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor==0 && overlaps(s.bounds,path)) return false;
    }
    return true;
}

static Opening exitToRoad(Rect r, Side side, double along, double width) {
    if (side%2) return {{side==RightSide ? right(r) : r.x,along},width,true,side};
    return {{along,side==FrontSide ? bottom(r) : r.y},width,false,side};
}

bool gardenWalk(const Plan &plan,const Space &garden,Opening gate,Rect path[2]) {
    Fittings items=roomFittings(plan,garden);
    for (int i=0;i<plan.links.count;++i) {
        const Link &link=plan.links[i];
        if (link.a!=garden.id && link.b!=garden.id) continue;
        const Space &room=plan.spaces[findSpace(plan,link.a==garden.id ? link.b : link.a)];
        if (room.floor || (room.kind!=Passage && room.kind!=Hall && room.kind!=Stairs)) continue;
        Opening door=opening(plan,garden,room,link.door);
        if (door.vertical==gate.vertical || clearDoorWidth(door)<2 || obstruction(plan,room,door)>=70) continue;
        Point a=gate.center,b=door.center;
        double half=fmin(1.45,clearDoorWidth(door)*.5);
        Point corner=gate.vertical ? Point{b.x,a.y} : Point{a.x,b.y};
        Point start=gate.vertical ? a : b,end=gate.vertical ? b : a;
        path[0]={fmin(start.x,corner.x-half),corner.y-half,fabs(start.x-corner.x)+half,2*half};
        path[1]={corner.x-half,fmin(end.y,corner.y+half),2*half,fabs(end.y-corner.y)-half};
        if (path[1].h<0 || !contains(inset(garden.bounds,-epsilon),{path[0].x,path[0].y}) ||
            !contains(inset(garden.bounds,-epsilon),{right(path[0]),bottom(path[0])})) continue;
        bool clear=true;
        for (int j=0;j<items.count;++j) {
            const Fitting &item=items.pieces[j];
            if (!solidArticle(item.article)) continue;
            Rect r=turnBounds(garden.bounds,item.bounds,roomTurn(garden));
            if (item.article==ShadeTree || item.article==FruitTree) r=inset(r,r.w*.448);
            if (overlaps(r,inset(path[0],half-personRadius)) || overlaps(r,inset(path[1],half-personRadius))) {
                clear=false;
                break;
            }
        }
        if (clear) return true;
    }
    return false;
}

Rect driveway(const Plan &plan, const Space &parking, Side *road) {
    if (parking.floor || parking.kind!=Parking || !carFits(parking.bounds)) return {};
    Rect r=parking.bounds;
    for (int i=0;i<4;++i) {
        Side side=(Side)((i+plan.plot.mainRoad)%4);
        if (plan.plot.sides[side]!=Road) continue;
        double width=side%2 ? r.h : r.w;
        double center=side%2 ? midY(r) : midX(r);
        Rect path=entryPath(plan.plot,exitToRoad(r,side,center,width));
        if (!clearToRoad(plan,path,side)) continue;
        if (road) *road=side;
        return path;
    }
    return {};
}

Span entranceSpan(const Plan &plan,const Space &room,Side side) {
    Rect r=room.bounds;
    double origin=side%2 ? r.y : r.x;
    double length=side%2 ? r.h : r.w;
    Rect clear=clearInside(plan,room);
    Span span=side%2 ? Span{clear.y,bottom(clear)} : Span{clear.x,right(clear)};
    if (room.kind!=Stairs) return span;
    int turn=roomTurn(room);
    if (turn%2==side%2) return (turn+2)%4==side ? span : Span{};
    double limit=stairRun(plan,room).nearY+.075;
    if (turn==0 || turn==3) span.start=fmax(span.start,origin+limit);
    else span.end=fmin(span.end,origin+length-limit);
    return span;
}

int entrancePosition(const Plan &plan,const Space &room,Opening door) {
    Span span=entranceSpan(plan,room,door.side);
    double travel=span.end-span.start-door.width;
    if (travel<epsilon) return 500;
    double offset=(door.vertical ? door.center.y : door.center.x)-span.start-door.width*.5;
    return (int)round(limit(offset/travel,0,1)*1000);
}

int placedEntrance(const Plan &plan,const Entrance &choice,Opening &out) {
    int index=findSpace(plan,choice.room);
    if (index<0) return 0;
    const Space &room=plan.spaces[index];
    Side side=choice.side;
    if (room.floor || !enclosed(room) || adjoiningWall(plan.plot,room,side) || (flat(plan.plot) && plan.plot.sides[side]!=Road)) return 0;
    Rect r=room.bounds;
    Span span=entranceSpan(plan,room,side);
    double available=span.end-span.start;
    double width=fmin(choice.width ? choice.width/3048. : fmin(3.3,(side%2 ? r.h : r.w)*.82),available);
    if (width<mm(600)-epsilon) return 0;
    double start=span.start+width*.5;
    Opening door=exitToRoad(r,side,start+(available-width)*choice.position*.001,width);
    if (!clearToRoad(plan,entryPath(plan.plot,door),side) || (room.kind==Stairs && !onLanding(plan,room,door))) return 0;
    out=door;
    return room.id;
}

int frontEntry(const Plan &plan, Opening &out) {
    if (plan.entrance.mode==RemovedEntrance) return 0;
    if (plan.entrance.mode==PlacedEntrance) return placedEntrance(plan,plan.entrance,out);
    return automaticEntry(plan,out);
}

int automaticEntry(const Plan &plan,Opening &out) {
    for (int j=0;j<4;++j) {
        Side side=(Side)((j+plan.plot.mainRoad)%4);
        if (plan.plot.sides[side]!=Road) continue;
        int id=0;
        bool missedLanding=false;
        double best=-1e9;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            Rect r=s.bounds;
            double span=side%2 ? r.h : r.w;
            if (s.floor || span<2.8) continue;
            if (s.kind!=Passage && s.kind!=Hall && s.kind!=Stairs && s.kind!=Dining) continue;
            double preference=s.kind==Hall ? 4 : s.kind==Passage ? 3 : s.kind==Stairs ? 2 : 1;
            Span allowed=entranceSpan(plan,s,side);
            double width=fmin(allowed.end-allowed.start,fmin(3.3,span*.82));
            if (width<mm(600)) {if (s.kind==Stairs) missedLanding=true;continue;}
            double center=(allowed.start+allowed.end)*.5;
            double offset=(allowed.end-allowed.start-width)*.5;
            double options[]={center,center-offset,center+offset};
            for (double along:options) {
                Opening door=exitToRoad(r,side,along,width);
                Rect path=entryPath(plan.plot,door);
                if (!clearToRoad(plan,path,side)) continue;
                if (s.kind==Stairs && !onLanding(plan,s,door)) {missedLanding=true;continue;}
                double length=door.vertical ? path.w : path.h;
                double score=preference-obstruction(plan,s,door)-.05*fabs(along-center)/span-length*.06;
                if (along==center && (s.kind==Hall || s.kind==Dining) && offset<mm(450)+.92) score-=.12;
                if (score>best) {best=score;out=door;id=s.id;}
            }
        }
        if (id) return id;
        if (!missedLanding) continue;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &stairs=plan.spaces[i];
            if (stairs.kind!=Stairs || stairs.floor) continue;
            Entrance fit={PlacedEntrance,stairs.id,side,500,0,TimberEntrance};
            if (placedEntrance(plan,fit,out)) return stairs.id;
        }
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor || s.kind!=Garden) continue;
            Rect r=s.bounds;
            double span=side%2 ? r.h : r.w;
            if (span<3.3) continue;
            double center=side%2 ? midY(r) : midX(r);
            double offset=(span-3.3)*.4;
            double options[]={center,center-offset,center+offset};
            for (double along:options) {
                Opening gate=exitToRoad(r,side,along,3.3);
                Rect path[2];
                if (!clearToRoad(plan,entryPath(plan.plot,gate),side) || !gardenWalk(plan,s,gate,path)) continue;
                out=gate;
                return s.id;
            }
        }
    }
    return 0;
}

static void alignLandings(Plan &plan,int index) {
    int lower;
    while ((lower=linkedFlight(plan,plan.spaces[index],-1))>=0) index=lower;
    const Space &bottom=plan.spaces[index];
    Records<int,4> stack;
    for (int i=index;i>=0;i=linkedFlight(plan,plan.spaces[i],1)) stack.append()=i;
    if (stack.count>1) {
        double best=-1;
        int turn=roomTurn(bottom);
        for (int t=0;t<4;++t) {
            int candidate=(roomTurn(bottom)+t)%4;
            double score=0;
            for (int j=0;j<stack.count;++j) {
                Space stair=plan.spaces[stack[j]];
                stair.turns=candidate;
                int access=0;
                for (int k=0;k<plan.links.count;++k) {
                    const Link &link=plan.links[k];
                    if (link.a!=stair.id && link.b!=stair.id) continue;
                    const Space &room=plan.spaces[findSpace(plan,link.a==stair.id ? link.b : link.a)];
                    if (room.floor!=stair.floor) continue;
                    Opening door=opening(plan,stair,room,link.door);
                    if (!door.width || obstruction(plan,room,door)>=70) continue;
                    bool hall=room.kind==Hall || room.kind==Passage;
                    if (!link.automatic) score+=10;
                    if (hall || !access) access=hall ? 4 : 1;
                }
                score+=access+fmin(stairRun(plan,stair).tread,mm(260));
            }
            if (score>best) {turn=candidate;best=score;}
        }
        for (int j=0;j<stack.count;++j) plan.spaces[stack[j]].turns=turn;
    }
    for (int i=plan.links.count-1;i>=0;--i) {
        Link link=plan.links[i];
        if (!link.automatic || !(link.door==DoorChoice{})) continue;
        const Space &a=plan.spaces[findSpace(plan,link.a)],&b=plan.spaces[findSpace(plan,link.b)];
        if (a.floor!=b.floor || (a.kind!=Stairs && b.kind!=Stairs)) continue;
        const Space &stair=a.kind==Stairs ? a : b;
        int level=stair.floor-bottom.floor;
        if (level<0 || level>=stack.count || plan.spaces[stack[level]].id!=stair.id) continue;
        const Space &room=a.kind==Stairs ? b : a;
        if (room.kind==Hall || room.kind==Passage) continue;
        for (int j=0;j<plan.spaces.count;++j) {
            const Space &hall=plan.spaces[j];
            if (a.floor!=hall.floor || (hall.kind!=Hall && hall.kind!=Passage)) continue;
            int first=linkIndex(plan,hall.id,a.id),second=linkIndex(plan,hall.id,b.id);
            if (first<0 || second<0 || !opening(plan,hall,a,plan.links[first].door).width ||
                !opening(plan,hall,b,plan.links[second].door).width) continue;
            plan.links[i]=plan.links[--plan.links.count];
            break;
        }
    }
}

void restoreAutomaticLandings(Plan &plan) {
    if (plan.floors<2) return;
    for (int i=0;i<plan.links.count;++i) {
        const Link &link=plan.links[i];
        int index=findSpace(plan,link.a);
        const Space &a=plan.spaces[index];
        if (a.kind!=Stairs) continue;
        const Space &b=plan.spaces[findSpace(plan,link.b)];
        if (!matchingStairs(a,b) || roomTurn(a)==roomTurn(b)) continue;
        bool manual=false;
        for (int j=0;j<plan.links.count;++j) {
            const Link &other=plan.links[j];
            if (other.automatic && other.door==DoorChoice{}) continue;
            const Space &from=plan.spaces[findSpace(plan,other.a)];
            const Space &to=plan.spaces[findSpace(plan,other.b)];
            if (from.floor!=to.floor) continue;
            if ((from.kind==Stairs && sameBounds(from.bounds,a.bounds)) ||
                (to.kind==Stairs && sameBounds(to.bounds,a.bounds))) {manual=true;break;}
        }
        if (manual) continue;
        Plan repaired;
        if (b.floor<a.floor) index=findSpace(plan,b.id);
        if (improveStairs(repaired,plan,index,MisplacedLanding)) {
            plan=repaired;
            i=-1;
        }
    }
}

bool streetAccess(const Plan &plan,int requiredSide) {
    Opening entry;
    if (requiredSide>=0) {
        if (!automaticEntry(plan,entry) || entry.side!=requiredSide) return false;
    } else if (!frontEntry(plan,entry) || plan.plot.sides[entry.side]!=Road) return false;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (!s.floor && s.kind==Parking && !hasDriveway(plan,s)) return false;
    }
    return true;
}

void orientFurniture(Plan &plan, int floor, int id) {
    Opening entry={};
    int entrance=floor==0 ? frontEntry(plan,entry) : 0;
    for (int i=0;i<plan.spaces.count;++i) {
        Space &room=plan.spaces[i];
        if (room.floor!=floor || (id && room.id!=id) || room.decor.count || room.decor.layout==Individual || room.kind==Stairs ||
            room.kind==Passage || room.kind==Custom || room.kind==Parking || room.kind==Garden || room.kind==Terrace || room.kind==Cutout) continue;
        int first=room.turns,choice=first;
        double best=1e9;
        for (int t=0;t<4;++t) {
            room.turns=(first+t)%4;
            double cost=entrance==room.id ? obstruction(plan,room,entry) : 0;
            for (int j=0;j<plan.links.count;++j) {
                const Link &link=plan.links[j];
                if (link.a!=room.id && link.b!=room.id) continue;
                const Space &other=plan.spaces[findSpace(plan,link.a==room.id ? link.b : link.a)];
                if (other.floor!=floor) continue;
                Opening door=opening(plan,room,other,link.door);
                if (door.width>0) cost+=obstruction(plan,room,door)+obstruction(plan,other,door);
            }
            if (cost>=best) continue;
            if (furnitureWarning(plan,room)) cost+=100;
            if (room.kind==Bath && roomFittings(plan,room).layout==WetRoom) cost+=2;
            if (room.kind==Bedroom || room.kind==Kitchen || room.kind==Office || room.kind==Hall) {
                RoomWall sides[4];
                roomWalls(plan,room,entrance==room.id ? &entry : nullptr,sides,false);
                bool window=false;
                for (const RoomWall &side:sides) if (side.window.width) window=true;
                if (!window) cost+=8;
            }
            if (cost<best) {best=cost;choice=room.turns;}
            if (best<epsilon) break;
        }
        room.turns=choice;
    }
}

static bool exterior(const Plot &p,const Space &s) {
    return s.kind==Parking || s.kind==Garden || s.kind==Cutout || (s.wallFree && !flat(p) && !s.floor && s.kind!=Stairs);
}

static int doorPriority(Kind kind) {
    switch (kind) {
        case Hall: case Passage: return 4;
        case Dining: case Stairs: return 3;
        case Kitchen: case Office: case Utility: case Custom: case Gym: return 2;
        case Bath: return 0;
        default: return 1;
    }
}

static int openGroundRoute(const Plan &plan) {
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor || enclosed(s) || s.kind==Stairs || s.kind==Cutout) continue;
        for (int side=0;side<4;++side) {
            if (plan.plot.sides[side]!=Road) continue;
            double start=side%2 ? s.bounds.y : s.bounds.x,length=side%2 ? s.bounds.h : s.bounds.w;
            if (length<3) continue;
            for (int step=0;step<=4;++step) {
                Opening way=exitToRoad(s.bounds,(Side)side,start+1.5+(length-3)*step*.25,3);
                if (clearToRoad(plan,entryPath(plan.plot,way),(Side)side)) return s.id;
            }
        }
    }
    return 0;
}

void inspectPlan(const Plan &plan, PlanReview &review,bool openGround) {
    review.entry={};
    review.doorCount=review.stairCount=review.count=0;
    review.reached.clear(plan.spaces.count);
    review.concerns.count=0;
    review.concerns.reserve(2*plan.spaces.count+plan.floors+1);
    review.entrance=frontEntry(plan,review.entry);
    Records<int> group(plan.spaces.count);
    int highest=0,first=-1;
    Records<bool> stairs;
    stairs.clear(plan.floors);
    for (int i=0;i<plan.spaces.count;++i) {
        group[i]=i;
        const Space &s=plan.spaces[i];
        if (s.floor>highest) highest=s.floor;
        if (!s.floor && !exterior(plan.plot,s) && (first<0 || s.kind==Hall)) first=i;
    }
    for (int i=0;i<plan.links.count;++i) {
        Link link=plan.links[i];
        int a=findSpace(plan,link.a),b=findSpace(plan,link.b);
        const Space &from=plan.spaces[a], &to=plan.spaces[b];
        if (from.floor==to.floor) {
            if (!opening(plan,from,to,link.door).width) continue;
            if (enclosed(from) || enclosed(to)) ++review.doorCount;
        } else {
            if (!matchingStairs(from,to)) continue;
            stairs[from.floor<to.floor ? from.floor : to.floor]=true;
            ++review.stairCount;
        }
        int previous=group[b];
        if (previous!=group[a])
            for (int j=0;j<plan.spaces.count;++j) if (group[j]==previous) group[j]=group[a];
    }
    for (int i=0;i<highest;++i)
        if (!stairs[i]) review.concerns[review.count++]={NoStairs,i+1,-1,-1};
    int start=review.entrance;
    if (openGround && !start && first>=0) {
        int open=openGroundRoute(plan);
        for (int i=0;open && !start && i<plan.spaces.count;++i)
            if (!plan.spaces[i].floor && !exterior(plan.plot,plan.spaces[i]) && group[i]==group[findSpace(plan,open)]) start=open;
    }
    if (first>=0 && (!start || (review.entrance && plan.plot.sides[review.entry.side]!=Road)))
        review.concerns[review.count++]={NoEntrance,0,first,-1};
    if (start) {
        int entryGroup=group[findSpace(plan,start)];
        for (int i=0;i<plan.spaces.count;++i) review.reached[i]=group[i]==entryGroup;
        int lastFloor=0;
        while (lastFloor<highest && stairs[lastFloor]) ++lastFloor;
        Records<int> concerns,scores;
        concerns.clear(plan.spaces.count);
        scores.clear(plan.spaces.count);
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (review.reached[i] || s.floor>lastFloor || exterior(plan.plot,s)) continue;
            int &note=concerns[group[i]];
            if (!note) {
                review.concerns[review.count++]={NoDoor,s.floor,i,-1};
                note=review.count;
            }
            int &best=scores[group[i]];
            for (int k=0;k<plan.spaces.count;++k) {
                const Space &other=plan.spaces[k];
                if (other.floor!=s.floor || !review.reached[k] || other.kind==Bath) continue;
                int priority=doorPriority(other.kind)*5+doorPriority(s.kind);
                if (priority<=best || !opening(plan,s,other).width) continue;
                review.concerns[note-1]={NoDoor,s.floor,i,k};
                best=priority;
            }
        }
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (furnitureWarning(plan,s)) review.concerns[review.count++]={SmallSpace,s.floor,i,-1};
        else if (s.kind==Parking && !s.floor && !hasDriveway(plan,s))
            review.concerns[review.count++]={NoDriveway,0,i,-1};
    }
    review.concerns.count=review.count;
}
static Rect passageZone(const Space &s,Opening door,double offset) {
    int turn=roomTurn(s);
    if (door.vertical) door.center.y+=offset;
    else door.center.x+=offset;
    Point p=localPoint(s.bounds,door.center,turn);
    double across=personRadius+.012,along=personRadius+1.08;
    bool vertical=door.vertical!=bool(turn%2);
    double x=vertical ? along : across,y=vertical ? across : along;
    return {p.x-x,p.y-y,2*x,2*y};
}

static int obstacle(const Space &room,const Fittings &set,Opening door,double *clearance) {
    double width=clearDoorWidth(door);
    int turn=roomTurn(room);
    Point center=localPoint(room.bounds,door.center,turn);
    bool vertical=door.vertical!=bool(turn%2);
    double across=vertical ? center.y : center.x;
    double along=vertical ? center.x : center.y;
    Span opening={across-width*.5,across+width*.5};
    Records<Span,3> spans;
    spans.append()=opening;
    int hit=-1;
    for (int i=0;i<set.count && spans.count;++i) {
        const Fitting &piece=set.pieces[i];
        if (!solidArticle(piece.article)) continue;
        Rect b=piece.bounds;
        if (piece.article==ShadeTree || piece.article==FruitTree) b=inset(b,b.w*.448);
        if (vertical) b={b.y,b.x,b.h,b.w};
        if (right(b)<=opening.start || b.x>=opening.end) continue;
        if (fmax(b.y-along,along-bottom(b))>=personRadius+1.08) continue;
        excludeSpan(spans,b.x,right(b));
        if (hit<0) hit=i;
    }
    if (hit<0) return -1;
    double widest=0;
    for (int i=0;i<spans.count;++i) widest=fmax(widest,spans[i].end-spans[i].start);
    bool narrow=clearance && enclosed(room) && widest<mm(900) && width-widest>=mm(100);
    if (!narrow && widest>=2*(personRadius+.012)) return -1;
    if (clearance) *clearance=widest;
    return hit;
}

bool clearOpening(const Plan &plan,const Space &room,Opening door) {
    double clearance;
    return obstacle(room,roomFittings(plan,room),door,&clearance)<0;
}

static int roomObstacle(const Plan &plan,const Space &room,Opening &door,const Fittings &set,double *clearance) {
    if (room.kind==Stairs) return -1;
    if (!set.count) return -1;
    if (!room.floor && (room.kind==Hall || room.kind==Dining || plan.entrance.room==room.id) && frontEntry(plan,door)==room.id) {
        int hit=obstacle(room,set,door,clearance);
        if (hit>=0) return hit;
    }
    for (int i=0;i<plan.links.count;++i) {
        Link link=plan.links[i];
        if (link.a!=room.id && link.b!=room.id) continue;
        const Space &other=plan.spaces[findSpace(plan,link.a==room.id ? link.b : link.a)];
        if (room.floor!=other.floor || (!enclosed(room) && !enclosed(other))) continue;
        door=opening(plan,room,other,link.door);
        if (door.width<epsilon) continue;
        int hit=obstacle(room,set,door,clearance);
        if (hit>=0) return hit;
    }
    return -1;
}

int blockingPiece(const Plan &plan,const Space &room,Opening &door,double *clearance) {
    return roomObstacle(plan,room,door,roomFittings(plan,room),clearance);
}

void inspectAccess(const Plan &plan,PlanReview &review) {
    inspectPlan(plan,review,true);
    for (int side=0;side<4;++side)
        if (shortSetback(plan.plot,side)) review.concerns.append()={ShortSetback,0,-1,-1,(Side)side};
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (plan.plot.setbackMode==WarnSetbacks && setbackConflict(plan,s))
            review.concerns.append()={OutsideSetback,s.floor,i,-1};
        if (s.kind==Stairs) {
            int above=linkedFlight(plan,s,1);
            bool missing=above>=0 && roomTurn(s)!=roomTurn(plan.spaces[above]);
            for (int j=0;!missing && j<plan.links.count;++j) {
                const Link &link=plan.links[j];
                if (link.a!=s.id && link.b!=s.id) continue;
                const Space &other=plan.spaces[findSpace(plan,link.a==s.id ? link.b : link.a)];
                if (s.floor==other.floor && !opening(plan,s,other,link.door).width) missing=true;
            }
            if (missing) review.concerns.append()={MisplacedLanding,s.floor,i,-1};
            else if (linkedFlight(plan,s,-1)<0 && stairRun(plan,s).tread<mm(250)-epsilon)
                review.concerns.append()={ShortTread,s.floor,i,-1};
            continue;
        }
        Opening door={};
        double clearance=0;
        Fittings set=roomFittings(plan,s);
        int item=roomObstacle(plan,s,door,set,&clearance);
        if (item<0) continue;
        review.concerns.append()={BlockedDoor,s.floor,i,-1,door.side,clearance,door.center,set.pieces[item].article};
    }
    if (plan.plot.setbackMode!=IgnoreSetbacks && exceededLimit(plan)) review.concerns.append()={OverLimit,0,-1,-1};
    review.count=review.concerns.count;
}

bool clearDoorway(Plan &plan,int index,bool checkWidth) {
    Space &room=plan.spaces[index];
    Space original=room;
    Opening door;
    double width=0;
    double *clearance=checkWidth ? &width : nullptr;
    int item=blockingPiece(plan,room,door,clearance);
    if (item<0) return false;
    if (movableRoom(room.kind)) {
        room.turns=roomTurn(room);
        double w=room.turns%2 ? room.bounds.h : room.bounds.w;
        double d=room.turns%2 ? room.bounds.w : room.bounds.h;
        Fittings set=roomFittings(plan,room);
        bool changed[pieceLimit]={};
        while (item>=0 && !changed[item]) {
            Fitting piece=set.pieces[item];
            Point center={midX(piece.bounds),midY(piece.bounds)};
            Point point=localPoint(room.bounds,door.center,room.turns);
            double radius=door.width*.5+.13;
            bool vertical=door.vertical!=bool(room.turns%2);
            Rect zone=vertical ? Rect{point.x-3.1,point.y-radius,6.2,radius*2} :
                                 Rect{point.x-radius,point.y-3.1,radius*2,6.2};
            bool moved=false;
            if ((piece.article==SmallSofa || piece.article==LargeSofa) && vertical!=bool(piece.turn%2)) {
                Point opposite=vertical ? Point{center.x,d-center.y} : Point{w-center.x,center.y};
                moved=placeFurniture(set,item,piece.article,(piece.turn+2)%4,opposite,w,d,true,&zone);
            }
            if (piece.article==Wardrobe || piece.article==Bookcase || piece.article==MediaUnit) {
                Rect alongWall=vertical ? Rect{0,zone.y,w,zone.h} : Rect{zone.x,0,zone.w,d};
                moved=placeFurniture(set,item,piece.article,piece.turn,center,w,d,true,&alongWall);
            }
            if (!moved && !placeFurniture(set,item,piece.article,piece.turn,center,w,d,true,&zone)) {
                zone=passageZone(room,door,0);
                if (!placeFurniture(set,item,piece.article,piece.turn,center,w,d,true,&zone)) break;
            }
            storeFurniture(room.decor,set,w,d);
            changed[item]=true;
            item=blockingPiece(plan,room,door,clearance);
        }
        if (item<0 && furnitureFits(plan,room)) return true;
        room=original;
    }
    for (int i=1;i<=3;++i) {
        room.turns=(original.turns+i)%4;
        if (!furnitureFits(plan,room)) continue;
        if (blockingPiece(plan,room,door,clearance)<0) return true;
    }
    if (room.kind==Kitchen && room.decor.layout==Automatic && !room.decor.count) {
        const Configuration layouts[]={CornerKitchen,OneWall};
        for (Configuration layout:layouts) {
            if (!configurationFits(layout,room.bounds)) continue;
            room.decor.layout=layout;
            for (int i=0;i<4;++i) {
                room.turns=(original.turns+i)%4;
                if (roomTurn(room)==room.turns && blockingPiece(plan,room,door,clearance)<0) return true;
            }
        }
    }
    room=original;
    return false;
}

static bool refitSeating(const Plan &plan,Space &room,Rect seating) {
    if (room.decor.layout!=Individual) return true;
    int turn=roomTurn(room);
    double w=turn%2 ? seating.h : seating.w,d=turn%2 ? seating.w : seating.h;
    Fittings set=roomFittings(plan,room);
    int total=set.count;
    for (int i=0;i<total;++i) {
        set.count=i+1;
        Fitting piece=set.pieces[i];
        Rect r=piece.bounds;
        if (!fitsFurniture(set,i,r,w,d) &&
            !placeFurniture(set,i,piece.article,piece.turn,{midX(r),midY(r)},w,d,true)) return false;
    }
    Point center=localPoint(room.bounds,{midX(seating),midY(seating)},turn);
    for (int i=0;i<total;++i) {
        set.pieces[i].bounds.x+=center.x-w*.5;
        set.pieces[i].bounds.y+=center.y-d*.5;
    }
    w=turn%2 ? room.bounds.h : room.bounds.w;
    d=turn%2 ? room.bounds.w : room.bounds.h;
    set.clear=localInterior(plan,room);
    storeFurniture(room.decor,set,w,d);
    return furnitureFits(plan,room);
}

const Space *keepDoorsClear(Plan &plan,const Plan &before) {
    updateConnections(plan);
    const Space *changed=nullptr;
    for (int i=0;i<plan.spaces.count;++i) {
        Space &room=plan.spaces[i];
        const Space &old=before.spaces[i];
        Opening door;
        double width;
        if (room.kind==Stairs || room.decor.count || room.decor.layout==Individual) continue;
        if (blockingPiece(plan,room,door,&width)<0 || blockingPiece(before,old,door,&width)>=0) continue;
        const int turns[]={2,1,3};
        const Space original=room;
        bool clear=false;
        for (int turn:turns) {
            room.turns=(original.turns+turn)%4;
            clear=roomTurn(room)==room.turns && !furnitureWarning(plan,room) && blockingPiece(plan,room,door,&width)<0;
            if (clear) break;
        }
        if (clear) {changed=&room;continue;}
        room=original;
        if (room.kind!=Kitchen || !clearDoorway(plan,i,true)) continue;
        if (furnitureWarning(plan,room) && !furnitureWarning(before,old)) room=original;
        else changed=&room;
    }
    return changed;
}

bool refitFurniture(Plan &plan,int index) {
    Space &room=plan.spaces[index];
    if (room.decor.layout!=Individual || furnitureFits(plan,room)) return false;
    Decor original=room.decor;
    if (!refitSeating(plan,room,room.bounds)) {
        room.decor=original;
        return false;
    }
    clearDoorway(plan,index,true);
    return true;
}

static bool fitStairPassage(Plan &plan,int index,bool left) {
    const Plot &plot=plan.plot;
    Side side=plot.mainRoad;
    Rect site=layout(plot);
    int turn=(side+2)%4;
    double width=turn%2 ? site.h : site.w,depth=turn%2 ? site.w : site.h;
    constexpr double stairDepth=12.5;
    if (width<9.75 || width>13 || depth<stairDepth || plan.spaces[index].floor || plot.sides[side]!=Road) return false;
    double stairWidth=fmin(7.5,width-3.5);
    double start=depth-stairDepth;
    Rect stairs=turnBounds(site,{left ? 0 : width-stairWidth,start,stairWidth,stairDepth},turn);
    Rect path=turnBounds(site,{left ? stairWidth : 0,start,width-stairWidth,stairDepth},turn);
    while (index>=0) {
        int next=linkedFlight(plan,plan.spaces[index],1);
        Space &flight=plan.spaces[index];
        int floor=flight.floor,id=flight.id;
        int hall=-1,kitchen=-1,bath=-1;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor!=floor || i==index) continue;
            int *slot=s.kind==Hall ? &hall : s.kind==Kitchen ? &kitchen : s.kind==Bath ? &bath : nullptr;
            if (!slot || *slot>=0) return false;
            *slot=i;
        }
        flight.bounds=stairs;
        flight.turns=turn;
        index=next;
        if (hall<0 && kitchen<0 && bath<0) continue;
        if (hall<0) return false;
        double available=start-9.5-(kitchen<0 ? 0 : 8.5)-(bath<0 ? 0 : 5);
        if (available<0) return false;
        double y=0;
        if (bath>=0) {
            Space &s=plan.spaces[bath];
            double d=limit(turn%2 ? s.bounds.w : s.bounds.h,5,5+available);
            s.bounds=turnBounds(site,{0,0,width,d},turn);
            y=d;available-=d-5;
        }
        if (kitchen>=0) {
            Space &s=plan.spaces[kitchen];
            double d=limit(turn%2 ? s.bounds.w : s.bounds.h,8.5,8.5+available);
            s.bounds=turnBounds(site,{0,y,width,d},turn);
            y+=d;
        }
        plan.spaces[hall].bounds=turnBounds(site,{0,y,width,start-y},turn);
        Rect seating=turnBounds(site,{left ? 0 : width-stairWidth,y,stairWidth,start-y},turn);
        if (!refitSeating(plan,plan.spaces[hall],seating)) return false;
        int room=plan.spaces[hall].id;
        int link=linkIndex(plan,id,room);
        if (link>=0) {
            if (!plan.links[link].automatic || !(plan.links[link].door==DoorChoice{})) return false;
            toggleLink(plan,id,room);
        }
        int passage=addSpace(plan,floor,Passage,path);
        if (!passage || !toggleLink(plan,passage,id,true) || !toggleLink(plan,passage,room,true)) return false;
        matchHomeStyle(plan,passage);
        orientFurniture(plan,floor);
        if (kitchen>=0) clearDoorway(plan,kitchen,true);
    }
    return true;
}

bool improveStairs(Plan &plan,const Plan &before,int index,Problem problem) {
    const Space &stairs=before.spaces[index];
    PlanReview original,after;
    inspectAccess(before,original);
    Plan trial=before;
    auto accept=[&](){
        inspectAccess(trial,after);
        for (int i=0;i<after.count;++i) {
            const Concern &issue=after.concerns[i];
            if (issue.index==index && issue.problem==problem) return false;
            if (issue.problem==ShortTread && problem==MisplacedLanding) continue;
            bool known=false;
            for (int j=0;j<original.count;++j) {
                const Concern &existing=original.concerns[j];
                if (issue.index==existing.index && issue.problem==existing.problem && issue.floor==existing.floor) known=true;
            }
            if (!known) return false;
        }
        plan=trial;
        return true;
    };
    if (problem==MisplacedLanding) {
        alignLandings(trial,index);
        return accept();
    }
    StairRun run=stairRun(before,stairs);
    bool across=roomTurn(stairs)%2;
    double growth=mm(250)*(run.risers-1)+mm(1800)-run.clear.h;
    if (growth<=epsilon) return false;
    double anchors[]={0,1,.5};
    for (double anchor:anchors) {
        Rect target=stairs.bounds;
        if (across) {target.x-=growth*anchor;target.w+=growth;}
        else {target.y-=growth*anchor;target.h+=growth;}
        if (editBounds(trial,before,index,target,true) && accept()) return true;
    }
    Rect site=layout(before.plot);
    double length=mm(250)*(run.risers-1)+mm(1900+2*before.appearance.exteriorMM);
    double width=run.folded ? 7.5 : 4.8;
    Rect bounds=across ? Rect{0,0,length,width} : Rect{0,0,width,length};
    if (bounds.w>site.w || bounds.h>site.h) {
        bounds={0,0,bounds.h,bounds.w};
        if (bounds.w>site.w || bounds.h>site.h) return false;
    }
    int col=(int)limit(round(3*(midX(stairs.bounds)-site.x)/site.w-.5),0,2);
    int row=(int)limit(round(3*(midY(stairs.bounds)-site.y)/site.h-.5),0,2);
    for (int i=0;i<9;++i) {
        Rect target=stairPosition(before.plot,bounds,(row*3+col+i)%9);
        if (!moveStairs(trial,before,index,target)) continue;
        if (stairRun(trial,trial.spaces[index]).tread<mm(250)-epsilon) continue;
        alignLandings(trial,index);
        if (accept()) return true;
    }
    for (int side=0;side<2;++side) {
        trial=before;
        if (fitStairPassage(trial,index,!side) && accept()) return true;
    }
    return false;
}
