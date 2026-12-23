#include "planner.h"

static constexpr int choices=4;
static Plan base,options[choices];
static Records<int> kept,baseKept;
static int baseFloor=-1,count,chosen=-1,skipped;

static bool changeable(const Space &s) {
    return s.floor==app.level && s.kind!=Stairs && s.kind!=Balcony && s.kind!=Parking && s.kind!=Garden && s.kind!=Cutout;
}

static bool sameKept() {
    if (kept.count!=baseKept.count) return false;
    for (int i=0;i<kept.count;++i) if (kept[i]!=baseKept[i]) return false;
    return true;
}

static void findLayouts() {
    count=otherLayouts(base,baseFloor,kept,options,choices,skipped);
    if (count || !skipped) return;
    skipped=0;
    count=otherLayouts(base,baseFloor,kept,options,choices,0);
}

static void refreshLayouts() {
    if (app.drag!=NoDrag) return;
    if (baseFloor==app.level && sameKept()) {
        if (samePlan(base,app.plan)) {chosen=-1;return;}
        if (chosen>=0 && samePlan(options[chosen],app.plan)) return;
        for (int i=0;i<count;++i) if (samePlan(options[i],app.plan)) {chosen=i;return;}
    }
    base=app.plan;
    baseFloor=app.level;
    baseKept=kept;
    chosen=-1;
    skipped=0;
    findLayouts();
}

bool roomKept(int id) {
    for (int i=0;i<kept.count;++i) if (kept[i]==id) return true;
    return false;
}

void keepRoom(int id) {
    for (int i=0;i<kept.count;++i) if (kept[i]==id) {
        kept[i]=kept[kept.count-1];
        --kept.count;
        return;
    }
    kept.append()=id;
}

void releaseRooms() {
    kept.count=0;
    baseFloor=-1;
}

const Plan &otherLayout(int index) {
    return index==chosen ? base : options[index];
}

void moreLayouts() {
    refreshLayouts();
    if (chosen>=0) {
        base=app.plan;
        chosen=-1;
        skipped=0;
    } else skipped+=choices;
    findLayouts();
}

bool layoutsShown() {
    return app.floorActions && !app.selected && !app.menu && !app.model && !app.replacing && !app.dividing && !app.anchored &&
           app.step==Rooms && !roofShown();
}

static void layoutTile(Rect tile,int index) {
    bool over=contains(tile,app.mouse),active=index==chosen;
    fill(tile,over || active ? mint : paper,5);
    miniature(options[index],{tile.x+4,tile.y+4,tile.w-8,tile.h-8},app.level,true);
    border(tile,over || active ? pine : edge,active ? 2.4 : over ? 1.8 : 1.2,5);
    if (active) {
        circle(right(tile)-13,tile.y+13,9,pine);
        icon(CheckIcon,right(tile)-13,tile.y+13,paper,12);
    }
    target(tile,OtherLayout,index);
}

static bool movableRooms() {
    int count=0;
    for (int i=0;i<app.plan.spaces.count;++i) if (changeable(app.plan.spaces[i])) ++count;
    return count>1;
}

double otherLayouts(Rect r,int columns) {
    if (!movableRooms()) return r.y;
    refreshLayouts();
    double y=r.y;
    label("Other layouts",r.x,y+13,app.touch ? 18 : 15,ink,true);
    if (count==choices || skipped) button({right(r)-84-(app.touch ? 46 : 0),app.touch ? y+2 : y-4,84,34},MoreLayouts,0,RotateIcon,"More",false,false,true);
    y+=36;
    double gap=8,width=(r.w-gap*(columns-1))/columns,height=(r.h-46)/(choices/columns)-gap;
    for (int i=0;i<count;++i)
        layoutTile({r.x+i%columns*(width+gap),y+i/columns*(height+gap),width,height},i);
    if (!count) {
        label(kept.count ? "Nothing else fits. Unlock a room." : "No other layout fits here.",r.x,y+10,13,muted,false,0,r.w);
        return y+34;
    }
    y+=(count+columns-1)/columns*(height+gap)+8;
    label(app.touch ? "Tap a room on the plan to keep it." : "Lock a room on the plan to keep it.",r.x,y,13,muted,false,0,r.w);
    return y+24;
}

void drawKeptRooms(const Plan &plan) {
    if (!layoutsShown() || app.confirmation || app.drag!=NoDrag || !movableRooms()) return;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (!changeable(s)) continue;
        Rect r=screenRect(s.bounds);
        double size=app.touch ? 9 : 12,margin=app.touch ? 2 : 5;
        Point at={r.x+size+margin,r.y+size+margin};
        Rect badge={at.x-size,at.y-size,size*2,size*2};
        bool held=roomKept(s.id),over=contains(app.touch ? r : badge,app.mouse);
        if (held) border(inset(r,2),pine,2.4);
        circle(at.x,at.y,size,held ? pine : over ? mint : paper,held ? 1 : .94);
        ring(at.x,at.y,size,held ? pine : over ? pine : edge,1.3);
        icon(LockIcon,at.x,at.y,held ? paper : pine,size*1.2);
        target(app.touch ? r : badge,KeepRoom,s.id,held ? "Let this room move" : "Keep this room");
    }
}
