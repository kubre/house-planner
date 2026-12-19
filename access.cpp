#include "plan.h"
#include "fittings.h"

static double intrusion(Rect a, Rect b) {
    return fmax(0,fmin(right(a),right(b))-fmax(a.x,b.x))*fmax(0,fmin(bottom(a),bottom(b))-fmax(a.y,b.y));
}

static double obstruction(const Space &room, Opening door) {
    Rect r=room.bounds;
    int turn=roomTurn(room);
    double w=turn%2 ? r.h : r.w,d=turn%2 ? r.w : r.h;
    Point point=localPoint(r,door.center,turn);
    double x=point.x,y=point.y;
    bool vertical=door.vertical!=bool(turn%2);
    double width=door.width+.18;
    Rect clear=vertical ? Rect{x-2,y-width/2,4,width} : Rect{x-width/2,y-2,width,4};
    switch (room.kind) {
        case Hall: {
            double length=fmin(9.1,w*.51),left=w*.45-length*.5,back=fmin(d*.15,2.1);
            double overlap=intrusion(clear,{w-2.13,back,1.6,fmin(7.94,d-back-4)})+
                           intrusion(clear,{left,back,length,3})+
                           intrusion(clear,{w*.45-2.05,back+4.63,4.1,2.27});
            if (w>14) overlap+=intrusion(clear,{left-3.35,back+2.15,2.91,5.8});
            return overlap;
        }
        case Bedroom: {
            double width=fmin(w*.55,6.9);
            double cost=intrusion(clear,{(w-width)*.5,.3,width,7.76});
            if (d>12 && w>10.5) cost+=intrusion(clear,{w-2.45,d-6.6,2.25,6.6});
            if (w-width>4) cost+=intrusion(clear,{(w-width)*.5-2,.5,width+4,1.7});
            return cost;
        }
        case Kitchen: case Bath: {
            Fittings set=fittings(room.kind,room.decor,w,d);
            double overlap=0;
            for (int i=0;i<set.count;++i) {
                const Fitting &item=set.pieces[i];
                if (item.article==Drain) continue;
                overlap+=intrusion(clear,item.bounds);
                if (solidArticle(item.article) && contains(inset(item.bounds,-.82),point)) overlap+=30;
            }
            return overlap;
        }
        case Office: return intrusion(clear,{w*.5-2.28,.5,4.56,1.89})+intrusion(clear,{w*.5-1.1,3,2.2,1.96});
        case Dining: {
            double width=fmin(w-1.2,6.9),depth=fmin(2.18,d*.27)+.72;
            return intrusion(clear,{(w-width)*.5,d*.46-depth,width,depth*2});
        }
        case Utility: return intrusion(clear,{.2,.19,5,2.5});
        default: return 0;
    }
}

Opening opening(const Space &a, const Space &b) {
    double x=fmax(a.bounds.x,b.bounds.x),y=fmax(a.bounds.y,b.bounds.y);
    double w=fmin(right(a.bounds),right(b.bounds))-x,h=fmin(bottom(a.bounds),bottom(b.bounds))-y;
    bool vertical=fabs(w)<epsilon;
    if ((vertical ? h : w)<2-epsilon || (!vertical && fabs(h)>epsilon)) return {};
    double length=vertical ? h : w,width=fmin(3,length*.72);
    double margin=width*.5+fmin(.36,(length-width)*.5);
    double locations[]={vertical ? length-margin : margin,length*.5,vertical ? margin : length-margin,
                        margin+.25*(length-2*margin),margin+.75*(length-2*margin)};
    Opening best={};
    double cost=1e9;
    for (double t:locations) {
        Opening trial={{x+(vertical ? 0 : t),y+(vertical ? t : 0)},width,vertical};
        double value=obstruction(a,trial)+obstruction(b,trial);
        if (value<cost) {cost=value;best=trial;}
        if (cost<epsilon) break;
    }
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
    plot.sides[from]=plot.sides[to]==Road ? OpenLand : plot.sides[to];
    plot.sides[to]=Road;
    if (plot.mainRoad==from) plot.mainRoad=to;
}

Rect entryPath(Plot plot, Opening entry) {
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

int frontEntry(const Plan &plan, Opening &out) {
    for (int j=0;j<4;++j) {
        Side side=(Side)((j+plan.plot.mainRoad)%4);
        if (plan.plot.sides[side]!=Road) continue;
        int id=0;
        double best=-1e9;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            Rect r=s.bounds;
            double span=side%2 ? r.h : r.w;
            if (s.floor || span<2.8) continue;
            if (s.kind!=Passage && s.kind!=Hall && s.kind!=Stairs && s.kind!=Dining) continue;
            double preference=s.kind==Hall ? 4 : s.kind==Passage ? 3 : s.kind==Stairs ? 2 : 1;
            double width=fmin(3.3,span*.82);
            double center=side%2 ? midY(r) : midX(r);
            double offset=(span-width)*.5-.18;
            double options[]={center,center-offset,center+offset};
            for (double along:options) {
                Opening door=exitToRoad(r,side,along,width);
                Rect path=entryPath(plan.plot,door);
                if (!clearToRoad(plan,path,side)) continue;
                double length=door.vertical ? path.w : path.h;
                double score=preference-obstruction(s,door)-.05*fabs(along-center)/span-length*.06;
                if (score>best) {best=score;out=door;id=s.id;}
            }
        }
        if (id) return id;
    }
    return 0;
}

bool streetAccess(const Plan &plan) {
    Opening entry;
    if (!frontEntry(plan,entry)) return false;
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
        if (room.floor!=floor || (id && room.id!=id) || (room.kind!=Hall && room.kind!=Bedroom && room.kind!=Kitchen &&
           room.kind!=Bath && room.kind!=Office && room.kind!=Utility)) continue;
        int first=room.turns,choice=first;
        double best=1e9;
        for (int t=0;t<4;++t) {
            room.turns=(first+t)%4;
            double cost=entrance==room.id ? obstruction(room,entry) : 0;
            for (int j=0;j<plan.links.count;++j) {
                const Link &link=plan.links[j];
                if (link.a!=room.id && link.b!=room.id) continue;
                const Space &other=plan.spaces[findSpace(plan,link.a==room.id ? link.b : link.a)];
                if (other.floor!=floor) continue;
                Opening door=opening(room,other);
                if (door.width>0) cost+=obstruction(room,door)+obstruction(other,door);
            }
            if (cost<best) {best=cost;choice=room.turns;}
            if (best<epsilon) break;
        }
        room.turns=choice;
    }
}

static bool exterior(Kind kind) { return kind==Parking || kind==Garden; }

static int doorPriority(Kind kind) {
    switch (kind) {
        case Hall: case Passage: return 4;
        case Dining: case Stairs: return 3;
        case Kitchen: case Office: case Utility: case Custom: return 2;
        case Bath: return 0;
        default: return 1;
    }
}

void inspectPlan(const Plan &plan, PlanReview &review) {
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
        if (!s.floor && !exterior(s.kind) && (first<0 || s.kind==Hall)) first=i;
    }
    for (int i=0;i<plan.links.count;++i) {
        Link link=plan.links[i];
        int a=findSpace(plan,link.a),b=findSpace(plan,link.b);
        const Space &from=plan.spaces[a], &to=plan.spaces[b];
        if (from.floor==to.floor) {
            if (!opening(from,to).width) continue;
            ++review.doorCount;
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
    if (!review.entrance && first>=0) review.concerns[review.count++]={NoEntrance,0,first,-1};
    if (review.entrance) {
        int entryGroup=group[findSpace(plan,review.entrance)];
        for (int i=0;i<plan.spaces.count;++i) review.reached[i]=group[i]==entryGroup;
        int lastFloor=0;
        while (lastFloor<highest && stairs[lastFloor]) ++lastFloor;
        Records<int> concerns,scores;
        concerns.clear(plan.spaces.count);
        scores.clear(plan.spaces.count);
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (review.reached[i] || s.floor>lastFloor || exterior(s.kind)) continue;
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
                if (priority<=best || !opening(s,other).width) continue;
                review.concerns[note-1]={NoDoor,s.floor,i,k};
                best=priority;
            }
        }
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (furnitureWarning(s)) review.concerns[review.count++]={SmallSpace,s.floor,i,-1};
        else if (s.kind==Parking && !s.floor && !hasDriveway(plan,s))
            review.concerns[review.count++]={NoDriveway,0,i,-1};
    }
    review.concerns.count=review.count;
}
