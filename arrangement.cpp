#include "plan.h"

static constexpr int sectionLimit=spaceLimit*4;

static void include(Rect *sections, int &count, Rect r) {
    if (r.w>=2.5 && r.h>=2.5 && count<sectionLimit) sections[count++]=r;
}

static int sectionsAroundStairs(const Plan &plan, int floor, bool horizontal, Rect *sections) {
    int count=1;
    sections[0]=layout(plan.plot);
    for (int i=0;i<plan.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=floor || s.kind!=Stairs) continue;
        Rect stairs=s.bounds;
        for (int j=count-1;j>=0;--j) {
            Rect r=sections[j];
            if (!overlaps(r,stairs)) continue;
            sections[j]=sections[--count];
            double x=fmax(r.x,stairs.x),y=fmax(r.y,stairs.y);
            double last=fmin(right(r),right(stairs)),base=fmin(bottom(r),bottom(stairs));
            double left=horizontal ? r.x : x, width=horizontal ? r.w : last-x;
            double top=horizontal ? y : r.y, height=horizontal ? base-y : r.h;
            include(sections,count,{left,r.y,width,y-r.y});
            include(sections,count,{left,base,width,bottom(r)-base});
            include(sections,count,{r.x,top,x-r.x,height});
            include(sections,count,{last,top,right(r)-last,height});
        }
    }
    return count;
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

static void divide(const Plan &plan, Rect r, const int *indices, int count, int variant, Rect *result) {
    if (count==1) {result[indices[0]]=r;return;}
    double total=0;
    for (int i=0;i<count;++i) total+=weight(plan.spaces[indices[i]]);
    int split=1;
    double amount=weight(plan.spaces[indices[0]]);
    while (split<count-1) {
        double next=amount+weight(plan.spaces[indices[split]]);
        if (fabs(next-total*.5)>fabs(amount-total*.5)) break;
        amount=next;++split;
    }
    if (variant&8 && count>2) {
        split=count/2;
        amount=0;
        for (int i=0;i<split;++i) amount+=weight(plan.spaces[indices[i]]);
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
    if (vertical) {
        a.w=r.w*ratio;b.w=r.w-a.w;
        if (variant&2) a.x=right(b);
        else b.x=right(a);
    } else {
        a.h=r.h*ratio;b.h=r.h-a.h;
        if (variant&4) a.y=bottom(b);
        else b.y=bottom(a);
    }
    divide(plan,a,indices,split,variant,result);
    divide(plan,b,indices+split,count-split,variant&16 ? variant^6 : variant,result);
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
    for (int i=0;i<plan.count;++i) {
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
        for (int j=0;j<plan.count;++j) {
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
    for (int i=0;i<plan.count;++i) {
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
        passage=next.count;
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

bool arrangeFloor(Plan &plan, int floor, int alternative) {
    if (arrangeShallowFloor(plan,floor,alternative)) {
        updateConnections(plan);
        orientFurniture(plan,floor);
        return true;
    }
    int indices[spaceLimit],bySize[spaceLimit],count=0;
    bool fixed=false;
    for (int i=0;i<plan.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=floor) continue;
        if (s.kind==Stairs) fixed=true;
        else indices[count++]=i;
    }
    if (!count) return false;
    for (int i=0;i<count;++i) {
        int j=i;
        while (j>0 && weight(plan.spaces[bySize[j-1]])<weight(plan.spaces[indices[i]])) {
            bySize[j]=bySize[j-1];
            --j;
        }
        bySize[j]=indices[i];
    }
    Rect site=layout(plan.plot);
    Rect best[spaceLimit];
    Rect passage={};
    double score=1e8;
    for (int orientation=0;orientation<=(fixed ? 1 : 0);++orientation) {
        Rect sections[sectionLimit];
        int n=sectionsAroundStairs(plan,floor,orientation!=0,sections);
        if (!n) continue;
        int available=n;
        int groups[spaceLimit];
        n=groupRooms(sections,n,count,groups);
        int orders=count<12 ? count : 12;
        for (int shift=0;shift<orders*2;++shift) {
            int order[spaceLimit];
            const int *sequence=shift<orders ? indices : bySize;
            for (int i=0;i<count;++i) order[i]=sequence[(i+shift%orders+alternative)%count];
            int variants=count<3 ? 8 : 32;
            for (int k=0;k<variants;++k) {
                int variant=(k+alternative)%variants;
                Rect trial[spaceLimit];
                int first=0;
                for (int i=0;i<n;++i) {
                    divide(plan,sections[i],order+first,groups[i],variant,trial);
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
                if (difference<epsilon || cost>=1e8) continue;
                cost+=accessCost(plan,floor,trial,indices,count);
                if (cost>=score) continue;
                for (int i=0;i<count;++i) best[indices[i]]=trial[indices[i]];
                passage={};
                if (count>=2 && available==n+1 && plan.count<spaceLimit) {
                    Rect gap=sections[n];
                    int neighbors=0;
                    for (int i=0;i<count;++i) if (adjacent(gap,trial[indices[i]])) ++neighbors;
                    if (neighbors>=2 && fmin(gap.w,gap.h)<=7) passage=gap;
                }
                score=cost;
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
    for (int k=plan.linkCount-1;k>=0;--k) {
        Link &door=plan.links[k];
        if (!door.automatic) continue;
        if (door.a!=a && door.a!=b && door.b!=a && door.b!=b) continue;
        door.a=door.a==a ? b : door.a==b ? a : door.a;
        door.b=door.b==a ? b : door.b==b ? a : door.b;
        if (door.a==a || door.b==a) doorA=true;
        if (door.a==b || door.b==b) doorB=true;
        for (int n=0;n<plan.linkCount;++n) {
            const Link &other=plan.links[n];
            if (other.automatic) continue;
            if ((door.a==other.a && door.b==other.b) || (door.a==other.b && door.b==other.a)) {
                door=plan.links[--plan.linkCount];
                break;
            }
        }
    }
    if (!doorA) connectNearest(plan,a);
    if (!doorB) connectNearest(plan,b);
    return true;
}
