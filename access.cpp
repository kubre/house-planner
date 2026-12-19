#include "plan.h"

static double intrusion(Rect a, Rect b) {
    return fmax(0,fmin(right(a),right(b))-fmax(a.x,b.x))*fmax(0,fmin(bottom(a),bottom(b))-fmax(a.y,b.y));
}

static double obstruction(const Space &room, Opening door) {
    Rect r=room.bounds;
    int turn=furnitureTurns(room.kind,r,room.turns);
    double w=turn%2 ? r.h : r.w,d=turn%2 ? r.w : r.h;
    double x=door.center.x-r.x,y=door.center.y-r.y;
    for (int i=0;i<turn;++i) {
        double a=x;
        x=y;y=(i%2 ? r.h : r.w)-a;
    }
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
        case Kitchen:
            return intrusion(clear,{.2,.2,w-.4,2.35})+(w>9.5 && d>7.5 ? intrusion(clear,{w-2.6,2.5,2.4,d-6.5}) : 0);
        case Bath:
            return intrusion(clear,{.3,.3,fmin(6.6,w-.6),fmin(2.75,d-3.1)})+
                   intrusion(clear,{w-2.2,d>7.8 ? d-4.55 : d-2.56,1.96,2.36});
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

static bool clearToRoad(const Plan &plan, Rect path) {
    if (path.h<epsilon) return true;
    if (!onPlot(plan.plot,{path.x+epsilon,bottom(path)-epsilon},false) ||
        !onPlot(plan.plot,{right(path)-epsilon,bottom(path)-epsilon},false)) return false;
    if (path.h<=plan.plot.front+epsilon) return true;
    for (int i=0;i<plan.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor==0 && overlaps(s.bounds,path)) return false;
    }
    return true;
}

Rect driveway(const Plan &plan, const Space &parking) {
    if (parking.floor || parking.kind!=Parking || !carFits(parking.bounds)) return {};
    Rect r=parking.bounds;
    Rect path={r.x,bottom(r),r.w,depth(plan.plot)-bottom(r)};
    return clearToRoad(plan,path) ? path : Rect{};
}

int frontEntry(const Plan &plan, Opening &out) {
    int id=0;
    double best=-1e9;
    double front=depth(plan.plot);
    for (int i=0;i<plan.count;++i) {
        const Space &s=plan.spaces[i];
        Rect r=s.bounds;
        if (s.floor || r.w<2.8) continue;
        if (s.kind!=Passage && s.kind!=Hall && s.kind!=Stairs && s.kind!=Dining) continue;
        double preference=s.kind==Hall ? 4 : s.kind==Passage ? 3 : s.kind==Stairs ? 2 : 1;
        double width=fmin(3.3,r.w*.82);
        double options[]={midX(r),r.x+width*.5+.18,right(r)-width*.5-.18};
        for (double x:options) {
            Opening door={{x,bottom(r)},width,false};
            double length=front-bottom(r);
            if (!clearToRoad(plan,{x-width*.5,bottom(r),width,length})) continue;
            double score=preference-obstruction(s,door)-.05*fabs(x-midX(r))/r.w-length*.06;
            if (score>best) {best=score;out=door;id=s.id;}
        }
    }
    return id;
}

bool streetAccess(const Plan &plan) {
    Opening entry;
    if (!frontEntry(plan,entry)) return false;
    for (int i=0;i<plan.count;++i) {
        const Space &s=plan.spaces[i];
        if (!s.floor && s.kind==Parking && !driveway(plan,s).w) return false;
    }
    return true;
}

void orientFurniture(Plan &plan, int floor) {
    Opening entry={};
    int entrance=floor==0 ? frontEntry(plan,entry) : 0;
    for (int i=0;i<plan.count;++i) {
        Space &room=plan.spaces[i];
        if (room.floor!=floor || (room.kind!=Hall && room.kind!=Bedroom && room.kind!=Kitchen &&
           room.kind!=Bath && room.kind!=Office && room.kind!=Utility)) continue;
        int first=room.turns,choice=first;
        double best=1e9;
        for (int t=0;t<4;++t) {
            room.turns=(first+t)%4;
            double cost=entrance==room.id ? obstruction(room,entry) : 0;
            for (int j=0;j<plan.linkCount;++j) {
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
    review={};
    review.entrance=frontEntry(plan,review.entry);
    int group[spaceLimit],highest=0,first=-1;
    bool stairs[floorLimit]={};
    for (int i=0;i<plan.count;++i) {
        group[i]=i;
        const Space &s=plan.spaces[i];
        if (s.floor>highest) highest=s.floor;
        if (!s.floor && !exterior(s.kind) && (first<0 || s.kind==Hall)) first=i;
    }
    for (int i=0;i<plan.linkCount;++i) {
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
            for (int j=0;j<plan.count;++j) if (group[j]==previous) group[j]=group[a];
    }
    for (int i=0;i<highest;++i)
        if (!stairs[i]) review.concerns[review.count++]={NoStairs,i+1,-1,-1};
    if (!review.entrance && first>=0) review.concerns[review.count++]={NoEntrance,0,first,-1};
    if (review.entrance) {
        int entryGroup=group[findSpace(plan,review.entrance)];
        for (int i=0;i<plan.count;++i) review.reached[i]=group[i]==entryGroup;
        int lastFloor=0;
        while (lastFloor<highest && stairs[lastFloor]) ++lastFloor;
        int concerns[spaceLimit]={},scores[spaceLimit]={};
        for (int i=0;i<plan.count;++i) {
            const Space &s=plan.spaces[i];
            if (review.reached[i] || s.floor>lastFloor || exterior(s.kind)) continue;
            int &note=concerns[group[i]];
            if (!note) {
                review.concerns[review.count++]={NoDoor,s.floor,i,-1};
                note=review.count;
            }
            int &best=scores[group[i]];
            for (int k=0;k<plan.count;++k) {
                const Space &other=plan.spaces[k];
                if (other.floor!=s.floor || !review.reached[k] || other.kind==Bath) continue;
                int priority=doorPriority(other.kind)*5+doorPriority(s.kind);
                if (priority<=best || !opening(s,other).width) continue;
                review.concerns[note-1]={NoDoor,s.floor,i,k};
                best=priority;
            }
        }
    }
    for (int i=0;i<plan.count;++i) {
        const Space &s=plan.spaces[i];
        if (furnitureWarning(s.kind,s.bounds)) review.concerns[review.count++]={SmallSpace,s.floor,i,-1};
        else if (s.kind==Parking && !s.floor && !driveway(plan,s).w)
            review.concerns[review.count++]={NoDriveway,0,i,-1};
    }
}
