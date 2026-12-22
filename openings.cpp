#include "fittings.h"

static constexpr double railDepth=.36;

static void addDoor(RoomWall &wall,double center,double width,DoorType type,int other=0) {
    if (width<=epsilon) return;
    int i=wall.doors.count;
    wall.doors.append();
    while (i>0 && wall.doors[i-1].start>center-width*.5) {
        wall.doors[i]=wall.doors[i-1];
        --i;
    }
    wall.doors[i]={center-width*.5,center+width*.5,type,other};
}

static WindowType usualWindow(Kind kind) {
    switch (kind) {
        case Bath: case Utility: return HighWindow;
        case Hall: case Dining: return WideWindow;
        case Stairs: case Passage: return TallWindow;
        default: return Casement;
    }
}

static void placeWindow(RoomWall &wall,const Space &room,int side,const Fittings &furniture,bool aboveFurniture) {
    if (!wall.exposed.count) return;
    WindowChoice choice=room.decor.windows[side];
    WindowType type=choice.type==AutoWindow ? usualWindow(room.kind) : choice.type;
    if (aboveFurniture && room.kind==Hall) type=HighWindow;
    bool overSink=aboveFurniture && room.kind==Kitchen;
    Records<Span,3> clear=wall.exposed;
    for (int i=0;i<wall.doors.count;++i) excludeSpan(clear,wall.doors[i].start-.18,wall.doors[i].end+.18);
    for (int i=0;i<wall.decks.count;++i) {
        Span rail=wall.decks[i];
        excludeSpan(clear,rail.start,rail.start+railDepth);
        excludeSpan(clear,rail.end-railDepth,rail.end);
    }
    Rect r=room.bounds;
    int turn=roomTurn(room);
    Rect inner=turnBounds(r,furniture.clear,turn);
    Point centre=localPoint(r,{midX(inner),midY(inner)},side);
    double halfSpan=(side%2 ? inner.h : inner.w)*.5;
    excludeSpan(clear,-1,centre.x-halfSpan-.46);
    excludeSpan(clear,centre.x+halfSpan+.46,1e8);
    bool countertop=false,headboard=false,screen=false;
    for (int i=0;i<furniture.count && clear.count;++i) {
        const Fitting &f=furniture.pieces[i];
        bool bed=f.article>=SingleFrame && f.article<=KingFrame && (turn+f.turn)%4==side;
        if (!bed && f.article!=KitchenUnit && f.article!=Refrigerator && f.article!=SideUnit &&
            f.article!=Wardrobe && f.article!=Bookcase && f.article!=MediaUnit && f.article!=Basin) continue;
        Rect piece=turnBounds(r,f.bounds,turn);
        double gap=side==BackSide ? piece.y-r.y : side==RightSide ? right(r)-right(piece) :
                   side==FrontSide ? bottom(r)-bottom(piece) : piece.x-r.x;
        if (gap>wall.depth+.29) continue;
        if (f.article==MediaUnit && type==HighWindow) {screen=true;continue;}
        if (bed) {headboard=true;continue;}
        if (f.article==SideUnit) {countertop=true;continue;}
        double start=side==BackSide ? piece.x-r.x : side==RightSide ? piece.y-r.y :
                     side==FrontSide ? right(r)-right(piece) : bottom(r)-bottom(piece);
        if (overSink && f.article==KitchenUnit && turn==side) {
            Rect hob=appliances(furniture.layout,f.bounds.w,room.decor).hob;
            excludeSpan(clear,start+hob.x-.13,start+right(hob)+.13);
            continue;
        }
        excludeSpan(clear,start,start+(side%2 ? piece.h : piece.w));
    }
    Span usable={};
    double length=side%2 ? r.h : r.w;
    double nearest=1e20;
    for (int i=0;i<clear.count;++i) {
        Span s=clear[i];
        double span=s.end-s.start;
        if (span<.92+mm(450)) continue;
        if (choice.offset) {
            double origin=(side>=FrontSide ? length-s.end : s.start)+.46;
            double travel=span-.92-mm(choice.width);
            double along=choice.offset/3048.;
            double gap=fabs(along-limit(along,origin,origin+fmax(0,travel)))+fmax(0,-travel);
            if (gap<nearest) {nearest=gap;usable=s;}
        } else if (choice.position!=50) {
            bool first=(choice.position<50)==(side<FrontSide);
            if (!usable.end || (first ? s.start<usable.start : s.end>usable.end)) usable=s;
        } else if (span>usable.end-usable.start) usable=s;
    }
    double available=usable.end-usable.start-.92;
    if (available<mm(450)) return;
    WindowOpening &window=wall.window;
    window.available=fmin(mm(6000),available);
    if (type==SolidWall) return;
    bool high=type==HighWindow,tall=type==TallWindow;
    double width=high ? mm(900) : tall ? mm(1200) : type==WideWindow ? mm(2400) : mm(1500);
    if (choice.width) width=mm(choice.width);
    else if (choice.type==AutoWindow) width=fmin(width,fmax(mm(450),available*.74));
    window.width=limit(width,mm(450),window.available);
    window.travel=available-window.width;
    window.origin=(side>=FrontSide ? length-usable.end : usable.start)+.46;
    double offset=choice.offset ? limit(choice.offset/3048.-window.origin,0,window.travel) : window.travel*choice.position*.01;
    window.start=usable.start+.46+(side>=FrontSide ? window.travel-offset : offset);
    int minimum=screen ? 1800 : headboard ? 1200 : 120;
    if (room.kind==Kitchen) minimum=overSink ? 1520 : countertop ? 1380 : 1100;
    if (room.kind==Bath) minimum=1450;
    window.minimumSill=mm(minimum);
    window.sill=fmax(window.minimumSill,mm(choice.sill ? choice.sill : high ? 1800 : tall ? 450 : 900));
    window.head=choice.height ? fmin(mm(2700),window.sill+mm(choice.height)) : mm(2400);
    window.panes=(int)limit(ceil(window.width/mm(875)),1,8);
    window.cover=choice.cover;
    window.frosted=room.kind==Bath;
}

static void placeShower(const Space &room,RoomWall *walls,const Fittings &set) {
    if (!set.count || (set.layout!=Shower && set.layout!=WetRoom)) return;
    const Fitting &item=set.pieces[0];
    Rect bounds=room.bounds;
    int turn=roomTurn(room);
    Rect tray=turnBounds(bounds,item.bounds,turn);
    Point drain={midX(tray),midY(tray)};
    int start=(turn+item.turn)%4;
    int choice=-1;
    double best=1e30,center=0;
    for (int j=0;j<4;++j) {
        int side=(start+j)%4;
        Point local=localPoint(bounds,drain,side);
        double length=side%2 ? bounds.h : bounds.w;
        bool fixed=item.article==ShowerBase;
        double half=.5*(side%2 ? tray.h : tray.w);
        if (fixed && local.y>walls[side].depth+half+epsilon) continue;
        const RoomWall &wall=walls[side];
        Records<Span,3> clear;
        clear.append()={walls[(side+3)%4].depth,length-walls[(side+1)%4].depth};
        for (int i=0;i<wall.doors.count;++i) excludeSpan(clear,wall.doors[i].start-.22,wall.doors[i].end+.22);
        if (wall.window.width) excludeSpan(clear,wall.window.start-.25,wall.window.start+wall.window.width+.25);
        for (int i=1;i<set.count;++i) {
            Rect r=turnBounds(bounds,set.pieces[i].bounds,turn);
            Point p=localPoint(bounds,{midX(r),midY(r)},side);
            double size=.5*(side%2 ? r.h : r.w);
            if (p.y-.5*(side%2 ? r.w : r.h)<.85) excludeSpan(clear,p.x-size-.08,p.x+size+.08);
        }
        for (int i=0;i<clear.count;++i) {
            Span free=clear[i];
            double a=fmax(.81,free.start+.36),b=fmin(length-.81,free.end-.36);
            if (fixed) {a=fmax(a,local.x-half+.68);b=fmin(b,local.x+half-.68);}
            if (a>b) continue;
            double left=fmax(a,free.start+.88),right=fmin(b,free.end-.68);
            bool roomy=left<=right;
            double x=roomy ? limit(local.x,left,right) : limit(local.x,a,b);
            double cost=fabs(x-local.x)+fabs(local.y-1.37)+(j ? .24 : 0)+(roomy ? 0 : 1.8);
            if (cost<best) {best=cost;center=x;choice=side;}
        }
    }
    if (choice>=0) {
        walls[choice].shower=center;
        walls[choice].wetRoom=set.layout==WetRoom;
    }
}

static bool atEdge(const Plot &plot,Rect r,int side) {
    return side==BackSide ? r.y<epsilon : side==RightSide ? right(r)>plot.width-epsilon :
           side==FrontSide ? bottom(r)>depth(plot)-epsilon : r.x<epsilon;
}

static bool corridorWall(const Plot &plot,Rect r,int side) {
    return flat(plot) && plot.sides[side]==Road && atEdge(plot,r,side);
}

bool adjoiningWall(const Plot &plot,const Space &room,int side) {
    if (!closedBoundary(plot,side) && (plot.sides[side]!=Neighbour || plot.surroundings[side].houseGap>epsilon ||
        plot.surroundings[side].houseHeight<=room.floor*storeyHeight+epsilon)) return false;
    return atEdge(plot,room.bounds,side);
}

int sharedWallSide(Rect r,Rect b,Span &span) {
    int side;
    if (fabs(r.y-bottom(b))<epsilon) {
        side=BackSide;span={b.x-r.x,right(b)-r.x};
    } else if (fabs(right(r)-b.x)<epsilon) {
        side=RightSide;span={b.y-r.y,bottom(b)-r.y};
    } else if (fabs(bottom(r)-b.y)<epsilon) {
        side=FrontSide;span={right(r)-right(b),right(r)-b.x};
    } else if (fabs(r.x-right(b))<epsilon) {
        side=LeftSide;span={bottom(r)-bottom(b),bottom(r)-b.y};
    } else return -1;
    if (span.end<=epsilon || span.start>=(side%2 ? r.h : r.w)-epsilon) return -1;
    return side;
}

static bool removedAt(const Plan &plan,const Space &room,int side,bool atEnd) {
    for (int i=0;i<plan.links.count;++i) {
        const Link &link=plan.links[i];
        if (link.door.type!=NoPartition || (link.a!=room.id && link.b!=room.id)) continue;
        const Space &other=plan.spaces[findSpace(plan,link.a==room.id ? link.b : link.a)];
        Span span;
        if (other.floor!=room.floor || sharedWallSide(room.bounds,other.bounds,span)!=side) continue;
        double length=side%2 ? room.bounds.h : room.bounds.w;
        if (atEnd ? span.end>=length-epsilon : span.start<=epsilon) return opening(plan,room,other,link.door).type==NoPartition;
    }
    return false;
}

Span removedSpan(const Plan &plan,const Space &room,int side,Span shared,Span span) {
    double length=side%2 ? room.bounds.h : room.bounds.w;
    if (shared.start>epsilon) span.start=shared.start;
    else if (removedAt(plan,room,(side+3)%4,true)) span.start=0;
    if (shared.end<length-epsilon) span.end=shared.end;
    else if (removedAt(plan,room,(side+1)%4,false)) span.end=length;
    return span;
}

void wallSpans(const Plan &plan,const Space &room,const Opening *entry,RoomWall *walls,bool insideDoors) {
    Rect r=room.bounds;
    for (int side=0;side<4;++side) {
        RoomWall &wall=walls[side];
        wall.doors.count=wall.exposed.count=wall.decks.count=0;
        wall.adjacentRoom=-1;
        wall.adjoining=adjoiningWall(plan.plot,room,side) || corridorWall(plan.plot,room.bounds,side);
        wall.shower=0;
        wall.depth=mm(plan.appearance.exteriorMM);
        wall.partitionDepth=0;
        wall.window={};
        if (!wall.adjoining) wall.exposed.append()={0,side%2 ? r.h : r.w};
    }
    if (entry) addDoor(walls[entry->side],localPoint(r,entry->center,entry->side).x,entry->width,entry->type);
    bool railing=guarded(room);
    for (int j=0;j<plan.spaces.count;++j) {
        const Space &other=plan.spaces[j];
        if (room.floor!=other.floor || room.id==other.id) continue;
        Span span;
        int side=sharedWallSide(r,other.bounds,span);
        if (side<0) continue;
        RoomWall &wall=walls[side];
        if (railing || enclosed(other)) {
            excludeSpan(wall.exposed,span.start,span.end);
            double middle=(side%2 ? r.h : r.w)*.5;
            if (wall.adjacentRoom<0 || (span.start<=middle && span.end>middle)) wall.adjacentRoom=j;
            if (railing || !insideDoors) continue;
        }
        if (deck(other.kind)) wall.decks.append()=span;
        int link=linkIndex(plan,room.id,other.id);
        if (link<0) continue;
        Opening door=opening(plan,room,other,plan.links[link].door);
        double center=localPoint(r,door.center,side).x;
        if (door.type==NoPartition) {
            Span open=removedSpan(plan,room,side,span,{center-door.width*.5,center+door.width*.5});
            addDoor(wall,(open.start+open.end)*.5,open.end-open.start,door.type,other.id);
        } else addDoor(wall,center,door.width,door.type,other.id);
    }
    if (!enclosed(room)) return;
    for (int i=0;i<4;++i) {
        RoomWall &wall=walls[i];
        if (wall.adjoining || wall.adjacentRoom<0) continue;
        wall.partitionDepth=mm(plan.appearance.partitionMM*.5);
        if (!wall.exposed.count) wall.depth=wall.partitionDepth;
    }
}

void fitWindows(const Space &room,RoomWall *walls,const Fittings &furniture) {
    for (int side=0;side<4;++side) placeWindow(walls[side],room,side,furniture,false);
    if (room.kind==Hall) {
        for (int i=0;i<4;++i) if (walls[i].window.width) return;
        for (int i=0;i<4;++i) {
            if (room.decor.windows[i].type!=AutoWindow || !walls[i].exposed.count) continue;
            placeWindow(walls[i],room,i,furniture,true);
            if (walls[i].window.width) return;
        }
    } else if (room.kind==Kitchen) {
        int side=roomTurn(room);
        if (walls[side].window.available || !walls[side].exposed.count) return;
        placeWindow(walls[side],room,side,furniture,true);
        if (room.decor.windows[side].type==AutoWindow) {
            for (int i=0;i<4;++i) if (i!=side && walls[i].window.width) walls[side].window.width=0;
        }
    }
}

void roomWalls(const Plan &plan,const Space &room,const Opening *entry,RoomWall *walls,bool insideDoors) {
    wallSpans(plan,room,entry,walls,insideDoors);
    if (!enclosed(room)) return;
    Fittings furniture=roomFittings(plan,room);
    fitWindows(room,walls,furniture);
    if (room.kind==Bath && insideDoors) placeShower(room,walls,furniture);
}

void lowerRoofEdge(const Plan &plan,const Space &room,int side,const RoomWall &wall,Records<Span,3> &edge) {
    edge.count=0;
    if (!enclosed(room)) return;
    Rect r=room.bounds;
    double length=side%2 ? r.h : r.w;
    Rect strip=turnBounds(r,{0,.02,length,.02},side);
    if (wall.adjoining) edge.append()={0,length};
    else edge=wall.exposed;
    bool below=false;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &other=plan.spaces[i];
        if (other.floor!=room.floor+1) continue;
        below=true;
        Rect b=other.bounds;
        if (!overlaps(b,strip)) continue;
        const double starts[]={b.x-r.x,b.y-r.y,right(r)-right(b),bottom(r)-bottom(b)};
        excludeSpan(edge,starts[side],starts[side]+(side%2 ? b.h : b.w));
    }
    if (!below) edge.count=0;
}

void roomWindows(const Plan &plan,const Space &room,RoomWall *walls) {
    Opening entry={};
    bool front=!room.floor && frontEntry(plan,entry)==room.id;
    roomWalls(plan,room,front ? &entry : nullptr,walls,false);
}


Span artSpace(const Plan &plan,const Space &room,int side,const RoomWall &wall) {
    Rect bounds=room.bounds;
    Records<Span,3> free;
    free.append()={.37,(side%2 ? bounds.h : bounds.w)-.37};
    for (int i=0;i<wall.doors.count;++i) excludeSpan(free,wall.doors[i].start-.34,wall.doors[i].end+.34);
    if (wall.window.width) excludeSpan(free,wall.window.start-.39,wall.window.start+wall.window.width+.39);
    if (wall.shower) excludeSpan(free,wall.shower-.97,wall.shower+.68);
    int turn=roomTurn(room);
    const Fittings set=roomFittings(plan,room);
    for (int i=0;i<set.count && free.count;++i) {
        const Fitting &piece=set.pieces[i];
        switch (piece.article) {
            case KitchenUnit: case Refrigerator: case Basin: case ShowerBase: case BathBody: case Drain:
            case Wardrobe: case MediaUnit: case Bookcase: case FloorLamp: case LargePlant: case DumbbellRack: break;
            default: continue;
        }
        Rect r=turnBounds(bounds,piece.bounds,turn);
        Point center=localPoint(bounds,{midX(r),midY(r)},side);
        double half=.5*(side%2 ? r.h : r.w);
        if (center.y-.5*(side%2 ? r.w : r.h)<wall.depth+.38) excludeSpan(free,center.x-half-.12,center.x+half+.12);
    }
    Span best={};
    for (int i=0;i<free.count;++i) {
        Span a=free[i];
        if (a.end-a.start>best.end-best.start) best=a;
    }
    return best.end-best.start>=mm(450) ? best : Span{};
}

Span artSpace(const Plan &plan,const Space &room,int side) {
    RoomWall walls[4];
    Opening entry={};
    bool front=!room.floor && frontEntry(plan,entry)==room.id;
    roomWalls(plan,room,front ? &entry : nullptr,walls,true);
    return artSpace(plan,room,side,walls[side]);
}
