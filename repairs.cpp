#include "plan.h"
#include "fittings.h"

static int problemCount(const Plan &plan) {
    PlanReview review;
    inspectAccess(plan,review);
    return review.count;
}

static bool joinReached(Plan &plan,int index) {
    PlanReview review;
    inspectPlan(plan,review,true);
    for (int i=0;i<review.count;++i) {
        const Concern &item=review.concerns[i];
        if (item.problem!=NoDoor || item.index!=index) continue;
        return item.neighbor>=0 && toggleLink(plan,plan.spaces[index].id,plan.spaces[item.neighbor].id,true);
    }
    return review.reached[index];
}

static bool enlarge(Plan &plan,int index,Problem problem) {
    const Plan before=plan;
    int count=problemCount(before);
    for (double distance=.5;distance<=8;distance+=.5) for (int side=0;side<4;++side) {
        Records<int> rooms;
        wallRooms(before,index,side,false,rooms);
        double line=wallLine(before.spaces[index].bounds,side);
        Plan trial;
        if (pullWall(trial,before,rooms,side,line+(side==RightSide || side==FrontSide ? distance : -distance))) continue;
        if (problem==NoDoor && !joinReached(trial,index)) continue;
        if (problem==SmallSpace && furnitureWarning(trial,trial.spaces[index])) continue;
        if (problemCount(trial)>=count) continue;
        plan=trial;
        return true;
    }
    return false;
}

static bool widenGap(Plan &plan,int side) {
    Plot &p=plan.plot;
    double &gap=side==FrontSide ? p.front : side==BackSide ? p.back : side==LeftSide ? p.left : p.right;
    const Plan before=plan;
    gap+=requiredSetback(p,side)-setback(p,side);
    if (layout(p).w<1 || layout(p).h<1) {plan=before;return false;}
    for (int i=0;i<plan.spaces.count;++i)
        if (setbackConflict(plan,plan.spaces[i]) && !setbackConflict(before,before.spaces[i])) pullInside(plan,i);
    return true;
}

static bool closeStepDoors(Plan &plan,int index) {
    bool closed=false;
    for (int i=plan.links.count-1;i>=0;--i) {
        const Link link=plan.links[i];
        if (link.a!=plan.spaces[index].id && link.b!=plan.spaces[index].id) continue;
        const Space &a=plan.spaces[findSpace(plan,link.a)],&b=plan.spaces[findSpace(plan,link.b)];
        if (a.floor==b.floor && !opening(plan,a,b,link.door).width) closed|=toggleLink(plan,link.a,link.b);
    }
    return closed;
}

bool repairProblem(Plan &plan,const Concern &item) {
    const Plan before=plan;
    Space *room=item.index>=0 ? &plan.spaces[item.index] : nullptr;
    Opening door={};
    switch (item.problem) {
        case NoEntrance:
            if (plan.entrance.mode==AutomaticEntrance || !automaticEntry(plan,door)) return false;
            plan.entrance={};
            return true;
        case NoStairs: return alignStairs(plan,item.floor-1);
        case NoDoor:
            if (item.neighbor>=0) return toggleLink(plan,room->id,plan.spaces[item.neighbor].id,true);
            return enlarge(plan,item.index,NoDoor);
        case SmallSpace:
            if (room->decor.layout==Individual) return refitFurniture(plan,item.index);
            if (room->decor.layout!=Automatic) {
                room->decor.layout=Automatic;
                if (!furnitureWarning(plan,*room)) return true;
                plan=before;
            }
            return enlarge(plan,item.index,SmallSpace);
        case NoDriveway: return turnSpace(plan,item.index);
        case BlockedDoor: return clearDoorway(plan,item.index,true);
        case MisplacedLanding: case ShortTread:
            if (improveStairs(plan,before,item.index,item.problem)) return true;
            return item.problem==MisplacedLanding && closeStepDoors(plan,item.index);
        case ShortSetback: return widenGap(plan,item.side);
        case OutsideSetback: return pullInside(plan,item.index);
        default: return false;
    }
}

int repairPlan(Plan &plan) {
    PlanReview review;
    inspectAccess(plan,review);
    int count=review.count;
    for (int i=0;i<review.count;++i) {
        Plan trial=plan;
        PlanReview after;
        if (!repairProblem(trial,review.concerns[i])) continue;
        updateConnections(trial);
        inspectAccess(trial,after);
        if (after.count>=review.count) continue;
        plan=trial;
        review=after;
        i=-1;
    }
    return count-review.count;
}
