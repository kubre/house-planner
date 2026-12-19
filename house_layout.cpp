#include "plan.h"

struct RoomSize {
    double minimumWidth, minimumDepth, width, depth;
};

static RoomSize sizes(Kind kind) {
    switch (kind) {
        case Hall: return {8,10,15,16};
        case Bedroom: return {7.5,8,12,12};
        case Kitchen: return {6,6,10,10};
        case Bath: return {4,5,6,7};
        case Dining: return {7,7,10,10};
        case Office: return {6,6,9,10};
        case Balcony: return {3.5,4,6,8};
        default: return {3,3,4,12};
    }
}

struct Wing {
    double minimumWidth, minimumDepth, width, depth;
};

static void include(Wing &wing, Kind kind) {
    RoomSize room=sizes(kind);
    wing.minimumWidth=fmax(wing.minimumWidth,room.minimumWidth);
    wing.minimumDepth+=room.minimumDepth;
    wing.width=fmax(wing.width,room.width);
    wing.depth+=room.depth;
}

struct FloorLayout {
    Kind kind[11];
    Rect bounds[11];
    int count;
    double cost;
};

static void append(FloorLayout &floor, Kind kind, Rect r) {
    floor.kind[floor.count]=kind;
    floor.bounds[floor.count++]=r;
    RoomSize room=sizes(kind);
    double x=log(r.w/room.width),y=log(r.h/room.depth);
    floor.cost+=(x*x+y*y)*2+(x-y)*(x-y);
    if (kind==Bath && area(r)>75) floor.cost+=(area(r)-75)/20;
}

static Rect orient(Rect r, Rect site, bool turn) {
    if (turn) return {right(site)-bottom(r),site.y+site.h-right(r),r.h,r.w};
    return {site.x+r.x,site.y+r.y,r.w,r.h};
}

static void planWings(FloorLayout &best, const Kind *rooms, int count, Kind common, Rect site, Rect stairs, bool turn) {
    double w=turn ? site.h : site.w,h=turn ? site.w : site.h;
    double stairWidth=turn ? stairs.h : stairs.w,stairDepth=turn ? stairs.w : stairs.h;
    RoomSize center=sizes(common);
    if (h<center.minimumDepth) return;
    for (int mask=0;mask<(1<<count);++mask) {
        Wing sides[2]={};
        for (int i=0;i<count;++i) include(sides[mask>>i&1],rooms[i]);
        if (sides[0].minimumDepth>h || sides[1].minimumDepth>h-stairDepth+epsilon ||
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
        double top[]={0,stairDepth};
        for (int i=0;i<count;++i) {
            int k=mask>>i&1;
            Wing side=sides[k];
            RoomSize room=sizes(rooms[i]);
            double freeDepth=h-(k ? stairDepth : 0)-side.minimumDepth;
            double length=room.minimumDepth+room.depth/side.depth*freeDepth;
            Rect r={k ? w-last : 0,top[k],k ? last : left,length};
            append(trial,rooms[i],r);
            if (rooms[i]==Balcony && (k || turn) && top[k]>epsilon && bottom(r)<h-epsilon) trial.cost+=2;
            top[k]+=length;
        }
        if (stairWidth && !sides[1].depth) trial.cost+=stairWidth*(h-stairDepth)/15;
        if (!best.count || trial.cost<best.cost) {
            for (int i=0;i<trial.count;++i) trial.bounds[i]=orient(trial.bounds[i],site,turn);
            best=trial;
        }
    }
}

static void planRow(FloorLayout &best, const Kind *rooms, int count, Kind common, Rect site, Rect stairs, bool turn) {
    double w=turn ? site.h : site.w,h=turn ? site.w : site.h;
    double stairWidth=turn ? stairs.h : stairs.w,stairDepth=turn ? stairs.w : stairs.h;
    double path=fmin(4,h*.27);
    if (path<3 || count<2) return;
    double available=w-stairWidth;
    double required=common==Hall ? 8 : 0;
    double preferred=common==Hall ? 14 : 0;
    for (int i=0;i<count;++i) {
        RoomSize room=sizes(rooms[i]);
        if (h-path<room.minimumDepth) return;
        required+=room.minimumWidth;
        preferred+=room.width;
    }
    if (required>available) return;
    double extra=(available-required)/preferred;
    double living=common==Hall ? 8+extra*14 : 0;
    double length=available-living;
    FloorLayout trial={};
    if (living) append(trial,Hall,{length,0,living,h});
    append(trial,Passage,{0,h-path,length,path});
    double x=0;
    for (int i=0;i<count;++i) {
        RoomSize room=sizes(rooms[i]);
        double width=room.minimumWidth+extra*room.width;
        append(trial,rooms[i],{x,0,width,h-path});
        x+=width;
    }
    if (!living && stairWidth && h-stairDepth>path-2) return;
    trial.cost+=stairWidth*(h-stairDepth)/15;
    if (!best.count || trial.cost<best.cost) {
        for (int i=0;i<trial.count;++i) trial.bounds[i]=orient(trial.bounds[i],site,turn);
        best=trial;
    }
}

static FloorLayout homeFloor(Rect site, Rect stairs, HomeOptions options, int bedrooms, bool sleeping) {
    Kind rooms[9];
    int count=0;
    for (int i=0;i<bedrooms;++i) rooms[count++]=Bedroom;
    if (!sleeping) {
        rooms[count++]=Kitchen;
        if (options.dining) rooms[count++]=Dining;
        if (options.office) rooms[count++]=Office;
    }
    rooms[count++]=Bath;
    if (!sleeping && options.balcony) rooms[count++]=Balcony;
    FloorLayout best={};
    Kind common=sleeping ? Passage : Hall;
    for (int i=0;i<2;++i) {
        planWings(best,rooms,count,common,site,stairs,i);
        planRow(best,rooms,count,common,site,stairs,i);
    }
    return best;
}

static bool outdoorFloor(FloorLayout &floor, Rect r, Rect stairs, GroundUse use) {
    double below=r.h-stairs.h;
    double strip=stairs.w;
    if (use!=GardenOnly) {
        bool front=below>=15 && r.w>=12;
        bool sideways=r.h<15;
        double width=sideways ? 16 : 10;
        if (use==ParkingOnly) width=fmin(19,front ? r.w : r.w-stairs.w);
        if (front) {
            strip=fmin(fmax(width,stairs.w),r.w-(use==GardenAndParking ? 4 : 0));
            if (strip<stairs.w) return false;
            Rect bay={right(r)-strip,bottom(stairs),strip,below};
            if (!carFits(bay)) return false;
            append(floor,Parking,bay);
            if (strip-stairs.w>=2.5) append(floor,Passage,{bay.x,r.y,strip-stairs.w,stairs.h});
        } else {
            width=fmin(width,r.w-stairs.w-(use==GardenAndParking ? 4 : 0));
            Rect bay={stairs.x-width,r.y,width,r.h};
            if (!carFits(bay)) return false;
            append(floor,Parking,bay);
            strip+=width;
        }
    }
    if (use!=ParkingOnly) {
        if (r.w-strip<4) return false;
        append(floor,Garden,{r.x,r.y,r.w-strip,r.h});
    }
    if (below>=2.5 && (use==GardenOnly || below<15)) append(floor,Passage,{stairs.x,bottom(stairs),stairs.w,below});
    return true;
}

static bool addLayout(Plan &plan, int floor, const FloorLayout &layout, Rect stairs, int &previous) {
    int start=plan.count;
    if (stairs.w) {
        int id=addSpace(plan,floor,Stairs,stairs);
        if (!id || (previous && !toggleLink(plan,previous,id))) return false;
        previous=id;
    }
    for (int i=0;i<layout.count;++i) {
        if (!addSpace(plan,floor,layout.kind[i],layout.bounds[i])) return false;
    }
    for (int i=start;i<plan.count;++i) connectNearest(plan,plan.spaces[i].id);
    return true;
}

bool designHome(const Plan &source, HomeOptions options, Plan &result) {
    Rect site=layout(source.plot);
    bool outdoors=options.ground!=LivingRooms;
    bool found=false;
    double best=0;
    if (options.bedrooms<0 || options.bedrooms>4) return false;
    for (int upstairs=0;upstairs<=options.bedrooms;++upstairs) {
        bool stair=outdoors || upstairs;
        const double widths[]={7,8,6,6.5,7.5,8,5.5,7};
        const double depths[]={11,12,10,9,10,9,8,15};
        for (int i=0;i<(stair ? 8 : 1);++i) {
            double sw=stair ? widths[i] : 0,sh=stair ? fmin(site.h,depths[i]) : 0;
            if (sw>=site.w || (stair && sh<8)) continue;
            Rect stairs={right(site)-sw,site.y,sw,sh};
            FloorLayout outside={},sleep={};
            if (outdoors && !outdoorFloor(outside,site,stairs,options.ground)) continue;
            FloorLayout living=homeFloor(site,stairs,options,options.bedrooms-upstairs,false);
            if (!living.count) continue;
            if (upstairs) {
                sleep=homeFloor(site,stairs,options,upstairs,true);
                if (!sleep.count) continue;
            }
            double score=living.cost+sleep.cost+(upstairs ? 12 : 0)+(stair ? fabs(sw-7)*.5+fabs(sh-11)*.3 : 0);
            if (found && score>=best) continue;
            Plan next={};
            next.metric=source.metric;next.plot=source.plot;next.nextId=1;
            next.mode=FitToLand;next.requirements=options;
            next.floors=1+outdoors+(upstairs>0);
            snprintf(next.name,sizeof(next.name),"%s",source.name);
            int previous=0;
            if (outdoors && !addLayout(next,0,outside,stairs,previous)) continue;
            if (!addLayout(next,outdoors,living,stairs,previous)) continue;
            if (upstairs && !addLayout(next,next.floors-1,sleep,stairs,previous)) continue;
            best=score;result=next;found=true;
        }
        if (found && best<12) break;
    }
    if (found && options.mirrored) {
        for (int i=0;i<result.count;++i) {
            Rect &r=result.spaces[i].bounds;
            r.x=site.x+right(site)-right(r);
        }
    }
    if (found) for (int i=0;i<result.floors;++i) orientFurniture(result,i);
    return found;
}
