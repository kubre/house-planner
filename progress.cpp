#include "planner.h"

static Plan inspected;

HomeProgress homeProgress() {
    static HomeProgress result;
    if (app.drag!=NoDrag || (result.total && samePlan(inspected,app.plan))) return result;
    inspected=app.plan;
    const Plan &plan=app.plan;
    PlanReview review;
    inspectAccess(plan,review);
    bool present[kindCount]={},entry=true,doors=true,comfort=true,rules=true;
    bool started=false;
    for (int i=0;i<plan.spaces.count;++i) {
        present[plan.spaces[i].kind]=true;
        started=started || plan.spaces[i].kind!=Cutout;
    }
    for (int i=0;i<review.count;++i) switch (review.concerns[i].problem) {
        case NoEntrance: case NoStairs: entry=false; break;
        case NoDoor: doors=false; break;
        case ShortSetback: case OutsideSetback: case OverLimit: rules=false; break;
        default: comfort=false; break;
    }
    rules=rules && !ruleBroken(plan);
    struct Goal {bool done;const char *text;Action action;int value;};
    const Goal goals[]={
        {present[Hall],"Add a living room",QuickAdd,Hall},
        {present[Kitchen],"Add a kitchen",QuickAdd,Kitchen},
        {present[Bath],"Add a bathroom",QuickAdd,Bath},
        {present[Bedroom],"Add a bedroom",QuickAdd,Bedroom},
        {started && entry,flat(plan.plot) ? "Add the main door" : "Connect the road and floors",CheckPlan,0},
        {started && doors,"Give every room a door",CheckPlan,0},
        {started && comfort,"Clear tight spots",CheckPlan,0},
        {started && rules,"Meet the building rules",rulebook(plan.plot.place) ? OpenSpaceTab : CheckPlan,0}
    };
    int before=result.total ? result.done : 8;
    result={0,plan.plot.setbackMode==IgnoreSetbacks ? 7 : 8,flat(plan.plot) ? "Walk through your flat" : "Walk through your home",EnterWalk,0};
    bool found=false;
    for (int i=0;i<result.total;++i) {
        if (goals[i].done) ++result.done;
        else if (!found) {
            result.text=goals[i].text;result.action=goals[i].action;result.value=goals[i].value;
            found=true;
        }
    }
    if (result.done==result.total && before<result.done) app.sound=DoneSound;
    return result;
}

void drawProgress(Rect r) {
    HomeProgress progress=homeProgress();
    bool complete=progress.done==progress.total;
    char count[24];
    snprintf(count,sizeof(count),"%d of %d",progress.done,progress.total);
    label(complete ? "Every step done" : "Next",r.x,r.y+9,13,muted,true);
    label(count,right(r),r.y+9,13,pine,true,1);
    double step=(r.w+4)/progress.total;
    for (int i=0;i<progress.total;++i)
        fill({r.x+i*step,r.y+22,step-4,5},i<progress.done ? 0x2f9a63 : edge,2.5);
    button({r.x,r.y+36,r.w,40},progress.action,progress.value,complete ? EyeIcon : progress.action==QuickAdd ? AddIcon : CheckIcon,
           progress.text,false,true);
}
