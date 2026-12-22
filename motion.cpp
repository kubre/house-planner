#include "planner.h"
#include "fittings.h"

static struct {
    Records<Rect> bounds;
    Records<int> rooms;
    Plan plan;
    Plot plot;
    int level=-1;
    bool preview=false,active=false;
    unsigned long long time=0;
} motion;

bool roomsMoving() {return motion.active;}

static double approach(double from,double to,double share) {
    return fabs(to-from)<.004 ? to : from+(to-from)*share;
}

const Plan &movingPlan(const Plan &plan,int level,bool preview) {
    bool wasActive=motion.active;
    motion.active=false;
    if (!app.interactive || app.exporting || plan.spaces.count>400) {motion.level=-1;return plan;}
    unsigned long long time=now();
    double elapsed=wasActive ? limit((double)(time-motion.time),0,64) : 16;
    motion.time=time;
    bool follow=motion.level==level && motion.preview==preview && samePlotGeometry(motion.plot,plan.plot);
    double share=1-exp(-elapsed/(app.drag==Resize ? 28 : 60));
    Records<Rect> bounds;
    Records<int> rooms;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (room.floor!=level) continue;
        Rect target=room.bounds,shown=target;
        if (follow) {
            int previous=0;
            while (previous<motion.rooms.count && motion.rooms[previous]!=room.id) ++previous;
            shown=previous<motion.rooms.count ? motion.bounds[previous] :
                  inset(target,fmin(target.w,target.h)*.09);
            shown={approach(shown.x,target.x,share),approach(shown.y,target.y,share),
                   approach(shown.w,target.w,share),approach(shown.h,target.h,share)};
            if (memcmp(&shown,&target,sizeof(Rect))) motion.active=true;
        }
        rooms.append()=room.id;
        bounds.append()=shown;
    }
    motion.level=level;motion.preview=preview;motion.plot=plan.plot;
    motion.rooms=rooms;motion.bounds=bounds;
    if (!motion.active) return plan;
    motion.plan=plan;
    int next=0;
    for (int i=0;i<motion.plan.spaces.count;++i)
        if (motion.plan.spaces[i].floor==level) motion.plan.spaces[i].bounds=bounds[next++];
    return motion.plan;
}

static void useMark(const Plan &plan,const Space &room) {
    Rect r=screenRect(room.bounds);
    RoomUse use=roomUse(plan,room);
    if (!use.text[0] || r.w<74 || r.h<66) return;
    double words=textWidth(use.text,12.5,true)+35,width=words*.85>r.w-20 ? 26 : fmin(words,r.w-20);
    Rect mark={midX(r)-width*.5,r.y+13,width,25};
    Color tone=use.good ? 0x217a4b : warning;
    fill(mark,paper,12.5,.97);
    border(mark,tone,1.3,12.5);
    circle(mark.x+13,midY(mark),7.5,tone);
    if (use.good) icon(CheckIcon,mark.x+13,midY(mark),paper,11);
    else label("!",mark.x+13,midY(mark),11,paper,true,.5);
    if (width>26) label(use.text,mark.x+25,midY(mark),12.5,ink,true,0,width-33);
}

void drawRoomUse(const Plan &plan,int level,bool preview) {
    static char previous[64];
    if (app.exporting || app.confirmation || app.field || app.anchored || app.dividing || app.placing!=kindCount) return;
    bool editing=(app.drag==Resize || app.drag==Move) && app.moved;
    if (!editing) {
        previous[0]=0;
        if (app.drag!=NoDrag || app.hand || app.wall.first || (app.menu && !preview) || app.sitePanel ||
            hit(app.mouse).action || !contains(app.view.canvas,app.mouse)) return;
        int index=findSpace(plan,spaceAt(app.mouse));
        if (index>=0) useMark(plan,plan.spaces[index]);
        return;
    }
    if (app.dropTarget || app.drag==Resize || app.before.spaces.count!=plan.spaces.count) return;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (room.floor!=level || sameBounds(room.bounds,app.before.spaces[i].bounds)) continue;
        useMark(plan,room);
        if (room.id!=(preview ? app.ideaSelected : app.selected)) continue;
        RoomUse use=roomUse(plan,room);
        if (previous[0] && strcmp(previous,use.text)) app.sound=StepSound;
        snprintf(previous,sizeof(previous),"%s",use.text);
    }
}
