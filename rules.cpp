#include "fittings.h"

static bool countedArea(const Space &room) {
    return enclosed(room.kind) && !(room.wallFree && (room.kind==Custom || (room.kind==Passage && !room.floor)));
}

static int ascending(const void *a,const void *b) {
    double x=*(const double *)a,y=*(const double *)b;
    return (x>y)-(x<y);
}

static double coveredArea(const Plan &plan) {
    Records<double,64> edges;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (!countedArea(room)) continue;
        edges.append()=room.bounds.x;
        edges.append()=right(room.bounds);
    }
    qsort(edges.data,edges.count,sizeof(double),ascending);
    double total=0;
    for (int i=1;i<edges.count;++i) {
        double start=edges[i-1],width=edges[i]-start;
        if (width<epsilon) continue;
        Records<Span,3> open;
        open.append()={0,depth(plan.plot)};
        for (int j=0;j<plan.spaces.count;++j) {
            const Space &room=plan.spaces[j];
            if (countedArea(room) && room.bounds.x<start+epsilon && right(room.bounds)>start+epsilon)
                excludeSpan(open,room.bounds.y,bottom(room.bounds));
        }
        double covered=depth(plan.plot);
        for (int j=0;j<open.count;++j) covered-=open[j].end-open[j].start;
        total+=covered*width;
    }
    return total;
}

BuildingUse buildingUse(const Plan &plan) {
    double floorArea=0;
    AreaCount counted=areaCount(plan.plot);
    int storeys=0,roof=roofFloor(plan);
    double stairRooms=0;
    bool parking=(!counted.parkingArea || !counted.parkingHeight) && parkingFloor(plan,0);
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        bool below=parking && !room.floor;
        if (room.kind==Balcony) floorArea+=area(room.bounds)*counted.balcony;
        if (!countedArea(room)) continue;
        if (room.kind==Stairs && room.floor==roof) stairRooms+=area(room.bounds);
        else if (!below || counted.parkingArea) floorArea+=area(room.bounds);
        if (room.kind!=Stairs && room.floor>=storeys) storeys=room.floor+1;
    }
    if (roof<storeys) floorArea+=stairRooms;
    return {coveredArea(plan)*100/plan.plot.area,floorArea/plan.plot.area,fmax(0,storeys-(parking && !counted.parkingHeight))*counted.storey,parking && !counted.parkingHeight};
}

static bool above(double amount,double maximum) {return maximum>0 && amount>maximum+.0001;}

BuildingLimit exceededLimit(const Plan &plan) {
    const Plot &p=plan.plot;
    if (!hasBuildingLimits(p)) return WithinLimits;
    BuildingUse use=buildingUse(plan);
    return above(use.cover,p.coverLimit) ? GroundCover : above(use.ratio,p.ratioLimit) ? FloorArea :
           above(use.height,p.heightLimit) ? BuildingHeight : WithinLimits;
}

BuildingLimit limitBroken(const Plan &plan,const Plan &before) {
    const Plot &p=plan.plot;
    if (p.setbackMode!=EnforceSetbacks || !hasBuildingLimits(p)) return WithinLimits;
    BuildingUse use=buildingUse(plan),old=buildingUse(before);
    if (above(use.cover,fmax(p.coverLimit,p.coverLimit ? old.cover : 0))) return GroundCover;
    if (above(use.ratio,fmax(p.ratioLimit,p.ratioLimit ? old.ratio : 0))) return FloorArea;
    if (above(use.height,fmax(p.heightLimit,p.heightLimit ? old.height : 0))) return BuildingHeight;
    return WithinLimits;
}
