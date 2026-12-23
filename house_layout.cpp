#include "fittings.h"

struct RoomSize {
    double minimumWidth, minimumDepth, width, depth;
};

struct FloorLayout {
    Kind kind[13];
    Rect bounds[13];
    int count;
    double cost;
};

struct FloorLimits {
    bool compact=false,flexible=false,dining=false,sleeping=false;
    double allowance=0;
    const FloorLayout *avoid=nullptr;
};

static int scheme(const HomeOptions &options) {return options.variant%3;}

static RoomSize sizes(Kind kind,FloorLimits limits={}) {
    double extra=limits.allowance;
    bool compact=limits.compact;
    switch (kind) {
        case Hall: return {8+extra,10,15,16};
        case Bedroom: return {compact ? 7. : 7.5+extra,8+extra,12,12};
        case Kitchen: return {compact ? 5. : 6.+extra,6+extra,10,10};
        case Bath: return {compact ? 3.5 : 4.+extra,5+extra,6,7};
        case Dining: return {compact ? 6. : 7.+extra,7+extra,10,10};
        case Office: return {compact ? 5. : 6.+extra,6+extra,9,10};
        case Gym: return {5,7,11,12};
        case Balcony: return {3.5,4,6,8};
        case Terrace: return {5,5,14,12};
        case Utility: return {5,5,7,7};
        case Custom: return {5,5,10,10};
        case Passage: return {3+extra,3,4,12};
        default: return {3,3,4,12};
    }
}

struct Wing {
    double minimumWidth, minimumDepth, width, depth;
};

static RoomSize wingSize(Kind kind,FloorLimits limits) {
    RoomSize room=sizes(kind,limits);
    if (limits.compact) return {room.minimumDepth,room.minimumWidth,room.width,room.depth};
    return room;
}

static void include(Wing &wing,Kind kind,FloorLimits limits) {
    RoomSize room=wingSize(kind,limits);
    wing.minimumWidth=fmax(wing.minimumWidth,room.minimumWidth);
    wing.minimumDepth+=room.minimumDepth;
    wing.width=fmax(wing.width,room.width);
    wing.depth+=room.depth;
}

static double roomCost(Kind kind,Rect r) {
    double length=fmax(r.w,r.h),width=fmin(r.w,r.h);
    if (kind==Passage) return .9+area(r)/106;
    double excess=fmax(0,length/width-(kind==Hall ? 1.6 : 1.95));
    double cost=(kind==Hall ? 3.9 : 2.8)*excess*excess;
    RoomSize room=sizes(kind);
    double x=log(r.w/room.width),y=log(r.h/room.depth);
    cost+=(x*x+y*y)*2+(x-y)*(x-y);
    if (kind==Bath && area(r)>75) cost+=(area(r)-75)/20;
    if (kind==Hall) {
        if (area(r)>340) cost+=(area(r)-340)/28;
        if (area(r)<137) cost+=(137-area(r))/44;
    }
    if (kind==Kitchen) {
        if (area(r)>200) cost+=(area(r)-200)/55;
        if (width<8) cost+=(8-width)*.85;
        if (area(r)<80) cost+=(80-area(r))*.08;
    }
    if (kind==Bedroom) {
        if (area(r)>200) cost+=(area(r)-200)/40;
        if (width<10) cost+=(10-width)*1.05;
        if (area(r)<98) cost+=(98-area(r))*.097;
    }
    if (kind==Office && width<6.5) cost+=6.5-width;
    return cost;
}

static void append(FloorLayout &floor, Kind kind, Rect r) {
    floor.kind[floor.count]=kind;
    floor.bounds[floor.count++]=r;
    floor.cost+=roomCost(kind,r);
}

static Rect orient(Rect r, Rect site, bool turn) {
    if (turn) return {right(site)-bottom(r),site.y+site.h-right(r),r.h,r.w};
    return {site.x+r.x,site.y+r.y,r.w,r.h};
}

static Rect floorExtent(Rect site, Rect stairs, bool turn, double width, double length) {
    double w=fmin(site.w,turn ? length : width);
    double h=fmin(site.h,turn ? width : length);
    if (w+3>site.w) w=site.w;
    if (h+3>site.h) h=site.h;
    return {stairs.w ? right(site)-w : midX(site)-w*.5,stairs.w ? site.y : midY(site)-h*.5,w,h};
}

static bool sameArrangement(const FloorLayout &a,const FloorLayout &b) {
    for (int i=0;i<a.count;++i) {
        if (a.kind[i]==Passage) continue;
        bool found=false;
        for (int j=0;j<b.count && !found;++j)
            found=a.kind[i]==b.kind[j] && hypot(midX(a.bounds[i])-midX(b.bounds[j]),midY(a.bounds[i])-midY(b.bounds[j]))<4;
        if (!found) return false;
    }
    return true;
}

static void considerFloor(FloorLayout &best,FloorLayout &trial,Rect site,bool turn,const FloorLimits &limits) {
    if (limits.flexible) trial.cost+=8*fmax(0,fmax(site.w,site.h)/fmin(site.w,site.h)-2.2);
    if (best.count && trial.cost>=best.cost) return;
    if (limits.dining && !limits.sleeping) {
        Rect kitchen={},table={};
        for (int i=0;i<trial.count;++i) {
            if (trial.kind[i]==Kitchen) kitchen=trial.bounds[i];
            if (trial.kind[i]==Dining) table=trial.bounds[i];
        }
        if (sharedLength(kitchen,table)<4) trial.cost+=7;
        if (best.count && trial.cost>=best.cost) return;
    }
    int baths=0;
    bool attached=false;
    for (int i=0;i<trial.count;++i) {
        if (trial.kind[i]!=Bath) continue;
        ++baths;
        for (int j=0;j<trial.count;++j)
            if (trial.kind[j]==Bedroom && sharedLength(trial.bounds[i],trial.bounds[j])>=3) attached=true;
    }
    if (baths>1 && !attached) {
        trial.cost+=6;
        if (best.count && trial.cost>=best.cost) return;
    }
    for (int i=0;i<trial.count;++i) trial.bounds[i]=orient(trial.bounds[i],site,turn);
    if (!limits.avoid || !sameArrangement(trial,*limits.avoid)) best=trial;
}

static void planWings(FloorLayout &best, const Kind *rooms, int count, Kind common, Rect site, Rect stairs, bool turn, bool ground, double hallWeight, FloorLimits limits) {
    double stairWidth=turn ? stairs.h : stairs.w,stairDepth=turn ? stairs.w : stairs.h;
    RoomSize center=sizes(common,limits);
    if (common==Hall) center.width*=hallWeight;
    if ((turn ? site.w : site.h)<center.minimumDepth) return;
    for (int mask=0;mask<(1<<count);++mask) {
        Wing sides[2]={};
        for (int i=0;i<count;++i) include(sides[mask>>i&1],rooms[i],limits);
        double entry=ground && turn && sides[0].depth ? 3.5 : 0;
        Rect extent=site;
        if (limits.flexible) {
            double length=fmax(center.depth,fmax(sides[0].depth+entry,sides[1].depth+stairDepth));
            double middle=common==Hall ? limit(400/length,11,center.width) : center.width;
            double width=sides[0].width+middle+(stairWidth ? stairWidth : sides[1].width);
            extent=floorExtent(site,stairs,turn,width*1.1,length*1.08);
        }
        double w=turn ? extent.h : extent.w,h=turn ? extent.w : extent.h;
        if (sides[0].minimumDepth>h-entry || sides[1].minimumDepth>h-stairDepth+epsilon ||
            (stairWidth && sides[1].minimumWidth>stairWidth)) continue;
        double minimum=center.minimumWidth+sides[0].minimumWidth+(stairWidth ? stairWidth : sides[1].minimumWidth);
        if (minimum>w+epsilon) continue;
        double extra=w-minimum;
        double total=sides[0].width+center.width+(stairWidth ? 0 : sides[1].width);
        double left=sides[0].minimumWidth+extra*sides[0].width/total;
        double last=stairWidth ? stairWidth : sides[1].minimumWidth+extra*sides[1].width/total;
        double publicWidth=w-left-last;
        if (common==Passage && left>0 && publicWidth>5) {
            left+=publicWidth-5;
            publicWidth=5;
        }
        FloorLayout trial={};
        append(trial,common,{left,0,publicWidth,h});
        if (entry) append(trial,Passage,{0,0,left,entry});
        double top[]={entry,stairDepth};
        for (int i=0;i<count;++i) {
            int k=mask>>i&1;
            Wing side=sides[k];
            RoomSize room=wingSize(rooms[i],limits);
            double freeDepth=h-(k ? stairDepth : entry)-side.minimumDepth;
            double length=room.minimumDepth+room.depth/side.depth*freeDepth;
            Rect r={k ? w-last : 0,top[k],k ? last : left,length};
            append(trial,rooms[i],r);
            if (rooms[i]==Balcony && (k || turn) && top[k]>epsilon && bottom(r)<h-epsilon) trial.cost+=2;
            top[k]+=length;
        }
        if (stairWidth && !sides[1].depth) trial.cost+=stairWidth*(h-stairDepth)/15;
        considerFloor(best,trial,extent,turn,limits);
    }
}

static void planRow(FloorLayout &best, const Kind *rooms, int count, Kind common, Rect site, Rect stairs, bool turn, double hallWeight, FloorLimits limits) {
    double w=turn ? site.h : site.w,h=turn ? site.w : site.h;
    double stairWidth=turn ? stairs.h : stairs.w,stairDepth=turn ? stairs.w : stairs.h;
    if (limits.sleeping && stairWidth) h=stairDepth;
    double path=limits.sleeping ? fmin(4.2,h*.35) : fmin(4,h*.27);
    if (path<3 || count<2) return;
    double required=common==Hall ? 8 : 0;
    double preferred=common==Hall ? 14*hallWeight : 0;
    double lengthNeeded=fmax(stairDepth,common==Hall ? 16. : 0.);
    for (int i=0;i<count;++i) {
        RoomSize room=sizes(rooms[i],limits);
        if (h-path<room.minimumDepth) return;
        required+=room.minimumWidth;
        preferred+=room.width;
        lengthNeeded=fmax(lengthNeeded,room.depth+path);
    }
    if (limits.flexible) {
        site=floorExtent(site,stairs,turn,stairWidth+preferred*1.08,limits.sleeping ? h : lengthNeeded);
        w=turn ? site.h : site.w;
        if (!limits.sleeping) h=turn ? site.w : site.h;
    }
    double available=w-stairWidth;
    if (required>available) return;
    double extra=(available-required)/preferred;
    double living=common==Hall ? 8+extra*14*hallWeight : 0;
    double length=available-living;
    FloorLayout trial={};
    if (living) append(trial,Hall,{length,0,living,h});
    append(trial,Passage,{0,h-path,length,path});
    double x=0;
    for (int i=0;i<count;++i) {
        RoomSize room=sizes(rooms[i],limits);
        double width=room.minimumWidth+extra*room.width;
        append(trial,rooms[i],{x,0,width,h-path});
        x+=width;
    }
    if (!living && stairWidth && h-stairDepth>path-2) return;
    trial.cost+=stairWidth*(h-stairDepth)/15;
    limits.dining=false;
    considerFloor(best,trial,site,turn,limits);
}

static void includeInRow(Wing &row,Kind kind,FloorLimits limits) {
    RoomSize room=sizes(kind,limits);
    row.minimumWidth+=room.minimumWidth;
    row.minimumDepth=fmax(row.minimumDepth,room.minimumDepth);
    row.width+=room.width;
    row.depth=fmax(row.depth,room.depth);
}

static void appendRow(FloorLayout &trial,Rect area,const Kind *rooms,int count,Wing row,FloorLimits limits) {
    double x=area.x;
    for (int i=0;i<count;++i) {
        RoomSize room=sizes(rooms[i],limits);
        double width=room.minimumWidth+(area.w-row.minimumWidth)*room.width/row.width;
        append(trial,rooms[i],{x,area.y,width,area.h});
        x+=width;
    }
}

static void planCrossPassage(FloorLayout &best,const Kind *rooms,int count,Rect site,Rect stairs,bool turn,double hallWeight,FloorLimits limits) {
    double stairWidth=turn ? stairs.h : stairs.w,stairDepth=turn ? stairs.w : stairs.h;
    double available=turn ? site.h : site.w,depth=turn ? site.w : site.h;
    double path=fmax(3.75,3.25+limits.allowance*.5);
    if (stairDepth && stairDepth<path+5) return;
    RoomSize hall=sizes(Hall,limits);
    hall.width*=limit(hallWeight,.8,1.35);
    Wing rear={};
    for (int back=1;back<=count;++back) {
        includeInRow(rear,rooms[back-1],limits);
        if (rear.minimumWidth+stairWidth>available || (stairDepth && rear.minimumDepth+path>stairDepth)) break;
        Wing front={};
        for (int end=back;end<=count;++end) {
            if (end>back) includeInRow(front,rooms[end-1],limits);
            Wing side={};
            for (int i=end;i<count;++i) include(side,rooms[i],limits);
            double minimum=front.minimumWidth+hall.minimumWidth+side.minimumWidth;
            double minimumDepth=fmax(hall.minimumDepth,fmax(front.minimumDepth,side.minimumDepth));
            double backDepth=stairDepth ? stairDepth-path : fmin(rear.depth,depth-path-minimumDepth);
            if (minimum>available || backDepth<rear.minimumDepth || backDepth+path+minimumDepth>depth) continue;
            double preferred=front.width+hall.width+side.width;
            double width=fmax(rear.width+stairWidth,preferred);
            double length=backDepth+path+fmax(hall.depth,fmax(front.depth,side.depth));
            Rect extent=floorExtent(site,stairs,turn,width*1.055,length*1.055);
            double w=turn ? extent.h : extent.w,h=turn ? extent.w : extent.h;
            double extra=(w-minimum)/preferred;
            double left=front.minimumWidth+extra*front.width;
            double rightWidth=side.minimumWidth+extra*side.width;
            double hallWidth=w-left-rightWidth;
            if (w-stairWidth-left<3.5) continue;
            double y=backDepth+path,frontDepth=h-y;
            FloorLayout trial={};
            append(trial,Hall,{left,y,hallWidth,frontDepth});
            append(trial,Passage,{0,backDepth,w-stairWidth,path});
            appendRow(trial,{0,0,w-stairWidth,backDepth},rooms,back,rear,limits);
            appendRow(trial,{0,y,left,frontDepth},rooms+back,end-back,front,limits);
            for (int i=end;i<count;++i) {
                RoomSize room=sizes(rooms[i],limits);
                double d=room.minimumDepth+(frontDepth-side.minimumDepth)*room.depth/side.depth;
                append(trial,rooms[i],{w-rightWidth,y,rightWidth,d});
                y+=d;
            }
            considerFloor(best,trial,extent,turn,limits);
        }
    }
}

static void planEndHall(FloorLayout &best,const Kind *rooms,int count,Rect site,Rect stairs,bool turn,bool ground,double hallWeight,FloorLimits limits) {
    double stairWidth=turn ? stairs.h : stairs.w,stairDepth=turn ? stairs.w : stairs.h;
    double available=turn ? site.h : site.w,depth=turn ? site.w : site.h;
    RoomSize hall=sizes(Hall,limits);
    hall.width*=limit(hallWeight,.82,1.32);
    Wing rear={};
    for (int back=1;back<=count;++back) {
        includeInRow(rear,rooms[back-1],limits);
        double backDepth=fmin(rear.depth,depth-hall.minimumDepth);
        if (stairWidth) backDepth=fmin(backDepth,stairDepth-3.55);
        if (backDepth<rear.minimumDepth || rear.minimumWidth+stairWidth>available) break;
        Wing left={};
        for (int end=back;end<=count;++end) {
            if (end>back) {
                if (ground && turn) break;
                include(left,rooms[end-1],limits);
            }
            if (!stairWidth && end<count) continue;
            Wing side={};
            for (int i=end;i<count;++i) include(side,rooms[i],limits);
            if (side.minimumWidth>stairWidth || side.minimumDepth+stairDepth>depth ||
                left.minimumWidth+hall.minimumWidth+stairWidth>available || left.minimumDepth+backDepth>depth) continue;
            double width=fmax(left.width+hall.width,rear.width)+stairWidth;
            double length=fmax(backDepth+fmax(hall.depth,left.depth),stairDepth+side.depth);
            Rect extent=floorExtent(site,stairs,turn,width*1.045,length*1.035);
            double w=turn ? extent.h : extent.w,h=turn ? extent.w : extent.h;
            double extra=w-left.minimumWidth-hall.minimumWidth-stairWidth;
            double leftWidth=left.minimumWidth+extra*left.width/(left.width+hall.width);
            RoomSize first=sizes(rooms[0],limits);
            double firstWidth=first.minimumWidth+(w-stairWidth-rear.minimumWidth)*first.width/rear.width;
            leftWidth=fmin(leftWidth,firstWidth-3.5);
            if (leftWidth<left.minimumWidth) continue;
            FloorLayout trial={};
            append(trial,Hall,{leftWidth,backDepth,w-leftWidth-stairWidth,h-backDepth});
            appendRow(trial,{0,0,w-stairWidth,backDepth},rooms,back,rear,limits);
            double y=backDepth;
            for (int i=back;i<count;++i) {
                bool east=i>=end;
                if (i==end) y=stairDepth;
                const Wing &wing=east ? side : left;
                RoomSize room=sizes(rooms[i],limits);
                double extraDepth=h-(east ? stairDepth : backDepth)-wing.minimumDepth;
                double d=room.minimumDepth+extraDepth*room.depth/wing.depth;
                append(trial,rooms[i],{east ? w-stairWidth : 0,y,east ? stairWidth : leftWidth,d});
                y+=d;
            }
            if (stairWidth && !side.depth) trial.cost+=stairWidth*(h-stairDepth)/20;
            considerFloor(best,trial,extent,turn,limits);
        }
    }
}

static void planCentralHall(FloorLayout &best,Rect site,Rect stairs,bool dining) {
    double width=fmin(site.w,28);
    double living=width-stairs.w;
    double rear=dining ? limit(living*.6,8.75,11) : 9;
    double split=fmax(rear+10,stairs.h+5.5);
    if (stairs.w<6.75 || stairs.h<13 || living<15 || split+9.5>site.h) return;
    double bedroomWidth=width*.5;
    if (living-bedroomWidth<3.75) return;
    double front=fmin(13,site.h-split);
    double x=right(site)-width,y=site.y;
    FloorLayout trial={};
    append(trial,Hall,{x,y+rear,living,split-rear});
    append(trial,Kitchen,{x,y,dining ? living*.5 : living,rear});
    if (dining) append(trial,Dining,{x+living*.5,y,living*.5,rear});
    append(trial,Bath,{stairs.x,bottom(stairs),stairs.w,split-stairs.h});
    append(trial,Bedroom,{x,y+split,bedroomWidth,front});
    append(trial,Bedroom,{x+bedroomWidth,y+split,bedroomWidth,front});
    if (!best.count || trial.cost<best.cost) best=trial;
}

static FloorLayout homeFloor(Rect site, Rect stairs, HomeOptions options, int bedrooms, bool sleeping,double allowance) {
    FloorLayout usual={};
    if (options.variant>=3) {
        HomeOptions first=options;
        first.variant=scheme(options);
        usual=homeFloor(site,stairs,first,bedrooms,sleeping,allowance);
        if (!usual.count) return usual;
    }
    Kind rooms[10];
    int count=0;
    for (int i=0;i<bedrooms;++i) rooms[count++]=Bedroom;
    if (!sleeping) {
        rooms[count++]=Kitchen;
        if (options.dining) rooms[count++]=Dining;
    }
    if (options.office) rooms[count++]=Office;
    rooms[count++]=Bath;
    if (options.balcony) rooms[count++]=Balcony;
    double target=sleeping ? 80 : 240;
    target+=area(stairs);
    for (int i=0;i<count;++i) {
        RoomSize room=sizes(rooms[i]);
        target+=room.width*room.depth;
    }
    bool flexible=area(site)>fmax(900,target*1.4);
    if (flexible && bedrooms>2) {
        for (int i=count++;i>1;--i) rooms[i]=rooms[i-1];
        rooms[1]=Bath;
    }
    Kind reversed[10];
    const Kind *order=rooms;
    if (scheme(options)==1) {
        for (int i=0;i<count;++i) reversed[i]=rooms[count-1-i];
        order=reversed;
    }
    double hallWeight=scheme(options)==1 ? 2.2 : scheme(options)==2 ? .45 : 1;
    FloorLayout best={};
    Kind common=sleeping ? Passage : Hall;
    if (flexible) hallWeight=limit(hallWeight,.74,1.25);
    for (int pass=allowance>0 ? 0 : 1;pass<3 && !best.count;++pass) {
        FloorLimits limits={pass==2,flexible,options.dining,sleeping,pass==0 ? allowance : 0,usual.count ? &usual : nullptr};
        for (int i=0;i<2;++i) {
            planWings(best,order,count,common,site,stairs,i,!sleeping && options.ground==LivingRooms,hallWeight,limits);
            planRow(best,order,count,common,site,stairs,i,hallWeight,limits);
            if (!sleeping && !limits.compact) {
                planCrossPassage(best,order,count,site,stairs,i,hallWeight,limits);
                planEndHall(best,order,count,site,stairs,i,options.ground==LivingRooms,hallWeight,limits);
                if (order!=rooms) {
                    planCrossPassage(best,rooms,count,site,stairs,i,hallWeight,limits);
                    planEndHall(best,rooms,count,site,stairs,i,options.ground==LivingRooms,hallWeight,limits);
                }
            }
        }
        if (best.count && pass>0 && allowance>0) best.cost+=pass==1 ? 14 : 24;
    }
    if (!usual.count && bedrooms==2 && !sleeping && options.ground!=LivingRooms && !options.office && !options.balcony)
        planCentralHall(best,site,stairs,options.dining);
    return best;
}

bool fitRooms(Plan &plan, int floor, const Kind *additions, int added) {
    if (added<=0 || plan.spaces.count+added>spaceLimit || floor<0 || floor>=plan.floors) return false;
    Rect site=layout(plan.plot),stairs={};
    bool reflect=false;
    Kind rooms[9];
    int indices[9],count=0,hall=-1,passage=-1;
    for (int i=0;i<plan.spaces.count+added;++i) {
        if (i<plan.spaces.count && plan.spaces[i].floor!=floor) continue;
        Kind use=i>=plan.spaces.count ? additions[i-plan.spaces.count] : plan.spaces[i].kind;
        if (use==Parking || use==Garden || use==Cutout) return false;
        if (use==Passage) {
            if (passage>=0) return false;
            passage=i;
        } else if (use==Stairs) {
            if (stairs.w || i>=plan.spaces.count) return false;
            stairs=plan.spaces[i].bounds;
            reflect=fabs(stairs.x-site.x)<epsilon;
            if ((!reflect && fabs(right(stairs)-right(site))>epsilon) || fabs(stairs.y-site.y)>epsilon) return false;
        } else if (use==Hall) {
            if (hall>=0) return false;
            hall=i;
        } else {
            if (count==9) return false;
            indices[count]=i;
            rooms[count++]=use;
        }
    }
    int center=hall>=0 ? hall : passage;
    if (center<0 || !count) return false;
    Kind common=hall>=0 ? Hall : Passage;
    if (center==passage) passage=-1;
    FloorLayout best={};
    for (int compact=0;compact<2 && !best.count;++compact) {
        for (int turn=0;turn<2;++turn) {
            FloorLayout trial={};
            planWings(trial,rooms,count,common,site,stairs,turn,!floor,1,{bool(compact)});
            if (passage>=0 && trial.count==count+1) trial={};
            planRow(trial,rooms,count,common,site,stairs,turn,1,{bool(compact)});
            if (trial.count && (!best.count || trial.cost<best.cost)) best=trial;
        }
    }
    if (!best.count) return false;
    if (reflect) {
        for (int i=0;i<best.count;++i) best.bounds[i].x=site.x+right(site)-right(best.bounds[i]);
    }
    Plan next=plan;
    for (int i=0;i<added;++i) next.spaces.append()={next.nextId++,floor,additions[i],{},0,{}};
    next.spaces[center].bounds=best.bounds[0];
    int start=best.count-count;
    for (int i=0;i<count;++i) next.spaces[indices[i]].bounds=best.bounds[start+i];
    if (passage>=0) next.spaces[passage].bounds=best.bounds[1];
    else if (start>1 && !addSpace(next,floor,Passage,best.bounds[1])) return false;
    for (int i=next.links.count-1;i>=0;--i) {
        Link link=next.links[i];
        const Space &a=next.spaces[findSpace(next,link.a)],&b=next.spaces[findSpace(next,link.b)];
        if (a.floor!=floor || b.floor!=floor) continue;
        if (link.automatic) next.links[i]=next.links[--next.links.count];
        else if (!opening(next,a,b).width) return false;
    }
    for (int i=0;i<next.spaces.count;++i) {
        const Space &s=next.spaces[i];
        if (s.floor!=floor) continue;
        if (!fits(next,floor,s.bounds,s.id) || furnitureWarning(s.kind,s.bounds)) return false;
        connectNearest(next,s.id);
    }
    Opening entry;
    if (!floor && next.entrance.mode!=RemovedEntrance && !frontEntry(next,entry)) return false;
    orientFurniture(next,floor);
    plan=next;
    return true;
}

static bool outdoorFloor(FloorLayout &floor, Rect r, Rect stairs, HomeOptions options) {
    GroundUse use=options.ground;
    double below=r.h-stairs.h;
    double strip=stairs.w;
    double gardenX=r.x;
    double freeWidth=r.w-stairs.w-(use==GardenOnly ? 0 : 8)-(use==ParkingOnly ? 0 : 4);
    double aisle=scheme(options)==2 && freeWidth>=2.85 && (r.h>=15 || use==GardenOnly) ? fmin(3.5,freeWidth) : 0;
    bool separateEntry=below>=2.5 && !aisle;
    strip+=aisle;
    if (aisle) append(floor,Passage,{stairs.x-aisle,r.y,aisle,r.h});
    if (use!=GardenOnly) {
        double garden=use==GardenAndParking ? 4 : 0;
        bool front=below>=15 && r.w-stairs.w<8+garden;
        bool sideways=r.h<15;
        double width=sideways ? 16 : scheme(options)==1 ? 9 : scheme(options)==2 ? 12 : 10;
        if (use==ParkingOnly) width=fmin(19,front ? r.w : r.w-stairs.w);
        if (front) {
            if (r.w<11) return false;
            double door=fmin(3.5,r.w-8);
            if (garden && r.w<8+door+garden) {
                if (r.w-stairs.w<garden) return false;
                append(floor,Garden,{r.x,r.y,r.w-stairs.w,stairs.h});
                append(floor,Parking,{r.x,bottom(stairs),r.w-door,below});
                append(floor,Passage,{right(r)-door,bottom(stairs),door,below});
                return true;
            }
            separateEntry=false;
            strip=fmin(fmax(width+door,stairs.w),r.w-garden);
            if (strip<stairs.w) return false;
            Rect bay={right(r)-strip,bottom(stairs),strip-door,below};
            if (!carFits(bay)) return false;
            append(floor,Parking,bay);
            append(floor,Passage,{right(bay),bay.y,door,below});
            if (strip-stairs.w>=2.5) append(floor,Passage,{bay.x,r.y,strip-stairs.w,stairs.h});
        } else {
            width=fmin(width,r.w-strip-garden);
            Rect bay={stairs.x-aisle-width,r.y,width,r.h};
            if (scheme(options)==1 && garden) {bay.x=r.x;gardenX=right(bay);}
            if (!carFits(bay)) return false;
            append(floor,Parking,bay);
            strip+=width;
        }
    }
    if (use!=ParkingOnly) {
        if (r.w-strip<4) return false;
        Rect plot={gardenX,r.y,r.w-strip,r.h};
        if (plot.h>=25 && plot.w>=10) {
            double front=scheme(options)==0 ? 13 : scheme(options)==1 ? plot.h*.54 : 10;
            append(floor,Garden,{plot.x,plot.y,plot.w,plot.h-front});
            plot.y=bottom(plot)-front;
            plot.h=front;
        } else if (plot.w>=24 && plot.h>=12) {
            double garden=plot.w*.53;
            append(floor,Garden,{plot.x,plot.y,garden,plot.h});
            plot.x+=garden;
            plot.w-=garden;
        }
        append(floor,Garden,plot);
    }
    if (separateEntry) append(floor,Passage,{stairs.x,bottom(stairs),stairs.w,below});
    return true;
}

static bool addLayout(Plan &plan, int floor, const FloorLayout &layout, Rect stairs, int &previous) {
    int start=plan.spaces.count;
    if (stairs.w) {
        int id=addSpace(plan,floor,Stairs,stairs);
        if (!id || (previous && !toggleLink(plan,previous,id))) return false;
        previous=id;
    }
    for (int i=0;i<layout.count;++i) {
        if (!addSpace(plan,floor,layout.kind[i],layout.bounds[i])) return false;
    }
    int kitchen=-1,dining=-1;
    for (int i=start;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.kind==Kitchen) kitchen=i;
        if (s.kind==Dining) dining=i;
        connectNearest(plan,s.id);
        if (stairs.w && s.kind==Passage && !linked(plan,previous,s.id) &&
            opening(plan,s,plan.spaces[start]).width) toggleLink(plan,previous,s.id,true);
    }
    if (kitchen>=0 && dining>=0) {
        const Space &a=plan.spaces[kitchen],&b=plan.spaces[dining];
        if (!linked(plan,a.id,b.id) && opening(plan,a,b).width>=mm(800)) toggleLink(plan,a.id,b.id,true);
    }
    return true;
}

static Appearance suggestedExterior(int variant,Appearance style) {
    const Finish finish[]={Ivory,Sandstone,Slate};
    const RoofForm roof[]={HipRoof,FlatRoof,SingleSlope};
    const Cladding facing[]={WoodCladding,FiredBrick,LimestoneCladding};
    const RoofCover covering[]={CopperRoof,MatchingRoof,ZincRoof};
    style.finish=finish[variant];
    style.roof=roof[variant];
    style.cladding=facing[variant];
    style.cover=covering[variant];
    return style;
}

static Decor suggestedInterior(const Space &room,int variant,bool secondGarden=false) {
    Decor d={};
    Kind kind=room.kind;
    Rect r=room.bounds;
    bool compact=area(r)<200 || fmin(r.w,r.h)<13;
    if (kind==Garden) {
        Configuration choices[]={secondGarden ? GardenPatio : Orchard,secondGarden ? VegetableGarden : GardenPatio,
                                 secondGarden ? FlowerGarden : VegetableGarden};
        d.layout=configurationFits(choices[variant],r) ? choices[variant] : configurationFits(FlowerGarden,r) ? FlowerGarden : Lawn;
        return d;
    }
    if (kind==Parking) {
        if (variant==2 && configurationFits(CarAndBike,r)) d.layout=CarAndBike;
        return d;
    }
    if (deck(kind)) {
        Configuration choice=variant==0 ? RoofGarden : variant==1 ? OutdoorDining : SunDeck;
        if (configurationFits(choice,r)) d.layout=choice;
        else if (configurationFits(Bistro,r)) d.layout=Bistro;
        return d;
    }
    Palette base[]={Sage,Terracotta,Indigo};
    Palette accent[]={Natural,Walnut,Graphite};
    Palette scheme=kind==Hall || kind==Kitchen || kind==Office ? base[variant] : accent[variant];
    applyStyle(d,kind,styleChoice(kind,scheme));
    if (kind==Kitchen) {
        d.oven=true;
        d.sink=variant==0 ? DrainboardSink : variant==1 ? TwinSink : SingleSink;
        d.storage=variant==1 ? OpenShelves : variant==2 ? FullCabinets : MixedStorage;
        d.fridge=variant==2 ? BlackSteel : CabinetPanel;
        d.cooktop=variant==1 ? Gas : Induction;
        if (variant==1 && fmin(r.w,r.h)>=13) d.layout=Island;
        d.lamp=compact ? Downlights : LinearPendant;
        if (compact) d.tile=MatchingTile;
    } else if (kind==Bath) {
        d.shower=variant==2 ? DualShower : RainShower;
        d.toilet=variant==0 ? WallHung : variant==1 ? FloorMounted : Washlet;
        d.rinseSpray=true;
        d.lamp=Downlights;
    } else if (kind==Hall || kind==Bedroom || kind==Office || kind==Dining) {
        const WallFinish finish[]={MossPaint,ClayPaint,OakSlats};
        const WallArt print[]={LeafPrint,SunPrints,LandscapePrint};
        if (!compact) d.finishes[BackSide]=kind==Bedroom ? OakSlats : finish[variant];
        d.art[RightSide]=print[variant];
        d.lamp=compact ? Downlights : variant==0 ? WovenShade : variant==1 ? GlobeCluster : LinearPendant;
        if (kind==Bedroom || kind==Hall)
            for (WindowChoice &w:d.windows) w.cover=variant==2 ? SlattedBlind : Drapes;
        if (kind==Office && variant==0 && fmin(r.w,r.h)>=9) d.layout=ReadingRoom;
        if (kind==Dining && variant==1 && fmin(r.w,r.h)>=10) d.layout=RoundTable;
    }
    return d;
}

static void furnishSuggestion(const Plan &source,Plan &plan,int start) {
    int variant=scheme(plan.requirements);
    Appearance plain=plan.appearance;
    plain.finish=Ivory;plain.roof=FlatRoof;plain.cladding=WoodCladding;plain.cover=MatchingRoof;
    if ((!source.spaces.count && source.appearance==plain) ||
        (source.mode==FitToLand && source.appearance==suggestedExterior(scheme(source.requirements),plain)))
        plan.appearance=suggestedExterior(variant,plain);
    bool garden=false;
    for (int i=start;i<plan.spaces.count;++i) {
        Space &room=plan.spaces[i];
        room.decor=suggestedInterior(room,variant,garden);
        if (room.kind==Garden) garden=true;
        if (room.kind==Passage && !room.floor && plan.requirements.ground!=LivingRooms) room.wallFree=true;
        if (room.kind==Stairs && !room.floor && plan.requirements.ground!=LivingRooms && variant==2) room.wallFree=true;
    }
    for (int i=0;i<plan.links.count;++i) {
        Link &link=plan.links[i];
        if (!link.automatic) continue;
        int a=findSpace(plan,link.a),b=findSpace(plan,link.b);
        if (a<start || b<start) continue;
        const Space &one=plan.spaces[a],&two=plan.spaces[b];
        if (one.floor!=two.floor) continue;
        auto common=[](Kind kind){return kind==Hall || kind==Kitchen || kind==Dining;};
        if (common(one.kind) && common(two.kind)) {
            link.door.type=variant==1 ? Archway : OpenPassage;
            link.door.width=variant==2 ? 24000 : variant==1 ? 19000 : 15000;
        } else if (one.kind==Bath || two.kind==Bath) link.door.type=PocketDoor;
    }
}

static bool clearBathroomDoor(Plan &plan,Space &room,Opening door,int item) {
    double clearance;
    Fittings set=roomFittings(plan,room);
    int turn=roomTurn(room);
    Point entry=localPoint(room.bounds,door.center,turn);
    Rect clear=set.clear;
    double x=entry.x<midX(clear) ? right(clear) : clear.x;
    double y=entry.y<midY(clear) ? bottom(clear) : clear.y;
    Point positions[]={{x,y},{x,midY(clear)},{midX(clear),y},{x,entry.y},{entry.x,y}};
    double w=turn%2 ? room.bounds.h : room.bounds.w,d=turn%2 ? room.bounds.w : room.bounds.h;
    for (Point target:positions) {
        if (!positionFixture(room.decor,set,item,target,w,d)) continue;
        Fittings next=roomFittings(plan,room);
        if (!next.restored && next.count==set.count && blockingPiece(plan,room,door,&clearance)<0) return true;
        room.decor.count=0;
    }
    return false;
}

static bool leaveAisle(Plan &plan,Space &room,int item) {
    int turn=roomTurn(room);
    Fittings set=roomFittings(plan,room);
    Article article=set.pieces[item].article;
    Rect clear=set.clear;
    int original=room.turns;
    Decor style=room.decor;
    room.turns=turn;
    double w=turn%2 ? room.bounds.h : room.bounds.w,d=turn%2 ? room.bounds.w : room.bounds.h;
    ItemSize sizes[]={standardSize(article),sizeLimits(article).minimum};
    for (ItemSize size:sizes) {
        if (!size.width) break;
        for (int angle=0;angle<4;++angle) {
            double width=angle%2 ? size.depth : size.width,depth=angle%2 ? size.width : size.depth;
            if (width>clear.w || depth>clear.h) continue;
            double dx=fmin((clear.w-width)*.5,fmax(0,mm(950)-(clear.w-width)*.5));
            double dy=fmin((clear.h-depth)*.5,fmax(0,mm(950)-(clear.h-depth)*.5));
            Point shifts[]={{-dx,0},{dx,0},{0,-dy},{0,dy}};
            for (Point shift:shifts) {
                if (!shift.x && !shift.y) continue;
                Point point={midX(clear)+shift.x,midY(clear)+shift.y};
                if (!placeFurniture(set,item,article,angle,point,w,d,false,nullptr,size)) continue;
                storeFurniture(room.decor,set,w,d);
                Opening door;
                double clearance;
                if (blockingPiece(plan,room,door,&clearance)<0 && furnitureFits(plan,room)) return true;
            }
            if (room.kind==Dining && angle) break;
        }
    }
    room.turns=original;
    room.decor=style;
    return false;
}

static void clearSuggestedDoors(Plan &plan,int first) {
    for (int i=first;i<plan.spaces.count;++i) {
        Space &room=plan.spaces[i];
        if (room.kind==Stairs || room.kind==Passage) continue;
        Opening door;
        double clearance;
        int item=blockingPiece(plan,room,door,&clearance);
        if (item<0) continue;
        if (room.kind==Bath && clearBathroomDoor(plan,room,door,item)) continue;
        if (room.kind==Dining && leaveAisle(plan,room,item)) continue;
        if (clearDoorway(plan,i,true)) continue;
        if (room.kind==Balcony) room.decor.layout=Planters;
        if (room.kind==Office || room.kind==Hall || room.kind==Bedroom) leaveAisle(plan,room,item);
    }
}

static double windowWidth(const Plan &plan,const Space &room) {
    RoomWall walls[4]={};
    roomWindows(plan,room,walls);
    double width=0;
    for (const RoomWall &wall:walls) width+=wall.window.width;
    return width;
}

static Rect takeBath(Rect &room,int side) {
    constexpr double width=5.5;
    Rect bath=room;
    if (side%2) {room.w-=width;bath.w=width;}
    else {room.h-=width;bath.h=width;}
    if (side==BackSide) room.y+=width;
    if (side==RightSide) bath.x=right(room);
    if (side==FrontSide) bath.y=bottom(room);
    if (side==LeftSide) room.x+=width;
    return bath;
}

static void keepConnected(Plan &plan,int id) {
    int floor=plan.spaces[findSpace(plan,id)].floor;
    for (int i=0;i<plan.links.count;++i) {
        const Link &link=plan.links[i];
        if ((link.a==id || link.b==id) && plan.spaces[findSpace(plan,link.a==id ? link.b : link.a)].floor==floor) return;
    }
    connectNearest(plan,id);
}

static void furnishDressing(Plan &plan,int index) {
    Space &room=plan.spaces[index];
    snprintf(room.name,sizeof(room.name),"Dressing");
    room.decor.layout=Individual;
    double w=room.bounds.w,d=room.bounds.h;
    for (double width=mm(2400);width>mm(1100);width-=mm(600)) for (int turn=0;turn<4;++turn) {
        Fittings set=roomFittings(plan,room);
        ItemSize size={width,mm(600)};
        Rect r=set.clear;
        double depth=size.depth*.5+.02;
        Point walls[]={{midX(r),r.y+depth},{right(r)-depth,midY(r)},{midX(r),bottom(r)-depth},{r.x+depth,midY(r)}};
        if (!placeFurniture(set,0,Wardrobe,turn,walls[turn],w,d,false,nullptr,size)) continue;
        storeFurniture(room.decor,set,w,d);
        Opening door;
        double clearance;
        if (furnitureFits(plan,room) && blockingPiece(plan,room,door,&clearance)<0) return;
        room.decor.count=0;
    }
}

static bool opensToHall(const Plan &plan,int id) {
    for (int i=0;i<plan.links.count;++i) {
        const Link &link=plan.links[i];
        if (link.a!=id && link.b!=id) continue;
        const Space &other=plan.spaces[findSpace(plan,link.a==id ? link.b : link.a)];
        if ((other.kind==Hall || other.kind==Passage) && opening(plan,plan.spaces[findSpace(plan,id)],other).width) return true;
    }
    return false;
}

static bool attachBath(Plan &plan,int first,int bedroom,int side,bool bathFirst,double &cost) {
    Rect room=plan.spaces[bedroom].bounds,bath=takeBath(room,side),dressing={};
    if (fmin(room.w,room.h)<10 || area(room)<115) return false;
    if (fmax(bath.w,bath.h)>13) {
        dressing=bath;
        if (bath.w>bath.h) {
            bath.w=8.5;dressing.w-=8.5;
            if (bathFirst) dressing.x+=8.5;else bath.x+=dressing.w;
        } else {
            bath.h=8.5;dressing.h-=8.5;
            if (bathFirst) dressing.y+=8.5;else bath.y+=dressing.h;
        }
        if (fmax(dressing.w,dressing.h)>10) return false;
    } else if (!bathFirst) return false;
    int variant=scheme(plan.requirements);
    Space &sleep=plan.spaces[bedroom];
    sleep.bounds=room;
    int level=sleep.floor,id=addSpace(plan,level,Bath,bath);
    if (!id) return false;
    updateConnections(plan);
    keepConnected(plan,plan.spaces[bedroom].id);
    if (!opensToHall(plan,plan.spaces[bedroom].id) || !toggleLink(plan,plan.spaces[bedroom].id,id,true)) return false;
    plan.links[plan.links.count-1].door.type=PocketDoor;
    plan.spaces[bedroom].decor=suggestedInterior(plan.spaces[bedroom],variant);
    Space &added=plan.spaces[plan.spaces.count-1];
    added.decor=suggestedInterior(added,variant);
    cost=fabs(log(room.w/room.h))*3+fmax(0,fmax(bath.w,bath.h)-9)*.3+(windowWidth(plan,added) ? 0 : 2);
    int extra=0;
    if (dressing.w) {
        extra=addSpace(plan,level,Custom,dressing);
        if (!extra || !toggleLink(plan,plan.spaces[bedroom].id,extra,true)) return false;
        plan.links[plan.links.count-1].door.type=OpenPassage;
        plan.spaces[plan.spaces.count-1].wallFree=false;
    }
    orientFurniture(plan,level);
    clearSuggestedDoors(plan,first);
    if (extra) furnishDressing(plan,plan.spaces.count-1);
    return windowWidth(plan,plan.spaces[bedroom])>0;
}

static void addSecondBath(Plan &plan,int first) {
    int bedrooms=0,baths=0;
    for (int i=0;i<plan.spaces.count;++i) {
        if (plan.spaces[i].kind==Bedroom) ++bedrooms;
        if (plan.spaces[i].kind==Bath) ++baths;
    }
    if (bedrooms<2 || baths!=1) return;
    PlanReview before;
    inspectPlan(plan,before);
    Plan best;
    double least=1e9;
    for (int i=first;i<plan.spaces.count;++i) {
        if (plan.spaces[i].kind!=Bedroom) continue;
        for (int side=0;side<4;++side) for (int order=0;order<2;++order) {
            Plan next=plan;
            double cost;
            if (!attachBath(next,first,i,side,!order,cost) || cost>=least) continue;
            PlanReview after;
            inspectPlan(next,after);
            if (after.count>before.count) continue;
            least=cost;best=next;
        }
    }
    if (least<1e9) plan=best;
}

static void attachSpareBath(Plan &plan,int first) {
    PlanReview before;
    inspectPlan(plan,before);
    Plan best;
    double least=1e9;
    for (int i=first;i<plan.spaces.count;++i) {
        const Space bath=plan.spaces[i];
        if (bath.kind!=Bath || !opensToHall(plan,bath.id)) continue;
        bool spare=false;
        for (int j=first;j<plan.spaces.count;++j) {
            const Space &other=plan.spaces[j];
            if (j!=i && other.kind==Bath && other.floor==bath.floor && opensToHall(plan,other.id)) spare=true;
        }
        if (!spare) continue;
        for (int j=first;j<plan.spaces.count;++j) {
            const Space &sleep=plan.spaces[j];
            if (sleep.kind!=Bedroom || sleep.floor!=bath.floor || sharedLength(sleep.bounds,bath.bounds)<3) continue;
            double cost=area(bath.bounds)-area(sleep.bounds);
            if (cost>=least) continue;
            Plan next=plan;
            for (int k=next.links.count-1;k>=0;--k)
                if (next.links[k].a==bath.id || next.links[k].b==bath.id) next.links[k]=next.links[--next.links.count];
            if (!toggleLink(next,sleep.id,bath.id,true)) continue;
            next.links[next.links.count-1].door.type=PocketDoor;
            if (!opensToHall(next,sleep.id) || !opening(next,next.spaces[j],next.spaces[i]).width) continue;
            orientFurniture(next,bath.floor);
            clearSuggestedDoors(next,first);
            PlanReview after;
            inspectPlan(next,after);
            if (after.count>before.count) continue;
            least=cost;best=next;
        }
    }
    if (least<1e9) plan=best;
}

static void divideLongBath(Plan &plan,int first) {
    PlanReview before;
    inspectPlan(plan,before);
    int count=plan.spaces.count;
    for (int i=first;i<count;++i) {
        if (plan.spaces[i].kind!=Bath) continue;
        Rect r=plan.spaces[i].bounds;
        bool deep=r.h>r.w;
        double length=deep ? r.h : r.w,width=deep ? r.w : r.h;
        if (length<13 || width<5) continue;
        bool common=opensToHall(plan,plan.spaces[i].id);
        for (int end=0;end<2;++end) {
            Plan next=plan;
            Rect bath=r,wash=r;
            if (deep) {bath.h=8;wash.h=length-8;if (end) bath.y+=wash.h;else wash.y+=8;}
            else {bath.w=8;wash.w=length-8;if (end) bath.x+=wash.w;else wash.x+=8;}
            next.spaces[i].bounds=bath;
            int id=addSpace(next,next.spaces[i].floor,Utility,wash);
            if (!id) continue;
            updateConnections(next);
            keepConnected(next,next.spaces[i].id);
            connectNearest(next,id);
            if (common && !opensToHall(next,next.spaces[i].id)) continue;
            next.spaces[i].decor=suggestedInterior(next.spaces[i],scheme(plan.requirements));
            orientFurniture(next,next.spaces[i].floor);
            clearSuggestedDoors(next,first);
            PlanReview after;
            inspectPlan(next,after);
            if (after.count>before.count) continue;
            plan=next;
            break;
        }
    }
}

static bool planPrivateFloor(Rect site,Rect stairs,HomeOptions options,FloorLayout &living,FloorLayout &sleep) {
    double width=fmin(28.,site.w);
    double depth=fmin(16.,site.h-stairs.h);
    double lobbyWidth=limit(width-stairs.w-11.5,5.25,6.5);
    double roomWidth=width-stairs.w-lobbyWidth;
    if (roomWidth<9.5 || roomWidth>15 || depth<10.5 || stairs.w<7 || stairs.h<13 || stairs.h>17) return false;
    if (options.dining && stairs.h<15) return false;
    double x=right(site)-width,y=site.y;
    double split=bottom(stairs),service=stairs.x-lobbyWidth;
    double bathDepth=fmin(8,stairs.h-5.5);
    Rect bath={service,y,lobbyWidth,bathDepth};
    Rect landing={service,bottom(bath),lobbyWidth,stairs.h-bathDepth};
    double kitchenDepth=options.dining ? stairs.h*.5 : stairs.h;
    append(living,Hall,{x,split,options.office ? width-stairs.w : width,depth});
    append(living,Kitchen,{x,y,roomWidth,kitchenDepth});
    if (options.dining) append(living,Dining,{x,y+kitchenDepth,roomWidth,stairs.h-kitchenDepth});
    append(living,Passage,landing);
    append(living,Bath,bath);
    if (options.office) append(living,Office,{stairs.x,split,stairs.w,depth});
    append(sleep,Passage,landing);
    append(sleep,Bath,bath);
    append(sleep,Bedroom,{x,y,roomWidth,stairs.h});
    append(sleep,Bedroom,{x,split,width-stairs.w,fmin(13.5,depth)});
    if (options.balcony) append(sleep,Balcony,{stairs.x,split,stairs.w,fmin(13.5,depth)});
    return true;
}

static void growRooms(FloorLayout &floor,Rect site,Rect stairs) {
    double left=stairs.x,base=bottom(stairs),hall=0;
    for (int i=0;i<floor.count;++i) {
        left=fmin(left,floor.bounds[i].x);
        base=fmax(base,bottom(floor.bounds[i]));
        if (floor.kind[i]==Hall) hall=area(floor.bounds[i]);
    }
    double across=left<stairs.x-epsilon ? fmin(1.25,(stairs.x-site.x)/(stairs.x-left)) : 1;
    double along=base>bottom(stairs)+epsilon ? fmin(1.25,(bottom(site)-bottom(stairs))/(base-bottom(stairs))) : 1;
    if (hall*across*along>400) {
        along=limit(400/(hall*across),1,along);
        across=limit(400/(hall*along),1,across);
    }
    if (left<stairs.x-epsilon && stairs.x-(stairs.x-left)*across<site.x+2.5) across=(stairs.x-site.x)/(stairs.x-left);
    if (base>bottom(stairs)+epsilon && bottom(stairs)+(base-bottom(stairs))*along>bottom(site)-2.5)
        along=(bottom(site)-bottom(stairs))/(base-bottom(stairs));
    auto column=[&](double x) {return x<stairs.x ? stairs.x-(stairs.x-x)*across : x;};
    auto row=[&](double y) {return y>bottom(stairs) ? bottom(stairs)+(y-bottom(stairs))*along : y;};
    for (int i=0;i<floor.count;++i) {
        Rect &r=floor.bounds[i];
        double x=column(r.x),y=row(r.y);
        Rect grown={x,y,column(right(r))-x,row(bottom(r))-y};
        floor.cost+=roomCost(floor.kind[i],grown)-roomCost(floor.kind[i],r);
        r=grown;
    }
}

static bool roundEdges(FloorLayout &floor,Rect site,Rect stairs,double step,Point shift) {
    auto nearest=[&](double distance,double limit,double shift) {
        return distance<epsilon || distance>limit-epsilon ? distance : fmin(limit,round(distance/step+shift)*step);
    };
    auto column=[&](double x) {
        return x<stairs.x ? stairs.x-nearest(stairs.x-x,stairs.x-site.x,shift.x) : right(site)-nearest(right(site)-x,stairs.w,shift.x);
    };
    auto row=[&](double y) {
        return y>bottom(stairs) ? bottom(stairs)+nearest(y-bottom(stairs),bottom(site)-bottom(stairs),shift.y) : site.y+nearest(y-site.y,stairs.h,shift.y);
    };
    FloorLayout rounded=floor;
    for (int i=0;i<floor.count;++i) {
        Rect r=floor.bounds[i];
        double x=column(r.x),y=row(r.y);
        Rect next={x,y,column(right(r))-x,row(bottom(r))-y};
        if (floor.kind[i]==Parking && carFits(r) && !carFits(next)) return false;
        if (next.w<step || next.h<step || (furnitureWarning(floor.kind[i],next) && !furnitureWarning(floor.kind[i],r))) return false;
        double least=floor.kind[i]==Passage ? 3.75 : floor.kind[i]==Bath ? 4.5 : floor.kind[i]==Kitchen ? 6.75 : 0;
        if (fmin(next.w,next.h)<fmin(least,fmin(r.w,r.h)-epsilon)) return false;
        rounded.bounds[i]=next;
    }
    floor=rounded;
    return true;
}

static void roundRooms(FloorLayout &floor,Rect site,Rect stairs,bool metric) {
    double step=metric ? .05/metresPerFoot : .25;
    const double shifts[]={0,.3,-.3,.49,-.49};
    for (double across:shifts) for (double along:shifts)
        if (roundEdges(floor,site,stairs,step,{across,along})) return;
}

static bool tryHome(const Plan &source, HomeOptions options, Plan &result, Rect site, bool moveOffice, bool moveBalcony, bool extraFloor, const Space *fixed) {
    bool outdoors=options.ground!=LivingRooms;
    HomeOptions livingOptions=options,upperOptions={};
    upperOptions.variant=options.variant;
    if (moveOffice) {livingOptions.office=false;upperOptions.office=true;}
    if (moveBalcony) {livingOptions.balcony=false;upperOptions.balcony=true;}
    bool found=false;
    double best=0;
    double allowance=mm(source.appearance.exteriorMM+source.appearance.partitionMM*.5)-2*insideWall;
    bool privateFloor=options.variant==1 && options.bedrooms==2 && !extraFloor && !moveOffice && !moveBalcony &&
                      (!options.floorCount || options.floorCount==2+outdoors);
    for (int upstairs=0;upstairs<=options.bedrooms;++upstairs) {
        if (!upstairs && moveBalcony && !moveOffice) continue;
        if (extraFloor && upstairs<2) continue;
        int topBedrooms=extraFloor ? (upstairs+1)/2 : 0;
        bool upper=upstairs || moveOffice;
        int floors=1+outdoors+upper+extraFloor;
        if (options.floorCount && options.floorCount!=floors) continue;
        bool stair=outdoors || upper;
        constexpr Point sizes[]={{7.5,14},{7.5,15.5},{7,14},{6,14},{7,13},{6,13},{7,11},{8,12},{6,10},{6.5,9},{7.5,10},{8,9},{5.5,8},{7,15}};
        int choices=stair && !fixed ? int(sizeof(sizes)/sizeof(*sizes)) : 1;
        for (int i=0;i<choices;++i) {
            double sw=stair ? sizes[i].x : 0,sh=stair ? fmin(site.h,sizes[i].y) : 0;
            if (fixed) {sw=fixed->bounds.w;sh=fixed->bounds.h;}
            if (sw>=site.w || (stair && !fixed && sh<8)) continue;
            if (stair && !fixed && site.h-sh<2.5) sh=site.h;
            Rect stairs={right(site)-sw,site.y,sw,sh};
            FloorLayout outside={},sleep={},top={};
            if (outdoors && !fixed) {
                if (!outdoorFloor(outside,site,stairs,options)) continue;
                roundRooms(outside,site,stairs,source.metric);
            }
            FloorLayout living={};
            bool separate=privateFloor && upstairs==2 && planPrivateFloor(site,stairs,options,living,sleep);
            if (!separate) {
                living=homeFloor(site,stairs,livingOptions,options.bedrooms-upstairs,false,allowance);
                if (!living.count) continue;
                if (upper) {
                    sleep=homeFloor(site,stairs,upperOptions,upstairs-topBedrooms,true,allowance);
                    if (!sleep.count) continue;
                }
            }
            if (topBedrooms) {
                top=homeFloor(site,stairs,{},topBedrooms,true,allowance);
                if (!top.count) continue;
            }
            if (stair) {
                growRooms(living,site,stairs);
                if (upper) growRooms(sleep,site,stairs);
                if (topBedrooms) growRooms(top,site,stairs);
            }
            roundRooms(living,site,stairs,source.metric);
            if (upper) roundRooms(sleep,site,stairs,source.metric);
            if (topBedrooms) roundRooms(top,site,stairs,source.metric);
            double score=living.cost+sleep.cost+top.cost+(upper ? 12 : 0);
            if (separate) score-=28;
            if (stair) {
                StairRun run=stairRun(sw,sh,AutomaticStair,inset({0,0,sw,sh},mm(source.appearance.exteriorMM)));
                score+=fabs(sw-7.5)*.5+fabs(sh-14)*.3+fmax(0,mm(250)-run.tread)*50;
                if (run.tread<mm(250)-epsilon) score+=24;
                if (run.flight<mm(800)-epsilon) score+=15;
                else if (run.flight<mm(900)-epsilon) score+=2;
            }
            if (found && score>=best) continue;
            Plan next={};
            if (fixed) next=source;
            else {
                next.metric=source.metric;next.plot=source.plot;next.nextId=1;
                next.appearance=source.appearance;
                snprintf(next.name,sizeof(next.name),"%s",source.name);
            }
            next.mode=fixed ? Manual : FitToLand;
            next.requirements=options;
            next.floors=floors;
            int previous=fixed ? fixed->id : 0;
            if (outdoors && !fixed && !addLayout(next,0,outside,stairs,previous)) continue;
            if (!addLayout(next,outdoors,living,stairs,previous)) continue;
            if (upper && !addLayout(next,1+outdoors,sleep,stairs,previous)) continue;
            if (extraFloor && !addLayout(next,next.floors-1,top,stairs,previous)) continue;
            if (!fixed) {
                for (int j=0;j<next.spaces.count;++j) {
                    const Space &s=next.spaces[j];
                    if (s.kind==Passage && s.floor) {
                        Rect clear=clearInside(next,s);
                        if (fmin(clear.w,clear.h)<mm(900)) score+=6;
                    } else if (furnitureWarning(next,s)) score+=45;
                }
                for (int j=0;j<next.links.count;++j) {
                    const Link &link=next.links[j];
                    const Space &a=next.spaces[findSpace(next,link.a)],&b=next.spaces[findSpace(next,link.b)];
                    if (a.floor!=b.floor || (a.kind!=Stairs && b.kind!=Stairs && sharedLength(a.bounds,b.bounds)>=5)) continue;
                    if (!opening(next,a,b).width) score+=75;
                }
                if (found && score>=best) continue;
            }
            best=score;result=next;found=true;
        }
        if (found && best<12 && !privateFloor) break;
    }
    if (found) furnishSuggestion(source,result,fixed ? source.spaces.count : 0);
    bool stairsAtFront=found && scheme(options)==2 && result.floors>1;
    if (stairsAtFront && outdoors) {
        stairsAtFront=false;
        for (int i=0;i<result.spaces.count;++i) {
            const Space &s=result.spaces[i];
            if (s.floor) break;
            if (s.kind==Passage && s.bounds.h>=site.h-epsilon) stairsAtFront=true;
        }
    }
    bool mirror=options.mirrored;
    if (fixed) {
        mirror=fabs(fixed->bounds.x-site.x)<epsilon;
        stairsAtFront=fabs(fixed->bounds.y-site.y)>epsilon;
    }
    if (found && (mirror || stairsAtFront)) {
        for (int i=fixed ? source.spaces.count : 0;i<result.spaces.count;++i) {
            Space &s=result.spaces[i];
            Rect &r=s.bounds;
            if (mirror) r.x=site.x+right(site)-right(r);
            if (stairsAtFront) {
                r.y=site.y+bottom(site)-bottom(r);
                if (s.kind==Stairs) s.turns=2;
            }
        }
    }
    if (stairsAtFront && !fixed && !streetAccess(result)) {
        for (int i=0;i<result.spaces.count;++i) {
            Space &room=result.spaces[i];
            room.bounds.y=site.y+bottom(site)-bottom(room.bounds);
            if (room.kind==Stairs) room.turns=0;
        }
    }
    if (found && source.plot.shape==Corner && (source.plot.corner&2) && !streetAccess(result)) return false;
    if (found && fixed) {
        for (int i=source.spaces.count;i<result.spaces.count;++i) {
            Space &s=result.spaces[i];
            if (s.kind!=Stairs) continue;
            s.stair=fixed->stair;
            s.turns=fixed->turns;
        }
    }
    if (found) {
        for (int i=fixed ? 1 : 0;i<result.floors;++i) orientFurniture(result,i);
        clearSuggestedDoors(result,fixed ? source.spaces.count : 0);
        addSecondBath(result,fixed ? source.spaces.count : 0);
        attachSpareBath(result,fixed ? source.spaces.count : 0);
        divideLongBath(result,fixed ? source.spaces.count : 0);
    }
    return found;
}

static bool fitHome(const Plan &source, HomeOptions options, Plan &result, const Space *fixed) {
    if (options.bedrooms<0 || options.bedrooms>4) return false;
    Plot p=source.plot;
    Rect site=layout(p);
    int additionalFloors=options.bedrooms>=2 ? 1 : 0;
    for (;;) {
        for (int extra=0;extra<=additionalFloors;++extra) {
            if (tryHome(source,options,result,site,false,false,extra,fixed)) return true;
            if (options.office && tryHome(source,options,result,site,true,false,extra,fixed)) return true;
            if (options.balcony && tryHome(source,options,result,site,false,true,extra,fixed)) return true;
            if (options.office && options.balcony && tryHome(source,options,result,site,true,true,extra,fixed)) return true;
        }
        if (fixed || p.shape!=Corner || !(p.corner&2) || site.h>=envelope(p).h-epsilon) break;
        site=envelope(p);
        site.w-=p.width*p.cutWidth;
        if (p.corner&1) site.x+=p.width*p.cutWidth;
    }
    return false;
}

static void restoreSuggestedFurniture(const Plan &source,Plan &defaults) {
    defaults=source;
    int turn=(source.plot.mainRoad+2)%4;
    bool garden=false;
    for (int i=0;i<defaults.spaces.count;++i) {
        Space &room=defaults.spaces[i];
        room.decor=suggestedInterior(room,scheme(source.requirements),garden);
        if (room.kind==Garden) garden=true;
        if (room.kind!=Stairs) room.turns=turn;
    }
    for (int level=0;level<defaults.floors;++level) orientFurniture(defaults,level);
    clearSuggestedDoors(defaults,0);
}

static void retainRoomDetails(const Plan &source, Plan &result) {
    constexpr Decor standard={};
    if (source.entrance.mode==RemovedEntrance) result.entrance=source.entrance;
    int first=0;
    while (first<source.spaces.count && !source.spaces[first].name[0] &&
           source.spaces[first].decor==standard && source.spaces[first].id!=source.entrance.room) ++first;
    if (first==source.spaces.count) return;
    Records<bool> matched;
    matched.clear(result.spaces.count);
    Plan defaults;
    for (int i=0;i<source.spaces.count;++i) {
        const Space &old=source.spaces[i];
        int next=-1;
        for (int j=0;j<result.spaces.count;++j) {
            const Space &room=result.spaces[j];
            if (room.kind!=old.kind || matched[j]) continue;
            if (next<0) next=j;
            if (room.floor==old.floor) {next=j;break;}
        }
        if (next<0) continue;
        matched[next]=true;
        if (old.id==source.entrance.room && !result.spaces[next].floor) {
            result.entrance=source.entrance;
            result.entrance.room=result.spaces[next].id;
        }
        if (old.name[0]) snprintf(result.spaces[next].name,sizeof(old.name),"%s",old.name);
        if (source.mode==FitToLand) {
            if (old.decor==suggestedInterior(old,scheme(source.requirements)) ||
                (old.kind==Garden && old.decor==suggestedInterior(old,scheme(source.requirements),true))) continue;
            if (!defaults.spaces.count) restoreSuggestedFurniture(source,defaults);
            if (old.decor==defaults.spaces[i].decor && old.turns==defaults.spaces[i].turns) continue;
        }
        result.spaces[next].decor=old.decor;
        if (old.decor.count || old.decor.layout==Individual) result.spaces[next].turns=old.turns;
    }
}

int fitAddition(Plan &trial, const Plan &source, int floor, Kind kind) {
    if (source.spaces.count>=spaceLimit || floor<0 || floor>=source.floors) return 0;
    int id=quickAdd(trial,floor,kind);
    PlanReview review;
    if (id) {
        updateConnections(trial);
        inspectPlan(trial,review);
        if (!review.count) return id;
    }
    trial=source;
    id=trial.nextId++;
    trial.spaces.append()={id,floor,kind,{},0,{}};
    if (!arrangeFloor(trial,floor,0)) return 0;
    inspectPlan(trial,review);
    return review.count ? 0 : id;
}

static bool retainRooms(const Plan &source, Plan &result) {
    if (!source.spaces.count) return true;
    if (source.mode==Manual) {
        const HomeOptions &o=result.requirements;
        int available[kindCount]={};
        for (int i=0;i<result.spaces.count;++i) ++available[result.spaces[i].kind];
        for (int i=0;i<source.spaces.count;++i) {
            const Space &room=source.spaces[i];
            Kind kind=room.kind;
            if (kind==Stairs || kind==Passage || kind==Bedroom || (kind==Custom && room.wallFree) ||
                (kind==Office && !o.office) || (kind==Dining && !o.dining) || (kind==Balcony && !o.balcony) ||
                (kind==Garden && o.ground!=GardenOnly && o.ground!=GardenAndParking) ||
                (kind==Parking && o.ground!=ParkingOnly && o.ground!=GardenAndParking)) continue;
            if (available[kind]) {--available[kind];continue;}
            bool outside=kind==Parking || kind==Garden;
            int first=outside || o.ground==LivingRooms ? 0 : 1;
            int end=outside ? 1 : result.floors;
            int preferred=room.floor>=first && room.floor<end ? room.floor : first;
            bool fitted=false;
            for (int offset=0;offset<end-first;++offset) {
                int floor=first+(preferred-first+offset)%(end-first);
                Plan addition=result;
                if (!fitAddition(addition,result,floor,kind)) continue;
                result=addition;
                result.mode=Manual;
                fitted=true;
                break;
            }
            if (!fitted) return false;
        }
    }
    retainRoomDetails(source,result);
    return true;
}

static bool fitAllRooms(const Plan &source, const Plan &base, HomeOptions options, Plan &result, const Space *fixed) {
    if (!fitHome(base,options,result,fixed)) return false;
    if (retainRooms(source,result)) return true;
    if (options.floorCount) return false;
    int maximum=1+(options.ground!=LivingRooms)+(options.bedrooms>0 || options.office)+(options.bedrooms>=2);
    for (options.floorCount=result.floors+1;options.floorCount<=maximum;++options.floorCount) {
        if (fitHome(base,options,result,fixed) && retainRooms(source,result)) {
            result.requirements.floorCount=0;
            return true;
        }
    }
    return false;
}

static bool faceRoad(const Plan &source, HomeOptions options, Plan &result, Rect site, Side side) {
    int turn=(side+2)%4;
    Plan base={};
    base.metric=source.metric;
    base.appearance=source.appearance;
    snprintf(base.name,sizeof(base.name),"%s",source.name);
    base.plot={area(site),turn%2 ? site.h : site.w,0,0,0,0,Rectangle,.3,.35,0};
    if (!fitAllRooms(source,base,options,result,nullptr)) return false;
    result.plot=source.plot;
    for (int i=0;i<result.spaces.count;++i) {
        Space &s=result.spaces[i];
        Rect r=s.bounds;
        if (turn==1) s.bounds={right(site)-bottom(r),site.y+r.x,r.h,r.w};
        else if (turn==2) s.bounds={right(site)-right(r),bottom(site)-bottom(r),r.w,r.h};
        else if (turn==3) s.bounds={site.x+r.y,bottom(site)-right(r),r.h,r.w};
        else s.bounds={site.x+r.x,site.y+r.y,r.w,r.h};
        s.turns=(s.turns+turn)%4;
    }
    return streetAccess(result,side);
}

static bool fitHome(const Plan &source, HomeOptions options, Plan &result) {
    if (options.variant<0 || options.variant>=layoutCount) return false;
    Plot p=source.plot;
    if (p.mainRoad==FrontSide && p.sides[FrontSide]==Road && fitAllRooms(source,source,options,result,nullptr)) {
        if (p.shape!=Corner || !(p.corner&2)) return true;
        Opening entry;
        if (automaticEntry(result,entry) && entry.side==FrontSide) return true;
    }
    Rect site=layout(p);
    for (int i=0;i<4;++i) {
        Side side=(Side)((p.mainRoad+i)%4);
        if (p.sides[side]!=Road) continue;
        if (faceRoad(source,options,result,site,side)) return true;
        if (p.shape!=Corner) continue;
        Rect second=envelope(p);
        Point c=cutPoint(p,true);
        if (site.w<second.w-epsilon) {
            if (!(p.corner&2)) second.y=c.y;
            second.h-=depth(p)*p.cutDepth;
        } else {
            if (p.corner&1) second.x=c.x;
            second.w-=p.width*p.cutWidth;
        }
        if (faceRoad(source,options,result,second,side)) return true;
    }
    return fitAllRooms(source,source,options,result,nullptr);
}

bool addProjectingBalcony(Plan &plan,int floor) {
    const Kind kinds[]={Hall,Bedroom,Passage};
    for (Kind kind:kinds) for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        int side,size;
        if (room.kind!=kind || (floor<0 && kind==Passage) || (floor>=0 && room.floor!=floor) || !projectingBalcony(plan,room,side,size) ||
            (floor<0 && side!=plan.plot.mainRoad) ||
            !placeBalcony(plan,i,balconyPlacement(plan,room,side,size))) continue;
        plan.spaces[plan.spaces.count-1].decor.layout=Planters;
        return true;
    }
    return false;
}

static bool designRooms(const Plan &source, HomeOptions options, Plan &result) {
    const Plot &p=source.plot;
    if (p.setbackMode!=EnforceSetbacks || !hasBuildingLimits(p)) return fitHome(source,options,result);
    Plan limited=source;
    double cover=p.area*p.coverLimit*.01;
    if (cover && buildableArea(p)>cover) {
        double low=p.back,high=depth(p)-p.front;
        for (int i=0;i<40;++i) {
            limited.plot.back=(low+high)*.5;
            if (buildableArea(limited.plot)>cover) low=limited.plot.back;
            else high=limited.plot.back;
        }
        limited.plot.back=high;
    }
    if (!fitHome(limited,options,result)) return false;
    result.plot=p;
    return exceededLimit(result)==WithinLimits;
}

HomeOptions startingHome(const Plot &plot,GroundUse ground) {
    return {ground,area(layout(plot))>=700 ? 2 : 1,false,false,false,false};
}

bool designHome(const Plan &source, HomeOptions options, Plan &result) {
    if (options.variant==layoutCount-1 && !options.floorCount) {
        HomeOptions compact=options;
        compact.floorCount=options.ground==LivingRooms ? 1 : 2;
        if (designHome(source,compact,result)) {
            result.requirements.floorCount=0;
            return true;
        }
    }
    if (options.balcony) {
        HomeOptions rooms=options;
        rooms.balcony=false;
        Plan projecting;
        if (designRooms(source,rooms,projecting) && addProjectingBalcony(projecting,-1) && exceededLimit(projecting)==WithinLimits) {
            projecting.requirements=options;
            result=projecting;
            return true;
        }
    }
    return designRooms(source,options,result);
}

static bool arrangeUpperRooms(Plan &plan, HomeOptions options, int bedrooms, bool sleeping) {
    int level=plan.floors-1;
    Kind kinds[10];
    int count=0;
    kinds[count++]=sleeping ? Passage : Hall;
    if (!sleeping) {
        kinds[count++]=Kitchen;
        if (options.dining) kinds[count++]=Dining;
        if (options.office) kinds[count++]=Office;
        if (options.balcony) kinds[count++]=Balcony;
    }
    for (int i=0;i<bedrooms;++i) kinds[count++]=Bedroom;
    kinds[count++]=Bath;
    if (plan.spaces.count+count>spaceLimit) return false;
    for (int i=0;i<count;++i) plan.spaces.append()={plan.nextId++,level,kinds[i],{},0,{}};
    if (!arrangeFloor(plan,level,options.variant)) return false;
    PlanReview review;
    inspectPlan(plan,review);
    return review.count==0;
}

static bool fitAroundStairs(Plan &base, HomeOptions options, Plan &result) {
    if (!addFloor(base,0,false) || (!stairConnection(base,0) && !alignStairs(base,0)) || !streetAccess(base)) return false;
    for (int above=0;above<=options.bedrooms;++above) {
        if (options.floorCount && options.floorCount!=(above ? 3 : 2)) continue;
        Plan trial=base;
        if (!arrangeUpperRooms(trial,options,options.bedrooms-above,false)) continue;
        if (above && (!addFloor(trial,1,false) || !arrangeUpperRooms(trial,options,above,true))) continue;
        trial.requirements=options;
        result=trial;
        return true;
    }
    return false;
}

bool keepGroundFloor(const Plan &source, HomeOptions options, Plan &result) {
    if (options.ground==LivingRooms || !source.spaces.count || options.bedrooms<0 || options.bedrooms>4) return false;
    if (options.variant==layoutCount-1 && !options.floorCount) {
        HomeOptions compact=options;
        compact.floorCount=2;
        if (keepGroundFloor(source,compact,result)) {
            result.requirements.floorCount=0;
            return true;
        }
    }
    Plan base=source;
    while (base.floors>1) removeFloor(base,base.floors-1);
    const Space *stairs=nullptr;
    bool parking=false,garden=false;
    for (int i=0;i<base.spaces.count;++i) {
        const Space &s=base.spaces[i];
        if (s.kind==Stairs && !stairs) stairs=&s;
        else if (s.kind==Parking) parking=true;
        else if (s.kind==Garden) garden=true;
        else if (s.kind!=Passage) return false;
    }
    if (parking!=(options.ground!=GardenOnly) || garden!=(options.ground!=ParkingOnly)) return false;
    Rect site=layout(base.plot);
    if (stairs) {
        Rect r=stairs->bounds;
        if (!streetAccess(base) || furnitureWarning(Stairs,r)) return false;
        bool corner=(fabs(r.x-site.x)<epsilon || fabs(right(r)-right(site))<epsilon) &&
                    (fabs(r.y-site.y)<epsilon || fabs(bottom(r)-bottom(site))<epsilon);
        if (corner && fitAllRooms(source,base,options,result,stairs)) return true;
        return fitAroundStairs(base,options,result) && retainRooms(source,result);
    }
    for (Point size:stairSizes) {
        if (size.x>site.w || size.y>site.h) continue;
        for (int corner=0;corner<4;++corner) {
            Rect r={corner&1 ? site.x : right(site)-size.x,corner&2 ? bottom(site)-size.y : site.y,size.x,size.y};
            int id=addSpace(base,0,Stairs,r);
            if (!id) continue;
            if (streetAccess(base)) {
                connectNearest(base,id);
                if (fitAllRooms(source,base,options,result,&base.spaces[base.spaces.count-1])) return true;
            }
            removeSpace(base,id);
        }
    }
    return fitAroundStairs(base,options,result) && retainRooms(source,result);
}

const FloorIdea floorIdeas[floorIdeaCount]={
    {"Garden + car",0,false,false,false,false},{"Hall + kitchen",0,true,false,false,false},
    {"2 bedrooms",2,false,false,false,false},{"1-bed home",1,true,false,false,false},
    {"2-bed home",2,true,false,false,false},{"3 bedrooms",3,false,false,false,false},
    {"Bedroom + office",1,false,false,true,false},{"2 beds + balcony",2,false,false,false,true},
    {"Hall + balcony",0,true,false,false,true}
};

static bool arrangeAroundStairs(Plan &plan,int floor,int stairs,const FloorIdea &idea,bool balcony) {
    Rect site=layout(plan.plot),steps=plan.spaces[stairs].bounds;
    double tolerance=mm(20);
    auto near=[&](double a,double b) {return fabs(a-b)<tolerance;};
    bool left=!near(right(steps),right(site)),front=!near(steps.y,site.y);
    if ((left && !near(steps.x,site.x)) || (front && !near(bottom(steps),bottom(site)))) return false;
    double x=left ? steps.x : site.x,y=front ? site.y : steps.y;
    site={x,y,(left ? right(site) : right(steps))-x,(front ? bottom(steps) : bottom(site))-y};
    auto reflect=[&](Rect r) {
        if (left) r.x=site.x+right(site)-right(r);
        if (front) r.y=site.y+bottom(site)-bottom(r);
        return r;
    };
    HomeOptions options={floor ? ParkingOnly : LivingRooms,idea.bedrooms,idea.dining,idea.office,balcony,false,plan.requirements.variant};
    double allowance=mm(plan.appearance.exteriorMM+plan.appearance.partitionMM*.5)-2*insideWall;
    FloorLayout rooms=homeFloor(site,reflect(steps),options,idea.bedrooms,!idea.living,allowance);
    if (!rooms.count) return false;
    roundRooms(rooms,site,reflect(steps),plan.metric);
    for (int i=0;i<rooms.count;++i) rooms.bounds[i]=reflect(rooms.bounds[i]);
    int first=plan.spaces.count,previous=0,id=plan.spaces[stairs].id;
    if (!addLayout(plan,floor,rooms,{},previous)) return false;
    connectNearest(plan,id);
    Appearance style=plan.appearance;
    furnishSuggestion(plan,plan,first);
    plan.appearance=style;
    orientFurniture(plan,floor);
    clearSuggestedDoors(plan,first);
    return true;
}

bool floorIdea(Plan &plan,int floor,int idea) {
    if (idea<1 || idea>=floorIdeaCount || floor<0 || floor>=plan.floors) return false;
    const FloorIdea &choice=floorIdeas[idea];
    if (choice.balcony && !floor) return false;
    Plan base=plan;
    if (floor && !stairConnection(base,floor-1)) alignStairs(base,floor-1);
    int stairs=-1;
    for (int i=0;i<base.spaces.count;++i) {
        if (base.spaces[i].floor!=floor) continue;
        if (base.spaces[i].kind!=Stairs || stairs>=0) return false;
        stairs=i;
    }
    Rect site=layout(plan.plot);
    for (Point size:stairSizes) {
        Plan start=base;
        int steps=stairs;
        if (steps<0) {
            if (size.x>site.w || size.y>site.h || !addSpace(start,floor,Stairs,{right(site)-size.x,site.y,size.x,size.y})) continue;
            steps=start.spaces.count-1;
        }
        for (int recessed=0;recessed<=choice.balcony;++recessed) {
            Plan next=start;
            if (!arrangeAroundStairs(next,floor,steps,choice,recessed) ||
                (choice.balcony && !recessed && !addProjectingBalcony(next,floor))) continue;
            PlanReview review;
            inspectPlan(next,review);
            bool sound=true;
            for (int i=0;i<review.count;++i) if (review.concerns[i].floor==floor) sound=false;
            for (int i=0;i<next.spaces.count;++i)
                if (next.spaces[i].floor==floor && furnitureWarning(next,next.spaces[i])) sound=false;
            if (sound) {plan=next;return true;}
        }
        if (stairs>=0) break;
    }
    return false;
}

const char *const flatIdeas[flatIdeaCount]={"1 RK","1 BHK","1 BHK + balcony","2 BHK","2 BHK + balcony","3 BHK"};

static Rect largestFreeArea(const Plan &plan) {
    Rect whole=envelope(plan.plot),site=layout(plan.plot);
    Point cut=cutPoint(plan.plot,false);
    Records<double> across,along;
    const double x[]={whole.x,right(whole),site.x,right(site),cut.x},y[]={whole.y,bottom(whole),site.y,bottom(site),cut.y};
    int edges=plan.plot.shape==Corner ? 5 : 4;
    for (int i=0;i<edges;++i) {across.append()=x[i];along.append()=y[i];}
    for (int i=0;i<plan.spaces.count;++i) {
        Rect r=plan.spaces[i].bounds;
        across.append()=r.x;across.append()=right(r);
        along.append()=r.y;along.append()=bottom(r);
    }
    Rect best={};
    for (int i=0;i<across.count;++i) for (int j=0;j<across.count;++j) {
        if (across[j]<across[i]+3) continue;
        for (int k=0;k<along.count;++k) for (int m=0;m<along.count;++m) {
            Rect r={across[i],along[k],across[j]-across[i],along[m]-along[k]};
            if (r.h>=3 && area(r)>area(best)+epsilon && fits(plan,0,r)) best=r;
        }
    }
    return best;
}

static double daylight(const Plot &p,Rect r) {
    double length=0;
    if (p.sides[BackSide]==OpenLand && r.y<epsilon) length=fmax(length,r.w);
    if (p.sides[RightSide]==OpenLand && right(r)>p.width-epsilon) length=fmax(length,r.h);
    if (p.sides[FrontSide]==OpenLand && bottom(r)>depth(p)-epsilon) length=fmax(length,r.w);
    if (p.sides[LeftSide]==OpenLand && r.x<epsilon) length=fmax(length,r.h);
    return length;
}

struct FlatChoice {
    FloorLayout rooms;
    double score;
};

static void fillSite(FloorLayout &rooms,Rect site,int turn,bool mirror) {
    double w=0,h=0,x=1e9,y=1e9;
    for (int i=0;i<rooms.count;++i) {
        Rect r=rooms.bounds[i];
        x=fmin(x,r.x);y=fmin(y,r.y);
        w=fmax(w,right(r));h=fmax(h,bottom(r));
    }
    double width=turn%2 ? site.h : site.w,length=turn%2 ? site.w : site.h;
    double sx=width/(w-x),sy=length/(h-y);
    for (int i=0;i<rooms.count;++i) {
        Rect r=rooms.bounds[i];
        r={(r.x-x)*sx,(r.y-y)*sy,r.w*sx,r.h*sy};
        if (mirror) r.x=width-right(r);
        rooms.bounds[i]=turnBounds(site,r,turn);
    }
}

static double flatScore(const Plan &plan,const FloorLayout &rooms) {
    double score=rooms.cost;
    for (int i=0;i<rooms.count;++i) {
        Kind kind=rooms.kind[i];
        if (daylight(plan.plot,rooms.bounds[i])>=(kind==Hall || kind==Bedroom ? 5 : 3)) continue;
        score+=kind==Balcony ? 1000 : kind==Hall || kind==Bedroom ? 9 : kind==Kitchen ? 4 : kind==Bath ? 1 : 0;
    }
    return score;
}

static void growRooms(Plan &plan,int first) {
    Records<double> across,along;
    across.append()=0;across.append()=plan.plot.width;
    along.append()=0;along.append()=depth(plan.plot);
    for (int i=0;i<first;++i) {
        Rect r=plan.spaces[i].bounds;
        across.append()=r.x;across.append()=right(r);
        along.append()=r.y;along.append()=bottom(r);
    }
    for (int i=first;i<plan.spaces.count;++i) {
        Space &room=plan.spaces[i];
        if (room.kind==Passage) continue;
        for (int side=0;side<4;++side) {
            const Records<double> &edges=side%2 ? across : along;
            for (int j=0;j<edges.count;++j) {
                Rect r=room.bounds;
                double at=edges[j];
                if (side==BackSide) {r.h=bottom(r)-at;r.y=at;}
                if (side==RightSide) r.w=at-r.x;
                if (side==FrontSide) r.h=at-r.y;
                if (side==LeftSide) {r.w=right(r)-at;r.x=at;}
                if (area(r)>area(room.bounds)+epsilon && r.w>0 && r.h>0 && fits(plan,0,r,room.id)) room.bounds=r;
            }
        }
    }
}

static bool finishFlat(Plan &plan,int first) {
    Appearance style=plan.appearance;
    furnishSuggestion(plan,plan,first);
    plan.appearance=style;
    orientFurniture(plan,0);
    clearSuggestedDoors(plan,first);
    PlanReview review;
    inspectPlan(plan,review);
    return !review.count;
}

static bool bedroomThroughKitchen(const Plan &plan) {
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (room.kind!=Bedroom) continue;
        bool kitchen=false,direct=false;
        for (int j=0;j<plan.links.count;++j) {
            const Link &link=plan.links[j];
            if (link.a!=room.id && link.b!=room.id) continue;
            const Space &other=plan.spaces[findSpace(plan,link.a==room.id ? link.b : link.a)];
            if (other.floor!=room.floor || !opening(plan,room,other,link.door).width) continue;
            if (other.kind==Kitchen) kitchen=true;
            else if (other.kind!=Bath && other.kind!=Utility && other.kind!=Balcony && other.kind!=Bedroom) direct=true;
        }
        if (kitchen && !direct) return true;
    }
    return false;
}

static bool attachFlatBath(Plan &plan,int first) {
    int largest=-1;
    for (int i=first;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.kind==Bedroom && (largest<0 || area(s.bounds)>area(plan.spaces[largest].bounds))) largest=i;
    }
    if (largest<0) return false;
    Rect r=plan.spaces[largest].bounds;
    for (int side=0;side<4;++side) {
        Rect room=r,bath=takeBath(room,side);
        if (fmin(room.w,room.h)<9.5 || fmax(bath.w,bath.h)>13 || daylight(plan.plot,room)<5) continue;
        Plan next=plan;
        next.spaces[largest].bounds=room;
        int id=addSpace(next,0,Bath,bath);
        if (!id || !toggleLink(next,next.spaces[largest].id,id)) continue;
        updateConnections(next);
        connectNearest(next,next.spaces[largest].id);
        if (finishFlat(next,first) && !bedroomThroughKitchen(next)) {plan=next;return true;}
    }
    return false;
}

static void fillFreeArea(Plan &plan,int first) {
    Rect free=largestFreeArea(plan);
    if (area(free)<16) return;
    Plan next=plan;
    int id=addSpace(next,0,Utility,free);
    if (!id) return;
    updateConnections(next);
    connectNearest(next,id);
    PlanReview review;
    if (!finishFlat(next,first)) return;
    inspectAccess(next,review);
    if (!review.count) plan=next;
}

bool flatLayout(Plan &plan,int idea) {
    if (idea<0 || idea>=flatIdeaCount) return false;
    constexpr int bedrooms[]={0,1,1,2,2,3};
    bool balcony=idea==2 || idea==4;
    int first=plan.spaces.count;
    Rect site=largestFreeArea(plan),wing={};
    if (site.w<8 || site.h<8) return false;
    Plan taken=plan;
    if (addSpace(taken,0,Custom,site)) wing=largestFreeArea(taken);
    Records<FlatChoice> choices;
    double allowance=mm(plan.appearance.exteriorMM+plan.appearance.partitionMM*.5)-2*insideWall;
    for (int use=0;use<3;++use) {
        if ((use==1 && (bedrooms[idea]<1 || furnitureWarning(Bedroom,wing))) ||
            (use==2 && (!balcony || fmin(wing.w,wing.h)<3.5))) continue;
        for (int turned=0;turned<2;++turned) for (int variant=0;variant<3;++variant) {
            Rect frame={0,0,turned ? site.h : site.w,turned ? site.w : site.h};
            HomeOptions options={LivingRooms,bedrooms[idea]-(use==1),false,false,balcony && use!=2,false,variant};
            FloorLayout found=homeFloor(frame,{},options,options.bedrooms,false,allowance);
            if (!found.count) continue;
            roundRooms(found,frame,{frame.w,0,0,0},plan.metric);
            for (int turn=turned;turn<4;turn+=2) for (int mirror=0;mirror<2;++mirror) {
                FloorLayout rooms=found;
                fillSite(rooms,site,turn,mirror);
                if (use) append(rooms,use==1 ? Bedroom : Balcony,wing);
                double score=flatScore(plan,rooms)+(use ? 0 : area(wing)*.03);
                if (score<900) choices.append()={rooms,score};
            }
        }
    }
    Plan reserve;
    bool reserved=false;
    while (choices.count) {
        int best=0;
        for (int i=1;i<choices.count;++i) if (choices[i].score<choices[best].score) best=i;
        Plan next=plan;
        int previous=0;
        next.entrance={};
        if (addLayout(next,0,choices[best].rooms,{},previous)) {
            Plan grown=next;
            growRooms(grown,first);
            bool full=finishFlat(grown,first);
            if (full || finishFlat(next,first)) {
                Plan &made=full ? grown : next;
                if (bedrooms[idea]>1) attachFlatBath(made,first);
                fillFreeArea(made,first);
                if (!bedroomThroughKitchen(made)) {plan=made;return true;}
                if (!reserved) reserve=made;
                reserved=true;
            }
        }
        choices[best]=choices[--choices.count];
    }
    if (reserved) plan=reserve;
    return reserved;
}
