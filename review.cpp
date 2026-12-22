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
    if (issue->problem==OutsideSetback) drawConflict(plan,boundaryConflict(plan,room));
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

static void reviewPanel(Rect r) {
    const Plan &plan=app.plan;
    const PlanReview &review=app.review;
    fill(r,paper);line(right(r)-.5,r.y,right(r)-.5,bottom(r),edge);
    double x=r.x+15,y=r.y+25,w=r.w-30;
    bool compact=r.h<595;
    label("Plan check",x,y,18,ink,true);
    double used=0,inside=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=app.level || s.kind==Cutout) continue;
        used+=area(s.bounds);
        inside+=areaInsideSetbacks(plan.plot,s);
    }
    y+=compact ? 39 : 52;
    if (flat(plan.plot)) {
        statistic(x,y,w,"Flat area",flatArea(plan));
        statistic(x,y+30,w,"Rooms",used);
        statistic(x,y+60,w,"Free",fmax(0,flatArea(plan)-used));
        y-=30;
    } else {
        statistic(x,y,w,"Total land",plan.plot.area);
        statistic(x,y+30,w,plan.plot.setbackMode==EnforceSetbacks ? "Set aside" : "Outside setback lines",plan.plot.area-buildableArea(plan.plot));
        statistic(x,y+60,w,"On this floor",used);
        statistic(x,y+90,w,"Free on this floor",fmax(0,availableArea(plan.plot)-inside));
    }
    y+=compact ? 116 : 127;
    line(x,y,x+w,y,edge);
    char text[164];
    y+=28;
    circle(x+6,y,5,pine);
    if (flat(plan.plot)) snprintf(text,sizeof(text),"%d %s",review.doorCount,review.doorCount==1 ? "doorway" : "doorways");
    else snprintf(text,sizeof(text),"%d %s   ·   %d %s",review.doorCount,review.doorCount==1 ? "doorway" : "doorways",
             review.stairCount,review.stairCount==1 ? "stair link" : "stair links");
    label(text,x+22,y,14,ink,true,0,w-22);
    y+=compact ? 31 : 44;
    if (!review.count) {
        Rect summary={x,y,w,97};
        fill(summary,mint,12);
        circle(x+24,y+25,11,pine);
        icon(CheckIcon,x+24,y+25,paper,15);
        label("No problems found",x+43,y+25,15,pine,true,0,w-51);
        label("The blue dots mark doorways.",x+14,y+56,13,ink,false,0,w-25);
        label("Click any room to edit it.",x+14,y+77,13,ink,false,0,w-25);
    } else {
        snprintf(text,sizeof(text),review.count==1 ? "1 problem" : "%d problems",review.count);
        label(text,x,y+5,16,warning,true,0,w);
        if (review.count>1) button({x+w-84,y-12,84,33},FixAll,0,NoIcon,"Fix all",true);
        y+=30;
        double end=bottom(r)-46;
        int first=app.concern<0 ? 0 : app.concern;
        double space=end-y-154;
        int before=(int)fmax(0,fmin(first,floor(space/61)));
        int start=first-before;
        for (int i=start;i<review.count;++i) {
            const Concern &item=review.concerns[i];
            bool open=i==app.concern;
            char sentence[180];
            concernText(sentence,sizeof(sentence),plan,item);
            const Space *s=item.index>=0 ? &plan.spaces[item.index] : nullptr;
            if (y+(open ? 150 : 56)>end) {
                snprintf(text,sizeof(text),"%d more",review.count-i);
                button({x,y,w,32},ReviewConcern,i,NoIcon,text,false,false,true);
                break;
            }
            Rect row={x,y,w,56};
            double inner=w-44;
            char place[104],floor[48];
            floorTitle(floor,sizeof(floor),item.floor);
            if (item.problem==ShortSetback || item.problem==OverLimit) snprintf(place,sizeof(place),"Rules");
            else snprintf(place,sizeof(place),"%s%s%s",floor,s ? "  ·  " : "",s ? spaceName(*s) : "");
            if (!open) {
                fill(row,contains(row,app.mouse) ? mint : 0xf7f9fa,8);
                border(row,edge,1,8);
                circle(x+17,y+15,8,warning);
                label("!",x+17,y+15,12,paper,true,.5);
                label(place,x+34,y+13,12.5,ink,true,0,inner);
                wrappedText(sentence,x+34,y+29,inner,11.5,muted);
                target(row,ReviewConcern,i);
                y+=61;
                continue;
            }
            fill({x,y,w,143},0xfff6f0,8);
            border({x,y,w,143},warning,1.6,8);
            circle(x+17,y+19,8,warning);
            label("!",x+17,y+19,12,paper,true,.5);
            label(place,x+34,y+19,13.5,ink,true,0,inner);
            wrappedText(sentence,x+14,y+43,w-28,13,ink);
            double half=(w-36)*.5;
            button({x+14,y+98,half,36},ApplyRepair,0,NoIcon,repairName(plan,item),false,true);
            button({x+22+half,y+98,half,36},EditRoom,s ? s->id : 0,PencilIcon,s ? "Edit" : "Edit floor",false,false,true);
            y+=150;
        }
    }
    label(flat(app.plan.plot) ? "Layout guide only. Measure your flat before work starts." : "Layout guide only. Check local building rules.",x,bottom(r)-27,12,muted,false,0,w);
}

void drawReview(double width, double height, double panel, double left) {
    app.targetCount=0;
    commandBar(width,"Check plan");
    label(flat(app.plan.plot) ? "Doors and room sizes" : "Spacing, doors, stairs, parking and room sizes",width*.5+9,23,13,edge,false,.5,width-611);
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
    reviewPanel({0,46,panel,height-46});
    markDoors(issue);
    if (app.messageUntil>now()) drawMessage(app.message,{center,height-32},width-left-40,app.error);
    else label("Click a room to edit it. Blue dots show doorways.",center,height-23,13,muted,true,.5,width-left-40);
}
