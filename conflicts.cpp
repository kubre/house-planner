#include "planner.h"
#include "fittings.h"

static const char *edges[]={"back","right","front","left"};

static const char *conflictName(const Plan &plan,int id,Kind kind) {
    int index=findSpace(plan,id);
    return index>=0 ? spaceName(plan.spaces[index]) : kind<kindCount ? types[kind].name : "This space";
}

static void partLength(char (&text)[24],double feet,bool metric) {
    if (metric && feet<2) shortDistance(text,sizeof(text),feet,metric);
    else ruleLength(text,feet,metric);
}

void conflictText(char *text,int size,const Plan &plan,const Conflict &c,bool proposed) {
    const char *name=conflictName(plan,c.space,c.kind),*edge=edges[c.side];
    const char *be=proposed ? "would be" : "is";
    char actual[24],needed[24];
    if (c.type==PlotCrossed || c.type==RoomOverlap) partLength(actual,c.actual,plan.metric);
    else ruleLength(actual,c.actual,plan.metric);
    ruleLength(needed,c.needed,plan.metric);
    switch (c.type) {
        case PlotCrossed:
            if (c.actual>0) snprintf(text,size,flat(plan.plot) ? "%.40s %s %s past the %s wall of the flat." : "%.40s %s %s past the %s edge of the plot.",name,proposed ? "would go" : "goes",actual,edge);
            else snprintf(text,size,flat(plan.plot) ? "%.40s %s past the wall of the flat." : "%.40s %s past the edge of the plot.",name,proposed ? "would go" : "goes");
            break;
        case GapShort:
            if (c.actual<.05) snprintf(text,size,"%.40s %s the %s edge. It needs a gap of %s.",name,proposed ? "would touch" : "touches",edge,needed);
            else snprintf(text,size,"%.40s %s %s from the %s edge. It needs %s.",name,be,actual,edge,needed);
            break;
        case LineCrossed: snprintf(text,size,"%.40s %s the setback line.",name,proposed ? "would cross" : "crosses"); break;
        case RoomOverlap:
            snprintf(text,size,"%.40s %s %.40s by %s.",name,proposed ? "would overlap" : "overlaps",conflictName(plan,c.other,kindCount),actual);
            break;
        case RoomNarrow: snprintf(text,size,"That leaves no space for %.40s.",name); break;
        case BalconyClosed: snprintf(text,size,"No balcony is allowed on the %s side. That boundary is closed.",edge); break;
        case BalconyDeep: snprintf(text,size,"%.40s %s %s deep. The most is %s.",name,be,actual,needed); break;
        case BalconyShallow: snprintf(text,size,"%.40s %s %s deep. It needs at least %s.",name,be,actual,needed); break;
        case BalconyLong: snprintf(text,size,"%.40s %s %s long. The most is %s here.",name,be,actual,needed); break;
        case BalconyCorner: snprintf(text,size,"%.40s can cross the setback line on one side only.",name); break;
        case BalconyLoose: snprintf(text,size,"%.40s must touch the outside wall of a room.",name); break;
        default: snprintf(text,size,"%.40s does not fit here.",name); break;
    }
}

void concernText(char *text,int size,const Plan &plan,const Concern &issue) {
    const Space *room=issue.index>=0 ? &plan.spaces[issue.index] : nullptr;
    const char *name=room ? spaceName(*room) : "";
    char actual[24],needed[24];
    switch (issue.problem) {
        case NoEntrance: snprintf(text,size,flat(plan.plot) ? "There is no main door." : "There is no clear way in from the road."); break;
        case NoStairs: snprintf(text,size,"No stairs connect %s floor to the floor below.",levelName(issue.floor)); break;
        case NoDoor:
            if (issue.neighbor>=0) snprintf(text,size,"You cannot get into %.40s. It needs a door from %.40s.",name,spaceName(plan.spaces[issue.neighbor]));
            else snprintf(text,size,"You cannot get into %.40s from the front door.",name);
            break;
        case NoDriveway: snprintf(text,size,"A car cannot drive straight from the road into %.40s.",name); break;
        case SmallSpace: {
            const char *reason=furnitureWarning(plan,*room);
            Point least=minimumSize(room->kind);
            if (!furnitureWarning(room->kind,room->bounds)) {snprintf(text,size,"%.40s: %s.",name,reason ? reason : "Too small");break;}
            ruleLength(actual,least.x,plan.metric);
            ruleLength(needed,least.y,plan.metric);
            snprintf(text,size,"%.40s is too small. It needs at least %s × %s.",name,actual,needed);
            break;
        }
        case BlockedDoor:
            if (issue.clearance>0) {
                shortDistance(actual,sizeof(actual),issue.clearance,plan.metric);
                snprintf(text,size,"%s in %.40s leaves only %s at a door.",articleName(issue.obstacle),name,actual);
            } else snprintf(text,size,"%s in %.40s blocks a door.",articleName(issue.obstacle),name);
            break;
        case MisplacedLanding: snprintf(text,size,"A door on %.40s opens onto steps, not the flat landing.",name); break;
        case ShortTread:
            partLength(actual,stairRun(plan,*room).tread,plan.metric);
            partLength(needed,mm(250),plan.metric);
            snprintf(text,size,"Steps are %s deep. They need at least %s.",actual,needed);
            break;
        case ShortSetback:
            ruleLength(actual,setback(plan.plot,issue.side),plan.metric);
            ruleLength(needed,requiredSetback(plan.plot,issue.side),plan.metric);
            snprintf(text,size,estimatedLimit(plan.plot,issue.side) ? "The %s gap is %s. About %s is usual." : "The %s gap is %s. It needs %s.",
                     edges[issue.side],actual,needed);
            break;
        case OutsideSetback: conflictText(text,size,plan,boundaryConflict(plan,*room),false); break;
        case OverLimit: limitText(text,size,plan,exceededLimit(plan),false); break;
    }
}

const char *repairName(const Plan &plan,const Concern &issue) {
    switch (issue.problem) {
        case NoEntrance: return plan.entrance.mode!=AutomaticEntrance ? "Add front door" : "Refit floor";
        case NoStairs: return "Add stairs";
        case NoDoor: return issue.neighbor>=0 ? "Add door" : "Refit floor";
        case SmallSpace: return plan.spaces[issue.index].decor.layout==Individual ? "Refit items" : "Refit floor";
        case NoDriveway: return "Refit floor";
        case BlockedDoor: return "Clear path";
        case MisplacedLanding: case ShortTread: return "Fix stairs";
        case ShortSetback: return "Open gaps";
        case OutsideSetback: return "Fix size";
        default: return "Open rules";
    }
}

static Plan inspected;
static PlanReview currentReview;
static bool reviewed;

const PlanReview &liveReview() {
    if (reviewed && samePlan(inspected,app.plan)) return currentReview;
    reviewed=true;
    inspected=app.plan;
    inspectAccess(app.plan,currentReview);
    return currentReview;
}

int roomConcern(const PlanReview &review,int index) {
    for (int i=0;i<review.count;++i) if (review.concerns[i].index==index && index>=0) return i;
    return -1;
}

static int splitLines(const char *text,double width,double size,char (*lines)[160],int most) {
    int count=0;
    lines[0][0]=0;
    while (*text) {
        size_t word=strcspn(text," ");
        char longer[160];
        snprintf(longer,sizeof(longer),"%s%s%.*s",lines[count],lines[count][0] ? " " : "",(int)word,text);
        if (lines[count][0] && count+1<most && textWidth(longer,size,true)>width) {lines[++count][0]=0;continue;}
        snprintf(lines[count],sizeof(lines[count]),"%s",longer);
        text+=word;
        while (*text==' ') ++text;
    }
    return count+1;
}

void drawMessage(const char *text,Point center,double width,bool error) {
    Rect area=app.view.canvas;
    char lines[3][160];
    double lead=error ? 31 : 14;
    width=fmin(width,460)-lead-14;
    int count=splitLines(text,width,13,lines,3);
    double longest=0;
    for (int i=0;i<count;++i) longest=fmax(longest,fmin(width,textWidth(lines[i],13,true)));
    double w=longest+lead+14,h=18+18*count;
    Rect r={limit(center.x-w*.5,area.x+6,fmax(area.x+6,right(area)-w-6)),
            limit(center.y-h*.5,area.y+6,fmax(area.y+6,bottom(area)-h-6)),w,h};
    fill(r,error ? warning : graphite,9,.97);
    if (error) {
        circle(r.x+17,midY(r),8,paper);
        label("!",r.x+17,midY(r),12,warning,true,.5);
    }
    for (int i=0;i<count;++i) label(lines[i],r.x+lead,r.y+18+18*i,13,paper,true,0,width);
}

void drawConflict(const Plan &plan,const Conflict &c) {
    if (!c.type) return;
    Rect r=screenRect(c.bounds);
    cairo_save(pen);
    clip(app.view.canvas);
    if (c.type==RoomOverlap) {
        int index=findSpace(plan,c.other);
        if (index>=0) {
            Rect other=screenRect(plan.spaces[index].bounds);
            double x=fmax(r.x,other.x),y=fmax(r.y,other.y);
            Rect common={x,y,fmin(right(r),right(other))-x,fmin(bottom(r),bottom(other))-y};
            if (common.w>0 && common.h>0) fill(common,warning,0,.45);
            border(other,warning,2.5);
        }
    } else if (c.type==GapShort || (c.type==PlotCrossed && c.actual>0)) {
        const Plot &p=plan.plot;
        Point corner=screen({0,0}),end=screen({p.width,depth(p)});
        bool upright=c.side%2,first=c.side==BackSide || c.side==LeftSide;
        double edge=upright ? (first ? corner.x : end.x) : first ? corner.y : end.y;
        double line=edge+(first ? 1 : -1)*c.needed*app.view.scale;
        double low=upright ? r.x : r.y,high=upright ? right(r) : bottom(r);
        double from=first ? low : fmax(low,line),to=first ? fmin(high,line) : high;
        Rect strip=upright ? Rect{from,r.y,to-from,r.h} : Rect{r.x,from,r.w,to-from};
        if (to>from) fill(strip,warning,0,.42);
        dash(6,4);
        if (upright) ::line(line,r.y-15,line,bottom(r)+15,warning,2);
        else ::line(r.x-15,line,right(r)+15,line,warning,2);
        dash();
        double outside=first ? low : high;
        if (c.type==GapShort && fabs(edge-outside)>21) {
            double at=upright ? r.y+r.h*.5 : r.x+r.w*.3;
            char amount[24];
            ruleLength(amount,c.actual,plan.metric);
            double w=textWidth(amount,12.5,true)+12;
            Point a=upright ? Point{outside,at} : Point{at,outside},b=upright ? Point{edge,at} : Point{at,edge};
            ::line(a.x,a.y,b.x,b.y,warning,1.8);
            circle(a.x,a.y,3,warning);
            circle(b.x,b.y,3,warning);
            Rect tag={(a.x+b.x-w)*.5,(a.y+b.y)*.5-10,w,20};
            fill(tag,warning,4);
            label(amount,midX(tag),midY(tag),12.5,paper,true,.5);
        }
    } else border(r,warning,3);
    cairo_restore(pen);
}

void drawProblems(const Plan &plan,int level) {
    if (app.exporting || app.menu || app.sitePanel || app.walk.active || app.ruler.active || app.step==Land) return;
    const PlanReview &review=liveReview();
    bool idle=!app.hand && !app.anchored && app.placing==kindCount && app.drag==NoDrag;
    for (int i=0;i<review.count;++i) {
        const Concern &issue=review.concerns[i];
        if (issue.index<0 || issue.floor!=level || roomConcern(review,issue.index)!=i) continue;
        const Space &room=plan.spaces[issue.index];
        for (int k=i;k<review.count;++k)
            if (review.concerns[k].index==issue.index && review.concerns[k].problem==OutsideSetback) drawConflict(plan,boundaryConflict(plan,room));
        Rect r=screenRect(room.bounds);
        if (fmin(r.w,r.h)<16) continue;
        border(inset(r,2),warning,2.5);
        double offset=r.w<118 ? 1 : 14;
        Point mark={r.x+offset,r.y+offset};
        circle(mark.x,mark.y,9.5,paper);
        circle(mark.x,mark.y,8,warning);
        label("!",mark.x,mark.y,12.5,paper,true,.5);
        if (idle) target({mark.x-11,mark.y-11,22,22},ShowConcern,i);
    }
}

int shownConcern() {
    const PlanReview &review=liveReview();
    if (!review.count) return -1;
    if (contains(app.view.canvas,app.mouse)) {
        int pointed=roomConcern(review,findSpace(app.plan,spaceAt(app.mouse)));
        if (pointed>=0) return pointed;
    }
    int selected=roomConcern(review,findSpace(app.plan,app.selected));
    if (selected>=0) return selected;
    for (int i=0;i<review.count;++i) if (review.concerns[i].floor==app.level) return i;
    return 0;
}

void drawRefusal() {
    if (!app.moved || app.dropTarget) return;
    char concern[180];
    const char *text=app.refusal;
    if (!app.blocked) {
        const Plan &plan=app.menu==HouseIdeas ? proposedHome : app.plan;
        int index=findSpace(plan,app.menu==HouseIdeas ? app.ideaSelected : app.selected);
        if ((app.drag!=Move && app.drag!=Resize) || index<0) return;
        Conflict conflict=boundaryConflict(plan,plan.spaces[index]);
        BuildingLimit limit=conflict.type || plan.plot.setbackMode==IgnoreSetbacks ? WithinLimits : exceededLimit(plan);
        if (conflict.type) conflictText(concern,sizeof(concern),plan,conflict,false);
        else if (limit) limitText(concern,sizeof(concern),plan,limit,false);
        else return;
        text=concern;
    }
    if (app.drag!=Move && app.drag!=Resize && app.drag!=Place && app.drag!=FromPalette && app.drag!=SetGap &&
        app.drag!=PlotWidth && app.drag!=PlotDepth && app.drag!=ChangeNotch && app.drag!=Proportions) return;
    double above=app.touch ? 74 : 46;
    double y=app.mouse.y-above<app.view.canvas.y+30 ? app.mouse.y+above : app.mouse.y-above;
    drawMessage(text,{app.mouse.x,y},app.view.canvas.w-12,!app.blocked || !app.refit);
}

void drawConcernStatus(Rect r) {
    int shown=app.northOpen ? -1 : shownConcern();
    if (shown<0) return;
    const PlanReview &review=liveReview();
    const Concern &issue=review.concerns[shown];
    char sentence[180],text[220],lines[2][160];
    concernText(sentence,sizeof(sentence),app.plan,issue);
    bool elsewhere=issue.floor!=app.level && issue.problem!=ShortSetback && issue.problem!=OverLimit && issue.problem!=NoStairs;
    char place[48];
    floorTitle(place,sizeof(place),issue.floor);
    snprintf(text,sizeof(text),elsewhere ? "%s: %s" : "%s%s",elsewhere ? place : "",sentence);
    char every[24];
    snprintf(every,sizeof(every),"Fix all %d",review.count);
    const char *repair=review.count>1 ? every : repairName(app.plan,issue);
    double action=textWidth(repair,13,true)+22;
    double room=r.w-action-45;
    int count=splitLines(text,room,12.5,lines,2);
    double longest=0;
    for (int i=0;i<count;++i) longest=fmax(longest,fmin(room,textWidth(lines[i],12.5,true)));
    double w=longest+action+45;
    r={midX(r)-w*.5,r.y,w,r.h};
    fill(r,paper,8);
    border(r,warning,1.6,8);
    target({r.x,r.y,w-action-6,r.h},ShowConcern,shown,"See every problem");
    circle(r.x+17,midY(r),8.5,warning);
    label("!",r.x+17,midY(r),12.5,paper,true,.5);
    for (int i=0;i<count;++i) label(lines[i],r.x+32,midY(r)+(i-(count-1)*.5)*16,12.5,ink,true,0,room);
    button({right(r)-action-5,r.y+5,action,r.h-10},review.count>1 ? FixAll : FixConcern,shown,NoIcon,repair,false,true);
}
