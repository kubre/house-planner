#include "fittings.h"

static void include(Records<Rect> &sections, Rect r) {
    if (r.w>=2.5 && r.h>=2.5) sections.append()=r;
}

static int freeSections(const Plan &plan,Rect region,const Records<bool> &fixed,bool horizontal,Records<Rect> &sections) {
    sections.count=0;
    sections.append()=region;
    for (int i=0;i<plan.spaces.count;++i) {
        if (!fixed[i]) continue;
        Rect stairs=plan.spaces[i].bounds;
        for (int j=sections.count-1;j>=0;--j) {
            Rect r=sections[j];
            if (!overlaps(r,stairs)) continue;
            sections[j]=sections[--sections.count];
            double x=fmax(r.x,stairs.x),y=fmax(r.y,stairs.y);
            double last=fmin(right(r),right(stairs)),base=fmin(bottom(r),bottom(stairs));
            double left=horizontal ? r.x : x, width=horizontal ? r.w : last-x;
            double top=horizontal ? y : r.y, height=horizontal ? base-y : r.h;
            include(sections,{left,r.y,width,y-r.y});
            include(sections,{left,base,width,bottom(r)-base});
            include(sections,{r.x,top,x-r.x,height});
            include(sections,{last,top,right(r)-last,height});
        }
    }
    return sections.count;
}

static double weight(const Space &s) {
    const SpaceType &type=types[s.kind];
    return type.width*type.depth;
}

static double preferredMinimum(Kind kind) {
    switch (kind) {
        case Hall: return 9;
        case Parking: case Bedroom: return 8;
        case Kitchen: case Dining: case Office: return 7;
        case Bath: return 5;
        default: return 3;
    }
}

static void divide(const Plan &plan, Rect r, const int *indices, int count, int variant, Rect *result,const double *share) {
    if (count==1) {result[indices[0]]=r;return;}
    double total=0;
    for (int i=0;i<count;++i) total+=share[indices[i]];
    int split=1;
    double amount=share[indices[0]];
    while (split<count-1) {
        double next=amount+share[indices[split]];
        if (fabs(next-total*.5)>fabs(amount-total*.5)) break;
        amount=next;++split;
    }
    if (variant&8 && count>2) {
        split=count/2;
        amount=0;
        for (int i=0;i<split;++i) amount+=share[indices[i]];
    }
    Rect a=r,b=r;
    double ratio=amount/total;
    bool vertical=r.w>r.h*(variant&1 ? .78 : 1.28);
    if (count==2) {
        double length=vertical ? r.w : r.h;
        double first=preferredMinimum(plan.spaces[indices[0]].kind);
        double second=preferredMinimum(plan.spaces[indices[1]].kind);
        if (first+second<=length) ratio=limit(ratio,first/length,1-second/length);
    }
    double step=plan.metric ? .05/metresPerFoot : .25;
    auto part=[&](double length) {return limit(round(length*ratio/step)*step,0,length);};
    if (vertical) {
        a.w=part(r.w);b.w=r.w-a.w;
        if (variant&2) a.x=right(b);
        else b.x=right(a);
    } else {
        a.h=part(r.h);b.h=r.h-a.h;
        if (variant&4) a.y=bottom(b);
        else b.y=bottom(a);
    }
    divide(plan,a,indices,split,variant,result,share);
    divide(plan,b,indices+split,count-split,variant&16 ? variant^6 : variant,result,share);
}

static double penalty(Kind kind, Rect r, Rect site) {
    if (r.w<2.5 || r.h<2.5) return 1e8;
    const SpaceType &type=types[kind];
    double w=r.w,h=r.h;
    if (kind==Parking) {
        if (!carFits(r)) return 1e8;
        if (w>h) {w=r.h;h=r.w;}
    }
    double squeeze=fmax(0,1-w/type.width)+fmax(0,1-h/type.depth);
    double ratio=(w/h)/(type.width/type.depth);
    double result=squeeze*8+fabs(log(ratio));
    if (kind==Bath && fmin(w,h)<4.5) result+=48;
    if (furnitureWarning(kind,r)) result+=90;
    if (kind==Parking || kind==Balcony) result+=8*(bottom(site)-bottom(r))/site.h;
    if (kind==Hall) result+=2*hypot(midX(r)-midX(site),midY(r)-midY(site))/fmax(site.w,site.h);
    return result;
}

static int groupRooms(Rect *sections, int sectionCount, int count, int *groups) {
    int n=sectionCount<count ? sectionCount : count;
    for (int i=0;i<n;++i) {
        int largest=i;
        for (int j=i+1;j<sectionCount;++j) if (area(sections[j])>area(sections[largest])) largest=j;
        Rect r=sections[i];sections[i]=sections[largest];sections[largest]=r;
        groups[i]=1;
    }
    for (int i=n;i<count;++i) {
        int best=0;
        for (int j=1;j<n;++j) if (area(sections[j])/groups[j]>area(sections[best])/groups[best]) best=j;
        ++groups[best];
    }
    return n;
}

static void connectFloor(Plan &plan, int floor) {
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor==floor) connectNearest(plan,s.id);
    }
}

static bool adjacent(Rect a, Rect b) {
    double x=fmin(right(a),right(b))-fmax(a.x,b.x);
    double y=fmin(bottom(a),bottom(b))-fmax(a.y,b.y);
    return (fabs(x)<epsilon && y>=2) || (fabs(y)<epsilon && x>=2);
}

static double accessCost(const Plan &plan, int floor, const Rect *trial, const int *indices, int count) {
    double cost=0;
    for (int i=0;i<count;++i) {
        int index=indices[i];
        Kind kind=plan.spaces[index].kind;
        if (kind==Garden || kind==Parking || kind==Balcony) continue;
        bool entrance=false,publicRoom=false,hasAccess=false;
        for (int j=0;j<plan.spaces.count;++j) {
            const Space &s=plan.spaces[j];
            if (s.floor!=floor || j==index || s.kind==Bath || s.kind==Bedroom || s.kind==Utility) continue;
            bool stairs=s.kind==Stairs;
            if (!adjacent(trial[index],stairs ? s.bounds : trial[j])) continue;
            hasAccess=true;
            if (stairs) entrance=true;
            if (s.kind==Hall || s.kind==Passage) publicRoom=true;
        }
        if (!hasAccess && kind!=Bath) cost+=35;
        if (kind==Hall && entrance) cost-=30;
        if (kind==Bath && entrance && !publicRoom) cost+=12;
        if (kind==Bedroom && !publicRoom) cost+=16;
        if (kind!=Hall && publicRoom) cost-=5;
    }
    return cost;
}

static bool arrangeShallowFloor(Plan &plan, int floor, int alternative) {
    int hall=-1,bedroom=-1,kitchen=-1,bath=-1,stairs=-1,passage=-1;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=floor) continue;
        int *slot=nullptr;
        switch (s.kind) {
            case Hall: slot=&hall;break;
            case Bedroom: slot=&bedroom;break;
            case Kitchen: slot=&kitchen;break;
            case Bath: slot=&bath;break;
            case Stairs: slot=&stairs;break;
            case Passage: slot=&passage;break;
            default: return false;
        }
        if (*slot!=-1) return false;
        *slot=i;
    }
    if (hall<0 || bedroom<0 || kitchen<0 || bath<0 || stairs<0) return false;
    Rect site=layout(plan.plot),fixed=plan.spaces[stairs].bounds;
    double width=site.w-fixed.w;
    if (fabs(right(fixed)-right(site))>epsilon || fabs(fixed.y-site.y)>epsilon ||
        fixed.h<site.h-1 || site.h<11 || site.h>16 || width<28) return false;
    double corridor=fmin(3.75,site.h*.27);
    double service=fmin(15,fmax(11,width*.39));
    double sleep=(width-service)*.46;
    double living=width-service-sleep;
    double wash=fmax(4.3,service*.4);
    double x=site.x+sleep;
    Rect path={x,bottom(site)-corridor,service,corridor};
    Plan next=plan;
    next.spaces[bedroom].bounds={site.x,site.y,sleep,site.h};
    next.spaces[hall].bounds={x+service,site.y,living,site.h};
    bool reverse=alternative%2;
    next.spaces[bath].bounds={reverse ? x+service-wash : x,site.y,wash,site.h-corridor};
    next.spaces[kitchen].bounds={reverse ? x : x+wash,site.y,service-wash,site.h-corridor};
    if (passage>=0) next.spaces[passage].bounds=path;
    else {
        passage=next.spaces.count;
        if (!addSpace(next,floor,Passage,path)) return false;
    }
    const int route[]={hall,bedroom,kitchen,bath,stairs};
    for (int i : route) {
        int a=next.spaces[i].id;
        int b=next.spaces[i==stairs ? hall : passage].id;
        if (!linked(next,a,b) && !toggleLink(next,a,b,true)) return false;
    }
    plan=next;
    return true;
}

static bool arrange(Plan &plan, int floor, int alternative, int stairIndex) {
    for (int i=0;i<plan.spaces.count;++i) if (plan.spaces[i].kind==Cutout) return false;
    bool movingStairs=stairIndex>=0;
    if (arrangeShallowFloor(plan,floor,alternative)) {
        updateConnections(plan);
        orientFurniture(plan,floor);
        return true;
    }
    Records<int> indices,bySize;
    Records<bool> steps;
    Records<double> share(plan.spaces.count);
    steps.clear(plan.spaces.count);
    bool fixed=false;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        share[i]=weight(s);
        if (s.floor!=floor) continue;
        if (s.kind==Stairs) fixed=steps[i]=true;
        else indices.append()=i;
    }
    int count=indices.count;
    if (!count) return false;
    bySize.resize(count);
    for (int i=0;i<count;++i) {
        int j=i;
        while (j>0 && weight(plan.spaces[bySize[j-1]])<weight(plan.spaces[indices[i]])) {
            bySize[j]=bySize[j-1];
            --j;
        }
        bySize[j]=indices[i];
    }
    Rect site=layout(plan.plot);
    Records<Rect> best(plan.spaces.count),trial(plan.spaces.count),sections;
    Records<int> groups(count),order(count);
    Rect passage={};
    double score=1e8;
    for (int orientation=0;orientation<=(fixed ? 1 : 0);++orientation) {
        int available=freeSections(plan,site,steps,orientation!=0,sections);
        if (!available) continue;
        int largest=groupRooms(sections.data,available,count,groups.data);
        if (movingStairs && !floor && available>largest && bottom(sections[largest])>bottom(sections[largest-1]) &&
            fabs(area(sections[largest])-area(sections[largest-1]))<epsilon) {
            Rect back=sections[largest-1];
            sections[largest-1]=sections[largest];
            sections[largest]=back;
        }
        int smallest=fixed && largest>2 ? 2 : largest;
        for (int n=largest;n>=smallest;--n) {
            if (n!=largest) groupRooms(sections.data,n,count,groups.data);
            int orders=count<12 ? count : 12;
            for (int shift=0;shift<orders*2;++shift) {
                const int *sequence=shift<orders ? indices.data : bySize.data;
                for (int i=0;i<count;++i) order[i]=sequence[(i+shift%orders+alternative)%count];
                int variants=count<3 ? 8 : 32;
                for (int k=0;k<variants;++k) {
                    int variant=(k+alternative)%variants;
                    int first=0;
                    for (int i=0;i<n;++i) {
                        divide(plan,sections[i],order.data+first,groups[i],variant,trial.data,share.data);
                        first+=groups[i];
                    }
                    double cost=0,difference=0;
                    for (int i=0;i<count;++i) {
                        int index=indices[i];
                        const Space &s=plan.spaces[index];
                        Rect r=trial[index];
                        cost+=penalty(s.kind,r,site);
                        difference+=fabs(r.x-s.bounds.x)+fabs(r.y-s.bounds.y)+fabs(r.w-s.bounds.w)+fabs(r.h-s.bounds.h);
                    }
                    if ((!movingStairs && difference<epsilon) || cost>=1e8) continue;
                    if (movingStairs) {
                        bool blocked=false;
                        for (int i=0;i<count;++i) {
                            int index=indices[i];
                            const Space &s=plan.spaces[index];
                            if (furnitureWarning(s.kind,trial[index])) {blocked=true;break;}
                            if (!floor && s.kind==Parking && bottom(trial[index])<bottom(site)-epsilon) {blocked=true;break;}
                            if (s.kind==Passage && adjacent(trial[index],plan.spaces[stairIndex].bounds)) cost-=5;
                            if (s.kind==Passage && !floor && bottom(trial[index])>=bottom(site)-epsilon) cost-=6;
                            if (s.kind==Passage && area(trial[index])>55) cost+=.16*(area(trial[index])-55);
                        }
                        if (blocked) continue;
                        cost+=.1*difference/(site.w+site.h);
                    }
                    for (int i=n;i<available;++i) cost+=25*area(sections[i])/area(site);
                    cost+=accessCost(plan,floor,trial.data,indices.data,count);
                    if (cost>=score) continue;
                    for (int i=0;i<count;++i) best[indices[i]]=trial[indices[i]];
                    passage={};
                    if (!movingStairs && count>=2 && available==n+1 && plan.spaces.count<spaceLimit) {
                        Rect gap=sections[n];
                        int neighbors=0;
                        for (int i=0;i<count;++i) if (adjacent(gap,trial[indices[i]])) ++neighbors;
                        if (neighbors>=2 && fmin(gap.w,gap.h)<=7) passage=gap;
                    }
                    score=cost;
                }
            }
        }
    }
    if (score>=1e8) return false;
    for (int i=0;i<count;++i) plan.spaces[indices[i]].bounds=best[indices[i]];
    if (passage.w) addSpace(plan,floor,Passage,passage);
    updateConnections(plan);
    connectFloor(plan,floor);
    orientFurniture(plan,floor);
    return true;
}

bool arrangeFloor(Plan &plan, int floor, int alternative) {
    return arrange(plan,floor,alternative,-1);
}

Rect stairPosition(const Plot &plot, Rect stairs, int position) {
    Rect site=layout(plot);
    return {site.x+(site.w-stairs.w)*(position%3)*.5,site.y+(site.h-stairs.h)*(position/3)*.5,
            stairs.w,stairs.h};
}

static bool connectMovedFloors(Plan &plan, const int *stairs) {
    updateConnections(plan);
    for (int i=0;i<plan.links.count;++i) {
        Link link=plan.links[i];
        if (link.automatic) continue;
        const Space &a=plan.spaces[findSpace(plan,link.a)],&b=plan.spaces[findSpace(plan,link.b)];
        if (a.floor==b.floor && stairs[a.floor]>=0 && !opening(plan,a,b).width) return false;
    }
    for (int i=0;i<plan.floors;++i) if (stairs[i]>=0) connectNearest(plan,plan.spaces[stairs[i]].id);
    for (int i=0;i<plan.spaces.count;++i) {
        PlanReview report;
        inspectPlan(plan,report);
        if (!report.count) return true;
        const Concern &issue=report.concerns[0];
        if (issue.problem!=NoDoor || issue.neighbor<0 || stairs[issue.floor]<0) return false;
        if (!toggleLink(plan,plan.spaces[issue.index].id,plan.spaces[issue.neighbor].id,true)) return false;
    }
    return false;
}

static bool fitMovedStairs(Plan &plan, const Plan &before, const int *stairs, Rect target,bool reverse=false) {
    Plan next=before;
    for (int floor=0;floor<before.floors;++floor) {
        int stair=stairs[floor];
        if (stair<0) continue;
        Space &s=next.spaces[stair];
        s.bounds=target;
        if (reverse) s.turns=(s.turns+2)%4;
        if (fits(next,floor,target,s.id)) continue;
        if (!arrange(next,floor,0,stair) || !fits(next,floor,target,s.id)) return false;
    }
    if (!connectMovedFloors(next,stairs)) return false;
    for (int i=next.links.count-1;i>=0;--i) {
        const Link &link=next.links[i];
        if (!link.automatic || !(link.door==DoorChoice{})) continue;
        const Space &a=next.spaces[findSpace(next,link.a)],&b=next.spaces[findSpace(next,link.b)];
        if (a.floor==b.floor && stairs[a.floor]>=0 && (a.kind==Stairs || b.kind==Stairs) &&
            !opening(next,a,b).width) next.links[i]=next.links[--next.links.count];
    }
    for (int i=0;i<next.spaces.count;++i) {
        const Space &s=next.spaces[i];
        if (stairs[s.floor]>=0 && s.kind!=Stairs && s.decor.layout==Automatic && !s.decor.count)
            clearDoorway(next,i,true);
    }
    next.mode=Manual;
    plan=next;
    return true;
}

static bool trimAroundFlight(Plan &plan,int index) {
    const Space &stairs=plan.spaces[index];
    Rect r=stairs.bounds;
    for (int i=0;i<plan.spaces.count;++i) {
        Space &room=plan.spaces[i];
        if (room.floor!=stairs.floor || i==index || !overlaps(r,room.bounds)) continue;
        if (room.kind==Stairs) return false;
        Rect old=room.bounds;
        Rect options[]={{old.x,old.y,r.x-old.x,old.h},{right(r),old.y,right(old)-right(r),old.h},
                        {old.x,old.y,old.w,r.y-old.y},{old.x,bottom(r),old.w,bottom(old)-bottom(r)}};
        Rect best={};
        for (Rect trial:options) {
            if (trial.w<2.5 || trial.h<2.5 || area(trial)<=area(best) || furnitureWarning(room.kind,trial)) continue;
            if (room.decor.layout!=Automatic && room.decor.layout!=Individual && room.decor.layout!=Unfurnished &&
                !configurationFits(room.decor.layout,trial)) continue;
            best=trial;
        }
        if (!best.w) return false;
        if (best.x>r.x && best.x-r.x<1 && best.y>=bottom(r)-epsilon) {
            Rect wider={r.x,best.y,right(best)-r.x,best.h};
            if (fits(plan,room.floor,wider,room.id)) best=wider;
        }
        room.bounds=best;
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &path=plan.spaces[i];
        if (path.kind!=Passage || path.floor!=stairs.floor || !adjacent(path.bounds,r) || opening(plan,stairs,path).width) continue;
        Rect b=path.bounds;
        int turn=roomTurn(stairs);
        if ((turn==1 || (turn==3 && b.x-r.x<3)) && b.x>r.x) {
            Rect adjusted={r.x,b.y,right(b)-r.x,b.h};
            if (editBounds(plan,plan,i,adjusted,true)) b=adjusted;
        }
        if (turn==3 && right(b)<right(r)) b.w=right(r)-b.x;
        if (turn==2 && b.y>r.y) {b.h=bottom(b)-r.y;b.y=r.y;}
        if (turn==0 && bottom(b)<bottom(r)) b.h=bottom(r)-b.y;
        if (!sameBounds(b,path.bounds) && fits(plan,path.floor,b,path.id)) editBounds(plan,plan,i,b,false);
    }
    return true;
}

static bool connectLanding(Plan &plan,int index) {
    const Space &stairs=plan.spaces[index];
    int best=-1;
    double score=-1;
    Rect extension={};
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (room.floor!=stairs.floor || room.kind==Stairs || room.kind==Bath) continue;
        int link=linkIndex(plan,room.id,stairs.id);
        if (link>=0 && opening(plan,stairs,room,plan.links[link].door).width) return true;
        Rect a=stairs.bounds,b=room.bounds;
        if (!adjacent(a,b)) {
            if (room.kind!=Passage && !room.wallFree) continue;
            if (b.y>bottom(a)) {b.h=bottom(b)-bottom(a);b.y=bottom(a);}
            else if (bottom(b)<a.y) b.h=a.y-b.y;
            else if (b.x>right(a)) {b.w=right(b)-right(a);b.x=right(a);}
            else if (right(b)<a.x) b.w=a.x-b.x;
            if (!adjacent(a,b) || !fits(plan,room.floor,b,room.id)) continue;
        }
        Space candidate=room;
        candidate.bounds=b;
        Opening gap=opening(plan,stairs,candidate);
        if (!gap.width) continue;
        double value=gap.width+(room.kind==Passage || room.kind==Hall ? 10 : 0)+(room.kind==Bedroom ? 0 : 4);
        if (value>score) {best=i;score=value;extension=b;}
    }
    if (best<0) {
        int turn=roomTurn(stairs);
        Rect a=stairs.bounds;
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &room=plan.spaces[i];
            if (room.floor!=stairs.floor || (room.kind!=Passage && room.kind!=Hall && !room.wallFree) || i==index) continue;
            Rect b=room.bounds;
            double width=mm(1200);
            Rect bridge={};
            if (turn==3 && right(b)<right(a)) bridge={right(b),bottom(a),right(a)-right(b),width};
            if (turn==1 && b.x>a.x) bridge={a.x,bottom(a),b.x-a.x,width};
            if (turn==2 && b.y>a.y) bridge={a.x-width,a.y,width,b.y-a.y};
            if (turn==0 && bottom(b)<bottom(a)) bridge={a.x-width,bottom(b),width,bottom(a)-bottom(b)};
            if (bridge.w<3 || bridge.h<3 || !fits(plan,room.floor,bridge)) continue;
            Space path={0,room.floor,Passage,bridge,0,{}};
            path.wallFree=!room.floor && room.wallFree;
            if (!opening(plan,stairs,path).width || !opening(plan,path,room).width) continue;
            int from=stairs.id,to=room.id;
            int added=addSpace(plan,room.floor,Passage,bridge);
            if (!added) break;
            plan.spaces[plan.spaces.count-1].wallFree=path.wallFree;
            return toggleLink(plan,from,added,true) && toggleLink(plan,to,added,true);
        }
        return false;
    }
    Space &next=plan.spaces[best];
    next.bounds=extension;
    return toggleLink(plan,stairs.id,next.id,true);
}

static void extendEntryPassage(Plan &plan,int stair) {
    Opening door={};
    if (plan.entrance.mode!=AutomaticEntrance || frontEntry(plan,door)) return;
    for (int i=0;i<plan.spaces.count;++i) {
        Space &path=plan.spaces[i];
        if (path.floor || path.kind!=Passage || !linked(plan,path.id,plan.spaces[stair].id)) continue;
        for (int j=0;j<plan.spaces.count;++j) {
            Space &garden=plan.spaces[j];
            if (garden.floor || garden.kind!=Garden || garden.decor.count || !adjacent(path.bounds,garden.bounds)) continue;
            Rect a=path.bounds,b=garden.bounds;
            int side=fabs(bottom(a)-b.y)<epsilon ? FrontSide : fabs(bottom(b)-a.y)<epsilon ? BackSide :
                     fabs(right(a)-b.x)<epsilon ? RightSide : LeftSide;
            if (plan.plot.sides[side]!=Road) continue;
            Point center=localPoint(b,{midX(a),midY(a)},side);
            double w=side%2 ? a.h : a.w,h=side%2 ? a.w : a.h;
            Rect lane={center.x-w*.5,center.y-h*.5,w,h},yard={0,0,side%2 ? b.h : b.w,side%2 ? b.w : b.h};
            if (fabs(lane.y-yard.h)>epsilon) continue;
            if (fabs(lane.x)<epsilon) {yard.x=lane.w;yard.w-=lane.w;}
            else if (fabs(right(lane)-yard.w)<epsilon) yard.w-=lane.w;
            else continue;
            if (yard.w<3) continue;
            lane.h+=lane.y;
            lane.y=0;
            path.bounds=turnBounds(b,lane,side);
            garden.bounds=turnBounds(b,yard,side);
            if (frontEntry(plan,door) && opening(plan,path,plan.spaces[stair]).width) return;
            path.bounds=a;
            garden.bounds=b;
        }
    }
}

bool fitStairOpening(Plan &plan,int index,Rect target) {
    if (!fits(plan,-1,target)) return false;
    Records<int,4> stack;
    for (int i=index;i>=0;i=linkedFlight(plan,plan.spaces[i],1)) stack.append()=i;
    for (int i=linkedFlight(plan,plan.spaces[index],-1);i>=0;i=linkedFlight(plan,plan.spaces[i],-1)) stack.append()=i;
    for (int j=0;j<stack.count;++j) plan.spaces[stack[j]].bounds=target;
    for (int j=0;j<stack.count;++j) {
        int stair=stack[j];
        int level=plan.spaces[stair].floor;
        if (fits(plan,level,target,plan.spaces[stair].id)) continue;
        if (!trimAroundFlight(plan,stair) && !arrange(plan,level,0,stair)) return false;
        if (!fits(plan,level,target,plan.spaces[stair].id)) return false;
    }
    for (int j=0;j<stack.count;++j) if (!plan.spaces[stack[j]].floor) extendEntryPassage(plan,stack[j]);
    for (int i=plan.links.count-1;i>=0;--i) {
        Link &link=plan.links[i];
        const Space &a=plan.spaces[findSpace(plan,link.a)],&b=plan.spaces[findSpace(plan,link.b)];
        if (a.floor!=b.floor) continue;
        bool affected=false;
        for (int j=0;j<stack.count;++j) if (a.floor==plan.spaces[stack[j]].floor) affected=true;
        if (!affected || opening(plan,a,b,link.door).width) continue;
        if (opening(plan,a,b).width) {link.door.position=-1;link.door.width=0;}
        else link=plan.links[--plan.links.count];
    }
    for (int j=0;j<stack.count;++j) connectLanding(plan,stack[j]);
    for (int i=0;i<plan.spaces.count;++i) {
        PlanReview review;
        inspectPlan(plan,review);
        int j=0;
        while (j<review.count && (review.concerns[j].problem!=NoDoor || review.concerns[j].neighbor<0)) ++j;
        if (j==review.count) break;
        const Concern &c=review.concerns[j];
        int a=plan.spaces[c.index].id,b=plan.spaces[c.neighbor].id;
        if (linked(plan,a,b) || !toggleLink(plan,a,b,true)) break;
    }
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.kind==Stairs) continue;
        bool affected=false;
        for (int j=0;j<stack.count;++j) if (s.floor==plan.spaces[stack[j]].floor) affected=true;
        if (!affected) continue;
        if (s.decor.layout==Individual && !furnitureFits(plan,s)) refitFurniture(plan,i);
        else clearDoorway(plan,i,true);
    }
    return true;
}

bool moveStairs(Plan &plan, const Plan &before, int index, Rect target) {
    if (index<0 || index>=before.spaces.count || before.spaces[index].kind!=Stairs) return false;
    const Space &selected=before.spaces[index];
    if (!memcmp(&target,&selected.bounds,sizeof(Rect))) {plan=before;return true;}
    Records<int> stairs(before.floors);
    for (int i=0;i<before.floors;++i) stairs[i]=-1;
    stairs[selected.floor]=index;
    for (int direction=-1;direction<=1;direction+=2) {
        int previous=index;
        for (int level=selected.floor+direction;level>=0 && level<before.floors;level+=direction) {
            for (int j=0;j<before.spaces.count;++j) {
                const Space &s=before.spaces[j];
                if (s.floor!=level || !matchingStairs(before.spaces[previous],s) || !linked(before,before.spaces[previous].id,s.id)) continue;
                stairs[level]=j;
                break;
            }
            if (stairs[level]<0) break;
            previous=stairs[level];
        }
    }
    if (fitMovedStairs(plan,before,stairs.data,target)) return true;
    Rect site=layout(before.plot);
    int position=-1;
    for (int i=0;i<9;++i) {
        Rect r=stairPosition(before.plot,target,i);
        if (fabs(r.x-target.x)<epsilon && fabs(r.y-target.y)<epsilon) {position=i;break;}
    }
    if (position<0) return false;
    const Point sizes[]={{7,12.5},{6,12.5},{5.5,12.5},{12.5,6},{12.5,5.5},{7,12},{7,11},{6,10},{5.5,8},{10,6},{4,20},{3.5,20},{4.5,12},{3.5,12}};
    for (Point size:sizes) {
        if ((size.x==target.w && size.y==target.h) || size.x>site.w || size.y>site.h) continue;
        Rect candidate=stairPosition(before.plot,{0,0,size.x,size.y},position);
        if (fitMovedStairs(plan,before,stairs.data,candidate)) return true;
        if ((size.x<5.5 || size.x>size.y) && fitMovedStairs(plan,before,stairs.data,candidate,true)) return true;
    }
    return false;
}

bool swapSpaces(Plan &plan, int a, int b) {
    int i=findSpace(plan,a),j=findSpace(plan,b);
    if (i<0 || j<0 || i==j) return false;
    Space &first=plan.spaces[i], &second=plan.spaces[j];
    if (first.floor!=second.floor || first.kind==Stairs || second.kind==Stairs) return false;
    if ((first.kind==Parking && !carFits(second.bounds)) || (second.kind==Parking && !carFits(first.bounds))) return false;
    Rect r=first.bounds;
    first.bounds=second.bounds;
    second.bounds=r;
    bool doorA=false,doorB=false;
    for (int k=plan.links.count-1;k>=0;--k) {
        Link &door=plan.links[k];
        if (!door.automatic) continue;
        if (door.a!=a && door.a!=b && door.b!=a && door.b!=b) continue;
        door.a=door.a==a ? b : door.a==b ? a : door.a;
        door.b=door.b==a ? b : door.b==b ? a : door.b;
        if (door.a==a || door.b==a) doorA=true;
        if (door.a==b || door.b==b) doorB=true;
        for (int n=0;n<plan.links.count;++n) {
            const Link &other=plan.links[n];
            if (other.automatic) continue;
            if ((door.a==other.a && door.b==other.b) || (door.a==other.b && door.b==other.a)) {
                door=plan.links[--plan.links.count];
                break;
            }
        }
    }
    if (!doorA) connectNearest(plan,a);
    if (!doorB) connectNearest(plan,b);
    return true;
}

static bool lacksWindow(const Plan &plan,Kind kind,Rect r,Rect region) {
    if (kind!=Bedroom && kind!=Hall && kind!=Kitchen && kind!=Office && kind!=Dining) return false;
    for (int side=0;side<4;++side)
        if (fabs(wallLine(r,side)-wallLine(region,side))<epsilon && !closedBoundary(plan.plot,side)) return false;
    return true;
}

static bool joinFloor(Plan &plan,const Plan &before,int floor,const Records<bool> &fixed) {
    for (int i=plan.links.count-1;i>=0;--i) {
        const Link link=plan.links[i];
        const Space &a=plan.spaces[findSpace(plan,link.a)],&b=plan.spaces[findSpace(plan,link.b)];
        if (a.floor!=floor || b.floor!=floor) continue;
        if (!fixed[findSpace(plan,link.a)] || !fixed[findSpace(plan,link.b)]) plan.links[i].door.position=-1;
        if (!opening(plan,a,b,plan.links[i].door).width) plan.links[i]=plan.links[--plan.links.count];
    }
    connectFloor(plan,floor);
    for (int i=0;i<plan.spaces.count;++i) {
        PlanReview review;
        inspectPlan(plan,review,true);
        int j=0;
        while (j<review.count && (review.concerns[j].problem!=NoDoor || review.concerns[j].neighbor<0)) ++j;
        if (j==review.count) break;
        if (!toggleLink(plan,plan.spaces[review.concerns[j].index].id,plan.spaces[review.concerns[j].neighbor].id,true)) break;
    }
    orientFurniture(plan,floor);
    for (int i=0;i<before.spaces.count;++i) {
        Space &room=plan.spaces[i];
        if (room.floor!=floor || room.kind==Stairs) continue;
        if (fixed[i]) {room=before.spaces[i];continue;}
        if (room.decor.layout==Individual) refitFurniture(plan,i);
        else if (room.decor.layout!=Automatic && furnitureWarning(plan,room)) room.decor.layout=Automatic;
        clearDoorway(plan,i,true);
        Opening door;
        double clearance=0;
        bool furnished=roomFittings(before,before.spaces[i]).count>0;
        if (!hasFittings(room.kind) && ((furnished && !roomFittings(plan,room).count) || blockingPiece(plan,room,door,&clearance)>=0)) {
            room.decor.layout=Automatic;
            room.decor.count=0;
            clearDoorway(plan,i,true);
        }
        if (furnished && !roomFittings(plan,room).count) return false;
    }
    PlanReview now,then;
    inspectAccess(plan,now);
    inspectAccess(before,then);
    return now.count<=then.count;
}

int otherLayouts(const Plan &plan,int floor,const Records<int> &kept,Plan *result,int most,int skip) {
    Records<int> indices;
    Records<bool> fixed;
    Records<double> share(plan.spaces.count);
    fixed.clear(plan.spaces.count);
    Rect region={};
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        share[i]=area(s.bounds);
        if (s.floor!=floor) continue;
        bool stays=s.kind==Stairs || s.kind==Balcony || s.kind==Parking || s.kind==Garden || s.kind==Cutout;
        for (int j=0;j<kept.count;++j) if (kept[j]==s.id) stays=true;
        fixed[i]=stays;
        if (stays) continue;
        Rect r=s.bounds;
        if (!indices.count) region=r;
        else {
            double x=fmin(region.x,r.x),y=fmin(region.y,r.y);
            region={x,y,fmax(right(region),right(r))-x,fmax(bottom(region),bottom(r))-y};
        }
        indices.append()=i;
    }
    int count=indices.count;
    if (count<2) return 0;
    constexpr int pool=48;
    Records<Rect> trial(plan.spaces.count),bounds(pool*count),sections;
    Records<double> costs(pool);
    Records<int> groups(count),order(count);
    int found=0;
    for (int i=0;i<plan.spaces.count;++i) trial[i]=plan.spaces[i].bounds;
    double spread=count*fmin(region.w,region.h);
    auto consider=[&](double cost) {
        double difference=0;
        for (int i=0;i<count;++i) {
            const Space &s=plan.spaces[indices[i]];
            Rect r=trial[indices[i]],old=s.bounds;
            double ratio=fmax(r.w/r.h,r.h/r.w),growth=area(r)/area(old);
            if (s.kind!=Passage && (ratio>fmax(2.6,fmax(old.w/old.h,old.h/old.w)) || growth<.55 || growth>1.8)) return;
            cost+=penalty(s.kind,r,region)+4*fabs(log(growth));
            if (cost>=1e8 || (!furnitureWarning(s.kind,old) && furnitureWarning(s.kind,r))) return;
            if (lacksWindow(plan,s.kind,r,region)) cost+=14;
            difference+=fabs(midX(r)-midX(old))+fabs(midY(r)-midY(old));
        }
        if (difference<.12*spread) return;
        cost+=accessCost(plan,floor,trial.data,indices.data,count);
        int place=found;
        for (int k=0;k<found;++k) {
            double change=0;
            for (int i=0;i<count;++i) {
                Rect a=trial[indices[i]],b=bounds[k*count+i];
                change+=fabs(midX(a)-midX(b))+fabs(midY(a)-midY(b));
            }
            if (change>=.12*spread) continue;
            if (cost>=costs[k]) return;
            place=k;
            break;
        }
        if (place==pool) {
            place=0;
            for (int k=1;k<pool;++k) if (costs[k]>costs[place]) place=k;
            if (cost>=costs[place]) return;
        }
        for (int i=0;i<count;++i) {
            const Space &s=plan.spaces[indices[i]];
            if (!hasFittings(s.kind)) continue;
            Space moved=s;
            moved.bounds=trial[indices[i]];
            if (!fittings(s.kind,s.decor,roomTurn(moved)%2 ? moved.bounds.h : moved.bounds.w,roomTurn(moved)%2 ? moved.bounds.w : moved.bounds.h).count) return;
        }
        if (place==found) ++found;
        costs[place]=cost;
        for (int i=0;i<count;++i) bounds[place*count+i]=trial[indices[i]];
    };
    auto swapRooms=[&](int a,int b) {
        Rect r=trial[indices[a]];
        trial[indices[a]]=trial[indices[b]];
        trial[indices[b]]=r;
    };
    for (int a=0;a<count;++a) for (int b=a+1;b<count;++b) {
        swapRooms(a,b);
        consider(0);
        for (int c=a;c<count;++c) for (int d=c+1;d<count;++d) {
            if (c==a && d<=b) continue;
            swapRooms(c,d);
            consider(0);
            swapRooms(c,d);
        }
        swapRooms(a,b);
    }
    for (int flip=1;flip<4;++flip) {
        bool clear=true;
        for (int i=0;i<count;++i) {
            Rect r=plan.spaces[indices[i]].bounds;
            if (flip&1) r.x=2*midX(region)-right(r);
            if (flip&2) r.y=2*midY(region)-bottom(r);
            trial[indices[i]]=r;
            for (int j=0;j<plan.spaces.count;++j) if (fixed[j] && overlaps(r,plan.spaces[j].bounds)) clear=false;
        }
        if (clear) consider(0);
    }
    unsigned seed=1;
    int orders=count<4 ? count*(count-1) : 80;
    for (int orientation=0;orientation<2;++orientation) {
        int available=freeSections(plan,region,fixed,orientation!=0,sections);
        if (!available) continue;
        int largest=groupRooms(sections.data,available,count,groups.data);
        for (int n=largest;n>=1 && n>=largest-1;--n) {
            if (n!=largest) groupRooms(sections.data,n,count,groups.data);
            double empty=0;
            for (int i=n;i<available;++i) empty+=area(sections[i]);
            for (int attempt=0;attempt<orders;++attempt) {
                for (int i=0;i<count;++i) order[i]=indices[i];
                for (int i=count-1;i>0;--i) {
                    seed=seed*1664525u+1013904223u;
                    int j=(int)((seed>>16)%(unsigned)(i+1)),swap=order[i];
                    order[i]=order[j];
                    order[j]=swap;
                }
                for (int variant=0;variant<32;++variant) {
                    int first=0;
                    for (int i=0;i<n;++i) {
                        divide(plan,sections[i],order.data+first,groups[i],variant,trial.data,share.data);
                        first+=groups[i];
                    }
                    consider(30*empty/area(region));
                }
            }
        }
    }
    int made=0;
    while (made<most) {
        int best=-1;
        for (int k=0;k<found;++k) if (costs[k]<1e8 && (best<0 || costs[k]<costs[best])) best=k;
        if (best<0) break;
        costs[best]=1e9;
        Plan &next=result[made];
        next=plan;
        for (int i=0;i<count;++i) next.spaces[indices[i]].bounds=bounds[best*count+i];
        if ((!validProjections(next) && validProjections(plan)) || !joinFloor(next,plan,floor,fixed)) continue;
        if (skip-->0) continue;
        next.mode=Manual;
        ++made;
    }
    return made;
}
