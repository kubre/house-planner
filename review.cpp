#include "planner.h"
#include "fittings.h"

void markDoors(const Concern *issue) {
    const Plan &plan=app.plan;
    auto mark=[](Point center) {
        Point p=screen(center);
        circle(p.x,p.y,7,paper);
        circle(p.x,p.y,5,pine);
    };
    if (!app.level && app.review.entrance) mark(app.review.entry.center);
    for (int i=0;i<plan.links.count;++i) {
        Link link=plan.links[i];
        const Space &a=plan.spaces[findSpace(plan,link.a)],&b=plan.spaces[findSpace(plan,link.b)];
        if (a.floor!=app.level || b.floor!=app.level) continue;
        Opening door=opening(plan,a,b,link.door);
        if (door.width) mark(door.center);
    }
    if (!issue) return;
    if (issue->problem==ShortSetback || issue->problem==OverLimit) return;
    if (issue->problem==NoStairs) {
        for (int i=0;i<plan.spaces.count;++i) {
            const Space &s=plan.spaces[i];
            if (s.floor!=app.level-1 || s.kind!=Stairs) continue;
            Rect r=screenRect(s.bounds);
            fill(r,warning,0,.12);
            dash(6,4);border(r,warning,2.5);dash();
        }
        return;
    }
    const Space &room=plan.spaces[issue->index];
    Rect bounds=screenRect(room.bounds);
    border(bounds,warning,3.5);
    if (issue->problem==BlockedDoor) {
        Point p=screen(issue->doorCenter);
        circle(p.x,p.y,15,paper);
        circle(p.x,p.y,12,warning);
        label("!",p.x,p.y,16,paper,true,.5);
        target({p.x-20,p.y-20,40,40},ApplyRepair);
        return;
    }
    if (issue->neighbor<0) return;
    const Space &other=plan.spaces[issue->neighbor];
    Point door=screen(opening(plan,room,other).center);
    circle(door.x,door.y,17,paper);
    circle(door.x,door.y,15,warning);
    icon(AddIcon,door.x,door.y,paper,21);
    target({door.x-19,door.y-19,38,38},ApplyRepair);
}

static void statistic(double x, double y, double w, const char *name, double amount) {
    char numberText[32],value[48];
    number(numberText,sizeof(numberText),amount*squareUnit(app.plan),1);
    snprintf(value,sizeof(value),"%s %s",numberText,areaUnit());
    label(name,x,y,14,muted);
    label(value,x+w,y,14,ink,true,1,w*.48);
}

static void reviewPanel(Rect r, const Concern *issue) {
    const Plan &plan=app.plan;
    const PlanReview &review=app.review;
    fill(r,paper);line(right(r)-.5,r.y,right(r)-.5,bottom(r),edge);
    double x=r.x+15,y=r.y+25,w=r.w-30;
    bool compact=r.h<595;
    label("Plan check",x,y,18,ink,true);
    double used=0,inside=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=app.level) continue;
        used+=area(s.bounds);
        inside+=areaInsideSetbacks(plan.plot,s);
    }
    y+=compact ? 39 : 52;
    statistic(x,y,w,"Total land",plan.plot.area);
    statistic(x,y+30,w,plan.plot.setbackMode==EnforceSetbacks ? "Set aside" : "Outside setback lines",plan.plot.area-buildableArea(plan.plot));
    statistic(x,y+60,w,"On this floor",used);
    statistic(x,y+90,w,"Free on this floor",fmax(0,placementArea(plan.plot)-inside));
    y+=compact ? 116 : 127;
    line(x,y,x+w,y,edge);
    char text[164];
    y+=28;
    circle(x+6,y,5,pine);
    snprintf(text,sizeof(text),"%d %s   ·   %d %s",review.doorCount,review.doorCount==1 ? "doorway" : "doorways",
             review.stairCount,review.stairCount==1 ? "stair link" : "stair links");
    label(text,x+22,y,14,ink,true,0,w-22);
    y+=compact ? 31 : 44;
    if (review.count) {
        snprintf(text,sizeof(text),app.concern<0 ? "%d to check" : "%d of %d to check",app.concern<0 ? review.count : app.concern+1,review.count);
        label(text,x,y+17,14,warning,true,0,w-115);
        if (app.concern>=0 && review.count>1)
            button({x+w-105,y,105,34},ReviewConcern,(app.concern+1)%review.count,NoIcon,"Next",false,false,true);
        else if (app.concern<0)
            button({x+w-105,y,105,34},ReviewConcern,0,NoIcon,"Show me",false,false,true);
        y+=compact ? 44 : 54;
    }
    if (!issue) {
        Rect summary={x,y,w,97};
        fill(summary,mint,12);
        circle(x+24,y+25,11,pine);
        icon(CheckIcon,x+24,y+25,paper,15);
        label(review.count ? "This floor looks clear" : "No issues found",x+43,y+25,15,pine,true,0,w-51);
        label("The blue dots mark doorways.",x+14,y+56,13,ink,false,0,w-25);
        label("Click any room to edit it.",x+14,y+77,13,ink,false,0,w-25);
    } else {
        const Space *s=issue->index>=0 ? &plan.spaces[issue->index] : nullptr;
        const char *first="",*second="",*action="Try fitting this floor";
        char repair[104],obstruction[104];
        switch (issue->problem) {
            case OutsideSetback:
                first="Crosses the setback line.";
                second="Move or resize this space.";
                action="Edit space";
                break;
            case OverLimit:
                limitText(repair,sizeof(repair),plan,exceededLimit(plan));
                first=repair;
                second="Make rooms smaller or change the limit.";
                action="Open rules";
                break;
            case ShortSetback:
                setbackReport(repair,sizeof(repair),plan.plot,issue->side);
                first=repair;
                second="Check the distances you entered.";
                action="Review spacing";
                break;
            case NoEntrance:
                first="No clear front entrance.";
                second="Leave a path from the hall to the road.";
                if (plan.entrance.mode!=AutomaticEntrance) {
                    second="Let the planner find a door to the road.";
                    action="Restore auto entrance";
                }
                break;
            case NoStairs:
                first="No stairs to the floor below.";
                second="Leave the same spot free on both.";
                action="Connect floors with stairs";
                break;
            case NoDoor:
                first="No route from the front door.";
                second=issue->neighbor>=0 ? "Add a doorway at the orange mark." : "Move the room beside a shared wall.";
                if (issue->neighbor>=0) {
                    snprintf(repair,sizeof(repair),"Add door to %s",spaceName(plan.spaces[issue->neighbor]));
                    action=repair;
                }
                break;
            case SmallSpace:
                first=furnitureWarning(app.plan,*s);
                if (s->decor.layout==Individual) {
                    second="Keep the sizes and move pieces apart.";
                    action="Refit furniture";
                } else second="Drag a wall to make more room.";
                break;
            case NoDriveway:
                first="No straight drive to the road.";
                second="Move parking to the front.";
                break;
            case BlockedDoor:
                snprintf(obstruction,sizeof(obstruction),"%s blocks the doorway.",articleName(issue->obstacle));
                first=obstruction;
                second="Leave room on both sides of the door.";
                if (issue->clearance>0) {
                    char width[32];
                    shortDistance(width,sizeof(width),issue->clearance,plan.metric);
                    snprintf(repair,sizeof(repair),"Only %s clear on this side.",width);
                    snprintf(obstruction,sizeof(obstruction),"%s narrows the doorway.",articleName(issue->obstacle));
                    second=repair;
                }
                action="Clear path";
                break;
            case MisplacedLanding:
                first="No landing at a stair connection.";
                second="Line up the doors and flights.";
                action="Preview aligned stairs";
                break;
            case ShortTread: {
                char tread[36],target[36];
                shortDistance(tread,sizeof(tread),stairRun(plan,*s).tread,plan.metric);
                shortDistance(target,sizeof(target),mm(250),plan.metric);
                snprintf(repair,sizeof(repair),"Tread %s. Aim for %s or more.",tread,target);
                first=repair;
                second="Rooms on all floors may move.";
                action="Preview deeper steps";
                break;
            }
        }
        if (issue->problem==ShortSetback) snprintf(text,sizeof(text),"%s setback",sideNames[issue->side]);
        else if (issue->problem==OverLimit) snprintf(text,sizeof(text),"Building limit");
        else snprintf(text,sizeof(text),"%s floor%s%s",levelName(issue->floor),s ? "   ·   " : "",s ? spaceName(*s) : "");
        label(text,x,y+11,16,ink,true,0,w);
        label(first,x,y+39,14,ink,false,0,w);
        label(second,x,y+61,13,muted,false,0,w);
        y+=compact ? 78 : 89;
        button({x,y,w,42},ApplyRepair,0,NoIcon,action,false,true);
        button({x,y+50,w,38},EditRoom,s ? s->id : 0,PencilIcon,s ? "Edit room" : "Edit floor",false,false,true);
    }
    label("Layout guide only. Check local building rules.",x,bottom(r)-27,12,muted,false,0,w);
}

void drawReview(double width, double height, double panel, double left) {
    app.targetCount=0;
    commandBar(width,"Check plan");
    label("Spacing, doors, stairs, parking and room sizes",width*.5+9,23,13,edge,false,.5,width-611);
    commandButton({width-238,6,33,34},canUndo() ? Undo : None,UndoIcon,nullptr);
    commandButton({width-201,6,33,34},canRedo() ? Redo : None,RedoIcon,nullptr);
    commandButton({width-152,8,140,30},Cancel,CheckIcon,"Back to rooms",false,true);
    int floors=app.plan.floors;
    double center=midX(app.view.canvas),slot=fmin(150,(width-left-37)/floors);
    Rect tabs={left+4,46,slot*floors,42};
    fill({left,46,width-left,42},paper);line(left,87.5,width,87.5,edge);
    if (slot<78 || floors>7) floorNavigation({left+9,50,259,34},ReviewFloor,app.level,floors);
    else for (int i=0;i<floors;++i)
        button({tabs.x+4+i*slot,tabs.y+4,slot-8,34},ReviewFloor,i,slot>115 ? FloorIcon : NoIcon,levelName(i),app.level==i);
    const Concern *issue=app.concern>=0 ? &app.review.concerns[app.concern] : nullptr;
    reviewPanel({0,46,panel,height-46},issue);
    markDoors(issue);
    if (app.messageUntil>now()) label(app.message,center,height-23,13,warning,true,.5,width-left-40);
    else label("Click a room to edit it. Blue dots show doorways.",center,height-23,13,muted,true,.5,width-left-40);
}
