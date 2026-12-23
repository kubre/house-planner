#include <time.h>
#include "planner.h"
#include "model.h"
#include "fittings.h"
#include <stdlib.h>
#include <unistd.h>

Editor app;
Plan proposedHome;
Plan layouts[layoutCount];
static Plan floorPreviews[floorIdeaCount],previewedPlan;
static int previewedLevel=-1;
static constexpr int historyLimit = 80;
struct PlanView {
    bool restore;
    Step step;
    int level;
};
struct History {
    int start, undo, redo;
    Plan entries[historyLimit];
    PlanView views[historyLimit];
};
static History history, drafts;

static History &currentHistory() { return app.menu==HouseIdeas ? drafts : history; }

bool canUndo() { return currentHistory().undo>0; }
bool canRedo() { return currentHistory().redo>0; }

static void remember(History &log, const Plan &before, PlanView view={}) {
    if (log.undo==historyLimit) {
        log.start=(log.start+1)%historyLimit;
        --log.undo;
    }
    int index=(log.start+log.undo++)%historyLimit;
    log.entries[index]=before;
    log.views[index]=view;
    log.redo=0;
}

static bool recall(History &log, Plan &plan, bool redo) {
    if (redo ? !log.redo : !log.undo) return false;
    int index=(log.start+log.undo-(redo ? 0 : 1))%historyLimit;
    PlanView &view=log.views[index];
    int &selected=(&log==&drafts) ? app.ideaSelected : app.selected;
    if (selected) {
        int current=findSpace(plan,selected),prior=findSpace(log.entries[index],selected);
        if (view.restore || current<0 || prior<0 || plan.spaces[current].floor!=log.entries[index].spaces[prior].floor ||
            plan.spaces[current].kind!=log.entries[index].spaces[prior].kind) selected=0;
    }
    Plan old=plan;
    plan=log.entries[index];
    log.entries[index]=old;
    if (view.restore && &log==&drafts) {
        int current=app.ideaLevel;
        app.ideaLevel=view.level;
        view.level=current;
    } else if (view.restore) {
        PlanView current={true,app.step,app.level};
        app.step=view.step;
        app.level=view.level;
        app.model=app.hand=app.matchGaps=app.below=false;
        app.offset={};app.zoom=1;
        view=current;
    }
    log.undo+=redo ? 1 : -1;
    log.redo+=redo ? -1 : 1;
    return true;
}

const char *levelName(int level,const Plan &plan) {
    if (flat(app.plan.plot)) return "Flat";
    if (level>0 && level==roofFloor(plan)) return "Roof";
    static const char *names[] = {"Ground", "First", "Second", "Third", "Fourth", "Fifth", "Sixth", "Seventh"};
    if (level<0) return "";
    if (level<8) return names[level];
    const char *suffix="th";
    if (level%100<11 || level%100>13) {
        if (level%10==1) suffix="st";
        if (level%10==2) suffix="nd";
        if (level%10==3) suffix="rd";
    }
    static char name[20];
    snprintf(name,sizeof(name),"%d%s",level,suffix);
    return name;
}

void floorTitle(char *text,int size,int level,const Plan &plan) {
    snprintf(text,size,flat(app.plan.plot) || level==roofFloor(plan) ? "%s" : "%s floor",levelName(level,plan));
}

const char *lengthUnit() { return app.plan.metric ? "m" : "ft"; }
const char *areaUnit() { return app.plan.metric ? "m²" : "ft²"; }
const char *spaceName(const Space &s) { return s.name[0] ? s.name : s.kind==Custom && s.wallFree ? "Open area" : types[s.kind].name; }

Point screen(Point p) { return {app.view.origin.x+p.x*app.view.scale,app.view.origin.y+p.y*app.view.scale}; }
Point world(Point p, View view) { return {(p.x-view.origin.x)/view.scale,(p.y-view.origin.y)/view.scale}; }

Rect screenRect(Rect r) {
    Point p = screen({r.x,r.y});
    return {p.x,p.y,r.w*app.view.scale,r.h*app.view.scale};
}

Target hit(Point p) {
    for (int i=app.targetCount-1;i>=0;--i) if (contains(app.targets[i].r,p)) return app.targets[i];
    return {};
}

int yardSide(Point mouse) {
    bool preview=app.menu==HouseIdeas;
    if ((preview ? !app.ideaValid || app.ideaSwap || app.trialLand : app.menu || app.step!=Rooms) || app.model || app.hand ||
        app.confirmation || app.placing!=kindCount || app.linkSource || app.swapSource || app.dividing || app.ruler.active ||
        app.view.scale<=0 || !contains(app.view.canvas,mouse) || (preview ? app.ideaLevel : app.level) || spaceAt(mouse)) return -1;
    const Plot &plot=preview ? proposedHome.plot : app.plan.plot;
    if (!onPlot(plot,world(mouse,app.view),false)) return -1;
    for (int i=0;i<4;++i)
        if (setback(plot,i)<mm(150) && siteEdge(plot,i).local(world(mouse,app.view)).y<12/app.view.scale) return i;
    Field side=marginAt(plot,mouse);
    return side==Back ? BackSide : side==Right ? RightSide : side==Front ? FrontSide : side==Left ? LeftSide : -1;
}

static void editYard(int side) {
    app.siteSide=(Side)side;
    app.siteTab=YardTab;
    app.sitePanel=true;
    app.anchored=false;
    app.dirty=true;
}

void target(Rect r, Action action, int value, const char *tip) {
    app.targets.resize(app.targetCount+1);
    app.targets[app.targetCount++]={r,action,value,tip};
}

void notify(const char *message, bool error) {
    snprintf(app.message,sizeof(app.message),"%s",message);
    app.messageUntil = now()+(error ? 2600+55*(int)strlen(message) : 3600);
    app.error = error;
    if (error) app.sound=StopSound;
    app.dirty = true;
}

void initialize(bool load) {
    app = {};
    history.start=history.undo=history.redo=0;
    app.grid = app.furniture = app.sharedWalls = app.showSizes = true;
    app.zoom = 1;
    app.modelZoom=1;
    app.azimuth=.49;
    app.elevation=.87;
    app.dirty = true;
    app.placing = kindCount;
    app.options={GardenAndParking,1,false,false,false,false};
    app.sampleGround=-1;
    app.mouse = {-10,-10};
    emptyPlan(app.plan);
    if (load && !saveDirectory[0]) {
        app.draftUnavailable=true;
        notify("Local storage unavailable. Export a .house file.",true);
    } else if (load) {
        char path[1200];
        snprintf(path,sizeof(path),"%sCurrent.house",saveDirectory);
        if (access(path,F_OK)!=0) autosave();
        else if (!loadPlan(path,app.plan)) {
#ifdef __EMSCRIPTEN__
            bool aside=false;
#else
            char copy[1240];
            snprintf(copy,sizeof(copy),"%sDesign-%012lld-99.house",saveDirectory,(long long)time(nullptr));
            bool aside=rename(path,copy)==0;
#endif
            app.saved=aside;
            app.draftUnavailable=!aside;
            notify(aside ? "Could not open your last plan. It is kept in My plans." : "Could not read your previous plan. Autosave is off.",true);
        } else app.saved=true;
        snprintf(path,sizeof(path),"%sSilent",saveDirectory);
        app.silent=access(path,F_OK)==0;
    }
}

static void prepareLayouts();

static void writeTrial(FILE *file, const Plan &plan) {
    if (!plan.floors) {
        fputs("Trial land\n",file);
        Plan land=plan;
        land.floors=land.nextId=1;
        writePlan(file,land);
        return;
    }
    fputs("Trial plan\n",file);
    writePlan(file,plan);
}

static bool readTrial(FILE *file, Plan &plan) {
    char state[16];
    if (fscanf(file," Trial %15s",state)!=1) return false;
    if (!strcmp(state,"plan")) return readPlan(file,plan);
    if (!strcmp(state,"land")) {
        if (!readPlan(file,plan) || plan.spaces.count || plan.links.count) return false;
        plan.floors=plan.nextId=0;
        return true;
    }
    if (!strcmp(state,"fitted")) return readPlan(file,plan) && plan.mode==FitToLand;
    double width;
    int ground,bedrooms,dining,office,balcony,mirror,variant;
    if (fscanf(file,"%lf %d %d %d %d %d %d %d",&width,&ground,&bedrooms,&dining,&office,&balcony,&mirror,&variant)!=8 ||
        ground<GardenAndParking || ground>LivingRooms || bedrooms<0 || bedrooms>4 || variant<0 || variant>=layoutCount) return false;
    if (!strcmp(state,"empty")) {
        plan={};
        plan.plot=app.plan.plot;
        Plot plot=plan.plot;
        plot.width=width;
        if (!changePlot(plan,plot)) return false;
        plan.metric=app.plan.metric;
        int finish,pitched;
        if (fscanf(file," Finish %d %d",&finish,&pitched)==2) {
            if (finish<0 || finish>=finishCount) return false;
            plan.appearance={(Finish)finish,pitched ? GableRoof : FlatRoof};
        }
        snprintf(plan.name,sizeof(plan.name),"%s",app.plan.name);
    } else if (strcmp(state,"edited") || !readPlan(file,plan)) return false;
    plan.requirements={(GroundUse)ground,bedrooms,bool(dining),bool(office),bool(balcony),bool(mirror),variant};
    return true;
}

static void restoreTrials(FILE *file) {
    int level,selected,swap,model,undo,redo;
    double zoom,x,y;
    if (fscanf(file," Preview %d %d %d %d %lf %lf %lf %d %d",&level,&selected,&swap,&model,&zoom,&x,&y,&undo,&redo)!=9 ||
        zoom<.35 || zoom>8 || !isfinite(zoom) || !isfinite(x) || !isfinite(y) ||
        undo<0 || undo>historyLimit || redo<0 || redo>historyLimit-undo || !readTrial(file,proposedHome)) return;
    for (int i=0;i<undo+redo;++i) {
        int focus;
        bool restore=fscanf(file," Focus %d",&focus)==1;
        if (!readTrial(file,drafts.entries[i])) return;
        drafts.views[i]={};
        if (restore && focus>=0 && focus<drafts.entries[i].floors) drafts.views[i]={true,Rooms,focus};
    }
    int land,editing=0;
    if (fscanf(file," TrialLand %d %d",&land,&editing)>=1) app.trialLand=land!=0;
    drafts.start=0;drafts.undo=undo;drafts.redo=redo;
    app.menu=HouseIdeas;
    app.options=proposedHome.requirements;
    app.ideaValid=proposedHome.floors>0;
    app.ideaLevel=level>=0 && level<(app.ideaValid ? proposedHome.floors : floorLimit) ? level : 0;
    int index=findSpace(proposedHome,selected);
    if (index>=0 && proposedHome.spaces[index].floor==app.ideaLevel) app.ideaSelected=selected;
    app.ideaSwap=swap && app.ideaSelected;
    app.replacing=editing && app.ideaSelected && !app.ideaSwap && !app.trialLand && !model && proposedHome.spaces[index].kind!=Stairs;
    app.model=model && app.ideaValid;
    app.ideaZoom=zoom;app.ideaOffset={x,y};
    prepareLayouts();
}

bool saveSession() {
    if (!app.saved || !saveDirectory[0]) return false;
    char path[1200],temporary[1220];
    snprintf(path,sizeof(path),"%sPreview.session",saveDirectory);
    snprintf(temporary,sizeof(temporary),"%s.tmp",path);
    FILE *file=fopen(temporary,"w");
    if (!file) return false;
    fprintf(file,"%d %d %d %d %d %d %d %.12g %.12g %.12g %d %d\n",
        app.level,app.selected,(int)app.step,app.grid,app.furniture,app.below,app.sharedWalls,
        app.zoom,app.offset.x,app.offset.y,history.undo,history.redo);
    for (int i=0;i<history.undo+history.redo;++i) {
        int index=(history.start+i)%historyLimit;
        const PlanView &view=history.views[index];
        if (view.restore) fprintf(file,"Focus %d %d\n",(int)view.step,view.level);
        writePlan(file,history.entries[index]);
    }
    HomeOptions o=app.options;
    fprintf(file,"Ideas %d %d %d %d %d %d %d\n",(int)o.ground,o.bedrooms,o.dining,o.office,o.balcony,o.mirrored,app.kept);
    fprintf(file,"View %d %d %.14g %.14g %.14g %.14g %.14g\n",app.model && !app.menu,(int)app.modelView,
            app.azimuth,app.elevation,app.modelZoom,app.modelOffset.x,app.modelOffset.y);
    fprintf(file,"Layout %d\n",o.variant);
    if (app.menu==HouseIdeas) {
        fprintf(file,"Preview %d %d %d %d %.14g %.14g %.14g %d %d\n",app.ideaLevel,app.ideaSelected,
                app.ideaSwap,app.model,app.ideaZoom,app.ideaOffset.x,app.ideaOffset.y,drafts.undo,drafts.redo);
        writeTrial(file,proposedHome);
        for (int i=0;i<drafts.undo+drafts.redo;++i) {
            int slot=(drafts.start+i)%historyLimit;
            if (drafts.views[slot].restore) fprintf(file,"Focus %d\n",drafts.views[slot].level);
            writeTrial(file,drafts.entries[slot]);
        }
        fprintf(file,"TrialLand %d %d\n",app.trialLand,app.replacing);
    }
    if (app.sitePanel) fprintf(file,"Site %d %d %d\n",app.siteSide,app.siteTab,app.light);
    bool ok=!ferror(file);
    return fclose(file)==0 && ok && rename(temporary,path)==0;
}

void resumeSession() {
    char path[1200];
    snprintf(path,sizeof(path),"%sPreview.session",saveDirectory);
    FILE *file=fopen(path,"r");
    if (!file) return;
    int level,selected,spaces,grid,furniture,below,shared,undo,redo;
    double zoom,x,y;
    if (fscanf(file,"%d %d %d %d %d %d %d %lf %lf %lf %d %d",&level,&selected,&spaces,&grid,&furniture,&below,&shared,
        &zoom,&x,&y,&undo,&redo)==12 && level>=0 && zoom>=.35 && zoom<=8 &&
        isfinite(x) && isfinite(y) && undo>=0 && undo<=historyLimit && redo>=0 && redo<=historyLimit-undo) {
        app.level=level<app.plan.floors ? level : app.plan.floors-1; app.step=spaces==Rooms ? Rooms : spaces==Margins ? Margins : Land; app.grid=grid; app.furniture=furniture; app.below=below;
        app.sharedWalls=shared; app.zoom=zoom; app.offset={x,y};
        if (findSpace(app.plan,selected)>=0) app.selected=selected;
        bool valid=true;
        for (int i=0;i<undo+redo;++i) {
            int step,floor;
            bool focus=fscanf(file," Focus %d %d",&step,&floor)==2;
            if (!readPlan(file,history.entries[i])) {valid=false;break;}
            history.views[i]={};
            if (focus && step>=Land && step<=Margins && floor>=0 && floor<history.entries[i].floors)
                history.views[i]={true,(Step)step,floor};
        }
        if (valid) {history.undo=undo; history.redo=redo;}
        int ground,bedrooms,dining,office,balcony,mirror,kept;
        if (valid && fscanf(file," Ideas %d %d %d %d %d %d %d",&ground,&bedrooms,&dining,&office,&balcony,&mirror,&kept)==7 &&
            ground>=GardenAndParking && ground<=LivingRooms && bedrooms>=0 && bedrooms<=4) {
            app.options={(GroundUse)ground,bedrooms,bool(dining),bool(office),bool(balcony),bool(mirror)};
            app.kept=kept;
            int model,mode;
            double angle,tilt,enlargement,a,b;
            if (fscanf(file," View %d %d %lf %lf %lf %lf %lf",&model,&mode,&angle,&tilt,&enlargement,&a,&b)==7 &&
                mode>=FloorCutaway && mode<=StreetView && isfinite(angle) && tilt>=.12 && tilt<=1.42 && enlargement>=.45 && enlargement<=4 &&
                isfinite(a) && isfinite(b)) {
                app.model=model && app.step==Rooms;
                app.modelView=(ModelView)mode;
                app.azimuth=angle;app.elevation=tilt;app.modelZoom=enlargement;app.modelOffset={a,b};
                int variant;
                if (fscanf(file," Layout %d",&variant)==1 && variant>=0 && variant<layoutCount) {
                    app.options.variant=variant;
                    restoreTrials(file);
                    int side,tab,light;
                    if (fscanf(file," Site %d %d %d",&side,&tab,&light)==3 && side>=0 && side<4 &&
                        tab>=SidesTab && tab<=DirectionTab && light>=Daylight && light<lightCount) {
                        app.sitePanel=true;
                        app.siteSide=(Side)side;
                        app.siteTab=(SiteTab)tab;
                        app.light=(LightMode)light;
                        if (!app.menu) app.model=model;
                    }
                }
            }
        }
    }
    fclose(file);
    unlink(path);
}

static void keepSoundChoice() {
    if (!saveDirectory[0]) return;
    char path[1200];
    snprintf(path,sizeof(path),"%sSilent",saveDirectory);
    if (!app.silent) unlink(path);
    else if (FILE *file=fopen(path,"w")) fclose(file);
}

static bool checkMinimum(const Plot &plot) {
    int side=minimumConflict(plot);
    if (side<0) return true;
    char distance[40],message[120];
    shortDistance(distance,sizeof(distance),requiredSetback(plot,side,false),app.plan.metric);
    snprintf(message,sizeof(message),"%s setback needs %s. Increase it or choose Warn.",sideNames[side],distance);
    notify(message,true);
    return false;
}

void limitText(char *text,int size,const Plan &plan,BuildingLimit limit,bool proposed) {
    BuildingUse use=buildingUse(plan);
    const Plot &p=plan.plot;
    char a[32],b[32];
    if (limit==BuildingHeight) {
        shortDistance(a,sizeof(a),use.height,plan.metric);
        shortDistance(b,sizeof(b),p.heightLimit,plan.metric);
        snprintf(text,size,"The house %s %s high. The limit is %s.",proposed ? "would be" : "is",a,b);
    } else if (limit==GroundCover) snprintf(text,size,"The house %s %.0f%% of the land. The limit is %g%%.",
                                            proposed ? "would cover" : "covers",ceil(use.cover-.0001),p.coverLimit);
    else snprintf(text,size,"The floor area ratio %s %.2f. The limit is %g.",proposed ? "would be" : "is",use.ratio,p.ratioLimit);
}

static void refuse(const Plan &plan,const Conflict &conflict) {
    if (!app.blocked) app.sound=StepSound;
    app.blocked=true;app.refit=false;
    app.conflict=conflict;
    conflictText(app.refusal,sizeof(app.refusal),plan,conflict,true);
}

static void plotRefusal(char *text,int size,const Plan &plan,const Plot &plot) {
    int side=minimumConflict(plot);
    if (side>=0) {
        char least[24];
        ruleLength(least,requiredSetback(plot,side,false),plan.metric);
        snprintf(text,size,"%s gap needs at least %s.",sideNames[side],least);
        return;
    }
    if (samePlotGeometry(plan.plot,plot)) {
        Plan changed=plan;
        changed.plot=plot;
        Conflict conflict=projectionConflict(changed);
        if (conflict.type) {conflictText(text,size,plan,conflict,true);return;}
    }
    Rect inner=layout(plot);
    snprintf(text,size,inner.w<1 || inner.h<1 ? "That leaves no land to build on. Use smaller gaps." :
             "The rooms would not fit in what is left. Make them smaller first.");
}

static void noteMinimum(const Plot &p) {
    if (p.setbackMode==IgnoreSetbacks || !rulebook(p.place)) return;
    for (int side=0;side<4;++side)
        if (setback(p,side)+epsilon<p.surroundings[side].plotMinimum) {
            char least[24],text[110];
            ruleLength(least,p.surroundings[side].plotMinimum,app.plan.metric);
            snprintf(text,sizeof(text),sharedSide(p)==(side+2)%4 ? "This side needs %s. Move the shared wall here to go lower." : "The rules need at least %s here.",least);
            notify(text);
            return;
        }
}

static bool meetPlace() {
    Plan next=app.plan;
    if (!followPlace(next)) return true;
    if (next.plot.setbackMode!=EnforceSetbacks || validProjections(next)) {app.plan=next;return true;}
    return next.mode==FitToLand && changePlot(app.plan,next.plot);
}

static void refuseEdit(const Plan &before,const char *message) {
    app.plan=before;
    if (app.level>=before.floors) app.level=before.floors-1;
    if (findSpace(before,app.selected)<0) app.selected=0;
    app.lastAdded=0;
    notify(message,true);
}

static void warnWhenBroken(Plan &plan) {
    if (plan.plot.setbackMode!=EnforceSetbacks || (validProjections(plan) && !exceededLimit(plan))) return;
    plan.plot.setbackMode=WarnSetbacks;
    notify("This house breaks a rule, so the app will only warn for now.");
}

static void applyRules(const Plan &before) {
    warnWhenBroken(app.plan);
    remember(history,before);
    app.kept=false;
    app.dirty=true;
    autosave();
}

static void commit(const Plan &before, PlanView previous={}) {
    if (samePlan(before,app.plan)) return;
    const char *narrow="The rules need wider gaps for this. Move rooms in first, or choose Warn.";
    if (!meetPlace()) {refuseEdit(before,narrow);return;}
    if (before.plot!=app.plan.plot && !checkMinimum(app.plan.plot)) {
        app.plan=before;
        return;
    }
    if (!validProjections(app.plan)) {
        char message[180];
        conflictText(message,sizeof(message),app.plan,projectionConflict(app.plan),true);
        refuseEdit(before,message);
        return;
    }
    app.sampleGround=-1;
    Plan &plan=app.plan;
    if (!previous.restore && plan.mode!=Manual) {
        bool siteChanged=!samePlotGeometry(before.plot,plan.plot);
        if (plan.mode==FitToLand && ((siteChanged && plan.plot.setbackMode==EnforceSetbacks) || before.mode==KeepPositions)) {
            if (app.drag!=SetGap) {
                Plan fitted;
                if (designHome(plan,plan.requirements,fitted)) plan=fitted;
                else notify("Some rooms may be too small. Try another shape or leave less space outside.",true);
            }
            if (app.level>=plan.floors) app.level=plan.floors-1;
            if (plan.floors!=before.floors) notify(plan.floors>before.floors ?
                "Added a floor to fit your rooms." : "Your rooms now fit on fewer floors.");
        } else if (!siteChanged && (plan.floors!=before.floors || !(plan.spaces==before.spaces) ||
                   !(plan.links==before.links))) {
            plan.mode=Manual;
        }
        if (!meetPlace()) {refuseEdit(before,narrow);return;}
    }
    if (BuildingLimit limit=limitBroken(plan,before)) {
        char message[150];
        limitText(message,sizeof(message),plan,limit,true);
        refuseEdit(before,message);
        return;
    }
    updateConnections(app.plan);
    app.kept=false;
    app.sound=PlaceSound;
    remember(history,before,previous);
    app.dirty = true;
    autosave();
}

static void restore(bool redo) {
    if (!recall(history,app.plan,redo)) return;
    app.sampleGround=-1;
    app.roof.item=0;
    if (app.level>=app.plan.floors) app.level = app.plan.floors-1;
    app.linkSource=0;
    app.kept=false;
    app.placing = kindCount;
    app.anchored=app.drawing=app.replacing=app.dividing=false;
    app.wall={};
    app.dropTarget=0;
    app.swapSource=0;
    app.lastAdded=0;
    app.scroll=0;
    autosave();
}

static const char *keepTrial() {
    if (app.menu!=HouseIdeas || !drafts.undo) return nullptr;
    for (int i=drafts.undo;i>=0;--i) {
        const Plan &idea=i==drafts.undo ? proposedHome : drafts.entries[(drafts.start+i)%historyLimit];
        if (idea.mode!=Manual || !idea.spaces.count || samePlan(idea,app.plan,false)) continue;
        remember(history,idea,{true,Rooms,app.ideaLevel<idea.floors ? app.ideaLevel : 0});
        return keepDesign(idea) ? "Your idea is in My plans. Undo opens it again." : "Undo opens your idea again.";
    }
    return nullptr;
}

void cancelEdit() {
    app.balconyRoom=0;
    if (app.ruler.active) {measureAction(CloseMeasure);return;}
    if (app.drag==MoveOpening || app.drag==MoveDoor || app.drag==PullWall) {
        if (app.moved) (app.menu==HouseIdeas ? proposedHome : app.plan)=app.before;
        if (app.drag==PullWall && app.grip.opening.other) app.wall={};
        app.blocked=false;app.drag=NoDrag;app.dirty=true;
        return;
    }
    app.northOpen=false;
    if (app.drag==TurnNorth || app.drag==ScalePerson) {app.drag=NoDrag;app.dirty=true;return;}
    if (app.drag==MoveFurniture) {releaseFurniture(true);return;}
    app.floorPicker=None;
    if (app.drag==MoveRoad || app.drag==MoveBend) {app.drag=NoDrag;app.dirty=true;return;}
    app.sitePanel=false;
    app.walk={};
    app.activeEdge=NoField;
    app.floorSample={};
    app.homeSample={};
    app.sampleGround=-1;
    if (app.drag==SetGap) {
        if (app.menu==HouseIdeas) app.ideaLevel=app.dragLevel;
        else app.level=app.dragLevel;
    }
    if (app.menu==HouseIdeas && (app.drag==Move || app.drag==Resize || app.drag==SetGap)) {
        proposedHome=app.before;
        app.drag=NoDrag;
        app.wall={};app.blocked=false;app.dropTarget=0;app.dirty=true;
        return;
    }
    if (app.drag!=NoDrag && app.drag!=Pan && app.drag!=Orbit && app.menu!=HouseIdeas) app.plan = app.before;
    const char *kept=keepTrial();
    drafts.undo=drafts.redo=0;
    if (app.menu==HouseIdeas) app.model=false;
    app.trialLand=app.addingRoom=false;
    app.floorOptions=false;
    app.drag = NoDrag;
    app.placing = kindCount;
    app.linkSource = 0;
    app.confirmation = None;
    app.menu=None;
    app.anchored=app.replacing=app.drawing=app.dividing=false;
    app.wall={};
    app.dropTarget=0;
    app.swapSource=0;
    app.field = NoField;
    app.messageUntil = 0;
    app.blocked = false;
    app.dirty = true;
    if (kept) notify(kept);
}

static bool protectPlan() {
    if (app.kept || (!saveDirectory[0] && !app.draftUnavailable)) return true;
    if (!keepDesign()) {
        notify("Cannot save the current plan. Nothing was replaced.",true);
        return false;
    }
    app.kept=true;
    return true;
}

void saveVersion() {
    if (app.drag!=NoDrag || (app.field && !finishField())) return;
    bool trial=app.menu==HouseIdeas;
    if (trial && !app.ideaValid) {notify("Complete the layout before saving.",true);return;}
    if (!trial && !app.saved && !app.draftUnavailable) autosave();
    if ((trial || !app.kept) && !keepDesign(trial ? proposedHome : app.plan)) {
        notify("Version not saved. Export a .house file.",true);
        return;
    }
    if (!trial) app.kept=true;
    if (app.menu==BrowsePlans) readDesigns(0);
    if (trial) notify("Idea saved in My plans.");
    else if (app.saved) notify("Version saved in My plans.");
    else notify("Version saved. Draft unavailable.",true);
}

static void readHistory(int page) {
    showingExamples=false;
    showingHistory=true;
    designCount=history.undo+history.redo;
    designPage=(int)limit(page,0,designCount ? (designCount-1)/pageSize : 0);
    int start=designPage*pageSize;
    for (int i=0;i<pageSize && start+i<designCount;++i) {
        int index=designCount-1-start-i;
        SavedDesign &design=designs[i];
        design.plan=history.entries[(history.start+index)%historyLimit];
        bool redo=index>=history.undo;
        int steps=redo ? index-history.undo+1 : history.undo-index;
        snprintf(design.date,sizeof(design.date),"%d edit%s %s",steps,steps==1 ? "" : "s",redo ? "ahead" : "ago");
    }
}

bool openDesign(const Plan &plan) {
    if (!samePlan(app.plan,plan) && !app.kept) {
        bool building=app.menu==HouseIdeas && !app.plan.spaces.count && app.plan.plot==plan.plot;
        Plan initial;
        emptyPlan(initial);
        if (!building && !samePlan(app.plan,initial) && !protectPlan()) return false;
    }
    Plan before=app.plan;
    PlanView previous={true,app.step,app.level};
    if (&plan==&proposedHome) drafts.undo=0;
    cancelEdit();
    app.holdFrame=false;
    releaseRooms();
    app.plan=plan;
    app.step=plan.spaces.count ? Rooms : Land;
    app.level=app.selected=app.lastAdded=app.linkSource=0;
    app.model=app.hand=app.matchGaps=app.below=false;
    app.offset={};app.scroll=0;app.zoom=1;
    commit(before,previous);
    return true;
}

Rect roomMeasurement(const Space &room) {
    return app.insideSizes ? clearInside(walkPlan(),room) : room.bounds;
}

static double fieldValue(Field field) {
    const Plan &plan=walkPlan();
    const Plot &p=plan.plot;
    const Boundary &b=p.surroundings[app.siteSide];
    double u=unit(plan);
    switch (field) {
        case Area: return p.area*u*u;
        case Width: return p.width*u;
        case Depth: return depth(p)*u;
        case Left: return p.left*u;
        case Right: return p.right*u;
        case Front: return p.front*u;
        case Back: return p.back*u;
        case SiteSetback: return setback(p,app.siteSide)*u;
        case PlotNumber: return b.plotNumber;
        case RoadWidth: return b.roadWidth*u;
        case ApproachWidth: return (b.approachWidth ? b.approachWidth : b.roadWidth)*u;
        case BendOffset: return roadApproach(p,app.siteSide).offset*u;
        case AdjacentDepth: return b.plotDepth*u;
        case NeighbourHeight: return b.houseHeight*u;
        case NeighbourGap: return b.houseGap*u;
        case PlotMinimum: return b.plotMinimum*u;
        case RoadMinimum: return b.roadMinimum*u;
        case HouseMinimum: return b.houseMinimum*u;
        case TrueNorth: return p.sun.north;
        case Latitude: return fabs(p.sun.latitude);
        case StudyDay: return studyDayOfMonth(p.sun.day);
        case SolarTime: return p.sun.minutes/60*100+p.sun.minutes%60;
        case CutDepth: return p.cutDepth*100;
        case CoverLimit: return p.coverLimit;
        case RatioLimit: return p.ratioLimit;
        case HeightLimit: return p.heightLimit*u;
        case CutWidth: return p.cutWidth*100;
        case OpeningWidth: case WindowHeight: case WindowSill: {
            if (app.wall.first) {
                int index=linkIndex(plan,app.wall.first,app.wall.second);
                if (index<0) return 0;
                return opening(plan,plan.spaces[findSpace(plan,app.wall.first)],plan.spaces[findSpace(plan,app.wall.second)],
                               plan.links[index].door).width*u;
            }
            if (app.room.entrance) {
                Opening door={};
                return frontEntry(plan,door)==app.room.id ? door.width*u : 0;
            }
            int index=findSpace(plan,app.room.id);
            if (index<0 || app.room.windowSide<0) return 0;
            RoomWall walls[4];
            roomWindows(plan,plan.spaces[index],walls);
            const WindowOpening &window=walls[app.room.windowSide].window;
            return u*(field==OpeningWidth ? window.width : field==WindowHeight ? window.head-window.sill : window.sill);
        }
        case ItemWidth: case ItemDepth: {
            int index=findSpace(plan,app.room.id);
            if (index<0) return 0;
            Fittings pieces=roomFittings(plan,plan.spaces[index]);
            int item=app.room.item-1;
            if (item<0 || item>=pieces.count) return 0;
            ItemSize size=itemSize(pieces.pieces[item]);
            return (field==ItemWidth ? size.width : size.depth)*u;
        }
        case SpaceWidth: case SpaceDepth: case Size: {
            int index=findSpace(plan,app.menu==HouseIdeas ? app.ideaSelected : app.selected);
            if (index<0) return 0;
            Rect r=roomMeasurement(plan.spaces[index]);
            return field==Size ? area(r)*u*u : (field==SpaceWidth ? r.w : r.h)*u;
        }
        default: return 0;
    }
}

static void edit(Field field) {
    app.field = field;
    app.replace = true;
    if (field==ProjectName) snprintf(app.input,sizeof(app.input),"%s",app.plan.name);
    else if (field==PlaceSearch) {
        snprintf(app.input,sizeof(app.input),"%s",app.placeQuery);
        app.replace=false;
    }
    else if (field==SolarTime) {
        int time=walkPlan().plot.sun.minutes;
        snprintf(app.input,sizeof(app.input),"%02d:%02d",time/60,time%60);
    }
    else if (field==Name) {
        bool trial=app.menu==HouseIdeas;
        const Plan &plan=trial ? proposedHome : app.plan;
        int index=findSpace(plan,trial ? app.ideaSelected : app.selected);
        if (index>=0) snprintf(app.input,sizeof(app.input),"%s",spaceName(plan.spaces[index]));
    } else number(app.input,sizeof(app.input),fieldValue(field),4);
}

static void skipSpaces(const char *&p) {
    while (*p==' ') ++p;
}

static bool consumeUnit(const char *&p,const char *unit) {
    size_t size=strlen(unit);
    for (size_t i=0;i<size;++i) {
        char ch=p[i];
        if (ch>='A' && ch<='Z') ch+='a'-'A';
        if (ch!=unit[i]) return false;
    }
    p+=size;
    skipSpaces(p);
    return true;
}

static bool readNumber(const char *&p,double &value) {
    if ((*p<'0' || *p>'9') && *p!='.') return false;
    char *end;
    value=strtod(p,&end);
    if (p==end || !isfinite(value) || value<0) return false;
    p=end;
    skipSpaces(p);
    return true;
}

static bool readMeasure(const char *&p,double &value) {
    bool hasNumber=readNumber(p,value);
    if ((unsigned char)*p>=128) {
        constexpr const char *fractions[]={"⅛","¼","⅜","½","⅝","¾","⅞"};
        for (int i=0;i<7;++i) if (consumeUnit(p,fractions[i])) {
            value=(hasNumber ? value : 0)+(i+1)*.125;
            return true;
        }
    }
    if (!hasNumber) return false;
    double numerator=0;
    if (*p=='/') {
        numerator=value;
        value=0;
    } else if (*p>='0' && *p<='9') {
        if (!readNumber(p,numerator) || *p!='/') return false;
    } else return true;
    ++p;
    skipSpaces(p);
    double denominator;
    if (!readNumber(p,denominator) || denominator<1) return false;
    value+=numerator/denominator;
    return true;
}

bool parseLength(const char *text,bool metric,double &feet) {
    const char *p=text;
    skipSpaces(p);
    double value;
    if (!readMeasure(p,value)) return false;
    if (!*p) feet=metric ? value/metresPerFoot : value;
    else if (consumeUnit(p,"mm")) feet=mm(value);
    else if (consumeUnit(p,"cm")) feet=mm(value*10);
    else if (consumeUnit(p,"m")) feet=value/metresPerFoot;
    else if (consumeUnit(p,"\"") || consumeUnit(p,"″") || consumeUnit(p,"in")) feet=value/12;
    else if (consumeUnit(p,"'") || consumeUnit(p,"′") || consumeUnit(p,"ft")) {
        feet=value;
        if (*p) {
            double inches;
            if (!readMeasure(p,inches) || inches>=12 || value!=floor(value)) return false;
            if (*p && !(consumeUnit(p,"\"") || consumeUnit(p,"″") || consumeUnit(p,"in"))) return false;
            feet+=inches/12;
        }
    } else return false;
    return !*p && isfinite(feet) && feet>=0 && feet<=10000;
}

void setInput(const char *text) {
    if (!app.field) return;
    bool words = app.field==Name || app.field==ProjectName || app.field==PlaceSearch;
    bool length=lengthField(app.field);
    char digits[32];
    if (!words) {
        int n=0;
        while (*text) {
            char ch=*text++;
            if (ch==',' || (!length && ch==' ')) continue;
            if (!length && (ch<'0' || ch>'9') && ch!=(app.field==SolarTime ? ':' : '.')) return;
            if (n==31) return;
            digits[n++]=ch;
        }
        if (!n) return;
        digits[n]=0;
        text=digits;
    }
    if (strpbrk(text,"\r\n\t")) return;
    size_t old = app.replace ? 0 : strlen(app.input);
    if (old+strlen(text) >= (words ? 60u : length ? 32u : 14u)) return;
    strcpy(app.input+old,text);
    app.replace = false;
    app.dirty = true;
}

static bool changeTrialLand(Plot p);
static void setGap(Plot &p, Field field, double d);
static void setSiteGap(Plot &p,Side side,double distance);
static void saveTrialEdit(const Plan &before, bool changedTypes=false,PlanView view={});
static bool setSiteValue(Field field,double value);
static bool setOpeningSize(Field field,double feet);
static void refitInsideOpening();

static void setLimit(Plan &plan,Field field,double value) {
    Plot &p=plan.plot;
    if (field==CoverLimit) p.coverLimit=limit(value,0,100);
    if (field==RatioLimit) p.ratioLimit=limit(value,0,100);
    if (field==HeightLimit) p.heightLimit=limit(value,0,10000);
    if (p.setbackMode==EnforceSetbacks && exceededLimit(plan)) {
        p.setbackMode=WarnSetbacks;
        notify("This house is over that limit. Rules now warn until it fits.");
    }
}

static void nudgeLimit(Plan &plan,Field field,int direction) {
    const Plot &p=plan.plot;
    BuildingUse use=buildingUse(plan);
    double value=field==CoverLimit ? p.coverLimit : field==RatioLimit ? p.ratioLimit : p.heightLimit;
    double step=field==CoverLimit ? 5 : field==RatioLimit ? .1 : plan.metric ? 1/metresPerFoot : 5;
    double used=field==CoverLimit ? use.cover : field==RatioLimit ? use.ratio : use.height;
    double start=field==CoverLimit ? 60 : field==RatioLimit ? 1 : 10/metresPerFoot;
    if (!value && direction<0) return;
    if (!value) value=ceil(fmax(start,used)/step-.001)*step;
    else value=(direction<0 ? ceil(value/step-.001)-1 : floor(value/step+.001)+1)*step;
    setLimit(plan,field,value);
}

static void keepKitchenAccess(Plan &plan,const Plan &before) {
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        if (room.kind!=Kitchen || room.decor.layout!=Automatic || room.decor.count ||
            sameBounds(room.bounds,before.spaces[i].bounds)) continue;
        Opening door;
        if (blockingPiece(before,before.spaces[i],door)<0 && clearDoorway(plan,i,true))
            notify("Moved the counter to keep the doorway clear.");
    }
}

static bool measureRoom(Plan &plan,const Plan &before,int index,Field field,double d,double value,Conflict &conflict) {
    const Space &s=before.spaces[index];
    Rect r=s.bounds,current=roomMeasurement(s);
    if (field==SpaceWidth) r.w+=d-current.w;
    if (field==SpaceDepth) r.h+=d-current.h;
    if (field==Size) {
        double scale=sqrt(value/(squareUnit(before)*area(current)));
        r.w+=current.w*(scale-1);
        r.h+=current.h*(scale-1);
    }
    if (editBounds(plan,before,index,r,app.sharedWalls,&conflict) || editBounds(plan,before,index,r,false)) return true;
    r.x-=fmax(0,r.w-s.bounds.w);
    r.y-=fmax(0,r.h-s.bounds.h);
    return editBounds(plan,before,index,r,app.sharedWalls) || editBounds(plan,before,index,r,false);
}

static bool wholeNumber(double value) {return fabs(value-round(value))<epsilon;}

static void useWholeSides(Plot &p,bool metric) {
    if (p.shape!=Rectangle || fabs(p.width-depth(p))<epsilon) return;
    double step=metric ? .5/metresPerFoot : 1,common=metric ? 2 : 5;
    double length=p.width,range=.15,best=1;
    for (double w=ceil(p.width*exp(-range)/step)*step;w<p.width*exp(range);w+=step) {
        double across=w/step,along=p.area/w/step;
        if (!wholeNumber(along)) continue;
        double cost=fabs(log(w/p.width))+(wholeNumber(across/common) && wholeNumber(along/common) ? 0 : .05);
        if (cost<best) {best=cost;length=w;}
    }
    p.width=length;
}

static bool stepRoom(Plan &plan,const Plan &before,int index,int value) {
    Field field=abs(value)==2 ? SpaceWidth : SpaceDepth;
    Rect size=roomMeasurement(before.spaces[index]);
    double step=plan.metric ? .1/metresPerFoot : .5,length=(field==SpaceWidth ? size.w : size.h)/step;
    length=(value>0 ? floor(length+.02)+1 : ceil(length-.02)-1)*step;
    Conflict conflict;
    if (length>=2 && measureRoom(plan,before,index,field,length,0,conflict)) return true;
    char text[200]="This is the smallest size.";
    if (length>=2) conflictText(text,sizeof(text),before,conflict,true);
    notify(text,true);
    return false;
}

static bool measurePlot(Plot &p,const Plan &plan,Field field,double d,double value) {
    switch (field) {
        case Area:
            p.area=value/squareUnit(plan);p.width*=sqrt(p.area/plan.plot.area);
            if (!plan.spaces.count) useWholeSides(p,plan.metric);
            return true;
        case Width: p.area*=d/p.width; p.width=d; return true;
        case Depth: p.area*=d/depth(p); return true;
        case Left: case Right: case Front: case Back: setGap(p,field,d); return true;
        case CutWidth: p.cutWidth=value/100; return true;
        case CutDepth: p.cutDepth=value/100; return true;
        default: return false;
    }
}

bool fieldProblem(char *text,int size) {
    Field field=app.field;
    if (!field || app.replace || field==Name || field==ProjectName || field==PlaceSearch || field==SolarTime) return false;
    const Plan &plan=walkPlan();
    double d=0,value=strtod(app.input,nullptr);
    if (lengthField(field) && !parseLength(app.input,plan.metric,d)) {
        snprintf(text,size,"This is not a length yet. Try 5′ 8″ or 1727 mm.");
        return true;
    }
    if (field==SpaceWidth || field==SpaceDepth || field==Size) {
        int index=findSpace(plan,app.menu==HouseIdeas ? app.ideaSelected : app.selected);
        if (index<0) return false;
        Plan next=plan;
        Conflict conflict;
        if (measureRoom(next,plan,index,field,d,value,conflict)) {
            conflict=boundaryConflict(next,next.spaces[index]);
            if (BuildingLimit limit=conflict.type ? WithinLimits : limitBroken(next,plan)) {
                limitText(text,size,next,limit,true);
                return true;
            }
        }
        if (!conflict.type) return false;
        conflictText(text,size,plan,conflict,true);
        return true;
    }
    Plot plot=plan.plot;
    if (!measurePlot(plot,plan,field,d,value) || plot==plan.plot) return false;
    Plan next=plan;
    if (minimumConflict(plot)<0 && changePlot(next,plot)) return false;
    plotRefusal(text,size,plan,plot);
    return true;
}

bool finishField() {
    Field field = app.field;
    if (!field) return true;
    app.dirty = true;
    app.field = NoField;
    if (app.replace || field==PlaceSearch) return true;
    bool trial=app.menu==HouseIdeas;
    Plan &plan=trial ? proposedHome : app.plan;
    int index=findSpace(plan,trial ? app.ideaSelected : app.selected);
    if (field==ProjectName || field==Name) {
        Plan before=plan;
        size_t begin=strspn(app.input," ");
        if (begin) memmove(app.input,app.input+begin,strlen(app.input+begin)+1);
        size_t n=strlen(app.input);
        while (n && app.input[n-1]==' ') app.input[--n]=0;
        if (field==ProjectName && app.input[0]) snprintf(plan.name,sizeof(plan.name),"%s",app.input);
        if (field==Name && index>=0) snprintf(plan.spaces[index].name,sizeof(Space::name),"%.60s",app.input);
        if (trial) saveTrialEdit(before);
        else commit(before);
        return true;
    }
    double d=0,value=0;
    if (lengthField(field)) {
        if (!parseLength(app.input,plan.metric,d)) {
            notify("Use a length such as 5′ 8″ or 1727 mm.",true);
            return false;
        }
    } else if (field==SolarTime) {
        size_t digits=strspn(app.input,"0123456789");
        bool colon=app.input[digits]==':';
        if (!digits || (colon ? digits>2 || strspn(app.input+digits+1,"0123456789")!=2 ||
                             app.input[digits+3] : digits>4 || app.input[digits])) {
            notify("Enter a time such as 08:30 or 1430.",true);
            return false;
        }
        int number=atoi(app.input);
        value=colon ? number*100+atoi(app.input+digits+1) : digits<=2 ? number*100 : number;
    } else {
        char *end;
        value=strtod(app.input,&end);
        if (!app.input[0] || *end || !isfinite(value) || value<0) {
            notify("Enter a positive number.",true);
            return false;
        }
    }
    if (field>=SiteSetback) return setSiteValue(field,lengthField(field) ? d : value);
    if (field>=OpeningWidth && field<=WindowSill) {
        if (!setOpeningSize(field,d)) return false;
        refitInsideOpening();
        return true;
    }
    if (field==ItemWidth || field==ItemDepth) return resizeItem(field,d);
    if (trial && field>=Front && field<=Right) {
        Plot p=plan.plot;
        setGap(p,field,d);
        return changeTrialLand(p);
    }
    Plan before=plan;
    if (field>=CoverLimit && field<=HeightLimit) {
        setLimit(plan,field,field==HeightLimit ? d : value);
        commit(before);
        return true;
    }
    if (field==SpaceWidth || field==SpaceDepth || field==Size) {
        if (index<0) return false;
        Conflict conflict;
        if (!measureRoom(plan,before,index,field,d,value,conflict)) {
            char message[180];
            conflictText(message,sizeof(message),plan,conflict,true);
            notify(message,true);
            return false;
        }
        keepKitchenAccess(plan,before);
    } else {
        Plot p = plan.plot;
        measurePlot(p,plan,field,d,value);
        if (field>=Front && field<=Right) noteMinimum(p);
        if (!changePlot(plan,p)) {
            char message[180];
            plotRefusal(message,sizeof(message),plan,p);
            notify(message,true);
            return false;
        }
    }
    if (trial) saveTrialEdit(before);
    else commit(before);
    return true;
}

void zoomAt(Point p, double factor) {
    if (!(factor>0)) return;
    if (!app.ruler.active && (app.walk.active || app.room.inside)) {
        if (app.walk.active && app.walk.follow) app.walk.zoom=limit(app.walk.zoom*factor,.38,1.72);
        else {
            double minimum=app.room.inside && !app.walk.active && (app.room.windowSide>=0 || app.wall.first) ? .21 : .64;
            app.walk.lens=limit(app.walk.lens*factor,minimum,1.65);
        }
        app.dirty=true;
        return;
    }
    bool preview=app.menu==HouseIdeas,sheet=app.menu==ViewDrawings;
    double &current=sheet ? app.sheets.zoom : app.ruler.active ? app.ruler.zoom : app.model ? app.modelZoom : preview ? app.ideaZoom : app.zoom;
    Point &offset=sheet ? app.sheets.offset : app.ruler.active ? app.ruler.offset : app.model ? app.modelOffset : preview ? app.ideaOffset : app.offset;
    double zoom=sheet ? limit(current*factor,1,12) : app.ruler.active ? limit(current*factor,.33,32) : app.model ? limit(current*factor,.45,4) : limit(current*factor,.35,8);
    double ratio=zoom/current;
    offset.x+=(p.x-midX(app.view.canvas)-offset.x)*(1-ratio);
    offset.y+=(p.y-(sheet || app.ruler.active || app.model ? midY(app.view.canvas) : planCenterY(app.view.canvas))-offset.y)*(1-ratio);
    current=zoom;
    app.dirty = true;
}

double aspectPosition(const Plot &plot) {
    return limit(.5+log(plot.width/depth(plot))/log(16.),0,1);
}

double gapValue(const Plot &p, Field field) {
    if (field==Front) return p.front;
    if (field==Back) return p.back;
    return field==Left ? p.left : p.right;
}

static Side gapSide(Field field) {
    return field==Front ? FrontSide : field==Back ? BackSide : field==Left ? LeftSide : RightSide;
}

static void setGap(Plot &p, Field field, double d) {
    if (app.matchGaps && app.menu!=HouseIdeas && !rulebook(p.place)) p.front=p.back=p.left=p.right=d;
    else setSiteGap(p,gapSide(field),d);
}

static double lengthStep() {return app.plan.metric ? .1/metresPerFoot : .5;}

static double snap(double d) {return round(d/lengthStep())*lengthStep();}

static double snapGap(const Plot &p,Field field,double d) {
    double least=requiredSetback(p,gapSide(field)),stop=snap(d);
    return fabs(d-least)<=fabs(d-stop) ? least : stop;
}

static double nextGap(const Plot &p,Field field,bool wider) {
    double gap=gapValue(p,field),least=requiredSetback(p,gapSide(field)),step=lengthStep();
    double next=wider ? (floor(gap/step+epsilon)+1)*step : fmax(0,(ceil(gap/step-epsilon)-1)*step);
    bool passes=wider ? least>gap+epsilon && least<next : least<gap-epsilon && least>next;
    return passes ? least : next;
}

static Plot revisedPlot(const Plan &plan, Action action, int value) {
    Plot p=plan.plot;
    if (action==ChooseProportions) {
        p.shape=value<3 ? Rectangle : value==3 ? Taper : Corner;
        if (p.shape!=plan.plot.shape && p.shape!=Rectangle && p.cutWidth<.12) p.cutWidth=.32;
        double ratio=value==0 ? 1 : value==1 ? 1.5 : value==2 ? 1/1.5 : 1.22;
        p.width=sqrt(depth(p)*p.width*ratio);
        useWholeSides(p,plan.metric);
    } else if (action==PickCorner) p.corner=value;
    else if (action==ChooseGap) {
        double step=unit(plan)*(plan.metric ? 10 : 2);
        double distance=fmin(p.width,depth(p))*value*.01;
        p.front=p.back=p.left=p.right=round(distance*step)/step;
    } else if (action==SetEdgeGap) {
        setGap(p,app.activeEdge,value*.1/unit(plan));
    } else if (action==NudgeGap) {
        Field side=(Field)abs(value);
        setGap(p,side,nextGap(p,side,value>0));
    } else if (action==AdjustEdge) {
        if (app.activeEdge==CutWidth) {
            p.cutWidth=limit(p.cutWidth+.05*value,.05,.8);
            if (p.shape==Corner) p.cutDepth=limit(p.cutDepth+.05*value,.05,.8);
        } else {
            bool horizontal=!app.activeEdge || app.activeEdge==Left || app.activeEdge==Right || app.activeEdge==Width;
            p.width*=horizontal==(value>0) ? 1.08 : 1/1.08;
        }
    }
    return p;
}

static void previewHomeChoice();

static Rect stairFootprint(const Plan &plan,const Space &s,int turn,StairForm form) {
    Rect b=s.bounds;
    bool split=form!=StraightStair;
    double w=roomTurn(s)%2 ? b.h : b.w,d=roomTurn(s)%2 ? b.w : b.h;
    if (w>d) {double swap=w;w=d;d=swap;}
    double walls=mm(plan.appearance.exteriorMM*2);
    double width=split ? fmax(w,mm(1800)+walls) : w>6 ? mm(950)+walls : fmax(w,mm(900)+walls);
    double length=fmax(d,mm(split ? 3820 : 5780)+walls);
    Rect site=layout(plan.plot);
    double depth=turn%2 ? site.w : site.h;
    if (length>depth && d<=depth) length=depth;
    return turn%2 ? Rect{0,0,length,width} : Rect{0,0,width,length};
}

static bool placeStairs(Plan &result, const Plan &source, int selected, int position) {
    int i=findSpace(source,selected);
    if (i<0 || position<0 || position>8 || source.spaces[i].kind!=Stairs) return false;
    const Space &s=source.spaces[i];
    StairRun run=stairRun(source,s);
    Rect bounds=s.bounds;
    if (run.tread<mm(250)-epsilon || run.flight<mm(750))
        bounds=stairFootprint(source,s,roomTurn(s),run.folded ? LeftFlight : StraightStair);
    Rect target=stairPosition(source.plot,bounds,position);
    if (sameBounds(target,s.bounds)) {result=source;return true;}
    if (s.stair==AutomaticStair && moveStairs(result,source,i,target) && sameBounds(result.spaces[i].bounds,target)) return true;
    result=source;
    return fitStairOpening(result,i,target);
}

const Plan &floorPreview(int idea) {
    if (app.drag==NoDrag && (previewedLevel!=app.level || !samePlan(previewedPlan,app.plan))) {
        previewedLevel=app.level;
        previewedPlan=app.plan;
        for (int i=0;i<floorIdeaTotal(app.plan);++i) {
            Plan next=app.plan;
            if ((i || !app.level) && replaceLayout(next,app.level,i)) floorPreviews[i]=next;
            else floorPreviews[i]={};
        }
    }
    return floorPreviews[idea];
}

void previewFloorEdit() {
    if (app.walk.active) return;
    if (!app.model && app.drag==NoDrag && !app.field && !app.confirmation && !app.floorSample.action &&
        (app.menu==HouseIdeas ? app.ideaSelected : !app.menu && app.selected)) {
        Target t=hit(app.mouse);
        if (t.action==PositionStairs) {
            bool trial=app.menu==HouseIdeas;
            app.floorSample=t;
            app.sampleSpace=trial ? app.ideaSelected : app.selected;
            app.sampleFits=placeStairs(trial ? app.before : proposedHome,trial ? proposedHome : app.plan,app.sampleSpace,t.value);
            app.dirty=true;
            return;
        }
    }
    if (app.menu==HouseIdeas) {previewHomeChoice();return;}
    if (app.menu || app.model || app.step!=Rooms || app.drag!=NoDrag || app.field || app.confirmation ||
        app.anchored || app.placing!=kindCount || app.linkSource || app.swapSource || app.dividing || app.drawing ||
        app.floorSample.action || app.lastControl.w) return;
    Target t=hit(app.mouse);
    if ((t.action!=QuickAdd || roofShown()) && t.action!=ChangeSize && t.action!=FurnishFloor && t.action!=OtherLayout) return;
    app.floorSample=t;
    app.sampleSpace=0;
    app.sampleMovesRooms=false;
    if (t.action==FurnishFloor || t.action==OtherLayout) {
        proposedHome=t.action==OtherLayout ? otherLayout(t.value) : floorPreview(t.value);
        app.sampleFits=proposedHome.floors>0;
        app.sampleAddsStairs=false;
        app.dirty=true;
        return;
    }
    proposedHome=app.plan;
    int index=findSpace(app.plan,app.selected);
    if (t.action==ChangeSize) {
        app.sampleSpace=app.selected;
        app.sampleFits=index>=0 && scaleRoom(proposedHome,app.plan,index,t.value,app.sharedWalls);
    } else if (app.replacing && index>=0) {
        Space &s=proposedHome.spaces[index];
        s.kind=(Kind)t.value;s.name[0]=0;s.decor={};s.wallFree=startsOpen(app.plan.plot,s.kind);
        matchHomeStyle(proposedHome,s.id);
        app.sampleSpace=s.id;
        app.sampleFits=true;
    } else {
        app.sampleSpace=quickAdd(proposedHome,app.level,(Kind)t.value);
        matchHomeStyle(proposedHome,app.sampleSpace);
        app.sampleFits=app.sampleSpace!=0;
        for (int i=0;i<app.plan.spaces.count && !app.sampleMovesRooms;++i)
            app.sampleMovesRooms=memcmp(&proposedHome.spaces[i].bounds,&app.plan.spaces[i].bounds,sizeof(Rect))!=0;
    }
    if (app.sampleFits) {
        updateConnections(proposedHome);
        app.sampleAddsStairs=app.level>0 && !stairConnection(app.plan,app.level-1) && stairConnection(proposedHome,app.level-1);
    }
    app.dirty=true;
}

static bool tryLayout(const Plan &site, HomeOptions options, Plan &result) {
    if (site.floors) return designHome(site,options,result);
    const Plan *previous=&app.plan;
    for (int i=drafts.undo;i>0;--i) {
        const Plan &plan=drafts.entries[(drafts.start+i-1)%historyLimit];
        if (plan.floors) {previous=&plan;break;}
    }
    if (!previous->spaces.count || previous->mode!=Manual) return designHome(site,options,result);
    if (previous->plot==site.plot && keepGroundFloor(*previous,options,result)) return true;
    Plan requested=*previous;
    requested.plot=site.plot;
    requested.appearance=site.appearance;
    return designHome(requested,options,result);
}

static void suggestChanges() {
    int &count=app.alternativeCount;
    count=0;
    const HomeOptions &o=app.options;
    if (o.floorCount) {
        HomeOptions automatic=o;
        automatic.floorCount=0;
        if (tryLayout(proposedHome,automatic,layouts[count])) ++count;
    }
    Plan site=proposedHome;
    for (int step=1;step<=6 && !count;++step) {
        for (int side=-1;side<=1;side+=2) {
            Plot shape=proposedHome.plot;
            shape.width*=pow(1.14,side*step);
            if (changePlot(site,shape) && tryLayout(site,o,layouts[0])) {++count;break;}
        }
    }
    HomeOptions trial=o;
    if (o.ground==GardenAndParking && count<layoutCount) {
        trial.ground=ParkingOnly;
        if (tryLayout(proposedHome,trial,layouts[count])) ++count;
        trial.ground=GardenOnly;
        if (tryLayout(proposedHome,trial,layouts[count])) ++count;
    }
    if (count<layoutCount && o.ground!=LivingRooms) {
        trial.ground=LivingRooms;
        if (tryLayout(proposedHome,trial,layouts[count])) ++count;
    }
    for (int i=0;i<3 && count<layoutCount;++i) {
        trial=o;
        bool &extra=i==0 ? trial.office : i==1 ? trial.balcony : trial.dining;
        if (!extra) continue;
        extra=false;
        if (tryLayout(proposedHome,trial,layouts[count])) ++count;
    }
    for (int beds=o.bedrooms-1;beds>=0 && count<layoutCount;--beds) {
        trial=o;
        trial.bedrooms=beds;
        if (tryLayout(proposedHome,trial,layouts[count])) {++count;break;}
    }
    if (count==0) {
        trial={LivingRooms,1,false,false,false,false};
        if (!tryLayout(proposedHome,trial,layouts[0])) trial.bedrooms=0;
        if (trial.bedrooms || tryLayout(proposedHome,trial,layouts[0])) ++count;
    }
}

static LayoutChange compareLayout(const Plan &a, const Plan &b, bool groundOnly) {
    int i=0,j=0;
    LayoutChange result=SameLayout;
    for (;;) {
        if (groundOnly) {
            while (i<a.spaces.count && a.spaces[i].floor) ++i;
            while (j<b.spaces.count && b.spaces[j].floor) ++j;
        }
        if (i==a.spaces.count && j==b.spaces.count) return result;
        if (groundOnly && i==a.spaces.count && b.spaces[j].kind==Stairs && result==SameLayout) {
            result=StairsAdded;
            ++j;
            continue;
        }
        if (i==a.spaces.count || j==b.spaces.count) return ChangedLayout;
        const Space &one=a.spaces[i++],&two=b.spaces[j++];
        if (one.floor!=two.floor || one.kind!=two.kind || one.turns!=two.turns ||
            memcmp(&one.bounds,&two.bounds,sizeof(Rect))) return ChangedLayout;
    }
}

static void reviewTrial() {
    app.repairLayout=-1;
    app.review.count=0;
    inspectPlan(proposedHome,app.review,true);
    if (!app.review.count) return;
    const Concern &first=app.review.concerns[0];
    if ((first.problem==NoDoor && first.neighbor>=0) ||
        (first.problem==NoEntrance && proposedHome.entrance.mode!=AutomaticEntrance)) return;
    int needed[kindCount]={};
    for (int i=0;i<proposedHome.spaces.count;++i) ++needed[proposedHome.spaces[i].kind];
    int best=floorLimit+1;
    for (int i=0;i<layoutCount;++i) {
        const Plan &option=layouts[i];
        if (!option.floors || option.floors>=best) continue;
        int present[kindCount]={};
        for (int j=0;j<option.spaces.count;++j) ++present[option.spaces[j].kind];
        bool complete=true;
        for (int j=0;j<kindCount;++j)
            if (j!=Stairs && j!=Passage && present[j]<needed[j]) complete=false;
        if (!complete) continue;
        PlanReview review;
        inspectPlan(option,review);
        if (review.count) continue;
        app.repairLayout=i;
        best=option.floors;
        if (best==proposedHome.floors) break;
    }
}

static void prepareLayouts() {
    app.activeLayout=-1;
    app.repairLayout=-1;
    app.review.count=0;
    app.upperLayouts=false;
    app.individualFloors=app.ideaValid && needsFloorControls(proposedHome);
    app.groundChange=app.ideaValid && app.plan.spaces.count ? compareLayout(app.plan,proposedHome,true) : SameLayout;
    if (!app.ideaValid) {suggestChanges();return;}
    if (app.individualFloors) {
        for (Plan &alternative:layouts) alternative={};
        inspectPlan(proposedHome,app.review,true);
        return;
    }
    HomeOptions choice=app.options;
    if (proposedHome.mode==Manual && app.ideaLevel>0 && choice.ground!=LivingRooms) {
        for (int i=0;i<layoutCount;++i) {
            choice.variant=i;
            if (keepGroundFloor(proposedHome,choice,layouts[i])) {
                app.upperLayouts=true;
                if (i==app.options.variant && compareLayout(proposedHome,layouts[i],false)==SameLayout) app.activeLayout=i;
            } else layouts[i]={};
        }
    }
    for (int i=0;!app.upperLayouts && i<layoutCount;++i) {
        if (i==app.options.variant && proposedHome.mode==FitToLand) {
            layouts[i]=proposedHome;
            app.activeLayout=i;
        }
        else {
            choice.variant=i;
            if (!designHome(proposedHome,choice,layouts[i])) layouts[i]={};
        }
    }
    for (int i=1;i<layoutCount;++i) for (int j=0;j<i;++j) {
        if (!layouts[i].floors || !layouts[j].floors || compareLayout(layouts[i],layouts[j],false)!=SameLayout) continue;
        layouts[i==app.activeLayout ? j : i]={};
    }
    reviewTrial();
}

static void showTrialFloor(int level) {
    app.wall={};
    bool differentLayouts=(!level)!=(!app.ideaLevel) && proposedHome.mode==Manual;
    app.ideaLevel=level;
    app.ideaSelected=0;app.ideaSwap=false;
    if (differentLayouts) prepareLayouts();
}

static bool currentRequirements(const Plan &plan, HomeOptions &options, bool starting=true) {
    int bedrooms=0,rooms=0;
    bool included[kindCount]={},garden=false,parking=false;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &room=plan.spaces[i];
        included[room.kind]=true;
        if (room.kind!=Parking && room.kind!=Garden && room.kind!=Passage && room.kind!=Stairs) ++rooms;
        if (room.kind==Bedroom) ++bedrooms;
        if (!room.floor && room.kind==Garden) garden=true;
        if (!room.floor && room.kind==Parking) parking=true;
    }
    bool keepRooms=rooms>=2;
    GroundUse ground=garden ? (parking ? GardenAndParking : GardenOnly) : parking ? ParkingOnly : LivingRooms;
    int requested=starting && bedrooms==0 && !keepRooms ? startingHome(plan.plot,ground).bedrooms : bedrooms;
    options={ground,requested>4 ? 4 : requested,
             included[Dining],included[Office],included[Balcony],plan.requirements.mirrored,plan.requirements.variant};
    if (plan.requirements.floorCount==plan.floors) options.floorCount=plan.requirements.floorCount;
    return keepRooms || needsFloorControls(plan);
}

static void showUnfittedLand(Plot plot, Appearance appearance) {
    proposedHome={};
    proposedHome.plot=plot;
    proposedHome.appearance=appearance;
    proposedHome.metric=app.plan.metric;
    snprintf(proposedHome.name,sizeof(proposedHome.name),"%s",app.plan.name);
    proposedHome.requirements=app.options;
    app.ideaValid=false;
    prepareLayouts();
}

static HomeOptions revisedOptions(HomeOptions options, Action action, int value) {
    if (action==GroundChoice) options.ground=(GroundUse)value;
    if (action==SetFloorCount) options.floorCount=value;
    if (action==BedroomChoice) options.bedrooms=value;
    if (action==ToggleExtra) {
        if (value==Dining) options.dining=!options.dining;
        if (value==Office) options.office=!options.office;
        if (value==Balcony) options.balcony=!options.balcony;
    }
    return options;
}

static bool planChoice(const Plan &site, HomeOptions options, Action action, Plan &result) {
    bool preserve=site.mode==Manual && (action==HouseIdeas || action==BedroomChoice || action==ToggleExtra || action==SetFloorCount);
    return (preserve && keepGroundFloor(site,options,result)) || tryLayout(site,options,result);
}

static int floorForChoice(const Plan &plan, Action action, int value) {
    if (action==GroundChoice || action==StartHome) return 0;
    if (action==FlipHome || (action==ChooseLayout && (app.ideaLevel || plan.requirements.ground==LivingRooms)))
        return app.ideaLevel<plan.floors ? app.ideaLevel : plan.floors-1;
    if ((action==BedroomChoice && plan.requirements.bedrooms) || action==SetFloorCount) return plan.floors-1;
    if (action==ToggleExtra) {
        for (int i=0;i<plan.spaces.count;++i)
            if (plan.spaces[i].kind==value) return plan.spaces[i].floor;
    }
    return plan.floors>1 && plan.requirements.ground!=LivingRooms;
}

const Plan &displayedHome() {
    if (!app.homeSample.action || !app.sampleFits) return proposedHome;
    if (app.homeSample.action==ChooseLayout) return layouts[app.homeSample.value];
    return app.before;
}

int displayedFloor() {
    return app.homeSample.action && app.sampleFits ? app.sampleLevel : app.ideaLevel;
}

static void previewHomeChoice() {
    if (!app.ideaValid || app.trialLand || app.drag!=NoDrag || app.anchored || app.replacing || app.dividing ||
        app.addingRoom || app.floorSample.action || app.homeSample.action || app.activeEdge || app.ideaSwap) return;
    Target t=hit(app.mouse);
    if (t.action==ChooseLayout) {
        if (t.value==app.activeLayout || !layouts[t.value].floors) return;
        app.sampleFits=true;
    } else {
        if (t.action!=GroundChoice && t.action!=BedroomChoice && t.action!=SetFloorCount && t.action!=ToggleExtra) return;
        if ((t.action==GroundChoice && t.value==app.options.ground) ||
            (t.action==BedroomChoice && t.value==app.options.bedrooms) ||
            (t.action==SetFloorCount && (t.value==app.options.floorCount || t.value==proposedHome.floors ||
                                        (!t.value && proposedHome.mode==Manual)))) return;
        HomeOptions options=revisedOptions(app.options,t.action,t.value);
        app.sampleFits=planChoice(proposedHome,options,t.action,app.before);
    }
    app.homeSample=t;
    if (app.sampleFits) app.sampleLevel=floorForChoice(displayedHome(),t.action,t.value);
    app.dirty=true;
}

static void suggest(Action action, int value, bool sampled=false) {
    HomeOptions &o=app.options;
    app.sampleGround=-1;
    app.ideaSelected=0;
    app.ideaSwap=false;
    app.wall={};
    bool starting=action==HouseIdeas || action==StartHome;
    if (starting) {
        cancelEdit();
        if (action==StartHome || !app.plan.spaces.count) o=startingHome(app.plan.plot,action==StartHome ? (GroundUse)value : GardenAndParking);
        else if (app.plan.mode!=Manual) o=app.plan.requirements;
        app.menu=HouseIdeas;
        app.ideaZoom=1;app.ideaOffset={};
        drafts.start=drafts.undo=drafts.redo=0;
        if (action==HouseIdeas && app.plan.spaces.count && app.plan.mode==Manual && currentRequirements(app.plan,o)) {
            proposedHome=app.plan;
            proposedHome.requirements=o;
            app.ideaLevel=app.level;app.ideaValid=true;
            prepareLayouts();
            return;
        }
    } else {
        if (action==SetFloorCount && app.ideaValid) {
            if (o.floorCount==value) return;
            if (proposedHome.floors==value || (!value && proposedHome.mode==Manual)) {
                remember(drafts,proposedHome);
                o.floorCount=value;
                proposedHome.requirements=o;
                prepareLayouts();
                return;
            }
        }
        if (app.ideaValid && ((action==GroundChoice && value==o.ground) ||
            (action==BedroomChoice && value==o.bedrooms))) {
            showTrialFloor(action==GroundChoice ? 0 : proposedHome.floors-1);
            return;
        }
        if (action==ChooseLayout && (value<0 || value>=(app.ideaValid ? layoutCount : app.alternativeCount) || !layouts[value].floors ||
            value==app.activeLayout)) return;
        if (action==FlipHome && app.ideaValid) {
            Plan flipped=proposedHome;
            double left=flipped.plot.width,last=0;
            for (int i=0;i<flipped.spaces.count;++i) {
                Rect r=flipped.spaces[i].bounds;
                left=fmin(left,r.x);last=fmax(last,right(r));
            }
            for (int i=0;i<flipped.spaces.count;++i) {
                Rect &r=flipped.spaces[i].bounds;
                r.x=left+last-right(r);
            }
            if (flipped.plot.shape!=Rectangle && flipped.mode==Manual) {
                for (int i=0;i<flipped.spaces.count;++i) {
                    const Space &s=flipped.spaces[i];
                    if (!fits(flipped,s.floor,s.bounds,s.id)) {
                        notify("The rooms would cross the land boundary. Try another layout.",true);
                        return;
                    }
                }
            }
            if (flipped.plot.shape==Corner && (flipped.plot.corner&2) && !streetAccess(flipped)) {
                notify("Flipping would block the way to the road. Try another layout.",true);
                return;
            }
            remember(drafts,proposedHome);
            proposedHome=flipped;
            o.mirrored=!o.mirrored;
            proposedHome.requirements=o;
            if (proposedHome.mode!=Manual)
                for (int i=0;i<proposedHome.floors;++i) orientFurniture(proposedHome,i);
            prepareLayouts();
            return;
        }
        if (action==ChooseLayout) {
            remember(drafts,proposedHome);
            proposedHome=layouts[value];
            o=proposedHome.requirements;
            if (!app.ideaValid) {
                app.trialLand=false;
                app.ideaValid=true;
                app.ideaLevel=0;
                app.ideaZoom=1;app.ideaOffset={};
                prepareLayouts();
            } else {
                app.activeLayout=value;
                if (app.plan.spaces.count) app.groundChange=compareLayout(app.plan,proposedHome,true);
                reviewTrial();
            }
            app.ideaLevel=floorForChoice(proposedHome,action,value);
            return;
        }
    }
    o=revisedOptions(o,action,value);
    const Plan &site=starting ? app.plan : proposedHome;
    bool example=starting && !site.spaces.count;
    if (example) {
        proposedHome=houseExample(o);
        if (!proposedHome.floors && o.bedrooms>1) {
            o.bedrooms=1;
            proposedHome=houseExample(o);
        }
        app.ideaValid=proposedHome.floors>0;
    } else {
        app.ideaValid=sampled ? app.sampleFits : planChoice(site,o,action,layouts[o.variant]);
        if (!starting) remember(drafts,proposedHome);
    }
    if (!app.ideaValid) {
        showUnfittedLand(site.plot,site.appearance);
        return;
    }
    if (!example) proposedHome=sampled ? app.before : layouts[o.variant];
    app.ideaLevel=floorForChoice(proposedHome,action,value);
    prepareLayouts();
}

static void turnFurniture(Space &space) {
    space.turns=furnitureTurns(space.kind,space.bounds,(roomTurn(space)+1)%4,space.decor.layout);
}

static bool turnRoom(Plan &plan,int index) {
    const Space &room=plan.spaces[index];
    Rect r=room.bounds;
    if (room.kind==Parking ? furnitureTurns(room.kind,r,(roomTurn(room)+1)%4,room.decor.layout)%2!=roomTurn(room)%2 : fabs(r.w-r.h)<.5) {
        turnFurniture(plan.spaces[index]);
        return true;
    }
    const Plan before=plan;
    char text[200];
    if (!turnSpace(plan,index)) {
        Conflict nearest={};
        for (int i=0;i<9;++i) {
            Space turned=room;
            turned.bounds={r.x+(r.w-r.h)*(i%3)*.5,r.y+(r.h-r.w)*(i/3)*.5,r.h,r.w};
            Conflict conflict=spaceConflict(plan,turned);
            if (!conflict.type && !withinSetbacks(plan.plot,turned.bounds)) conflict={LineCrossed,room.id,0,room.kind};
            if (!i || (conflict.type==RoomOverlap && (nearest.type!=RoomOverlap || conflict.actual<nearest.actual))) nearest=conflict;
        }
        char reason[150]="Another room would lose its door.";
        if (nearest.type) conflictText(reason,sizeof(reason),plan,nearest,true);
        snprintf(text,sizeof(text),"No space to turn it. %s",reason);
        notify(text,true);
        return false;
    }
    keepDoorsClear(plan,before);
    const char *changed=nullptr;
    int count=0;
    for (int i=0;i<plan.spaces.count;++i) {
        if (i==index || sameBounds(plan.spaces[i].bounds,before.spaces[i].bounds)) continue;
        changed=spaceName(plan.spaces[i]);
        ++count;
    }
    if (count==1) snprintf(text,sizeof(text),"Turned. %.60s changed size to make room.",changed);
    else if (count) snprintf(text,sizeof(text),"Turned. %d other spaces changed size to make room.",count);
    if (count) notify(text);
    return true;
}

static void checkTrial() {
    const PlanReview &review=app.review;
    if (!review.count) return;
    const Concern &issue=review.concerns[0];
    if (issue.problem==NoDoor) {
        char text[170];
        snprintf(text,sizeof(text),"No way into %s. %s a wall to add a doorway.",spaceName(proposedHome.spaces[issue.index]),app.touch ? "Tap" : "Click");
        notify(text,true);
    } else if (issue.problem==NoEntrance) notify("Keep a clear way from the road to the hall or stairs.",true);
    else if (issue.problem==NoDriveway) notify("Leave a clear way from parking to the road.",true);
    else if (issue.problem==SmallSpace) {
        if (app.repairLayout<0) notify("Some furniture no longer fits. Try moving a wall.",true);
    }
    else notify("Check the stairs between floors.",true);
}

static void leaveRoom();

static void previewStairChanges(int id) {
    if (app.room.id) leaveRoom();
    cancelEdit();
    app.menu=HouseIdeas;
    app.model=false;
    app.ideaValid=true;
    app.ideaSelected=id;
    app.ideaLevel=app.level;
    app.ideaZoom=1;
    app.ideaOffset={};
    drafts.start=drafts.undo=drafts.redo=0;
    currentRequirements(proposedHome,app.options,false);
    proposedHome.requirements=app.options;
    proposedHome.mode=Manual;
    prepareLayouts();
    if (app.review.count) {
        if (app.review.concerns[0].problem==SmallSpace)
            notify("This stair leaves too little room for furniture. Try a return stair or move a wall.",true);
        else checkTrial();
    } else notify("Preview. Rooms and doors may move. Check each floor before you keep it.");
}

static bool restoreEntryRoute(Plan &plan) {
    Opening door={};
    if (automaticEntry(plan,door)) {
        plan.entrance={};
        return true;
    }
    notify("No clear entrance. Check the roads and the path to the hall.",true);
    return false;
}

static void saveTrialEdit(const Plan &before, bool changedTypes,PlanView view) {
    if (samePlan(before,proposedHome)) return;
    if (!validProjections(proposedHome)) {
        char message[180];
        conflictText(message,sizeof(message),proposedHome,projectionConflict(proposedHome),true);
        proposedHome=before;
        notify(message,true);
        return;
    }
    remember(drafts,before,view);
    proposedHome.mode=Manual;
    if (changedTypes) {
        currentRequirements(proposedHome,app.options,false);
        proposedHome.requirements=app.options;
    }
    updateConnections(proposedHome);
    prepareLayouts();
    checkTrial();
#ifndef __EMSCRIPTEN__
    saveSession();
#endif
}

static bool changeTrialLand(Plot p) {
    if (p==proposedHome.plot) return true;
    if (!checkMinimum(p)) return false;
    Plan next=proposedHome;
    if (!changePlot(next,p)) {
        char message[180];
        plotRefusal(message,sizeof(message),proposedHome,p);
        notify(message,true);
        return false;
    }
    remember(drafts,proposedHome);
    app.ideaZoom=1;app.ideaOffset={};
    if (!app.ideaValid || (next.mode==FitToLand && p.setbackMode==EnforceSetbacks)) {
        if (!tryLayout(next,app.options,proposedHome)) {
            showUnfittedLand(p,next.appearance);
            return true;
        }
    } else {
        updateConnections(next);
        proposedHome=next;
    }
    app.ideaValid=true;
    if (app.ideaLevel>=proposedHome.floors) app.ideaLevel=proposedHome.floors-1;
    prepareLayouts();
    checkTrial();
    return true;
}

static void updateDoor(Plan &plan,const Plan &before,int index) {
    if (plan.links[index].door==before.links[index].door) return;
    const Space &a=plan.spaces[findSpace(plan,app.wall.first)],&b=plan.spaces[findSpace(plan,app.wall.second)];
    const DoorChoice &choice=plan.links[index].door;
    if (a.kind==Stairs || b.kind==Stairs) {
        const Space &stairs=a.kind==Stairs ? a : b;
        Opening door=opening(plan,a,b,choice);
        if (!door.width || !onLanding(plan,stairs,door)) {
            plan.links[index].door=before.links[index].door;
            notify("Keep this door on the landing. Try Auto.",true);
            return;
        }
    }
    if (app.menu==HouseIdeas) saveTrialEdit(before);
    else commit(before);
    if (app.room.id) checkClearance();
    Opening door;
    int rooms[]={app.wall.first,app.wall.second};
    for (int id:rooms) {
        int i=findSpace(plan,id);
        if (i>=0 && blockingPiece(plan,plan.spaces[i],door)>=0) {
            notify("Furniture blocks the way. Try Auto or move the item.",true);
            break;
        }
    }
}

static void adjustDoor(Action action,int value) {
    Plan &plan=app.menu==HouseIdeas ? proposedHome : app.plan;
    int index=linkIndex(plan,app.wall.first,app.wall.second);
    if (index<0) {
        if (action!=DoorForm || value!=NoPartition) return;
        Plan before=plan;
        if (!toggleLink(plan,app.wall.first,app.wall.second,true)) {
            notify("The plan has reached its connection limit.",true);
            return;
        }
        plan.links[plan.links.count-1].door.type=NoPartition;
        if (app.menu==HouseIdeas) saveTrialEdit(before);
        else commit(before);
        return;
    }
    const Space &a=plan.spaces[findSpace(plan,app.wall.first)],&b=plan.spaces[findSpace(plan,app.wall.second)];
    DoorChoice choice=plan.links[index].door;
    Opening door=opening(plan,a,b,choice);
    if (!door.width) return;
    if (action==DoorPosition && value>=-1 && value<=1000) choice.position=(short)value;
    if (action==DoorWidth) {
        if (!value) choice.width=0;
        else {
            double span=door.vertical ? app.wall.end.y-app.wall.start.y : app.wall.end.x-app.wall.start.x;
            double maximum=fmin(40000,floor((span-.4)*3048));
            double request=round(door.width*3048)+(plan.metric ? 750 : 762)*value;
            choice.width=(unsigned short)fmin(maximum,fmax(6000.,request));
            if ((value>0 && choice.width<=round(door.width*3048)) ||
                (value<0 && choice.width>=round(door.width*3048))) {
                notify(value>0 ? "The wall has no more room." : "This is the smallest opening.",true);
                return;
            }
        }
    }
    if (action==DoorForm && value>=0 && value<doorTypeCount) choice.type=(DoorType)value;
    if (choice==plan.links[index].door) return;
    Plan before=plan;
    plan.links[index].door=choice;
    updateDoor(plan,before,index);
}

static bool editWall(Plan &plan,Action action,int room,int other) {
    int first=findSpace(plan,room),second=findSpace(plan,other);
    if (first<0 || second<0 || plan.spaces[first].floor!=plan.spaces[second].floor) return false;
    if (action==JoinRooms) return joinSpaces(plan,room,other);
    bool exists=linked(plan,room,other);
    if (!exists && !opening(plan,plan.spaces[first],plan.spaces[second]).width) {
        bool stair=plan.spaces[first].kind==Stairs || plan.spaces[second].kind==Stairs;
        notify(stair ? "No landing here. Choose the wall beside the flat part of the stairs." :
                       "This shared wall is too short for an opening.",true);return false;
    }
    if (!toggleLink(plan,room,other,true)) {
        notify("The plan has reached its connection limit.",true);return false;
    }
    notify(exists ? "Doorway closed." : "Doorway added.");
    return true;
}

static int tryAddition(Plan &trial, Kind kind) {
    int floor=app.ideaLevel;
    app.sampleMovesRooms=false;
    if (app.anchored) return quickAdd(trial,floor,kind,&app.anchor);
    int id=fitAddition(trial,proposedHome,floor,kind);
    if (!id) return 0;
    for (int i=0;i<proposedHome.spaces.count;++i) {
        if (memcmp(&trial.spaces[i].bounds,&proposedHome.spaces[i].bounds,sizeof(Rect))) {
            app.sampleMovesRooms=true;
            break;
        }
    }
    return id;
}

static int tryRoomType(Plan &plan, Kind kind) {
    if (kind==Stairs || kind>=kindCount) return 0;
    if (app.addingRoom) {
        int id=tryAddition(plan,kind);
        matchHomeStyle(plan,id);
        return id;
    }
    int index=findSpace(plan,app.ideaSelected);
    if (index<0 || plan.spaces[index].kind==Stairs) return 0;
    if (app.dividing) {
        int id=divideSpace(plan,index,app.across,kind);
        matchHomeStyle(plan,id);
        return id;
    }
    Space &room=plan.spaces[index];
    if (room.kind!=kind) {
        room.kind=kind;
        room.wallFree=startsOpen(plan.plot,kind);
        room.decor={};
        room.name[0]=0;
        room.turns=furnitureTurns(kind,room.bounds,0);
        matchHomeStyle(plan,room.id);
    }
    return room.id;
}

static void previewAction(Action action, int value, bool sampled) {
    Wall wall=app.wall;
    app.wall={};
    if (action==Dismiss) return;
    if (action==Cancel) {cancelEdit();return;}
    if (action==SpacesTab && !app.ideaValid && !app.plan.spaces.count && app.plan.plot!=proposedHome.plot) {
        Plan land=app.plan;
        land.plot=proposedHome.plot;
        land.appearance=proposedHome.appearance;
        if (!openDesign(land)) return;
        app.step=Rooms;
        return;
    }
    if (action==OpenSpaceTab || action==SpacesTab) {cancelEdit();execute(action);return;}
    if (action==Undo || action==Redo) {
        if (!recall(drafts,proposedHome,action==Redo)) return;
        app.options=proposedHome.requirements;
        app.ideaValid=proposedHome.floors>0;
        if (app.ideaValid && app.ideaLevel>=proposedHome.floors) app.ideaLevel=proposedHome.floors-1;
        prepareLayouts();
        app.ideaSwap=false;
        if (!app.ideaSelected) app.replacing=false;
        return;
    }
    if (action==EditTrialLand) {
        app.trialLand=value!=0;
        app.ideaSelected=0;
        app.ideaSwap=false;
        return;
    }
    if (action==SelectEdge) {
        app.activeEdge=(Field)value;
        app.edgeAnchor=app.mouse;
        app.ideaSelected=0;app.ideaSwap=false;
        return;
    }
    if (action==LeaveSpace) {app.trialLand=true;app.activeEdge=NoField;return;}
    if (action==EditField && value>=Front && value<=Right && app.trialLand) {edit((Field)value);return;}
    if ((app.trialLand || app.activeEdge) && (action==ChooseProportions || action==PickCorner || action==AdjustEdge ||
        action==ChooseGap || action==NudgeGap || action==SetEdgeGap)) {
        changeTrialLand(revisedPlot(proposedHome,action,value));
        if (!app.ideaValid) {app.activeEdge=NoField;app.trialLand=true;}
        return;
    }
    if (!app.ideaValid) return;
    if (action==ApplyRepair && app.review.count) {
        const Concern &issue=app.review.concerns[0];
        if (issue.problem==NoEntrance && proposedHome.entrance.mode!=AutomaticEntrance) {
            Plan before=proposedHome;
            if (restoreEntryRoute(proposedHome)) saveTrialEdit(before);
        } else if (issue.problem==NoDoor && issue.neighbor>=0) {
            Plan before=proposedHome;
            int a=proposedHome.spaces[issue.index].id,b=proposedHome.spaces[issue.neighbor].id;
            if (!toggleLink(proposedHome,a,b,true)) {notify("No more connections fit in this plan.",true);return;}
            app.ideaLevel=issue.floor;
            app.ideaSelected=0;app.ideaSwap=false;
            saveTrialEdit(before);
        } else if (app.repairLayout>=0) {
            suggest(ChooseLayout,app.repairLayout);
        }
        return;
    }
    if (action==ToggleDoor || action==JoinRooms) {
        Plan before=proposedHome;
        if (editWall(proposedHome,action,wall.first,wall.second)) {
            app.ideaSelected=wall.first;
            saveTrialEdit(before,action==JoinRooms);
        }
        return;
    }
    if (action==Fit) {app.ideaZoom=1;app.ideaOffset={};return;}
    if (action==ZoomIn || action==ZoomOut) {
        zoomAt({midX(app.view.canvas),midY(app.view.canvas)},action==ZoomIn ? 1.2 : 1./1.2);
        return;
    }
    if (action==PreviewFloor && value>=0 && value<proposedHome.floors) {
        showTrialFloor(value);
    }
    if (action==UseHome) {
        if (app.plan.mode==Manual && app.plan.spaces.count && app.plan.requirements.floorCount==proposedHome.requirements.floorCount &&
            samePlan(app.plan,proposedHome,false)) {
            drafts.undo=0;
            cancelEdit();
            app.step=Rooms;app.level=app.ideaLevel;app.selected=app.ideaSelected;app.scroll=0;
            return;
        }
        if (!openDesign(proposedHome)) return;
        app.level=app.ideaLevel;
        app.selected=app.ideaSelected;
        return;
    }
    if (action==AddSpace) {
        app.trialLand=false;
        app.ideaSelected=0;app.ideaSwap=false;
        app.addingRoom=true;
        return;
    }
    if (action==ChooseRoomType) {
        if (!sampled) app.before=proposedHome;
        int id=sampled ? app.sampleSpace : tryRoomType(app.before,(Kind)value);
        if (!id) {
            notify(!app.addingRoom ? "Try turning the wall." :
                   app.anchored ? "Pick another spot or use Find space." : "Try another floor or split a room.",true);
            return;
        }
        Plan before=proposedHome;
        proposedHome=app.before;
        app.ideaSelected=id;
        app.addingRoom=app.anchored=app.replacing=app.dividing=false;
        saveTrialEdit(before,true);
        return;
    }
    int index=findSpace(proposedHome,app.ideaSelected);
    if (index<0) return;
    if (action==EditField && (value==Name || value==SpaceWidth || value==SpaceDepth || value==Size)) {edit((Field)value);return;}
    if (action==CloseSelection) {app.ideaSelected=0;app.ideaSwap=false;return;}
    if (action==Swap) {app.ideaSwap=!app.ideaSwap;return;}
    if (action==ChangeKind || action==SplitRoom || action==ChangeDivision) {
        const Space &s=proposedHome.spaces[index];
        if (s.kind==Stairs) return;
        app.ideaSwap=false;
        app.replacing=action==ChangeKind;
        app.dividing=!app.replacing;
        app.across=action==ChangeDivision ? !app.across : s.bounds.h>s.bounds.w;
        return;
    }
    if (action==Remove && proposedHome.spaces[index].kind!=Stairs) {
        Plan before=proposedHome;
        removeSpace(proposedHome,app.ideaSelected);
        app.ideaSelected=0;app.ideaSwap=false;
        saveTrialEdit(before,true);
        return;
    }
    if (action!=Rotate && action!=ChangeSize && action!=PickSpace) return;
    Space &s=proposedHome.spaces[index];
    Plan before=proposedHome;
    if (action==Rotate && !turnRoom(proposedHome,index)) return;
    if (action==ChangeSize) {
        if (sampled) proposedHome=app.before;
        else if (abs(value)>1) {
            if (!stepRoom(proposedHome,before,index,value)) return;
        } else if (!scaleRoom(proposedHome,before,index,value,true)) {
            notify("This size would affect other rooms. Try a different layout.",true);
            return;
        }
        keepKitchenAccess(proposedHome,before);
    }
    if (action==PickSpace) {
        if (s.id!=value && !swapSpaces(proposedHome,s.id,value)) {
            notify("Keep the stairs aligned and leave space for a car.",true);
            return;
        }
        app.ideaSwap=false;
    }
    saveTrialEdit(before);
}

static void selectConcern(int index) {
    app.concern=index;
    if (index>=0) app.level=app.review.concerns[index].floor;
    app.zoom=1;
    app.offset={};
}

static bool repairConcern() {
    Plan &plan=app.plan;
    const Concern item=app.review.concerns[app.concern];
    if (item.problem==OverLimit) {
        cancelEdit();
        execute(OpenSpaceTab);
        app.limits=true;
        return false;
    }
    if (item.problem==ShortSetback) {
        cancelEdit();
        app.sitePanel=true;
        app.siteSide=item.side;
        app.siteTab=SetbacksTab;
        return false;
    }
    if (item.problem==ShortTread || item.problem==MisplacedLanding) {
        if (!improveStairs(proposedHome,plan,item.index,item.problem)) {
            notify("No clear fit. Move the stairs or give them more space.",true);
            return false;
        }
        previewStairChanges(plan.spaces[item.index].id);
        return false;
    }
    Plan before=plan;
    if (item.problem==OutsideSetback) {
        if (!pullInside(plan,item.index)) {
            int id=plan.spaces[item.index].id;
            char message[180];
            snprintf(message,sizeof(message),"%.50s cannot shrink enough to fit. Move it or remove it.",spaceName(plan.spaces[item.index]));
            if (app.menu) execute(EditRoom,id);
            else app.selected=id;
            notify(message,true);
            return false;
        }
        keepKitchenAccess(plan,before);
    } else if (item.problem==NoEntrance && plan.entrance.mode!=AutomaticEntrance) {
        if (!restoreEntryRoute(plan)) return false;
    } else if (item.problem==SmallSpace && plan.spaces[item.index].decor.layout==Individual) {
        if (!refitFurniture(plan,item.index)) {
            notify("No clear fit. Move a wall or remove an item.",true);
            return false;
        }
    } else if (item.problem==BlockedDoor) {
        if (!clearDoorway(plan,item.index,true)) {
            notify("No clear spot. Edit the room to change its layout.",true);
            return false;
        }
    } else if (item.problem==NoStairs) {
        if (!alignStairs(plan,item.floor-1)) {
            notify("Leave a matching space on both floors for the stairs.",true);
            return false;
        }
    } else if (item.problem==NoDoor && item.neighbor>=0) {
        if (!toggleLink(plan,plan.spaces[item.index].id,plan.spaces[item.neighbor].id,true)) {
            notify("The plan has reached its connection limit.",true);
            return false;
        }
    } else {
        PlanReview trial;
        bool improved=repairProblem(plan,item);
        if (!improved && arrangeFloor(plan,item.floor,0)) {
            inspectAccess(plan,trial);
            improved=trial.count<app.review.count;
            for (int i=0;i<trial.count && improved;++i) {
                const Concern &other=trial.concerns[i];
                if (other.problem==item.problem && other.index==item.index) improved=false;
            }
        }
        if (!improved) {
            plan=before;
            notify("No better fit found. Move or resize the room yourself.",true);
            return false;
        }
    }
    app.messageUntil=0;
    commit(before);
    if (!samePlan(before,plan) && app.messageUntil<=now()) notify("Fixed. Undo goes back.");
    return true;
}

static void repairAll() {
    const Plan before=app.plan;
    int count=liveReview().count;
    if (!count) return;
    int fixed=repairPlan(app.plan);
    if (!fixed) {
        notify("These need your choice. Open each one to see why.",true);
        return;
    }
    app.messageUntil=0;
    commit(before);
    if (samePlan(before,app.plan)) return;
    char message[120];
    if (fixed==count) snprintf(message,sizeof(message),"All %d fixed. Undo goes back.",count);
    else snprintf(message,sizeof(message),"Fixed %d of %d. The rest need your choice.",fixed,count);
    notify(message);
}

static void reviewAction(Action action, int value) {
    Plan &plan=app.plan;
    if (action==Cancel || action==EditRoom) {
        cancelEdit();
        if (action==EditRoom && value>0) execute(PickSpace,value);
        return;
    }
    if (action==ReviewConcern) {
        if (value>=0 && value<app.review.count) selectConcern(value);
        return;
    }
    if (action==ReviewFloor) {
        app.level=value;
        selectConcern(-1);
        for (int i=0;i<app.review.count;++i)
            if (app.review.concerns[i].floor==value) {selectConcern(i);break;}
        return;
    }
    if (action==CheckPlan) {
        cancelEdit();
        app.step=Rooms;app.menu=CheckPlan;app.selected=app.lastAdded=0;
        app.scroll=0;app.hand=false;
    } else if (action==Undo || action==Redo) {
        restore(action==Redo);
    } else if (action==ApplyRepair && app.concern>=0) {
        if (!repairConcern()) return;
    } else if (action==FixAll) repairAll();
    else return;
    inspectAccess(plan,app.review);
    selectConcern(app.review.count ? 0 : -1);
}

static void setModelView(ModelView mode) {
    if (exteriorView(mode) && mode!=app.modelView) {
        app.elevation=.43;
        app.azimuth=(mode==StreetView ? .37 : .49)+(FrontSide-walkPlan().plot.mainRoad)*pi*.5;
    }
    if (!exteriorView(mode) && exteriorView(app.modelView)) app.elevation=.87;
    app.modelView=mode;
    app.modelOffset={};
    app.modelZoom=1;
}

static void setSiteGap(Plot &p,Side side,double distance) {
    int shared=sharedSide(p);
    if (shared==(side+2)%4 && distance<p.surroundings[shared].plotMinimum+epsilon) shareSide(p,side);
    if (side==FrontSide) p.front=distance;
    if (side==BackSide) p.back=distance;
    if (side==LeftSide) p.left=distance;
    if (side==RightSide) p.right=distance;
}

static bool updateSite(const Plot &desired) {
    bool trial=app.menu==HouseIdeas;
    Plan &plan=trial ? proposedHome : app.plan;
    if (plan.plot==desired) return true;
    Plan ruled=plan;
    ruled.plot=desired;
    bool followed=followPlace(ruled),keeps=followed && validProjections(ruled);
    const Plot p=ruled.plot;
    if (plan.plot==p) {noteMinimum(desired);return true;}
    if (followed && !keeps && p.setbackMode==EnforceSetbacks && plan.mode!=FitToLand) {
        notify("The rules need wider gaps for this. Move rooms in first, or choose Warn.",true);
        return false;
    }
    if (!checkMinimum(p)) return false;
    if (!samePlotGeometry(plan.plot,p)) {
        Plan next=keeps ? ruled : plan;
        if (!keeps && !changePlot(next,p)) {
            char message[180];
            plotRefusal(message,sizeof(message),plan,p);
            notify(message,true);
            return false;
        }
        if (plan.mode==FitToLand && p.setbackMode==EnforceSetbacks) {
            Plan fitted;
            if (!tryLayout(next,plan.requirements,fitted)) {
                notify("The rooms do not fit. Try a smaller gap.",true);
                return false;
            }
            remember(currentHistory(),plan);
            plan=fitted;
        } else {
            remember(currentHistory(),plan);
            updateConnections(next);
            plan=next;
        }
        int &level=trial ? app.ideaLevel : app.level;
        if (level>=plan.floors) level=plan.floors-1;
        if (trial) {prepareLayouts();checkTrial();}
    } else {
        Plot previous=plan.plot;
        plan.plot=p;
        Conflict conflict=projectionConflict(plan);
        plan.plot=previous;
        if (conflict.type) {
            char message[180];
            conflictText(message,sizeof(message),plan,conflict,true);
            notify(message,true);
            return false;
        }
        remember(currentHistory(),plan);
        plan.plot=p;
        if (trial)
            for (Plan &choice:layouts) if (choice.floors) choice.plot=p;
    }
    if (!trial) {app.kept=false;autosave();}
    return true;
}

static bool setSiteValue(Field field,double value) {
    Plot p=walkPlan().plot;
    Boundary &b=p.surroundings[app.siteSide];
    if ((field==RoadWidth || field==NeighbourHeight || (field==ApproachWidth && value)) && value<1) {
        notify("Enter at least 1 ft (304.8 mm).",true);
        return false;
    }
    if (field==PlotNumber) {
        if (value!=floor(value) || value<0 || value>999999) {
            notify("Use a whole plot number up to 999999. Zero clears it.",true);
            return false;
        }
        b.plotNumber=(int)value;
        if (value) b.layoutEdge=false;
    } else if (field==SiteSetback) setSiteGap(p,app.siteSide,value);
    else if (field==RoadWidth) {
        b.roadWidth=value;
        if (b.approachWidth>=value) {
            b.approachWidth=b.bendOffset=0;
            b.estimatedApproach=b.estimatedBend=false;
        }
    } else if (field==ApproachWidth) {
        if (value>b.roadWidth+epsilon) {
            notify("The approach can be as wide as the road end or narrower.",true);
            return false;
        }
        b.approachWidth=value>=b.roadWidth-epsilon ? 0 : value;
        b.estimatedApproach=false;
        if (!b.approachWidth) {b.bendOffset=0;b.estimatedBend=false;}
    } else if (field==BendOffset) {
        if (!b.approachWidth || value>siteEdge(p,app.siteSide).length+epsilon) {
            notify("The bend must start along this edge of the plot.",true);
            return false;
        }
        b.bendOffset=value;
        b.estimatedBend=false;
    } else if (field==AdjacentDepth) b.plotDepth=value;
    else if (field==NeighbourHeight) b.houseHeight=value;
    else if (field==NeighbourGap) b.houseGap=value;
    else if (field==PlotMinimum) {
        if (rulebook(p.place)) notify("Now using your own rules.");
        p.place=0;
        b.plotMinimum=value;
        b.estimatedMinimum=false;
    }
    else if (field==RoadMinimum) b.roadMinimum=value;
    else if (field==HouseMinimum) b.houseMinimum=value;
    else {
        if (field==TrueNorth && value<=360) {p.sun.north=value==360 ? 0 : value;p.sun.northSet=true;}
        else if (field==Latitude && value<=90) p.sun.latitude=copysign(value,p.sun.latitude);
        else if (field==StudyDay && value==floor(value) && value>=1 && value<=monthLength(p.sun.day))
            p.sun.day+=((int)value-studyDayOfMonth(p.sun.day));
        else if (field==SolarTime && value==floor(value) && value<2400 && (int)value%100<60)
            p.sun.minutes=(int)value/100*60+(int)value%100;
        else {
            notify(field==TrueNorth ? "North can be 0 to 360 degrees." : field==Latitude ? "Enter 0 to 90 degrees." :
                   field==StudyDay ? "Enter a day in the selected month." : "Enter a time such as 08:30 or 1430.",true);
            return false;
        }
        app.light=Daylight;
    }
    return updateSite(p);
}

static void editSite(Action action, int value) {
    bool trial=app.menu==HouseIdeas;
    Plan &plan=trial ? proposedHome : app.plan;
    Plot &p=plan.plot;
    app.wall={};
    app.floorOptions=app.anchored=app.hand=app.dividing=app.addingRoom=false;
    app.linkSource=app.swapSource=0;app.ideaSwap=false;
    app.placing=kindCount;
    if (action==EditRoads) {
        app.sitePanel=!app.sitePanel;
        int issue=firstShortSetback(p);
        app.siteSide=issue>=0 ? (Side)issue : p.mainRoad;
        app.siteTab=issue>=0 ? SetbacksTab : SidesTab;
        return;
    }
    if (action==SelectBoundary || action==SelectSetback) {
        if (action==SelectSetback) app.siteTab=SetbacksTab;
        else if (!app.sitePanel || app.siteTab>=SunTab) app.siteTab=shortSetback(p,value) ? SetbacksTab : SidesTab;
        app.sitePanel=true;
        app.siteSide=(Side)value;
        return;
    }
    if (action==SelectSiteTab) {
        if (!app.sitePanel) app.siteSide=p.mainRoad;
        app.sitePanel=true;
        app.siteTab=(SiteTab)value;
        if (app.siteTab>=SunTab) app.light=Daylight;
        return;
    }
    if (action>=SetYardSurface && action<=AdjustOverhang) {
        Plot next=p;
        int side=app.siteSide;
        Boundary &b=next.surroundings[side];
        if (action==SetYardSurface) b.surface=(YardSurface)value;
        if (action==SetFence) b.fence=(BoundaryType)value;
        if (action==SetTank) b.tankPosition=value;
        if (action==AdjustOverhang) b.overhangMM=(int)limit(b.overhangMM+value,0,fmin(1500,floor(setback(p,side)*304.8+epsilon)));
        if (value && (action==SetYardSurface || action==SetTank || action==AdjustOverhang) && !setback(p,side)) {
            notify("Set a gap on this side in Spacing first.",true);
            return;
        }
        if (action==SetTank && value) {
            Rect strip=layout(p);
            if (setback(p,side)<mm(1500) || (side%2 ? strip.h : strip.w)<mm(2100)) {
                notify("A tank needs a 2.1 × 1.5 m clear strip.",true);
                return;
            }
        }
        updateSite(next);
        return;
    }
    if (action==ChooseSunView) {
        app.model=value>=0;
        if (app.model) setModelView((ModelView)value);
        else releaseModel();
        return;
    }
    if (action==AdjustSite) {
        Field field=(Field)abs(value);
        double step=value>0 ? 1 : -1;
        if (field==StudyDay || field==SolarTime || field==TrueNorth) {
            Plot next=p;
            if (field==StudyDay) next.sun.day=studyMonth(p.sun.day,(int)step);
            if (field==SolarTime) next.sun.minutes=(p.sun.minutes+(int)step*15+1440)%1440;
            if (field==TrueNorth) {next.sun.north=fmod(p.sun.north+step*15+360,360);next.sun.northSet=true;}
            app.light=Daylight;
            updateSite(next);
        } else if (field==PlotNumber) setSiteValue(field,limit(fieldValue(field)+step,0,999999));
        else if (field==Latitude) setSiteValue(field,limit(fabs(p.sun.latitude)+step,0,90));
        else {
            bool fullStep=field==RoadWidth || field==ApproachWidth || field==NeighbourHeight;
            double amount=fullStep ? (plan.metric ? .5 : 2.) : (plan.metric ? .1 : .5);
            double maximum=field==ApproachWidth ? p.surroundings[app.siteSide].roadWidth : 10000;
            if (field==BendOffset) maximum=siteEdge(p,app.siteSide).length;
            setSiteValue(field,limit((fieldValue(field)+amount*step)/unit(plan),fullStep ? 1. : 0.,maximum));
        }
        return;
    }
    if (action==SetHouseFloors || action==ToggleOpposite || action==ToggleLayoutEdge || action==ToggleClosedEdge ||
        action==JoinNeighbour || action==ApplyMinimum || action==SetSolarTime ||
        action==SetStudyDay || action==SetNorth || action==SetHemisphere) {
        Plot next=p;
        Side side=app.siteSide;
        Boundary &b=next.surroundings[side];
        if (action==SetHouseFloors) b.houseHeight=value*storeyHeight;
        else if (action==ToggleOpposite) b.oppositeHouse=!b.oppositeHouse;
        else if (action==ToggleLayoutEdge) {
            b.layoutEdge=!b.layoutEdge;
            if (b.layoutEdge) b.plotNumber=0;
        }
        else if (action==ToggleClosedEdge) b.closedEdge=!b.closedEdge;
        else if (action==ApplyMinimum) setSiteGap(next,side,requiredSetback(p,side));
        else if (action==JoinNeighbour) {
            b.houseGap=value ? 0 : 3;
            if (value && next.setbackMode==EnforceSetbacks && requiredSetback(next,side,false)>epsilon && sharedSide(next)!=(side+2)%4) {
                notify("Your minimum gap prevents a shared wall. Check Spacing.",true);
                return;
            }
            if (value) setSiteGap(next,side,0);
        } else {
            if (action==SetSolarTime) next.sun.minutes=value;
            if (action==SetStudyDay) next.sun.day=value;
            if (action==SetNorth) {next.sun.north=value;next.sun.northSet=true;}
            if (action==SetHemisphere) next.sun.latitude=copysign(next.sun.latitude,value ? -1. : 1.);
            app.light=Daylight;
        }
        updateSite(next);
        return;
    }
    Plan before=plan;
    int previousLevel=app.level;
    if (action==FaceStreet) {
        Plan fitted;
        bool arranged=designHome(plan,plan.requirements,fitted);
        fitted.entrance={};
        if (!arranged || !streetAccess(fitted)) {
            notify("Try a different land shape or leave less space outside.",true);
            return;
        }
        plan=fitted;
        app.selected=app.ideaSelected=0;
        app.replacing=false;
        if (trial) app.ideaLevel=0;
        else app.level=0;
    } else if (action==SetSurrounding) setSurrounding(p,app.siteSide,(Surrounding)value);
    else if (action==SetMainRoad) {
        p.mainRoad=(Side)value;
        p.sides[value]=Road;
    } else if (action==ShiftRoad) {
        moveRoad(p,app.drag==MoveRoad ? (Side)app.handle : p.mainRoad,(Side)value);
        app.siteSide=(Side)value;
    }
    if (action!=FaceStreet && p==before.plot) return;
    if (!trial && action!=FaceStreet) {
        Plan next=plan;
        followPlace(next);
        if (action==SetMainRoad || (app.siteSide-p.mainRoad)%2) shareWithNeighbour(next);
        if (next.plot.setbackMode!=EnforceSetbacks || validProjections(next)) plan=next;
        warnWhenBroken(plan);
    }
    if (trial) {
        if (!checkMinimum(plan.plot) || !validProjections(plan)) {plan=before;return;}
        remember(drafts,before);
        prepareLayouts();
        checkTrial();
    } else commit(before,action==FaceStreet ? PlanView{true,app.step,previousLevel} : PlanView{});
}

static void roomCamera(const Space &s) {
    app.azimuth=.39-roomTurn(s)*pi*.5;
    app.elevation=.82;
    app.modelZoom=1;
    app.modelOffset={};
}

void setDecor(Space &room,const Decor &decor) {
    if (room.decor==decor) return;
    remember(currentHistory(),walkPlan());
    if (decor.layout==Individual) room.turns=roomTurn(room);
    room.decor=decor;
    if (app.menu!=HouseIdeas) {app.kept=false;autosave();}
}

static void leaveRoom() {
    app.wall={};
    app.model=app.room.savedModel;
    app.modelView=app.room.savedView;
    app.azimuth=app.room.savedAngle;
    app.elevation=app.room.savedTilt;
    app.modelZoom=app.room.savedZoom;
    app.modelOffset=app.room.savedOffset;
    app.room={};
    app.drag=NoDrag;
    app.messageUntil=0;
    releaseModel();
    if (app.menu==HouseIdeas) prepareLayouts();
}

static void frameOpening(Point camera,int side,double center,double height,double width,double openingHeight) {
    Rect canvas=app.view.canvas;
    if (canvas.w<100 || canvas.h<100) return;
    double across=center-camera.x,depth=fmax(.1,camera.y-.11);
    double half=width*.5+.13;
    double left=atan2(across-half,depth),right=atan2(across+half,depth);
    double angle=(left+right)*.5;
    double middle=depth*cos(angle)+across*sin(angle),extent=half*fabs(sin(angle));
    double near=middle-extent,far=middle+extent;
    double head=eyeHeight-height-openingHeight*.5-.13,sill=eyeHeight-height+openingHeight*.5+.11;
    double top=head/(head<0 ? near : far),bottom=sill/(sill>0 ? near : far);
    double inset=app.touch ? 61 : 51;
    double footer=app.room.obstruction>=0 && app.room.windowSide>=0 ? 66 : 16;
    double available=fmin((canvas.w*.5-inset)/tan((right-left)*.5),(canvas.h-inset-footer)/(bottom-top));
    double focal=interiorFocalLength(canvas.w,canvas.h);
    WalkView &view=app.walk;
    view.yaw=side*pi*.5+angle;
    view.pitch=0;
    view.lens=limit(available/focal,.21,1.5);
    app.room.openingShiftY=(inset-footer-(top+bottom)*view.lens*focal)*.5/canvas.h;
}

static void faceWall(const Space &room,int side,double center,double height,double openingWidth=0,double openingHeight=0) {
    if (app.room.outside) {
        app.azimuth=(FrontSide-side)*pi*.5+.12;
        app.elevation=.2;
        app.modelZoom=1;app.modelOffset={};
    } else if (app.room.inside) {
        Rect r=room.bounds;
        Rect pt=turnBounds(r,{center,0,0,0},side);
        WalkView &view=app.walk;
        double margin=personRadius+insideWall+.035;
        Point current=localPoint(r,view.position,side);
        if (current.y<4.6) {
            double width=side%2 ? r.h : r.w,depth=side%2 ? r.w : r.h;
            double best=0;
            for (int i=0;i<=8;++i) {
                double d=fmin(7,depth-margin)-(fmin(7,depth-margin)-margin)*i/8;
                if (d<margin || d<=best) break;
                for (int j=-1;j<=10;++j) {
                    double u=j<0 ? limit(center,margin,width-margin) : margin+(width-2*margin)*j/10;
                    double score=d-.28*fabs(center-u);
                    if (score<=best) continue;
                    Rect location=turnBounds(r,{u,d,0,0},side);
                    Point p={location.x,location.y};
                    if (!clearStep(p,p)) continue;
                    view.position=p;
                    best=score;
                }
            }
        }
        double dx=pt.x-view.position.x,dy=pt.y-view.position.y;
        view.yaw=atan2(dx,-dy);
        double distance=hypot(dx,dy);
        view.pitch=atan2(height-eyeHeight,distance);
        view.lens=limit(distance/5.4,.69,1);
        app.room.openingShiftY=0;
        if ((!openingWidth || app.room.wallRoom) && app.room.windowSide>=0) {
            openingWidth=side%2 ? r.h : r.w;
            center=openingWidth*.5;
            openingHeight=9.45;
            height=openingHeight*.5;
        }
        if (openingWidth>0) frameOpening(localPoint(r,view.position,side),side,center,height,openingWidth,openingHeight);
    } else {
        app.azimuth=.19-side*pi*.5;
        app.elevation=.62;
        app.modelZoom=1;app.modelOffset={};
    }
}

static void finishOpening() {
    RoomEditor &view=app.room;
    view.windowSide=-1;
    view.wallRoom=0;
    view.sizing=false;
    view.entrance=false;
    if (view.outside) {
        view.outside=false;
        app.modelView=FloorCutaway;
        int index=findSpace(walkPlan(),view.id);
        if (index>=0) roomCamera(walkPlan().spaces[index]);
    }
}

static void selectDoorway(int room,int other) {
    const Plan &plan=walkPlan();
    int link=linkIndex(plan,room,other);
    if (link<0) return;
    if (app.room.id==other) {int swap=room;room=other;other=swap;}
    const Space &a=plan.spaces[findSpace(plan,room)],&b=plan.spaces[findSpace(plan,other)];
    Opening door=opening(plan,a,b,plan.links[link].door);
    if (a.floor!=b.floor || !door.width) return;
    if (app.room.id!=room) execute(ChooseInterior,room);
    if (app.room.id!=room) return;
    bool selected=app.wall.first==room && app.wall.second==other;
    finishOpening();
    app.room.category=ArrangementTab;
    app.room.catalogue=app.room.sizing=app.room.stylePictures=false;
    app.room.item=0;
    Rect r=a.bounds,s=b.bounds;
    app.wall={room,other,0,{fmax(r.x,s.x),fmax(r.y,s.y)},{fmin(right(r),right(s)),fmin(bottom(r),bottom(s))}};
    if (!app.room.flat) {
        Span span;
        int side=sharedWallSide(r,s,span);
        faceWall(a,side,localPoint(r,door.center,side).x,3.55,door.width,7.1);
    }
    if (!selected) app.messageUntil=0;
    app.dirty=true;
}

static bool selectWall(Point mouse) {
    Point location;
    int id=app.room.id;
    double tolerance=.19;
    if (app.room.flat) {
        location=world(mouse,app.view);
        tolerance=fmin(.36,(app.touch ? 10 : 6)/app.view.scale);
    } else {
        id=wallSurface(mouse,location);
        if (!id || (app.room.inside && id!=app.room.id)) return false;
    }
    const Plan &plan=walkPlan();
    int index=findSpace(plan,id);
    if (index<0) return false;
    const Space &room=plan.spaces[index];
    if (!enclosed(room)) return false;
    Rect r=room.bounds;
    int side=-1;
    double position=0;
    for (int i=0;i<4;++i) {
        Point p=localPoint(r,location,i);
        if (fabs(p.y)>tolerance || p.x<-epsilon || p.x>(i%2 ? r.h : r.w)+epsilon) continue;
        side=i;
        position=p.x;
        tolerance=fabs(p.y);
    }
    if (side<0) return false;
    app.drag=NoDrag;
    if (app.room.id==id && app.room.category==DecorTab && app.room.windowSide<0) {
        execute(DecorSide,side);
        return true;
    }
    int adjacent=0;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &next=plan.spaces[i];
        if (i==index || next.floor!=room.floor || !enclosed(next)) continue;
        Span span;
        if (sharedWallSide(r,next.bounds,span)==side && position>=span.start && position<=span.end) {
            adjacent=next.id;
            break;
        }
    }
    execute(PickWindow,id*4+side);
    if (app.room.id==id) app.room.wallRoom=adjacent;
    return true;
}

static void setEntrance(Plan &plan,Entrance next) {
    if (next==plan.entrance) return;
    remember(currentHistory(),plan);
    plan.entrance=next;
    if (app.menu!=HouseIdeas) {app.kept=false;autosave();}
    checkClearance();
}

static void editEntrance(Plan &plan,const Space &room,Action action,int value) {
    RoomEditor &view=app.room;
    if (room.floor || !enclosed(room)) return;
    Opening current={};
    int owner=frontEntry(plan,current);
    if (action==EditEntrance) {
        if (value<0) value=owner==room.id ? current.side : plan.plot.mainRoad;
        if (value>3) return;
        view.entrance=true;
        view.item=0;view.catalogue=view.sizing=false;
        view.windowSide=value;
        if (!view.flat) {
            bool active=owner==room.id && current.side==value;
            double center=active ? localPoint(room.bounds,current.center,value).x : (value%2 ? room.bounds.h : room.bounds.w)*.5;
            faceWall(room,value,center,3.76,active ? current.width : 0,7.52);
        }
        return;
    }
    if (!view.entrance || view.windowSide<0) return;
    Side side=(Side)view.windowSide;
    bool active=owner==room.id && current.side==side;
    Entrance next=plan.entrance;
    if (action==RestoreEntrance) next={};
    else if (action==RemoveEntrance) {
        if (!active) return;
        next={RemovedEntrance,0,FrontSide,500,0,next.style};
    } else {
        if (!active || next.mode!=PlacedEntrance) {
            next={PlacedEntrance,room.id,side,active ? entrancePosition(plan,room,current) : 500,0,next.style};
        }
        if (action==EntrancePosition) next.position=(int)limit(value,0,1000);
        if (action==EntranceWidth && active) {
            Span range=entranceSpan(plan,room,side);
            double available=range.end-range.start;
            double step=plan.metric ? 1000 : 762;
            next.width=value ? (int)round(limit(current.width*3048+value*step,6000,fmin(60000,available*3048))) : 0;
            if (value && fabs(next.width-current.width*3048)<.51) {
                notify(value<0 ? "At the minimum door width." : room.kind==Stairs ? "This door fills the landing." : "No more wall space.",true);
                return;
            }
        }
        if (action==ChooseEntrance && value>=0 && value<entranceStyleCount) next.style=(EntranceStyle)value;
        Opening door={};
        if (!placedEntrance(plan,next,door)) {
            notify(room.kind==Stairs ? "Choose a wall beside the landing with a clear path outside." :
                   "No clear path from this spot. Try another wall or position.",true);
            return;
        }
    }
    setEntrance(plan,next);
    if (action==RestoreEntrance && frontEntry(plan,current)==room.id) view.windowSide=current.side;
}

static bool fitsOpening(double value,double low,double high) {
    if (value>=low-epsilon && value<=high+epsilon) return true;
    char a[32],b[32],text[112];
    shortDistance(a,sizeof(a),low,walkPlan().metric);
    shortDistance(b,sizeof(b),high,walkPlan().metric);
    snprintf(text,sizeof(text),"Choose a size from %s to %s.",a,b);
    notify(text,true);
    return false;
}

static bool sizeWindow(Space &room,const WindowOpening &window,Field field,double value,bool step) {
    if (!window.width) return false;
    double height=window.head-window.sill;
    double low=field==OpeningWidth ? mm(450) : field==WindowHeight ? mm(300) : window.minimumSill;
    double high=field==OpeningWidth ? window.available : mm(2700)-(field==WindowHeight ? window.sill : height);
    if (step) {
        double current=field==OpeningWidth ? window.width : field==WindowHeight ? height : window.sill;
        value=limit(current+value,low,high);
        if (fabs(value-current)<mm(.5)) {
            notify(field==OpeningWidth ? "The window is at its width limit." : "At the height limit. Adjust the other size.",true);
            return false;
        }
    } else if (!fitsOpening(value,low,high)) return false;
    Decor next=room.decor;
    WindowChoice &choice=next.windows[app.room.windowSide];
    if (field==OpeningWidth) choice.width=(unsigned short)round(value*304.8);
    else {
        choice.sill=(unsigned short)round((field==WindowSill ? value : window.sill)*304.8);
        choice.height=(unsigned short)round((field==WindowHeight ? value : height)*304.8);
    }
    setDecor(room,next);
    return true;
}

static bool setOpeningSize(Field field,double feet) {
    Plan &plan=app.menu==HouseIdeas ? proposedHome : app.plan;
    if (app.wall.first) {
        int index=linkIndex(plan,app.wall.first,app.wall.second);
        if (index<0 || field!=OpeningWidth) return false;
        const Space &a=plan.spaces[findSpace(plan,app.wall.first)],&b=plan.spaces[findSpace(plan,app.wall.second)];
        DoorChoice next=plan.links[index].door;
        Opening door=opening(plan,a,b,next);
        if (!door.width) return false;
        double span=door.vertical ? app.wall.end.y-app.wall.start.y : app.wall.end.x-app.wall.start.x;
        if (!fitsOpening(feet,mm(600),fmin(mm(4000),span-.4))) return false;
        next.width=(unsigned short)round(feet*3048);
        Opening revised=opening(plan,a,b,next);
        if (fabs(revised.width-feet)>mm(.06)) {
            notify("This width does not fit on the landing.",true);
            return false;
        }
        if (next==plan.links[index].door) return true;
        Plan before=plan;
        plan.links[index].door=next;
        updateDoor(plan,before,index);
        return true;
    }
    int index=findSpace(plan,app.room.id);
    if (index<0 || app.room.windowSide<0) return false;
    Space &room=plan.spaces[index];
    if (!app.room.entrance) {
        RoomWall walls[4];
        roomWindows(plan,room,walls);
        return sizeWindow(room,walls[app.room.windowSide].window,field,feet,false);
    }
    Opening door={};
    if (field!=OpeningWidth || frontEntry(plan,door)!=room.id || door.side!=app.room.windowSide) return false;
    Span span=entranceSpan(plan,room,door.side);
    if (!fitsOpening(feet,mm(600),fmin(mm(6000),span.end-span.start))) return false;
    Entrance next={PlacedEntrance,room.id,door.side,entrancePosition(plan,room,door),(int)round(feet*3048),plan.entrance.style};
    if (!placedEntrance(plan,next,door)) {
        notify("No clear path at this width. Try another position.",true);
        return false;
    }
    setEntrance(plan,next);
    return true;
}

static void editWindow(Space &room,Action action,int value) {
    RoomEditor &view=app.room;
    if (!enclosed(room)) return;
    if (action==EditWindows && view.windowSide>=0) {finishOpening();return;}
    if (action==ShowOpeningSize) {view.sizing=!view.sizing;return;}
    RoomWall walls[4];
    roomWindows(walkPlan(),room,walls);
    if (action==EditWindows || action==WindowSide) {
        int side=value;
        if (action==EditWindows) {
            double angle=view.inside ? app.walk.yaw : -app.azimuth;
            double best=-10;
            for (int i=0;i<4;++i) {
                double score=cos(angle-i*pi*.5)+(walls[i].window.available ? 3 : 0);
                if (score>best) {best=score;side=i;}
            }
            Opening entry={};
            if (!view.inside && !room.floor && frontEntry(walkPlan(),entry)==room.id && walls[entry.side].window.available) side=entry.side;
        }
        if (side<0 || side>3) return;
        view.item=0;view.catalogue=view.entrance=view.sizing=false;view.windowSide=side;
        if (!view.flat) {
            const WindowOpening &window=walls[side].window;
            double center=window.width ? window.start+window.width*.5 : (side%2 ? room.bounds.h : room.bounds.w)*.5;
            faceWall(room,side,center,window.width ? (window.sill+window.head)*.5 : eyeHeight,
                     window.width,window.head-window.sill);
        }
        return;
    }
    int side=view.windowSide;
    if (side<0) return;
    WindowOpening window=walls[side].window;
    if (!window.available && action!=ChooseWindow) return;
    if (action==WindowWidth || action==AdjustWindowHeight || action==AdjustWindowSill) {
        Field field=action==WindowWidth ? OpeningWidth : action==AdjustWindowHeight ? WindowHeight : WindowSill;
        double step=action==WindowWidth ? (walkPlan().metric ? 150 : 152.4) : (walkPlan().metric ? 50 : 50.8);
        sizeWindow(room,window,field,mm(step*value),true);
        return;
    }
    Decor next=room.decor;
    WindowChoice &item=next.windows[side];
    if (action==ChooseWindow && value>=0 && value<windowTypeCount) {
        if (value==AutoWindow) item={};
        else {item.type=(WindowType)value;item.width=item.sill=item.height=0;}
    } else if (action==ChooseCover && value>=0 && value<windowCoverCount) item.cover=(WindowCover)value;
    else if (action==WindowPosition && value>=0 && value<=100) {
        item.position=(unsigned char)value;
        item.offset=0;
    }
    else return;
    setDecor(room,next);
}

static void refitInsideOpening() {
    RoomEditor &view=app.room;
    if (!view.inside || app.walk.active || (!app.wall.first && view.windowSide<0)) return;
    Plan &plan=app.menu==HouseIdeas ? proposedHome : app.plan;
    int index=findSpace(plan,view.id);
    if (index<0) return;
    Space &room=plan.spaces[index];
    if (app.wall.first) selectDoorway(room.id,app.wall.second);
    else {
        bool sizing=view.sizing;
        if (view.entrance) editEntrance(plan,room,EditEntrance,view.windowSide);
        else editWindow(room,WindowSide,view.windowSide);
        view.sizing=sizing;
    }
}

static void faceDecor(const Space &room,bool ceiling=false) {
    RoomEditor &view=app.room;
    if (ceiling && !view.inside && positionInRoom(room)) {
        view.inside=true;
        view.flat=false;
    }
    if (view.flat) return;
    int side=view.decorSide;
    if (!view.inside) {faceWall(room,side,0,0);return;}
    Rect r=room.bounds;
    if (!ceiling) {
        Span art=artSpace(walkPlan(),room,side);
        double center=art.end ? (art.start+art.end)*.5 : (side%2 ? r.h : r.w)*.5;
        faceWall(room,side,center,mm(1660));
        return;
    }
    double dx=midX(r)-app.walk.position.x,dy=midY(r)-app.walk.position.y;
    app.walk.yaw=atan2(dx,-dy);
    app.walk.pitch=limit(atan2(7.73-eyeHeight,hypot(dx,dy)),0,1.25);
}

static void roomAction(Action action,int value) {
    bool trial=app.menu==HouseIdeas;
    Plan &plan=trial ? proposedHome : app.plan;
    int &selected=trial ? app.ideaSelected : app.selected;
    int &level=trial ? app.ideaLevel : app.level;
    RoomEditor &view=app.room;
    app.dirty=true;
    if (action==EditEntrance || action==WindowSide || action==Undo || action==Redo) view.wallRoom=0;
    app.messageUntil=0;
    app.floorSample=app.homeSample={};
    Configuration proposal=view.proposal;
    view.proposal=Automatic;
    if (action==PickDoorway) {selectDoorway(view.id,value);return;}
    if (action==AddDoorway || (app.wall.first && action==ToggleDoor)) {
        bool add=action==AddDoorway;
        int other=add ? value : app.wall.second;
        int first=findSpace(plan,view.id),second=findSpace(plan,other);
        if (first<0 || second<0 || linked(plan,view.id,other)==add) return;
        const Space &a=plan.spaces[first],&b=plan.spaces[second];
        Span span;
        int side=sharedWallSide(a.bounds,b.bounds,span);
        bool inside=enclosed(a) && enclosed(b);
        Plan before=plan;
        if (!editWall(plan,ToggleDoor,view.id,other)) return;
        if (trial) saveTrialEdit(before);
        else commit(before);
        checkClearance();
        app.wall={};
        if (add) selectDoorway(view.id,other);
        else if (inside) {view.windowSide=side;view.wallRoom=other;}
        return;
    }
    if (app.wall.first) {
        if (action==DoorPosition || action==DoorWidth || action==DoorForm) {adjustDoor(action,value);return;}
        if (action==Cancel || action==Dismiss) {app.wall={};return;}
        if (action!=ZoomIn && action!=ZoomOut && action!=TurnModel && action!=Fit &&
            action!=RoomModel && action!=RoomPlan && action!=RoomInside) app.wall={};
    }
    if (app.drag==MoveFurniture) {
        releaseFurniture(true);
        if (action==Cancel) return;
    }
    if (action==EditWindows || action==RoomCategory || action==NextRoom || action==ChooseInterior ||
        action==DeselectFurniture || action==AddFurniture || action==SwapFurniture || action==RemoveFurniture) view.sizing=false;
    if (action==ChooseInterior && !view.id) {
        int index=findSpace(plan,value);
        if (index<0) return;
        level=plan.spaces[index].floor;
        selected=value;
        app.trialLand=app.ideaSwap=app.anchored=app.dividing=app.replacing=app.addingRoom=app.sitePanel=false;
        action=FurnishRoom;
    }
    if (action==FurnishRoom && !view.id) {
        int index=findSpace(plan,selected);
        if (index<0 || plan.spaces[index].kind==Cutout) return;
        view={selected,0,false,app.azimuth,app.elevation,app.modelZoom,app.modelOffset,app.modelView};
        view.savedModel=app.model;
        app.wall={};
        app.model=true;
        app.modelView=FloorCutaway;
        app.drag=NoDrag;
        roomCamera(plan.spaces[index]);
        return;
    }
    if (action==Cancel && view.windowSide<0 && (view.category==StyleTab || view.category==DecorTab) && !view.item && !view.catalogue) {
        view.category=ArrangementTab;
        return;
    }
    if (action==Cancel && view.windowSide>=0) {finishOpening();return;}
    if (action==Cancel && view.catalogue) {view.catalogue=false;return;}
    if (action==Cancel && view.sizing) {view.sizing=false;return;}
    if (action==Cancel && view.item) {view.item=0;return;}
    if (action==LeaveRoom || action==Cancel || action==EnterWalk) {
        bool resume=view.resume;
        bool walk=action==EnterWalk || resume;
        int index=findSpace(plan,view.id);
        bool placed=walk && index>=0 && positionInRoom(plan.spaces[index]);
        if (action==EnterWalk && !placed) return;
        if (resume || !walk) leaveRoom();
        if (placed) {
            app.walk.active=true;
            if (!resume) app.walk.map=true;
            app.mouse={-1,-1};
        } else app.walk={};
        return;
    }
    if (action==Undo || action==Redo) {
        view.stylePictures=false;
        int resizing=view.sizing ? view.item : 0;
        Article prior=articleCount;
        if (resizing) {
            int source=findSpace(plan,view.id);
            if (source>=0) {
                Fittings items=roomFittings(plan,plan.spaces[source]);
                if (resizing<=items.count) prior=items.pieces[resizing-1].article;
            }
        }
        view.item=0;
        view.sizing=view.catalogue=false;
        if (trial) recall(drafts,plan,action==Redo);
        else restore(action==Redo);
        if (trial) {
            app.options=plan.requirements;
            app.ideaValid=plan.floors>0;
            if (level>=plan.floors) level=0;
        }
        int index=findSpace(plan,view.id);
        if (index<0) {
            selected=0;app.replacing=false;
            leaveRoom();return;
        }
        if (prior!=articleCount) {
            Fittings items=roomFittings(plan,plan.spaces[index]);
            if (resizing<=items.count && items.pieces[resizing-1].article==prior) {
                view.item=resizing;
                view.sizing=true;
            }
        }
        selected=view.id;
        level=plan.spaces[index].floor;
        app.model=true;
        if (trial) app.replacing=true;
        return;
    }
    int index=findSpace(plan,view.id);
    if (index<0) {leaveRoom();return;}
    if (action==NextRoom || action==ChooseInterior) {
        int j=index;
        if (action==ChooseInterior) j=findSpace(plan,value);
        else {
            for (int i=1;i<plan.spaces.count;++i) {
                int candidate=(index+i*value+plan.spaces.count)%plan.spaces.count;
                const Space &next=plan.spaces[candidate];
                if (next.floor==level && next.kind!=Cutout) {j=candidate;break;}
            }
        }
        if (j<0 || j==index) return;
        const Space &next=plan.spaces[j];
        view.id=selected=next.id;
        level=next.floor;
        finishOpening();
        if (view.category==StyleTab && enclosed(next)) {
            view.initialStyle=roomStyle(next.decor);
            for (int i=0;i<4;++i) view.initialWalls[i]=next.decor.finishes[i];
            view.stylePictures=false;
        } else view.category=ArrangementTab;
        view.item=0;
        view.catalogue=false;
        roomCamera(next);
        return;
    }
    Space &s=plan.spaces[index];
    if (action>=EditEntrance && action<=RestoreEntrance) {
        view.stylePictures=false;
        if (view.category==DecorTab) view.category=ArrangementTab;
        editEntrance(plan,s,action,value);
        return;
    }
    if (action>=EditWindows && action<=ShowOpeningSize) {
        if (view.wallRoom && action!=EditWindows && action!=WindowSide) return;
        view.stylePictures=false;
        if (view.category==DecorTab) view.category=ArrangementTab;
        editWindow(s,action,value);
        return;
    }
    if (s.kind==Stairs && action==Rotate) return;
    if (action==EditField && (value==ItemWidth || value==ItemDepth)) {edit((Field)value);return;}
    if (action>=AddFurniture && action<=AdjustItemSize) {
        editFurniture(s,action,value);
        return;
    }
    if (action==ClearDoorway) {
        view.stylePictures=false;
        Plan before=plan;
        if (!clearDoorway(plan,index)) {
            notify("No clear spot. Try a different layout or more space.",true);
            return;
        }
        remember(currentHistory(),before);
        if (!trial) {app.kept=false;autosave();}
        if (roomTurn(s)!=roomTurn(before.spaces[index])) roomCamera(s);
        notify("Doorway cleared. Undo restores the arrangement.");
        return;
    }
    if (action==RoomInside) {
        if (positionInRoom(s)) {
            view.inside=true;view.flat=view.outside=false;
            app.modelView=FloorCutaway;
            if (view.category==DecorTab) faceDecor(s);
            refitInsideOpening();
        }
        return;
    }
    if (action==RoomPlan || action==RoomModel || action==RoomOutside) {
        view.inside=false;
        view.flat=action==RoomPlan;
        view.outside=action==RoomOutside;
        app.modelView=view.outside ? HouseExterior : FloorCutaway;
        app.modelZoom=1;app.modelOffset={};
        if (!view.flat && app.wall.first) selectDoorway(s.id,app.wall.second);
        else if (!view.flat && view.entrance) editEntrance(plan,s,EditEntrance,view.windowSide);
        else if (!view.flat && view.windowSide>=0) editWindow(s,WindowSide,view.windowSide);
        if (view.category==DecorTab) faceDecor(s);
        return;
    }
    if (action==RoomCategory) {
        if (view.windowSide>=0) finishOpening();
        if (value==DecorTab) {
            if (!enclosed(s)) return;
            view.item=0;
            RoomWall walls[4];
            Opening entry={};
            bool front=!s.floor && frontEntry(plan,entry)==s.id;
            roomWalls(plan,s,front ? &entry : nullptr,walls,true);
            double best=-20;
            double angle=view.inside ? app.walk.yaw : -app.azimuth;
            for (int i=0;i<4;++i) {
                Span area=artSpace(plan,s,i,walls[i]);
                double score=(s.decor.art[i]!=BareWall ? 6 : 0)+fmin(area.end-area.start,4)+cos(angle-i*pi*.5);
                if (score>best) {best=score;view.decorSide=i;}
            }
            faceDecor(s);
        }
        if (value==StyleTab) {
            if (!enclosed(s)) return;
            view.initialStyle=roomStyle(s.decor);
            for (int i=0;i<4;++i) view.initialWalls[i]=s.decor.finishes[i];
            view.stylePictures=false;
        }
        view.category=value;
        view.catalogue=false;
        if (!hasFittings(s.kind) || value<FittingTab || value==StyleTab) view.item=0;
        return;
    }
    if (action>=DecorSide && action<=SetLighting && view.category==DecorTab) {
        Decor decor=s.decor;
        int side=view.decorSide;
        if (action==DecorSide && value>=0 && value<4) view.decorSide=value;
        else if (action==ChooseWallFinish && value>=0 && value<wallFinishCount) decor.finishes[side]=(WallFinish)value;
        else if (action==ChooseWallArt && value>=0 && value<wallArtCount) {
            if (value!=BareWall && !artSpace(plan,s,side).end) {
                notify("No clear wall here. Choose a different side.",true);
                return;
            }
            decor.art[side]=(WallArt)value;
        } else if (action==ChooseLamp && value>=0 && value<ceilingLampCount) decor.lamp=(CeilingLamp)value;
        else if (action==SetLighting && value>=0 && value<lightSettingCount) decor.lighting=(LightSetting)value;
        else return;
        setDecor(s,decor);
        if (action!=SetLighting) faceDecor(s,action==ChooseLamp);
        return;
    }
    if (action==ChooseRoomStyle || action==RestoreRoomStyle) {
        if (!enclosed(s) || value<0 || value>=paletteCount) return;
        Decor decor=s.decor;
        applyStyle(decor,s.kind,action==RestoreRoomStyle ? view.initialStyle : styleChoice(s.kind,(Palette)value));
        if (action==RestoreRoomStyle) for (int i=0;i<4;++i) decor.finishes[i]=view.initialWalls[i];
        setDecor(s,decor);
        return;
    }
    if (action==MatchRoomStyle) {
        InteriorStyle style=roomStyle(s.decor);
        int changed=0;
        for (int i=0;i<plan.spaces.count;++i) {
            Space &other=plan.spaces[i];
            if (other.id==s.id || other.kind!=s.kind) continue;
            Decor decor=other.decor;
            applyStyle(decor,s.kind,style);
            if (decor==other.decor) continue;
            if (!changed) remember(currentHistory(),plan);
            other.decor=decor;
            ++changed;
        }
        if (changed && !trial) {app.kept=false;autosave();}
        if (!changed) notify("The finishes already match.");
        else {
            char result[96];
            snprintf(result,sizeof(result),"Updated %d other %s. Undo to restore.",changed,changed==1 ? "room" : "rooms");
            notify(result);
        }
        return;
    }
    if (view.category==StyleTab && (action==Rotate || action==ResetFittings)) view.stylePictures=false;
    if (action==Fit && app.wall.first && !view.flat) {selectDoorway(view.id,app.wall.second);return;}
    if (action==Fit && view.windowSide>=0 && !view.flat) {
        if (view.entrance) editEntrance(plan,s,EditEntrance,view.windowSide);
        else editWindow(s,WindowSide,view.windowSide);
        return;
    }
    if (view.inside && action==Fit) {positionInRoom(s,true);return;}
    if (view.inside && action==TurnModel) {app.walk.yaw+=value*pi*.25;return;}
    if (action==Fit) {roomCamera(s);return;}
    if (action==TurnModel) {app.azimuth+=value*pi*.25;return;}
    if (action==ZoomIn || action==ZoomOut) {
        zoomAt({midX(app.view.canvas),midY(app.view.canvas)},action==ZoomIn ? 1.2 : 1./1.2);
        return;
    }
    if (action==EnlargeRoom && proposal!=Automatic && view.expansion.w>0) {
        Plan before=plan;
        if (!editBounds(plan,before,index,view.expansion,true)) return;
        s.decor.layout=proposal;
        s.decor.count=0;
        view.item=0;
        orientFurniture(plan,s.floor,s.id);
        keepKitchenAccess(plan,before);
        roomCamera(s);
        if (trial) saveTrialEdit(before);
        else commit(before);
        notify("Moved the walls to fit. Undo restores the previous size.");
        return;
    }
    Decor style=s.decor;
    if (action==ResetFittings && hasFittings(s.kind)) {
        style.count=0;
        view.item=0;
    } else if (action==ChooseConfiguration && value>=0 && value<configurationCount && configurationFor(s.kind,(Configuration)value)) {
        if (!configurationFits((Configuration)value,s.bounds)) {
            const Choice &choice=configurationChoice((Configuration)value);
            view.expansion=roomExpansion(plan,index,choice.configuration);
            if (view.expansion.w) view.proposal=choice.configuration;
            char text[154],size[64];
            if (view.expansion.w) {
                sizeText(size,sizeof(size),view.expansion.w,view.expansion.h);
                snprintf(text,sizeof(text),"Fit %s at %s?",choice.name,size);
            } else {
                double step=plan.metric ? mm(10) : 1/96.;
                sizeText(size,sizeof(size),ceil(choice.width/step-epsilon)*step,ceil(choice.depth/step-epsilon)*step);
                snprintf(text,sizeof(text),"%s needs %s",choice.name,size);
            }
            notify(text,true);
            return;
        }
        style.layout=(Configuration)value;
        style.count=0;
    } else if (action==ChooseToilet && s.kind==Bath && value>=0 && value<toiletCount) style.toilet=(Toilet)value;
    else if (action==ChoosePalette && value>=0 && value<paletteCount) style.palette=(Palette)value;
    else if (action==ChooseFlooring && value>=0 && value<flooringCount) style.floor=(Flooring)value;
    else if (action==ChoosePaint && value>=0 && value<paintCount) style.paint=(Paint)value;
    else if (action==ChooseFront && value>=0 && value<frontCount) style.front=(CabinetFront)value;
    else if (action==ChooseWorktop && value>=0 && value<surfaceCount) style.worktop=(WorkSurface)value;
    else if (action==ChooseTile && value>=0 && value<tileCount) style.tile=(WallTile)value;
    else if (action==ChooseMetal && value>=0 && value<metalCount) style.metal=(Hardware)value;
    else if (action==ChooseBasin && s.kind==Bath && value>=0 && value<basinCount) style.basin=(BasinType)value;
    else if (action==ChooseMirror && s.kind==Bath && value>=0 && value<mirrorCount) style.mirror=(MirrorShape)value;
    else if (action==ChooseCooktop && s.kind==Kitchen && value>=0 && value<cooktopCount) style.cooktop=(Cooktop)value;
    else if (action==ChooseSinkSide && s.kind==Kitchen) style.sinkRight=value!=0;
    else if (action==ChooseSink && s.kind==Kitchen && value>=0 && value<sinkTypeCount) style.sink=(SinkType)value;
    else if (action==ChooseStorage && s.kind==Kitchen && value>=0 && value<storageCount) style.storage=(WallStorage)value;
    else if (action==ChooseOven && s.kind==Kitchen) style.oven=value!=0;
    else if (action==ChooseFridge && s.kind==Kitchen && value>=0 && value<fridgeFinishCount) style.fridge=(FridgeFinish)value;
    else if (action==ChooseShower && s.kind==Bath && value>=0 && value<showerTypeCount) style.shower=(ShowerType)value;
    else if (action==ChooseTub && s.kind==Bath) style.ovalTub=value!=0;
    else if (action==ChooseSpray && s.kind==Bath) style.rinseSpray=value!=0;
    else if (action!=Rotate) return;
    if (action!=Rotate && s.decor==style) return;
    if (action==ChooseToilet && style.count) {
        Space candidate=s;
        candidate.decor=style;
        if (!furnitureFits(walkPlan(),candidate)) {
            notify("Move the toilet to make space for this type.",true);
            return;
        }
    }
    if (action==Rotate && (s.decor.layout==Individual || s.decor.count)) {
        Space turned=s;
        turnFurniture(turned);
        if (!furnitureFits(walkPlan(),turned)) {
            turned.turns=(s.turns+2)%4;
            if (!furnitureFits(walkPlan(),turned)) {notify("Move the pieces apart before turning the room.",true);return;}
        }
        remember(currentHistory(),plan);
        s.turns=turned.turns;
        if (!trial) {app.kept=false;autosave();}
        return;
    }
    remember(currentHistory(),plan);
    int previous=roomTurn(s);
    s.decor=style;
    if (action==Rotate && s.kind==Parking) turnRoom(plan,index);
    else if (action==Rotate) turnFurniture(s);
    if (action==ChooseConfiguration) view.item=0;
    if (action==ChooseConfiguration || action==ChooseToilet || action==ResetFittings) {
        orientFurniture(plan,s.floor,s.id);
        if (previous!=roomTurn(s)) roomCamera(s);
    }
    if (!view.flat && action==ChooseShower) {
        RoomWall walls[4];
        Opening entry={};
        bool front=!s.floor && frontEntry(plan,entry)==s.id;
        roomWalls(plan,s,front ? &entry : nullptr,walls,true);
        int side=0;
        while (side<4 && !walls[side].shower) ++side;
        if (side==4) notify("No clear wall for the shower. Move a fitting or a window.",true);
        else {
            faceWall(s,side,walls[side].shower,5.25);
            if (view.inside) {
                Rect canvas=app.view.canvas;
                Point camera=localPoint(s.bounds,app.walk.position,side);
                double x=camera.x-walls[side].shower;
                double top=atan2(7.24-eyeHeight,hypot(x,fmax(.1,camera.y-1.87)));
                double bottom=atan2(2.19-eyeHeight,hypot(x,camera.y-.46));
                double gap=fmin(.3,(app.touch ? 56 : 46)/canvas.h);
                app.walk.pitch=(top+bottom)*.5+gap*.86;
                double field=interiorFocalLength(canvas.w,canvas.h);
                app.walk.lens=limit((.485-gap)*canvas.h/(field*tan(fmax(.1,top-app.walk.pitch))),.48,1);
            }
        }
    } else if (!view.flat && (action==ChooseMirror || action==ChooseBasin || action==ChooseToilet ||
                       action==ChooseFront || action==ChooseCooktop || action==ChooseSinkSide ||
                       (action>=ChooseSink && action<=ChooseSpray))) {
        Article chosen=action==ChooseToilet || action==ChooseSpray ? ToiletBowl : action==ChooseFridge ? Refrigerator :
                       action==ChooseTub ? BathBody : s.kind==Kitchen ? KitchenUnit : Basin;
        Fittings set=roomFittings(plan,s);
        for (int i=0;i<set.count;++i) {
            const Fitting &piece=set.pieces[i];
            if (piece.article!=chosen) continue;
            if (view.inside) {
                Rect local=piece.bounds;
                bool cooker=action==ChooseOven || action==ChooseCooktop;
                if (chosen==KitchenUnit && (cooker || action==ChooseSink || action==ChooseSinkSide)) {
                    Worktop work=appliances(set.layout,local.w,style);
                    Rect part=cooker ? work.hob : work.sink;
                    local.x+=part.x;
                    local.y+=part.y;
                    local.w=part.w;
                    local.h=part.h;
                }
                Rect target=turnBounds(s.bounds,local,roomTurn(s));
                double dx=midX(target)-app.walk.position.x,dy=midY(target)-app.walk.position.y;
                double z=chosen==ToiletBowl || chosen==BathBody ? 1.75 :
                         action==ChooseOven ? 1.7 : action==ChooseStorage ? 5.8 : 3.3;
                double distance=hypot(dx,dy);
                if (distance>.45) {
                    app.walk.yaw=atan2(dx,-dy);
                    app.walk.pitch=limit(atan2(z-eyeHeight,distance),-1.13,.93);
                }
                break;
            }
            int facing=(roomTurn(s)+set.pieces[i].turn)%4;
            if (cos(app.azimuth+facing*pi*.5)<.58) {
                roomCamera(s);
                app.azimuth=.39-facing*pi*.5;
            }
            break;
        }
    }
    if (!trial) {app.kept=false;autosave();}
}

static void extendBuilding(Action action) {
    bool trial=app.menu==HouseIdeas;
    Plan &plan=trial ? proposedHome : app.plan;
    int &level=trial ? app.ideaLevel : app.level;
    PlanView previous={true,app.step,level};
    Plan before=plan;
    int terrace=0;
    int roof=roofFloor(plan),added=roof<0 ? plan.floors : roof;
    if (action==RoofTerrace) {
        if (roof>=0) {
            if (trial) app.ideaLevel=roof;
            else {app.step=Rooms;execute(ChangeFloor,roof);}
            return;
        }
        const char *reason;
        terrace=addRoofTerrace(plan,&reason);
        if (!terrace) {
            notify(reason,true);
            return;
        }
    } else {
        if (!addStorey(plan,action==CopyFloor && level!=roof ? level : added-1,action==CopyFloor)) {
            notify("Cannot add another floor to this plan.",true);
            return;
        }
        int lower=added-1;
        if (stairConnection(plan,lower))
            notify(roof>=0 ? action==CopyFloor ? "Floor copied. It sits below the roof." : "New floor added below the roof." :
                   action==CopyFloor ? "Floor copied to the top. Stairs connected." : "New floor added. Stairs line up with the floor below.");
        else {
            bool occupied=false;
            for (int i=0;i<plan.spaces.count;++i) if (plan.spaces[i].floor==lower) {occupied=true;break;}
            if (occupied && alignStairs(plan,lower)) notify("Added stairs on both floors. Your other spaces stayed in place.");
            else if (occupied) notify("No clear space for stairs. Leave room on the floor below.",true);
        }
    }
    level=added;
    app.roof={};
    app.wall={};
    app.scroll=0;app.placing=kindCount;
    app.linkSource=app.swapSource=0;
    app.anchored=app.replacing=app.drawing=app.dividing=app.hand=app.addingRoom=false;
    if (app.model) setModelView(FloorCutaway);
    if (trial) {
        app.ideaSelected=terrace;
        app.ideaSwap=app.trialLand=false;
        app.ideaZoom=1;app.ideaOffset={};
        saveTrialEdit(before,true,previous);
    } else {
        app.selected=0;
        app.step=Rooms;app.zoom=1;app.offset={};
        plan.mode=Manual;
        commit(before,previous);
    }
    if (terrace) notify("Roof added, with stairs up to it.");
}

static bool changeStairFlight(Action action,int value) {
    bool trial=app.menu==HouseIdeas;
    Plan &plan=trial ? proposedHome : app.plan;
    int id=app.room.id ? app.room.id : trial ? app.ideaSelected : app.selected;
    int index=findSpace(plan,id);
    if (index<0 || plan.spaces[index].kind!=Stairs) return false;
    const Space &original=plan.spaces[index];
    int prior=roomTurn(original);
    int turn=action==ChooseStairForm ? prior : action==TurnStairs ? value : (prior+1)%4;
    if (turn<0 || turn>3) return true;
    StairRun run=stairRun(plan,original);
    StairForm form=action==ChooseStairForm ? (StairForm)value : run.folded ? (run.rightFirst ? RightFlight : LeftFlight) : StraightStair;
    if (form<StraightStair || form>RightFlight) return true;
    Plan before=plan;
    Rect r=original.bounds;
    bool across=(turn%2)!=(prior%2);
    bool reshape=across || run.folded!=(form!=StraightStair) || run.tread<mm(250)-epsilon || run.flight<mm(750);
    Rect target=r;
    if (reshape) {
        Rect size=stairFootprint(plan,original,turn,form);
        Rect site=layout(plan.plot);
        target={limit(midX(r)-size.w*.5,site.x,right(site)-size.w),limit(midY(r)-size.h*.5,site.y,bottom(site)-size.h),size.w,size.h};
        if (fabs(r.x-site.x)<epsilon || (turn%2 && r.x-site.x<3)) target.x=site.x;
        if (fabs(r.y-site.y)<epsilon || (turn%2 && r.y-site.y<3)) target.y=site.y;
        if (right(site)-right(r)<2) target.x=right(site)-size.w;
        if (bottom(site)-bottom(r)<2) target.y=bottom(site)-size.h;
    }
    int first=index;
    while (true) {
        int below=linkedFlight(plan,plan.spaces[first],-1);
        if (below<0) break;
        first=below;
    }
    Records<int,4> flights;
    bool obstructed=false;
    for (int i=first;i>=0;i=linkedFlight(plan,plan.spaces[i],1)) {
        flights.append()=i;
        Space &s=plan.spaces[i];
        s.turns=turn;
        s.stair=form;
        if (!fits(plan,s.floor,target,s.id)) obstructed=true;
    }
    if (obstructed) {
        Plan adjusted=plan;
        bool fitted=fitStairOpening(adjusted,index,target);
        if (!fitted) {
            Rect site=layout(plan.plot);
            int col=(int)limit(round(3*(midX(r)-site.x)/site.w-.5),0,2);
            int row=(int)limit(round(3*(midY(r)-site.y)/site.h-.5),0,2);
            adjusted=plan;
            fitted=fitStairOpening(adjusted,index,stairPosition(plan.plot,target,row*3+col));
        }
        if (fitted) {
            if (!trial) {
                proposedHome=adjusted;
                plan=before;
                previewStairChanges(id);
                return true;
            }
            plan=adjusted;
        } else {
            plan=before;
            notify("This flight needs more space. Move the stairs or change the setbacks.",true);
            return true;
        }
    } else if (!sameBounds(target,r)) {
        for (int i=0;i<flights.count;++i) plan.spaces[flights[i]].bounds=target;
        updateConnections(plan);
        for (int i=0;i<flights.count;++i) connectNearest(plan,plan.spaces[flights[i]].id);
    }
    app.wall={};
    app.floorSample=app.homeSample={};
    if (app.room.id) {
        finishOpening();
        app.room.inside=false;
        app.room.category=ArrangementTab;
    }
    if (trial) saveTrialEdit(before);
    else if (!samePlan(plan,before)) {plan.mode=Manual;commit(before);}
    StairRun changed=stairRun(plan,plan.spaces[index]);
    if (changed.tread<mm(250)-epsilon) notify("Short treads. Lengthen the flight or use Check steps.",true);
    else if (changed.flight<mm(750)) notify("Narrow flight. Increase the stair width.",true);
    else if (flights.count>1) notify("Changed the stairs on all connected floors.");
    else app.dirty=true;
    return true;
}

static void changeConstruction(int value) {
    Plan before=app.plan;
    Appearance &a=app.plan.appearance;
    int sign=value<0 ? -1 : 1;
    switch (abs(value)) {
        case 0: a.exteriorMM=230;a.partitionMM=115;a.columnMM=300;a.bayMM=3600;break;
        case 1: a.exteriorMM=(int)limit(a.exteriorMM+10*sign,100,450);break;
        case 2: a.partitionMM=(int)limit(a.partitionMM+5*sign,65,300);break;
        case 3: a.columnMM=(int)limit(a.columnMM+25*sign,150,750);break;
        case 4: a.bayMM=(int)limit(a.bayMM+100*sign,2000,8000);break;
    }
    if (a==before.appearance) return;
    commit(before);
    app.dirty=true;
}

static bool houseOnly(Action action) {
    switch (action) {
        case OpenSpaceTab: case NewFloor: case CopyFloor: case DeleteFloor: case RoofTerrace: case AddStairs:
        case HouseIdeas: case StartHome: case FitToPlot: case Arrange: case BalconyPanel: case BrowsePlaces: case StartOver:
        case ShowExterior: case ShowStreet: case ToggleLevels: case ToggleWalls:
            return true;
        default: return action>=EditRoads && action<=ChooseSunView && action!=SetNorth;
    }
}

static bool outdoorFloor() {
    const Plan &home=walkPlan();
    int level=app.menu==HouseIdeas ? app.ideaLevel : app.level;
    bool indoors=false;
    for (int i=0;i<home.spaces.count;++i) {
        const Space &s=home.spaces[i];
        if (!enclosed(s) || s.kind==Stairs || s.kind==Passage) continue;
        if (s.floor==level) return false;
        indoors=true;
    }
    return indoors;
}

void execute(Action action, int value) {
    if (houseOnly(action) && flat(app.plan.plot)) return;
    if (app.drag==TurnNorth || app.drag==ScalePerson) return;
    if (action!=BalconySide && action!=BalconyDepth && action!=AddBalcony && action!=ZoomIn &&
        action!=ZoomOut && action!=Fit) app.balconyRoom=0;
    if (app.northOpen && action==EditField && value==TrueNorth) {edit(TrueNorth);return;}
    app.northOpen=false;
    if (action==Fit || action==ShowModel || action==ShowPlan || action==ChangeFloor || action==PreviewFloor || action==SelectPlan)
        app.holdFrame=false;
    if (action==SpacesTab || action==PickSpace || action==NewFloor || action==CopyFloor || action==ChangeFloor ||
        action==RoofTerrace || action==UseHome || action==SelectPlan || action==BlankPlan || action==BlankFlat) app.floorActions=false;
    if (action==SaveCopy) {saveVersion();return;}
    if (app.drag==MoveOpening || app.drag==MoveDoor || app.drag==PullWall) {
        if (action==Cancel) cancelEdit();
        return;
    }
    if (app.ruler.active || action==Measure) {measureAction(action);return;}
    if (action==EditField && value>=OpeningWidth && value<=WindowSill) {edit((Field)value);return;}
    if (action==PickWindow || action==PickEntrance) {
        int room=value/4,side=value%4;
        int index=findSpace(walkPlan(),room);
        if (index<0 || app.walk.active) return;
        bool flat=app.room.id ? app.room.flat : !app.model;
        bool outside=app.room.id ? app.room.outside : app.model && exteriorView(app.modelView);
        double angle=app.azimuth,tilt=app.elevation,zoom=app.modelZoom;
        Point offset=app.modelOffset;
        ModelView mode=app.modelView;
        if (app.room.id!=room) execute(ChooseInterior,room);
        if (app.room.id!=room) return;
        app.room.flat=flat;
        app.room.outside=outside;
        execute(action==PickWindow ? WindowSide : EditEntrance,side);
        if (outside) {
            app.azimuth=angle;app.elevation=tilt;app.modelZoom=zoom;app.modelOffset=offset;
            app.modelView=mode;
        }
        return;
    }
    if ((app.floorPicker || action==BrowseFloors) && handleFloorPicker(action,value)) return;
    if (app.menu==PlanDetails && (action==AdjustConstruction || action==ResetConstruction)) {
        changeConstruction(value);
        return;
    }
    if (app.menu==PlanDetails || action==PlanDetails) {detailsAction(action,value);return;}
    if (app.menu==ViewDrawings || action==ViewDrawings) {sheetAction(action,value);return;}
    if (action==SaveView) {
        if (app.walk.active || (app.room.id && !app.room.flat)) app.exporting=ViewImage;
        return;
    }
    if (action==ChangeLight) {
        app.light=(LightMode)((app.light+1)%lightCount);
        app.dirty=true;
        return;
    }
    if (app.walk.active && action==EditWalkRoom) {
        int index=findSpace(walkPlan(),app.walk.room);
        if (index<0 || app.walk.trip.climbing) return;
        bool resume=!app.room.id;
        app.walk.active=false;
        if (app.room.id && app.room.id!=app.walk.room) leaveRoom();
        if (app.menu==HouseIdeas) {
            app.ideaSelected=app.walk.room;
            app.ideaLevel=app.walk.level;
            app.ideaSwap=app.addingRoom=app.trialLand=false;
        } else {
            app.selected=app.walk.room;
            app.level=app.walk.level;
        }
        app.sitePanel=app.anchored=app.dividing=app.replacing=false;
        if (!app.room.id) roomAction(FurnishRoom,0);
        app.room.resume=resume;
        roomAction(RoomInside,0);
        checkClearance();
        return;
    }
    if (app.walk.active) {walkCommand(action,value);return;}
    if ((action==ChooseStairForm || action==TurnStairs || action==Rotate) && changeStairFlight(action,value)) return;
    if (action==ToggleWalls) {
        if (app.field && !finishField()) return;
        bool trial=app.menu==HouseIdeas;
        Plan &plan=trial ? proposedHome : app.plan;
        int index=findSpace(plan,app.room.id ? app.room.id : trial ? app.ideaSelected : app.selected);
        if (index<0 || !enclosed(plan.spaces[index].kind)) return;
        Plan before=plan;
        Space &s=plan.spaces[index];
        s.wallFree=!s.wallFree;
        if (s.wallFree && plan.entrance.room==s.id) plan.entrance={};
        app.wall={};
        app.floorSample=app.homeSample={};
        if (app.room.id) {
            finishOpening();
            app.room.category=ArrangementTab;
            app.room.inside=false;
        }
        if (trial) saveTrialEdit(before);
        else {plan.mode=Manual;commit(before);}
        notify(!s.wallFree ? "Walls restored." : s.floor ? "Open area. Exposed edges have a guard rail." :
               "Walls removed. The area keeps its size and name.");
        return;
    }
    if (app.room.id && (action==NewFloor || action==CheckPlan)) {
        int index=findSpace(walkPlan(),app.room.id);
        if (index<0 || walkPlan().spaces[index].kind!=Stairs || app.room.resume) return;
        if (action==CheckPlan && app.menu) return;
        if (action==NewFloor && walkPlan().spaces[index].floor!=walkPlan().floors-1) return;
        leaveRoom();
        app.model=false;
        app.walk={};
        if (action==NewFloor) extendBuilding(NewFloor);
        else {
            reviewAction(CheckPlan,0);
            for (int i=0;i<app.review.count;++i) {
                const Concern &item=app.review.concerns[i];
                if (item.index==index && (item.problem==ShortTread || item.problem==MisplacedLanding)) {
                    selectConcern(i);
                    break;
                }
            }
        }
        return;
    }
    if (app.room.id || action==FurnishRoom || action==ChooseInterior) {
        roomAction(action,value);
        if (app.room.id && (action==FurnishRoom || action==ChooseInterior || action==NextRoom || action==ChooseConfiguration ||
            action==ChooseToilet || action==ResetFittings || action==Undo || action==Redo || action==ClearDoorway || action==EnlargeRoom ||
            action==Rotate || action==PlaceFurniture || action==TurnFurniture || action==CopyFurniture ||
            action==RemoveFurniture || action==ClearFurniture)) {
            checkClearance();
            if (app.room.inside) {
                int i=findSpace(walkPlan(),app.room.id);
                app.room.inside=i>=0 && positionInRoom(walkPlan().spaces[i]);
            }
        }
        if (app.room.inside &&
            (action==DoorPosition || action==DoorWidth || action==ToggleDoor || action==EntrancePosition || action==EntranceWidth ||
             action==RestoreEntrance || action==RemoveEntrance || action==WindowPosition || action==ChooseWindow || action==WindowWidth ||
             action==AdjustWindowHeight || action==AdjustWindowSill || action==ClearDoorway ||
             action==Undo || action==Redo)) refitInsideOpening();
        return;
    }
    Plan &plan = app.plan;
    if (app.menu!=HouseIdeas && app.step!=Rooms && app.anchored && action!=AddHere && action!=MoreSpaces) app.anchored=false;
    if (action!=AdjustEdge && action!=SetEdgeGap && action!=LeaveSpace && action!=NudgeGap)
        app.activeEdge=NoField;
    if (action!=StartHome) app.sampleGround=-1;
    bool sampled=app.floorSample.action==action && app.floorSample.value==value && app.sampleFits;
    bool homeSample=app.homeSample.action==action && app.homeSample.value==value;
    app.floorSample=app.homeSample={};
    app.dirty = true;
    app.messageUntil = 0;
    if (app.field && !finishField()) return;
    if (action==DoorPosition || action==DoorWidth || action==DoorForm) {adjustDoor(action,value);return;}
    if (action==EditField && value>=SiteSetback && app.sitePanel) {edit((Field)value);return;}
    if (action>=EditRoads && action<=ChooseSunView) {editSite(action,value);return;}
    if (action!=Undo && action!=Redo && action!=ShowModel && action!=ShowPlan && action!=ShowExterior && action!=ShowStreet &&
        action!=ToggleLevels && action!=TurnModel && action!=ZoomOut && action!=ZoomIn && action!=Fit &&
        action!=ChangeFloor && action!=PreviewFloor && action!=EnterWalk) app.sitePanel=false;
    if (action==EnterWalk) {
        if (app.model && app.modelView==StreetView) {startAtEntrance();return;}
        bool trial=app.menu==HouseIdeas;
        int level=trial ? app.ideaLevel : app.level,room=trial ? app.ideaSelected : app.selected;
        Opening entry;
        if (!level && !room && outdoorFloor() && frontEntry(walkPlan(),entry)) startAtEntrance();
        else startWalk(level,room);
        return;
    }
    if (action==SizeBasis) {app.insideSizes=!app.insideSizes;return;}
    if (action==ToggleSizes) {app.showSizes=!app.showSizes;return;}
    if (action==SelectStairs) {
        if (app.menu==HouseIdeas) {
            app.trialLand=app.addingRoom=app.ideaSwap=app.replacing=app.dividing=app.anchored=false;
            app.wall={};
            app.ideaSelected=value;
        } else {
            cancelEdit();
            execute(PickSpace,value);
        }
        return;
    }
    if (action==PositionStairs) {
        bool trial=app.menu==HouseIdeas;
        Plan &current=trial ? proposedHome : app.plan;
        Plan &next=trial ? app.before : proposedHome;
        int id=trial ? app.ideaSelected : app.selected;
        if (!sampled && !placeStairs(next,current,id,value)) {
            notify("No clear route here. Try another position.",true);
            return;
        }
        if (samePlan(next,current)) return;
        if (!trial) {
            for (int i=0;i<current.spaces.count;++i) {
                if (current.spaces[i].kind==Stairs || sameBounds(current.spaces[i].bounds,next.spaces[i].bounds)) continue;
                previewStairChanges(id);
                return;
            }
        }
        Plan before=current;
        current=next;
        if (trial) saveTrialEdit(before);
        else commit(before);
        notify("Stairs moved on all linked floors.");
        return;
    }
    if (action==PreviewExterior) {
        suggest(HouseIdeas,0);
        if (app.ideaValid) {
            app.model=true;
            setModelView(HouseExterior);
            execute(Fit);
        }
        return;
    }
    if (app.menu==HouseIdeas && action==FloorOptions) {
        app.floorOptions=!app.floorOptions;
        app.ideaSwap=false;app.ideaSelected=0;
        app.wall={};
        return;
    }
    app.floorOptions=false;
    if (app.menu==HouseIdeas && action!=ChooseRoomType && action!=ChangeDivision && action!=EditField &&
        action!=Rotate && action!=ChangeSize &&
        action!=ZoomIn && action!=ZoomOut && action!=Fit) {
        if (action!=Undo && action!=Redo) app.replacing=false;
        app.dividing=app.anchored=false;
        if (action!=PreviewFloor) app.addingRoom=false;
    }
    if (action==ShowConcern) {
        reviewAction(CheckPlan,0);
        if (value<app.review.count) selectConcern(value);
        return;
    }
    if (action==FixAll && !app.menu) {repairAll();return;}
    if (action==FixConcern) {
        app.review=liveReview();
        app.concern=value;
        if (value>=app.review.count) return;
        app.level=app.review.concerns[value].floor;
        repairConcern();
        return;
    }
    if (action==CheckPlan || app.menu==CheckPlan) {reviewAction(action,value);return;}
    if (action==NewFloor || action==CopyFloor || action==RoofTerrace) {
        if (!app.menu || (app.menu==HouseIdeas && app.ideaValid)) extendBuilding(action);
        return;
    }
    if (action>=PlaceRoofItem && action<=CoverStairs) {
        Plan before=plan;
        if (!app.menu && editRoof(action,value)) commit(before);
        return;
    }
    if (action==ShowPlan || action==ShowModel) {
        bool site=app.sitePanel;
        if (!app.menu) cancelEdit();
        app.sitePanel=site;
        app.wall={};
        app.model=action==ShowModel;
        app.hand=false;app.scroll=0;
        if (app.model) setModelView(outdoorFloor() ? HouseExterior : FloorCutaway);
        else releaseModel();
        return;
    }
    if (app.model) {
        if (action==TogglePlotWall) {
            Plot next=plan.plot;
            bool walled=plotWalled(next);
            for (int side=0;side<4;++side) {
                BoundaryType &fence=next.surroundings[side].fence;
                if (walled) fence=NoFence;
                else if (side==next.mainRoad) fence=EntryGate;
                else if (!fence) fence=BoundaryWall;
            }
            updateSite(next);
            return;
        }
        if (action==ExteriorColours) {app.exteriorColours=!app.exteriorColours;return;}
        if (action==ChooseFinish || action==ChooseRoof || action==ChooseCladding || action==ChooseRoofCover || action==ChooseExterior) {
            Plan &shown=app.menu==HouseIdeas ? proposedHome : plan;
            Appearance next=shown.appearance;
            if (value<0) return;
            if (action==ChooseRoof && value<roofFormCount) next.roof=(RoofForm)value;
            if (action==ChooseFinish && value<finishCount) next.finish=(Finish)value;
            if (action==ChooseCladding && value<claddingCount) next.cladding=(Cladding)value;
            if (action==ChooseRoofCover && value<roofCoverCount) next.cover=(RoofCover)value;
            if (action==ChooseExterior && value<homeStyleCount) {
                const ExteriorStyle &style=exteriorStyles[value];
                next.finish=style.finish;next.roof=style.roof;next.cladding=style.cladding;next.cover=style.cover;
            }
            if (next==shown.appearance) return;
            if (app.menu==HouseIdeas) {
                remember(drafts,shown);
                shown.appearance=next;
                for (Plan &alternative:layouts) alternative.appearance=next;
            } else {
                Plan before=plan;
                plan.appearance=next;
                commit(before);
            }
            return;
        }
        if (action==TurnModel) {app.azimuth+=value*pi*.25;return;}
        if (action==ShowStreet) {
            setModelView(app.modelView==StreetView ? HouseExterior : StreetView);
            return;
        }
        if (action==ToggleLevels || action==ShowExterior) {
            ModelView mode=action==ShowExterior ? HouseExterior : FloorStack;
            bool active=action==ShowExterior ? exteriorView(app.modelView) : app.modelView==mode;
            setModelView(active ? FloorCutaway : mode);
            return;
        }
        if (action==ZoomIn || action==ZoomOut) {
            zoomAt({midX(app.view.canvas),midY(app.view.canvas)},action==ZoomIn ? 1.2 : 1./1.2);
            return;
        }
        if (action==Fit) {
            app.azimuth=(app.modelView==StreetView ? .37 : .49)+(exteriorView(app.modelView) ? (FrontSide-walkPlan().plot.mainRoad)*pi*.5 : 0);
            app.elevation=exteriorView(app.modelView) ? .43 : .87;
            app.modelZoom=1;app.modelOffset={};return;
        }
        if (action==ChangeFloor || action==PreviewFloor) setModelView(FloorCutaway);
        if (action==PlotTab || action==SpacesTab || action==OpenSpaceTab) {
            app.model=false;releaseModel();
        }
    }
    if (action==HouseIdeas || action==StartHome || action==GroundChoice || action==BedroomChoice ||
        action==ToggleExtra || action==FlipHome || action==ChooseLayout || action==SetFloorCount) {
        suggest(action,value,homeSample);
        return;
    }
    if (app.menu==HouseIdeas) {
        if (action==Arrange && app.ideaValid) {
            Plan before=proposedHome;
            if (!arrangeFloor(proposedHome,app.ideaLevel,++app.alternative)) {
                notify("Add some rooms to fit on this floor.",true);
                return;
            }
            saveTrialEdit(before);
            return;
        }
        previewAction(action,value,sampled);
        return;
    }
    int index = findSpace(plan,app.selected);
    Plan before = plan;
    if (action!=ToggleDoor && action!=JoinRooms) app.wall={};
    if (action!=SplitRoom && action!=ChangeDivision && action!=QuickAdd && action!=AddHere)
        app.dividing=false;
    if (action!=PickSpace && action!=Swap) app.swapSource=0;
    switch (action) {
        case EditField:
            if ((value==Width || value==Depth || value==CutWidth || value==CutDepth) && app.step!=Land) execute(PlotTab);
            if (value>=Front && value<=Right && app.step!=Margins) execute(OpenSpaceTab);
            edit((Field)value); return;
        case SetFeet: case SetMetres: plan.metric = action==SetMetres; break;
        case FitToPlot:
            if (plan.mode!=Manual) plan.mode=plan.mode==FitToLand ? KeepPositions : FitToLand;
            break;
        case PlotTab: case SpacesTab: case OpenSpaceTab:
            if (action==SpacesTab && app.step==Rooms) {execute(CloseSelection);return;}
            app.step=action==SpacesTab ? Rooms : action==OpenSpaceTab ? Margins : Land;
            app.selected=0;app.scroll=0;app.zoom=1;app.offset={};
            app.anchored=app.drawing=app.replacing=false;
            app.linkSource=0; app.placing=kindCount; app.hand=false; break;
        case CloseSelection:
            cancelEdit();app.selected=app.lastAdded=0;app.roof={};app.scroll=0;app.hand=false;return;
        case Dismiss: cancelEdit();return;
        case ChooseArea:
            edit(Area);
            snprintf(app.input,sizeof(app.input),"%d",value);
            app.replace=false;
            finishField();return;
        case SelectEdge:
            if (flat(plan.plot)) {
                if (app.step!=Land) execute(PlotTab);
                edit(value==Front || value==Back ? Depth : value==Left || value==Right ? Width : (Field)value);
                return;
            }
            app.activeEdge=(Field)value;
            app.edgeAnchor=app.step==Rooms ? app.mouse : screen(gapPosition(plan.plot,app.activeEdge));
            return;
        case LeaveSpace: {
            Field edge=app.activeEdge;
            execute(OpenSpaceTab);
            if (edge!=Width && edge!=Depth) app.activeEdge=edge;
            return;
        }
        case AdjustEdge: case ChooseProportions: case ChooseGap: case SetEdgeGap: case NudgeGap: case PickCorner: {
            Plot revised=revisedPlot(plan,action,value);
            if (!changePlot(plan,revised)) {
                char message[180];
                plotRefusal(message,sizeof(message),plan,revised);
                notify(message,true);
            } else noteMinimum(revised);
            if (action==ChooseProportions) {app.zoom=1;app.offset={};}
            break;
        }
        case ChooseSetbackMode:
            if (value<EnforceSetbacks || value>IgnoreSetbacks || plan.plot.setbackMode==value) return;
            plan.plot.setbackMode=(SetbackMode)value;
            if (value==EnforceSetbacks) {
                for (int i=0;i<plan.spaces.count;++i) {
                    const Space &space=plan.spaces[i];
                    if (!setbackConflict(plan,space)) continue;
                    plan.plot.setbackMode=before.plot.setbackMode;
                    char message[150];
                    conflictText(message,sizeof(message),plan,boundaryConflict(plan,space),false);
                    notify(message,true);
                    return;
                }
                if (BuildingLimit limit=exceededLimit(plan)) {
                    char message[150];
                    limitText(message,sizeof(message),plan,limit,false);
                    plan.plot.setbackMode=before.plot.setbackMode;
                    notify(message,true);
                    return;
                }
            }
            app.activeEdge=NoField;
            break;
        case NudgeLimit: if (!value) return; nudgeLimit(plan,(Field)abs(value),value<0 ? -1 : 1); break;
        case ShowLimits: app.limits=!app.limits; return;
        case BrowsePlaces: case PlacePage:
            if (action==BrowsePlaces) app.placeQuery[0]=0;
            app.menu=BrowsePlaces;
            app.activeEdge=NoField;
            app.placeTop=value;
            if (!app.touch) edit(PlaceSearch);
            return;
        case SelectPlace:
            app.menu=None;
            app.field=NoField;
            if (value==plan.plot.place) return;
            choosePlace(plan,value);
            plan.plot.sun.latitude=fabs(plan.plot.sun.latitude);
            applyRules(before);
            return;
        case ChooseHouseForm:
            if (value<Detached || value>=Flat || value==plan.plot.form) return;
            plan.plot.form=(HouseForm)value;
            followPlace(plan);
            shareWithNeighbour(plan);
            if (plan.plot==before.plot) return;
            applyRules(before);
            return;
        case ShareSide:
            if (value<BackSide || value>LeftSide) return;
            shareSide(plan.plot,value);
            if (plan.plot==before.plot) return;
            applyRules(before);
            return;
        case ToggleSound: app.silent=!app.silent; keepSoundChoice(); return;
        case StyleRoom:
            if (index<0 || value<0 || value>=paletteCount) return;
            styleRoom(plan.spaces[index],(Palette)value);
            break;
        case StyleHome:
            if (value<0 || value>=paletteCount) return;
            styleHome(plan,(Palette)value);
            if (!app.model) notify("Every room now uses this style. Undo goes back.");
            break;
        case MatchGaps:
            app.matchGaps=!app.matchGaps;
            if (app.matchGaps) {
                Plot p=plan.plot;
                p.left=p.right=p.back=p.front=(p.front+p.back+p.left+p.right)/4;
                if (!changePlot(plan,p)) app.matchGaps=false;
            }
            break;
        case OtherLayout:
            plan=otherLayout(value);
            app.selected=app.lastAdded=0;
            break;
        case MoreLayouts: moreLayouts();return;
        case KeepRoom: keepRoom(value);return;
        case FurnishFloor: {
            app.placing=kindCount;app.anchored=false;app.drawing=false;
            for (int i=0;i<plan.spaces.count;++i) {
                const Space &s=plan.spaces[i];
                if (s.floor==app.level && s.kind!=Stairs && s.kind!=Cutout) {
                    app.layoutChoice=value;app.confirmation=FurnishFloor;return;
                }
            }
            if (!furnish(plan,app.level,value)) notify("This layout needs more space. Try changing the shape or the open space.",true);
            app.scroll=0;app.lastAdded=0;break;
        }
        case DrawSpace: app.drawing=!app.drawing;app.anchored=false;app.placing=kindCount;break;
        case ToggleDoor: case JoinRooms: {
            Wall wall=app.wall;
            app.wall={};
            if (!editWall(plan,action,wall.first,wall.second)) return;
            if (action==JoinRooms) {
                app.selected=wall.first;app.scroll=0;
            }
            break;
        }
        case SplitRoom: case ChangeDivision:
            if (index>=0 && plan.spaces[index].kind!=Stairs) {
                Rect r=plan.spaces[index].bounds;
                app.dividing=true;app.replacing=false;app.linkSource=0;app.scroll=0;
                app.across=action==ChangeDivision ? !app.across : r.h>r.w;
            }
            return;
        case MoreSpaces:
            app.step=Rooms;app.scroll=0;
            return;
        case AddHere: case QuickAdd: {
            if (app.dividing) {
                int id=divideSpace(plan,index,app.across,(Kind)value);
                if (!id) {notify("Too little space to split that way. Try the other direction.",true);return;}
                matchHomeStyle(plan,id);
                app.selected=id;app.dividing=false;app.scroll=0;
                break;
            }
            if (app.replacing && index>=0) {
                Space &s=plan.spaces[index];
                if (s.kind!=value) {
                    s.kind=(Kind)value;
                    s.wallFree=startsOpen(plan.plot,s.kind);
                    s.name[0]=0;
                    s.decor={};
                    s.turns=furnitureTurns(s.kind,s.bounds,0);
                    matchHomeStyle(plan,s.id);
                }
                app.replacing=false;app.scroll=0;break;
            }
            if (app.drawing) {execute(AddSpace,value);return;}
            if (action==QuickAdd && !app.anchored && roofShown()) --app.level;
            int id;
            if (sampled && !app.anchored) {plan=proposedHome;id=app.sampleSpace;}
            else id=quickAdd(plan,app.level,(Kind)value,app.anchored ? &app.anchor : nullptr);
            if (!id) {notify("No room there. Try another spot or make a space smaller.",true);return;}
            matchHomeStyle(plan,id);
            app.anchored=false;app.selected=app.linkSource=0;app.hand=false;app.lastAdded=id;app.scroll=0;
            if (action==AddHere && app.step!=Rooms) {
                PlanView previous={true,app.step,app.level};
                app.step=Rooms;
                plan.mode=Manual;
                commit(before,previous);
                return;
            }
            int changed=0,last=0;
            for (int i=0;i<before.spaces.count;++i) {
                if (memcmp(&plan.spaces[i].bounds,&before.spaces[i].bounds,sizeof(Rect))) {
                    ++changed;last=i;
                }
            }
            if (changed) {
                char message[164];
                if (changed==1 && plan.spaces.count==before.spaces.count+1)
                    snprintf(message,sizeof(message),"Split %s to make room for %s. Undo to restore it.",spaceName(before.spaces[last]),types[value].name);
                else snprintf(message,sizeof(message),"Fitted the rooms together to add %s. Undo to go back.",types[value].name);
                notify(message);
            }
            break;
        }
        case ChangeKind: app.replacing=!app.replacing;app.scroll=0;break;
        case Swap:
            app.swapSource=app.swapSource ? 0 : app.selected;
            app.linkSource=0;
            break;
        case Arrange:
            if (!arrangeFloor(plan,app.level,app.alternative)) {
                notify("No other arrangement fits. Try moving a wall or changing the plot shape.",true);return;
            }
            app.alternative=(app.alternative+1)%96;
            app.selected=app.lastAdded=app.linkSource=0;app.anchored=false;app.placing=kindCount;
            app.replacing=app.drawing=false;
            notify(before.spaces.count<plan.spaces.count ? "Added a passage for access. Undo restores the previous layout." :
                "Rooms fitted together. Undo restores the previous layout.");
            break;
        case ChangeSize:
            if (sampled) plan=proposedHome;
            else if (index>=0 && abs(value)>1) {
                if (!stepRoom(plan,before,index,value)) return;
            } else if (index>=0 && !scaleRoom(plan,before,index,value,app.sharedWalls)) notify("Try Fit rooms or drag a wall to set the size yourself.",true);
            keepKitchenAccess(plan,before);
            break;
        case ChangeFloor:
            if (value<0 || value>=plan.floors) return;
            app.anchored=app.replacing=app.drawing=false; app.level=value; app.selected=0; app.roof={}; app.scroll=0; app.placing=kindCount; return;
        case AddStairs:
            if (!alignStairs(plan,value ? value-1 : app.level-1)) {
                notify("Leave a clear area in the same place on both floors for the stairs.",true);return;
            }
            app.anchored=false;app.placing=kindCount;app.linkSource=app.selected=0;app.scroll=0;
            if (value) app.level=value;
            notify("Stairs now connect these two floors.");
            break;
        case FloorActions:
            app.floorActions=!app.floorActions;
            app.scroll=0;
            return;
        case BalconyPanel: case BalconySide: case BalconyDepth:
            if (index<0) return;
            if (action==BalconyPanel) {
                app.scroll=0;
                if (!value) return;
                app.balconyRoom=app.selected;
                app.balconySide=plan.plot.mainRoad;
                app.balconyDepth=plan.metric ? 1000 : 1067;
                projectingBalcony(plan,plan.spaces[index],app.balconySide,app.balconyDepth);
            } else if (action==BalconySide) app.balconySide=value;
            else app.balconyDepth=value;
            app.balconyPreview=balconyPlacement(plan,plan.spaces[index],app.balconySide,app.balconyDepth);
            return;
        case AddBalcony: {
            if (index<0 || app.balconyRoom!=app.selected) return;
            BalconyPlacement placement=balconyPlacement(plan,plan.spaces[index],app.balconySide,app.balconyDepth);
            if (!placeBalcony(plan,index,placement)) {
                notify("Keep the existing doors and furniture clear. Try a different side or depth.",true);
                return;
            }
            app.balconyRoom=0;
            app.selected=plan.spaces[plan.spaces.count-1].id;
            app.scroll=0;
            break;
        }
        case RoomActions: app.roomActions=!app.roomActions;return;
        case EditPartition: {
            int other=findSpace(plan,value);
            if (index<0 || other<0) return;
            Rect a=plan.spaces[index].bounds,b=plan.spaces[other].bounds;
            if (sharedLength(a,b)<2-epsilon) return;
            app.linkSource=0;
            app.hand=false;
            app.wall={app.selected,value,0,{fmax(a.x,b.x),fmax(a.y,b.y)},{fmin(right(a),right(b)),fmin(bottom(a),bottom(b))}};
            return;
        }
        case FollowLink: {
            int other=findSpace(plan,value);
            if (other<0) return;
            cancelEdit();
            app.level=plan.spaces[other].floor;app.selected=value;
            app.scroll=0;app.offset={};app.zoom=1;
            return;
        }
        case ShapeChoice: {
            Plot p = plan.plot;
            p.shape = (Shape)value;
            if (!changePlot(plan,p)) notify("This shape needs more room between the setbacks.",true);
            break;
        }
        case AddSpace: {
            if (plan.spaces.count==spaceLimit) { notify("This plan has reached its space limit.",true); return; }
            app.selected=app.linkSource=0;
            app.hand=false; app.step=Rooms; app.scroll=0;
            app.placing=(Kind)value;
            break;
        }
        case PickSpace:
            if (app.selected!=value) app.roomActions=false;
            if (app.swapSource) {
                if (value!=app.swapSource && !swapSpaces(plan,app.swapSource,value)) {
                    notify("The stairs must align, and a parking bay must fit a car.",true);
                    return;
                }
                app.selected=app.swapSource;app.swapSource=0;
                break;
            }
            if (app.linkSource) {
                if (value!=app.linkSource) {
                    bool existed=linked(plan,app.linkSource,value);
                    if (toggleLink(plan,app.linkSource,value)) {
                        const Space &a=plan.spaces[findSpace(plan,app.linkSource)],&b=plan.spaces[findSpace(plan,value)];
                        if (existed) notify("Connection removed.");
                        else if (a.floor==b.floor && opening(plan,a,b).width) notify("Doorway added.");
                        else if (a.floor!=b.floor) notify("Linked across floors. Stairs provide physical access.");
                        else notify("Link saved. A doorway appears when the rooms share a wall.");
                    }
                }
                app.linkSource=0;
            }
            app.anchored=app.drawing=app.replacing=false;app.lastAdded=0;
            app.selected=value; app.step=Rooms; app.scroll=0; app.placing=kindCount; break;
        case Remove:
            if (index>=0) removeSpace(plan,app.selected);
            app.replacing=false;app.scroll=0;app.selected=app.linkSource=0; break;
        case Rotate:
            if (index>=0 && !turnRoom(plan,index)) return;
            break;
        case StartLink: app.linkSource=app.linkSource ? 0 : app.selected; break;
        case RemoveLink: toggleLink(plan,app.selected,value); break;
        case HandTool: case SelectTool: app.hand=action==HandTool; app.placing=kindCount; app.linkSource=0;app.anchored=app.replacing=false;break;
        case ZoomIn: case ZoomOut:
            zoomAt({midX(app.view.canvas),midY(app.view.canvas)},action==ZoomIn ? 1.2 : 1./1.2); return;
        case Fit: app.zoom=1; app.offset={}; break;
        case Undo: case Redo: restore(action==Redo); return;
        case ToggleFurniture: app.furniture=!app.furniture; break;
        case ToggleGrid: app.grid=!app.grid; break;
        case ShareWalls: app.sharedWalls=!app.sharedWalls; break;
        case ToggleBelow: app.below=!app.below; break;
        case Export: app.menu=Export; return;
        case ExportFile: app.menu=None;app.exporting=(FileType)value;return;
        case BrowsePlans:
            if (app.menu==ComparePlan) {app.menu=BrowsePlans;return;}
            app.menu=BrowsePlans;
            if (value==2) readHistory(0);
            else if (value) readExamples();
            else readDesigns(0);
            return;
        case ComparePlan:
            if (value>=0 && value<pageSize && designs[value].plan.floors>0) {
                app.comparedPlan=value;
                app.comparisonFloor=app.level<designs[value].plan.floors ? app.level : 0;
                app.menu=ComparePlan;
            }
            return;
        case CompareFloor: app.comparisonFloor=value;return;
        case VersionPage:
            if (showingHistory) readHistory(value);
            else readDesigns(value);
            return;
        case OpenPlan:
            if (!app.touch) app.menu=None;
            app.openRequested=true;return;
        case SelectPlan:
            if (value>=0 && value<pageSize && designPage*pageSize+value<designCount && designs[value].plan.floors>0) {
                if (showingHistory) {
                    int index=designCount-1-designPage*pageSize-value;
                    if (index>=history.undo+history.redo ||
                        !samePlan(designs[value].plan,history.entries[(history.start+index)%historyLimit])) {
                        readHistory(designPage);
                        app.menu=BrowsePlans;
                        notify("History changed. Select an edit again.",true);
                        return;
                    }
                    if (!protectPlan()) return;
                    bool redo=index>=history.undo;
                    int count=redo ? index-history.undo+1 : history.undo-index;
                    cancelEdit();
                    for (int i=1;i<count;++i) recall(history,app.plan,redo);
                    restore(redo);
                    app.selected=0;
                    app.step=app.plan.spaces.count ? Rooms : Land;
                } else {
                    if (!openDesign(designs[value].plan)) return;
                    app.kept=!showingExamples && samePlan(app.plan,designs[value].plan);
                }
                if (app.saved) notify(showingHistory ? "Restored as draft. Save a version to keep it." : "Plan opened. Undo goes back.");
            }
            return;
        case BlankPlan: {
            Plan blank;
            emptyPlan(blank);
            blank.metric=plan.metric;
            if (!flat(plan.plot)) blank.plot=plan.plot;
            if (!openDesign(blank)) return;
            if (app.saved) notify("New draft on the same plot.");
            return;
        }
        case BlankFlat: {
            Plan blank;
            emptyFlat(blank);
            blank.metric=plan.metric;
            if (!openDesign(blank)) return;
            app.menu=None;
            return;
        }
        case FlatEntrance:
            if (value<BackSide || value>LeftSide || plan.plot.sides[value]==Road) return;
            moveRoad(plan.plot,plan.plot.mainRoad,(Side)value);
            plan.entrance={};
            break;
        case FlatWall:
            if (value<BackSide || value>LeftSide || plan.plot.sides[value]==Road) return;
            shareFlatWall(plan.plot,value,plan.plot.sides[value]!=Neighbour);
            break;
        case ClearFloor: case StartOver: case DeleteFloor:
            app.placing=kindCount; app.confirmation=action; return;
        case Cancel: cancelEdit(); return;
        case Confirm:
            if (plan.spaces.count && !protectPlan()) {
                app.confirmation=None;
                return;
            }
            if (app.confirmation==FurnishFloor && !replaceLayout(plan,app.level,app.layoutChoice))
                notify("This layout does not fit around your stairs. Your floor is unchanged.",true);
            if (app.confirmation==ClearFloor) {
                for (int i=plan.spaces.count-1;i>=0;--i) if (plan.spaces[i].floor==app.level) removeSpace(plan,plan.spaces[i].id);
            }
            if (app.confirmation==StartOver) {
                plan.spaces.count=plan.links.count=0; plan.floors=1; app.level=0;
            }
            if (app.confirmation==DeleteFloor) {
                removeFloor(plan,app.level);
                if (app.level>=plan.floors) --app.level;
            }
            app.selected=app.lastAdded=0; app.linkSource=0; app.confirmation=None; app.scroll=0;
            app.anchored=app.replacing=app.drawing=false;
            break;
        default: return;
    }
    if (app.level>0 && (action==QuickAdd || action==AddHere || action==FurnishFloor) &&
        !stairConnection(before,app.level-1) && stairConnection(plan,app.level-1))
        notify("Stairs now connect to the floor below.");
    commit(before);
}

static void alignEdge(double position, double size, double a, double b, double &nearest) {
    double start = a-position;
    double end = b-position;
    double shifts[] = {start,end,start-size,end-size};
    for (double d : shifts) if (fabs(d)<fabs(nearest)) nearest=d;
}

static void snapToWalls(Rect &r, int id, int handle) {
    double x = handle&2 ? right(r) : r.x, y = handle&8 ? bottom(r) : r.y;
    double threshold = fmin(7/app.view.scale,1.25);
    double dx=threshold, dy=threshold;
    const Plan &reference=app.drag==Resize || app.menu==HouseIdeas ? app.before : app.plan;
    int level=app.menu==HouseIdeas ? app.ideaLevel : app.level;
    for (int i=-1;i<reference.spaces.count;++i) {
        if (i>=0 && (reference.spaces[i].id==id || reference.spaces[i].floor!=level)) continue;
        Rect other = i<0 ? placementBounds(reference.plot) : reference.spaces[i].bounds;
        alignEdge(x,handle ? 0 : r.w,other.x,right(other),dx);
        alignEdge(y,handle ? 0 : r.h,other.y,bottom(other),dy);
    }
    if (fabs(dx)<threshold) {
        if (!handle) r.x+=dx;
        if (handle&1) {r.x+=dx;r.w-=dx;}
        if (handle&2) r.w+=dx;
    }
    if (fabs(dy)<threshold) {
        if (!handle) r.y+=dy;
        if (handle&4) {r.y+=dy;r.h-=dy;}
        if (handle&8) r.h+=dy;
    }
}

int resizeHandle(Rect r, Point p) {
    if (!contains(inset(r,-8),p)) return 0;
    int horizontal=fabs(p.x-r.x)<=7 ? 1 : fabs(p.x-right(r))<=7 ? 2 : 0;
    int vertical=fabs(p.y-r.y)<=7 ? 4 : fabs(p.y-bottom(r))<=7 ? 8 : 0;
    return horizontal|vertical;
}

static void refusePlace(Kind kind,Rect bounds) {
    Space space={};
    space.floor=app.level;space.kind=kind;space.bounds=bounds;
    Conflict conflict=spaceConflict(app.plan,space);
    if (!conflict.type) {conflict.type=RoomNarrow;conflict.kind=kind;conflict.bounds=bounds;}
    refuse(app.plan,conflict);
}

void previewPlacement() {
    app.hasPreview=false;
    if (app.placing==kindCount || app.drag!=NoDrag || app.confirmation || !contains(app.view.canvas,app.mouse)) return;
    Point cursor=world(app.mouse,app.view);
    Rect r=placeAt(app.plan,app.level,app.placing,cursor);
    app.blocked=r.w<1-epsilon;
    if (app.blocked) {
        const SpaceType &type=types[app.placing];
        r={cursor.x-type.width*.5,cursor.y-type.depth*.5,type.width,type.depth};
        refusePlace(app.placing,r);
    }
    app.ghost=r;
    app.hasPreview=true;
}

int spaceAt(Point mouse) {
    bool preview=app.menu==HouseIdeas;
    const Plan &plan=preview ? proposedHome : app.plan;
    int level=preview ? app.ideaLevel : app.level;
    Point p = world(mouse,app.view);
    for (int i=plan.spaces.count-1;i>=0;--i) {
        const Space &s = plan.spaces[i];
        if (s.floor==level && contains(s.bounds,p)) return s.id;
    }
    return 0;
}

Wall wallAt(Point mouse) {
    bool preview=app.menu==HouseIdeas;
    if ((preview ? app.ideaSwap || !app.ideaValid : app.step!=Rooms || app.hand || app.menu) ||
        app.confirmation || app.drag!=NoDrag ||
        app.placing!=kindCount || app.linkSource || app.swapSource || app.dividing || (!preview && app.replacing) ||
        !contains(app.view.canvas,mouse)) return {};
    Point p=world(mouse,app.view);
    const Plan &plan=preview ? proposedHome : app.plan;
    int level=preview ? app.ideaLevel : app.level;
    double reach=(app.touch ? 16 : 7)/app.view.scale;
    int left=-1,rightSide=-1,top=-1,base=-1;
    for (int i=0;i<plan.spaces.count;++i) {
        const Space &s=plan.spaces[i];
        if (s.floor!=level) continue;
        Rect r=s.bounds;
        double distance=fmin(reach,fmin(r.w,r.h)*.25);
        if (p.y>r.y+distance*.5 && p.y<bottom(r)-distance*.5) {
            if (fabs(p.x-right(r))<distance) left=i;
            if (fabs(p.x-r.x)<distance) rightSide=i;
        }
        if (p.x>r.x+distance*.5 && p.x<right(r)-distance*.5) {
            if (fabs(p.y-bottom(r))<distance) top=i;
            if (fabs(p.y-r.y)<distance) base=i;
        }
    }
    for (int k=0;k<2;++k) {
        int i=k ? top : left,j=k ? base : rightSide;
        if (i<0 && j<0) continue;
        if (i<0 || j<0) {
            const Space &s=plan.spaces[i<0 ? j : i];
            Rect r=s.bounds;
            double x=i<0 ? r.x : right(r),y=i<0 ? r.y : bottom(r);
            Point start={k ? r.x : x,k ? y : r.y},end={k ? right(r) : x,k ? y : bottom(r)};
            return {s.id,0,k ? (i<0 ? 4 : 8) : (i<0 ? 1 : 2),start,end};
        }
        if (i==j) continue;
        const Space &a=plan.spaces[i],&b=plan.spaces[j];
        if (!enclosed(a) && !enclosed(b) && (a.wallFree || b.wallFree)) continue;
        Rect first=a.bounds,second=b.bounds;
        if (fabs(k ? bottom(first)-second.y : right(first)-second.x)>epsilon) continue;
        Point start={fmax(first.x,second.x),fmax(first.y,second.y)};
        Point end={fmin(right(first),right(second)),fmin(bottom(first),bottom(second))};
        if ((preview ? app.ideaSelected : app.selected)==b.id) return {b.id,a.id,k ? 4 : 1,start,end};
        return {a.id,b.id,k ? 8 : 2,start,end};
    }
    return {};
}

Wall sharedWall(Point mouse) {
    Wall wall=wallAt(mouse);
    return wall.second ? wall : Wall{};
}

static bool beginDoorShift(Point p) {
    int index=linkIndex(walkPlan(),app.wall.first,app.wall.second);
    if (index<0) return false;
    app.start=p;app.initialView=app.view;app.handle=index;
    app.drag=MoveDoor;app.moved=false;app.messageUntil=0;
    return true;
}

bool openingShift(const Plan &plan,OpeningPick pick,OpeningShift &slide) {
    int index=findSpace(plan,pick.room);
    if (index<0) return false;
    const Space &room=plan.spaces[index];
    if (pick.entrance) {
        Opening door={};
        if (frontEntry(plan,door)!=pick.room || door.side!=pick.side) return false;
        Span span=entranceSpan(plan,room,door.side);
        slide.width=door.width;
        slide.origin=span.start-(pick.side%2 ? room.bounds.y : room.bounds.x);
        slide.start=(door.vertical ? door.center.y : door.center.x)-span.start-door.width*.5;
        slide.travel=span.end-span.start-door.width;
    } else {
        RoomWall walls[4];
        roomWindows(plan,room,walls);
        const WindowOpening &window=walls[pick.side].window;
        if (!window.width) return false;
        double length=pick.side%2 ? room.bounds.h : room.bounds.w;
        double low=pick.side>=FrontSide ? length-window.start-window.width : window.start;
        slide.origin=window.origin;
        slide.width=window.width;
        slide.start=low-window.origin;
        slide.travel=window.travel;
    }
    slide.start=limit(slide.start,0,slide.travel);
    slide.pick=pick;
    return true;
}

static bool beginOpeningShift(OpeningPick pick,Point p,int edge=0) {
    const Plan &plan=walkPlan();
    OpeningShift &slide=app.opening;
    if (!app.model || app.room.flat) slide.axis=pick.side%2 ? Point{0,app.view.scale} : Point{app.view.scale,0};
    if (hypot(slide.axis.x,slide.axis.y)<epsilon) return false;
    if (pick.other) return beginDoorShift(p);
    if (!openingShift(plan,pick,slide)) return false;
    slide.edge=edge;
    slide.aligned=false;
    findAlignments(plan,pick);
    app.drag=MoveOpening;
    app.start=p;app.moved=app.blocked=false;
    app.messageUntil=0;
    return true;
}

void stretchOpening(const OpeningShift &slide,int end,double change,double &start,double &travel,double &width) {
    double unit=slide.pick.entrance ? 3048 : 304.8;
    double minimum=slide.pick.entrance ? 6000 : 450;
    double extra=end<0 ? start : travel-start;
    double maximum=fmin((width+extra)*unit,slide.pick.entrance ? 60000 : 6000);
    width=limit(round((width+end*change)*unit),minimum,maximum)/unit;
    if (end<0) start+=slide.width-width;
    travel+=slide.width-width;
}

void placeOpening(Plan &plan,double start,double travel,double width) {
    const OpeningShift &slide=app.opening;
    OpeningPick pick=slide.pick;
    double fraction=travel>epsilon ? limit(start/travel,0,1) : .5;
    bool resized=fabs(width-slide.width)>epsilon,changed=resized || fabs(start-slide.start)>epsilon;
    if (pick.entrance) {
        Entrance next=app.before.entrance;
        if (changed) {
            int size=resized ? (int)round(width*3048) : next.width;
            next={PlacedEntrance,pick.room,pick.side,(int)round(fraction*1000),size,next.style};
            Opening door={};
            if (!placedEntrance(plan,next,door)) {
                app.blocked=true;
                snprintf(app.refusal,sizeof(app.refusal),"There is no clear path from the road to a door here.");
                return;
            }
        }
        plan.entrance=next;
    } else {
        int index=findSpace(plan,pick.room);
        WindowChoice next=app.before.spaces[index].decor.windows[pick.side];
        if (changed) {
            next.width=(unsigned short)round(width*304.8);
            next.offset=(int)round((slide.origin+start)*3048);
            next.position=(unsigned char)round(fraction*100);
        }
        plan.spaces[index].decor.windows[pick.side]=next;
    }
    app.blocked=false;
}

void slideDoor(double distance) {
    Plan &plan=app.menu==HouseIdeas ? proposedHome : app.plan;
    Link &link=plan.links[app.handle];
    const Space &a=plan.spaces[findSpace(plan,link.a)],&b=plan.spaces[findSpace(plan,link.b)];
    Opening door=opening(app.before,a,b,app.before.links[app.handle].door);
    double initial=door.vertical ? door.center.y-app.wall.start.y : door.center.x-app.wall.start.x;
    double span=door.vertical ? app.wall.end.y-app.wall.start.y : app.wall.end.x-app.wall.start.x;
    const Space *stairs=a.kind==Stairs ? &a : b.kind==Stairs ? &b : nullptr;
    bool landing=stairs && door.vertical!=bool(roomTurn(*stairs)%2);
    double margin=door.width*.5+fmin(landing ? .2 : .36,(span-door.width)*.5);
    if (span<=2*margin+epsilon) return;
    link.door.position=(short)round(1000*limit((initial+distance-margin)/(span-2*margin),0,1));
}

static void finishOpeningShift() {
    const OpeningPick &pick=app.opening.pick;
    app.drag=NoDrag;
    if (!app.moved) {
        if (!selectedOpening(pick)) execute(pick.entrance ? PickEntrance : PickWindow,pick.room*4+pick.side);
        return;
    }
    Plan &plan=app.menu==HouseIdeas ? proposedHome : app.plan;
    if (!samePlan(plan,app.before)) {
        remember(currentHistory(),app.before);
        if (app.menu!=HouseIdeas) {app.kept=false;autosave();}
        else if (!app.room.id) prepareLayouts();
        if (app.room.id) checkClearance();
    }
    if (app.blocked) {
        app.blocked=false;
        notify(app.refusal,true);
    }
}

void startPan(Point p) {
    app.start=p;
    app.initialOffset=app.menu==HouseIdeas ? app.ideaOffset : app.offset;
    app.initialView=app.view;
    app.moved=false;
    app.drag=Pan;
}

void press(Point p, int button) {
    if (app.ruler.active) {pressMeasure(p,button);return;}
    if (app.walk.active) {pressWalk(p);return;}
    app.hoverSince=0;
    app.mouse = p;
    app.dirty = true;
    if (app.drag!=NoDrag) return;
    Target t = hit(p);
    static unsigned long long pressedAt;
    static Point pressed;
    unsigned long long time=now();
    bool twice=app.interactive && button==1 && time-pressedAt<380 && hypot(p.x-pressed.x,p.y-pressed.y)<6;
    pressedAt=twice ? 0 : time;
    pressed=p;
    if (twice && !t.action && !app.menu && !app.model && !app.sitePanel && !app.hand && !app.field && !app.room.id &&
        app.step==Rooms && app.selected && spaceAt(p)==app.selected) {
        execute(FurnishRoom);
        return;
    }
    if (app.menu==PlanDetails || (app.menu==ViewDrawings && t.action)) {
        if (t.action) execute(t.action,t.value);
        return;
    }
    if (app.menu==ViewDrawings) {
        if (!contains(app.view.canvas,p)) return;
        app.start=p;
        app.initialOffset=app.sheets.offset;
        app.moved=false;
        app.drag=Pan;
        return;
    }
    if (app.homeSample.action!=t.action || app.homeSample.value!=t.value) app.homeSample={};
    if (app.activeEdge && (!t.action || (app.menu==HouseIdeas && p.x<app.view.canvas.x))) app.activeEdge=NoField;
    if (app.floorSample.action!=t.action || app.floorSample.value!=t.value) app.floorSample={};
    if (t.action==QuickAdd || t.action==FurnishFloor || t.action==OtherLayout || t.action==ChangeSize || t.action==Arrange)
        app.lastControl=t.r;
    if (app.field && t.action==EditField && t.value==app.field) return;
    if (!finishField()) return;
    if (t.action==NorthDial && button==1) {
        if (t.value<0) {app.northOpen=false;return;}
        app.start=p;
        app.northCenter={midX(t.r),midY(t.r)};
        app.northAngle=walkPlan().plot.sun.north;
        app.drag=TurnNorth;
        app.moved=false;
        return;
    }
    if (app.northOpen && t.action!=EditField) {
        app.northOpen=false;
        if (!t.action) return;
    }
    if (t.action==PlacePerson && button==1) {
        app.start=p;
        app.moved=false;
        app.drag=ScalePerson;
        app.walk.level=app.level;
        prepareWalk(app.plan);
        return;
    }
    if (t.action==ItemHandle && button==1) {selectFurniture(p,t.value);return;}
    if (t.action==OpeningHandle && button==1) {
        beginOpeningShift({app.room.id,(Side)app.room.windowSide,app.room.entrance},p,t.value);
        return;
    }
    if ((t.action==PickWindow || t.action==PickEntrance) && button==1 && contains(app.view.canvas,p)) {
        OpeningPick pick={t.value/4,(Side)(t.value%4),t.action==PickEntrance};
        if (beginOpeningShift(pick,p)) return;
    }
    if (t.action==DoorHandle && button==1) {beginDoorShift(p);return;}
    if (t.action==EditField && t.value==BendOffset && button==1 && contains(app.view.canvas,p)) {
        app.start=p;
        app.initialView=app.view;
        app.bendPosition=roadApproach(walkPlan().plot,app.siteSide).offset;
        app.moved=false;
        app.drag=MoveBend;
        return;
    }
    if (t.action==SelectBoundary && contains(app.view.canvas,p) && !app.model &&
        (app.menu==HouseIdeas ? proposedHome : app.plan).plot.sides[t.value]==Road) {
        app.start=p;
        app.handle=t.value;
        app.moved=false;
        app.drag=MoveRoad;
        return;
    }
    if (t.action==SelectEdge && t.value>=Front && t.value<=Right && button==1 && app.menu==HouseIdeas &&
        contains(app.view.canvas,p) && !app.model) {
        app.activeEdge=NoField;
        app.start=p;app.initialView=app.view;app.handle=t.value;
        app.before=proposedHome;
        app.dragLevel=app.ideaLevel;
        app.drag=SetGap;app.moved=app.blocked=false;
        app.wall={};app.messageUntil=0;
        return;
    }
    if (t.action==AdjustProportions || t.action==DragGap || (t.action==QuickAdd && !app.drawing && !app.replacing && !app.dividing)) {
        app.start=p;app.before=app.plan;app.initialView=app.view;app.handle=t.value;
        app.moved=app.blocked=false;
        app.drag=t.action==AdjustProportions ? Proportions : t.action==DragGap ? SetGap : FromPalette;
        if (app.drag==Proportions) {app.moved=true;move(p);}
        return;
    }
    if (t.action) { execute(t.action,t.value); return; }
    if (app.sitePanel && !app.model) {
        if (!contains(app.view.canvas,p)) return;
        int side=yardSide(p);
        if (app.siteTab==YardTab && side>=0) {editYard(side);return;}
        app.sitePanel=false;
        if (app.menu || !spaceAt(p)) return;
    }
    if (app.menu==CheckPlan) {
        if (contains(app.view.canvas,p)) {
            int id=spaceAt(p);
            if (id) execute(EditRoom,id);
        }
        return;
    }
    if (app.model && (app.menu==HouseIdeas ? app.ideaValid : !app.menu) && !app.confirmation && contains(app.view.canvas,p)) {
        if (button==1 && !app.room.flat && (app.room.windowSide>=0 || app.wall.first)) {
            OpeningPick opening=modelOpening(p);
            if (selectedOpening(opening) && beginOpeningShift(opening,p)) return;
        }
        if (app.room.inside) {
            app.start=p;app.moved=false;
            app.initialAngle={app.walk.yaw,app.walk.pitch};
            app.drag=Orbit;
            return;
        }
        if (app.room.id && !app.wall.first && app.room.windowSide<0 && button==1 &&
            (app.room.flat || !modelOpening(p).room) && selectFurniture(p)) return;
        if (button==1 && (!app.touch || app.grip.room) && beginPull(p)) return;
        app.grip={};
        app.start=p;app.initialOffset=app.modelOffset;app.moved=false;
        app.initialAngle={app.azimuth,app.elevation};
        app.drag=button==1 && !app.room.flat ? Orbit : Pan;
        return;
    }
    if (app.menu==HouseIdeas) {
        if (!app.ideaValid || !contains(app.view.canvas,p)) return;
        app.wall={};
        app.dividing=app.replacing=false;
        app.start=p;app.initialView=app.view;app.moved=app.blocked=false;
        int id=spaceAt(p);
        Wall wall=button==1 ? wallAt(p) : Wall{};
        if (button!=1 || (!id && !wall.first)) {
            app.initialOffset=app.ideaOffset;
            app.drag=Pan;
            return;
        }
        if (app.ideaSwap && id) {execute(PickSpace,id);return;}
        app.addingRoom=app.anchored=false;
        app.trialLand=false;
        app.messageUntil=0;
        app.ideaSelected=wall.first ? wall.first : id;
        app.ideaSwap=false;
        if (!app.ideaSelected) return;
        app.before=proposedHome;
        app.dropTarget=0;
        app.ghost={};
        app.handle=wall.edge;
        app.drag=wall.first ? Resize : Move;
        if (wall.second) app.wall=wall;
        return;
    }
    if (app.confirmation || app.menu) { cancelEdit(); return; }
    if (!contains(app.view.canvas,p)) return;
    app.start=p;
    app.initialOffset=app.offset;
    app.initialView=app.view;
    app.moved=false;
    app.blocked=false;
    app.dropTarget=0;
    app.wall={};
    if (app.hand || button==2 || button==3) { app.drag=Pan; return; }
    app.before=app.plan;
    if (app.placing!=kindCount) { app.drag=Place; return; }
    app.balconyRoom=0;
    if (app.step==Rooms && pressRoofItem(p)) {
        RoofView held=app.roof;
        execute(CloseSelection);
        app.roof=held;
        app.start=p;
        app.drag=MoveRoofItem;
        return;
    }
    Wall wall=wallAt(p);
    if (flat(app.plan.plot) && app.step==Land && landHandle(p)) wall={};
    if (wall.second && app.sharedWalls) {
        execute(PickSpace,wall.first);
        app.wall=wall;
        app.handle=wall.edge;
        app.drag=Resize;
        return;
    }
    int selected=flat(app.plan.plot) && app.step==Land ? -1 : findSpace(app.plan,app.selected);
    if (selected>=0 && !app.linkSource && !app.swapSource) {
        Rect r=screenRect(app.plan.spaces[selected].bounds);
        app.handle=resizeHandle(r,p);
        if (app.handle) { app.drag=Resize; return; }
    }
    if (wall.first && !wall.second) {
        execute(PickSpace,wall.first);
        app.handle=wall.edge;
        app.drag=Resize;
        return;
    }
    if (app.step!=Rooms) {
        int edge=landHandle(p);
        app.anchored=false;
        app.handle=edge;
        if (edge && app.step==Margins) {app.drag=SetGap;app.dragLevel=app.level;}
        else if (edge==Left || edge==Right) app.drag=PlotWidth;
        else if (edge==Front || edge==Back) app.drag=PlotDepth;
        else if (edge==CutWidth) app.drag=ChangeNotch;
        else app.drag=PickOnLand;
        return;
    }
    int id=spaceAt(p);
    if (id) {
        bool linking=app.linkSource || app.swapSource;
        execute(PickSpace,id);
        if (!linking) {app.drag=Move;app.ghost={};}
    } else {
        app.selected=0;app.replacing=false;app.scroll=0;app.linkSource=app.swapSource=0;
        app.anchor=world(p,app.view);
        app.dividing=app.drawing=false;
        app.anchored=placeAt(app.plan,app.level,Custom,app.anchor).w>0;
        app.drag=Pan;
    }
}

void move(Point p) {
    if (app.menu==ViewDrawings) {moveSheet(p);return;}
    if (app.menu==PlanDetails) {
        Target old=hit(app.mouse),next=hit(p);
        if (old.action!=next.action || old.value!=next.value) app.dirty=true;
        app.mouse=p;
        return;
    }
    if (app.ruler.active) {app.mouse=p;moveMeasure(p);return;}
    if (app.walk.active) {lookAround(p);return;}
    if (app.lastControl.w && !contains(app.lastControl,p)) app.lastControl={};
    if (app.floorSample.action && !contains(app.floorSample.r,p)) app.floorSample={};
    if (app.homeSample.action && !contains(app.homeSample.r,p)) app.homeSample={};
    if (app.menu==HouseIdeas && (app.ideaSelected || app.addingRoom) && app.drag==NoDrag && !app.field && !app.floorSample.action && !app.lastControl.w) {
        Target t=hit(p);
        if (t.action==ChooseRoomType) {
            app.before=proposedHome;
            app.floorSample=t;
            app.sampleSpace=tryRoomType(app.before,(Kind)t.value);
            app.sampleFits=app.sampleSpace!=0;
        } else if (t.action==ChangeSize) {
            app.before=proposedHome;
            app.floorSample=t;
            app.sampleSpace=app.ideaSelected;
            int index=findSpace(proposedHome,app.ideaSelected);
            app.sampleFits=index>=0 && scaleRoom(app.before,proposedHome,index,t.value,true);
        }
    }
    if (showGroundChoices() && !app.menu && !app.field && !app.confirmation && app.drag==NoDrag) {
        Target choice=hit(p);
        int sample=choice.action==StartHome ? choice.value : -1;
        if (sample!=app.sampleGround) {
            app.sampleGround=sample;
            if (sample>=0) proposedHome=houseExample(startingHome(app.plan.plot,(GroundUse)sample));
            app.sampleFits=sample>=0 && proposedHome.floors;
        }
    }
    if (app.model && app.drag==NoDrag && (!app.menu || app.menu==HouseIdeas) && !app.confirmation) {
        Target old=hit(app.mouse),current=hit(p);
        WallGrip grip={};
        if (!app.touch) findGrip(p,grip);
        bool same=grip.room==app.grip.room && grip.side==app.grip.side && grip.edge==app.grip.edge &&
            grip.opening.room==app.grip.opening.room && grip.opening.other==app.grip.opening.other && grip.opening.entrance==app.grip.opening.entrance;
        if (!same) app.grip=grip;
        if (same && old.action==current.action && old.value==current.value) {app.mouse=p;return;}
    }
    app.mouse=p;
    app.dirty=true;
    app.hoverSince=now();
    double dx=p.x-app.start.x,dy=p.y-app.start.y;
    if (app.drag==TurnNorth) {
        if (hypot(dx,dy)>3) app.moved=true;
        double x=p.x-app.northCenter.x,y=app.northCenter.y-p.y;
        if ((app.moved || app.northOpen) && hypot(x,y)>6)
            app.northAngle=fmod(round(atan2(x,y)*180/pi)+360,360);
        return;
    }
    if (app.drag==NoDrag || app.drag==ScalePerson) return;
    if (!app.moved && hypot(dx,dy)<(app.drag==FromPalette ? 7 : 3)) return;
    if (!app.moved && app.drag==MoveOpening && !app.opening.edge && !app.model && !app.room.id) {
        const OpeningPick &pick=app.opening.pick;
        if (fabs(pick.side%2 ? dx : dy)>fabs(pick.side%2 ? dy : dx)) {
            constexpr int edges[]={4,2,8,1};
            (app.menu==HouseIdeas ? app.ideaSelected : app.selected)=pick.room;
            app.handle=edges[pick.side];
            app.wall={};app.ghost={};
            app.dropTarget=0;
            app.drag=Resize;
            app.before=walkPlan();
            app.initialView=app.view;
        }
    }
    if (!app.moved && (app.drag==MoveOpening || app.drag==MoveDoor)) app.before=walkPlan();
    app.moved=true;
    if (app.drag==MoveOpening) {
        Point axis=app.opening.axis;
        double length=hypot(axis.x,axis.y);
        slideOpening(app.menu==HouseIdeas ? proposedHome : app.plan,(dx*axis.x+dy*axis.y)/(length*length),length);
        return;
    }
    if (app.drag==PullWall) {
        dragGrip({dx,dy});
        return;
    }
    if (app.drag==MoveRoad) return;
    if (app.drag==MoveBend) {
        const Plot &plot=walkPlan().plot;
        RoadApproach approach=roadApproach(plot,app.siteSide);
        double change=app.siteSide%2 ? dy : dx;
        if (approach.side==RightSide || approach.side==FrontSide) change=-change;
        double position=approach.offset+change/app.initialView.scale;
        double step=walkPlan().metric ? mm(10) : 1./12;
        app.bendPosition=limit(round(position/step)*step,0,siteEdge(plot,app.siteSide).length);
        return;
    }
    if (app.drag==MoveDoor) {
        if (app.room.id && !app.room.flat) {
            Point axis=app.opening.axis;
            slideDoor((dx*axis.x+dy*axis.y)/(axis.x*axis.x+axis.y*axis.y));
        } else slideDoor((app.wall.start.x==app.wall.end.x ? dy : dx)/app.initialView.scale);
        return;
    }
    if (app.drag==MoveFurniture) {dragFurniture(p);return;}
    if (app.drag==MoveRoofItem) {dragRoofItem({dx,dy});return;}
    if (app.model) {
        if (app.room.inside) {
            app.walk.yaw=app.initialAngle.x+dx*.0055;
            app.walk.pitch=limit(app.initialAngle.y-dy*.004,-1.18,1.12);
        } else if (app.drag==Pan) app.modelOffset={app.initialOffset.x+dx,app.initialOffset.y+dy};
        else {
            app.azimuth=app.initialAngle.x-dx*.009;
            app.elevation=limit(app.initialAngle.y+dy*.006,exteriorView(app.modelView) ? .12 : .34,1.42);
        }
        return;
    }
    if (app.drag==Pan || app.drag==PickOnLand) {
        app.anchored=false;
        Point &offset=app.menu==HouseIdeas ? app.ideaOffset : app.offset;
        offset={app.initialOffset.x+dx,app.initialOffset.y+dy};
        return;
    }
    dx/=app.initialView.scale;
    dy/=app.initialView.scale;
    if (app.drag==FromPalette) {
        app.hasPreview=contains(app.view.canvas,p);
        if (app.hasPreview) {
            Point cursor=world(p,app.view);
            app.ghost=placeAt(app.plan,app.level,(Kind)app.handle,cursor);
            app.blocked=app.ghost.w<1-epsilon;
            if (app.blocked) {
                app.ghost={cursor.x-2,cursor.y-2,4,4};
                refusePlace((Kind)app.handle,app.ghost);
            }
        }
        return;
    }
    if (app.drag==Proportions || app.drag==SetGap) {
        Plot plot=app.before.plot;
        if (app.drag==Proportions) {
            double fraction=limit((p.x-app.slider.x)/app.slider.w,0,1);
            double ratio=pow(16.,fraction-.5);
            if (fabs(fraction-.5)<.015) ratio=1;
            plot.width=sqrt(plot.width*depth(plot)*ratio);
        } else {
            Field field=(Field)app.handle;
            double delta=field==Front ? -dy : field==Back ? dy : field==Left ? dx : -dx;
            if (plot.shape==Taper && (field==Left || field==Right)) delta/=hypot(1,plot.width*plot.cutWidth*.5/depth(plot));
            setGap(plot,field,snapGap(plot,field,fmax(0,gapValue(plot,field)+delta)));
        }
        if (app.drag==SetGap) {
            bool trial=app.menu==HouseIdeas;
            Plan &current=trial ? proposedHome : app.plan;
            if (plot==current.plot) {app.blocked=false;return;}
            Plan next=app.before;
            bool reset=plot==app.before.plot;
            app.blocked=!reset && (minimumConflict(plot)>=0 || !changePlot(next,plot));
            if (app.blocked) {plotRefusal(app.refusal,sizeof(app.refusal),app.before,plot);return;}
            if (!reset && next.mode==FitToLand && plot.setbackMode==EnforceSetbacks) {
                Plan fitted;
                if (!designHome(next,next.requirements,fitted)) {
                    app.blocked=true;
                    snprintf(app.refusal,sizeof(app.refusal),"The rooms would not fit in what is left. Use a smaller gap.");
                    return;
                }
                current=fitted;
            } else current=next;
            int &level=trial ? app.ideaLevel : app.level;
            level=app.dragLevel<current.floors ? app.dragLevel : current.floors-1;
            return;
        }
        Plan candidate=app.before;
        app.blocked=!changePlot(candidate,plot);
        if (app.blocked) plotRefusal(app.refusal,sizeof(app.refusal),app.before,plot);
        else app.plan=candidate;
        return;
    }
    if (app.drag==PlotWidth && app.handle==Left) dx=-dx;
    if (app.drag==PlotDepth && app.handle==Back) dy=-dy;
    if (app.drag==PlotWidth || app.drag==PlotDepth || app.drag==ChangeNotch) {
        Plot previous=app.before.plot;
        Plot plot=previous;
        if (app.drag==PlotWidth) plot.width=fmax(3,snap(previous.width+dx/(plot.shape==Taper ? .5-.25*plot.cutWidth : .5)));
        if (app.drag==PlotDepth) {
            double length=fmax(3,snap(depth(previous)+2*dy));
            if (flat(plot)) plot.area*=length/depth(previous);
            else plot.width*=depth(previous)/length;
        } else if (flat(plot)) plot.area*=plot.width/previous.width;
        if (app.drag==ChangeNotch) {
            double direction=plot.shape==Corner && (plot.corner&1) ? -1 : 1;
            plot.cutWidth=limit(previous.cutWidth-direction*dx/previous.width*(plot.shape==Corner ? 1 : 2),.05,.8);
            if (plot.shape==Corner) plot.cutDepth=limit(previous.cutDepth+dy/depth(previous)*(plot.corner&2 ? -1 : 1),.05,.8);
        }
        Plan candidate=app.before;
        app.blocked=!changePlot(candidate,plot);
        if (app.blocked) plotRefusal(app.refusal,sizeof(app.refusal),app.before,plot);
        else app.plan=candidate;
        return;
    }
    if (app.drag==Place) {
        Point a=world(app.start,app.initialView);
        Point b=world(p,app.initialView);
        app.ghost={snap(fmin(a.x,b.x)),snap(fmin(a.y,b.y)),snap(fabs(dx)),snap(fabs(dy))};
        snapToWalls(app.ghost,0,5);
        snapToWalls(app.ghost,0,10);
        app.blocked=!fits(app.plan,app.level,app.ghost);
        if (app.blocked) refusePlace(app.placing,app.ghost);
        return;
    }
    bool preview=app.menu==HouseIdeas;
    Plan &plan=preview ? proposedHome : app.plan;
    int selected=preview ? app.ideaSelected : app.selected;
    int level=preview ? app.ideaLevel : app.level;
    int index=findSpace(plan,selected);
    if (index<0) return;
    Rect r=app.before.spaces[index].bounds;
    if (app.drag==Move) { r.x=snap(r.x+dx); r.y=snap(r.y+dy); }
    else {
        if (app.handle&1) {double x=fmin(right(r)-1,snap(r.x+dx)); r.w+=r.x-x; r.x=x;}
        if (app.handle&2) r.w=fmax(1,snap(r.w+dx));
        if (app.handle&4) {double y=fmin(bottom(r)-1,snap(r.y+dy)); r.h+=r.y-y; r.y=y;}
        if (app.handle&8) r.h=fmax(1,snap(r.h+dy));
    }
    snapToWalls(r,selected,app.drag==Resize ? app.handle : 0);
    if (app.drag==Move && app.before.spaces[index].kind==Stairs) {
        Rect site=layout(app.before.plot,app.before.plot.setbackMode==EnforceSetbacks);
        r.x=limit(r.x,site.x,right(site)-r.w);
        r.y=limit(r.y,site.y,bottom(site)-r.h);
        Rect middle=stairPosition(app.before.plot,r,4);
        double distance=fmax(.31,12/app.initialView.scale);
        if (fabs(middle.x-r.x)<distance) r.x=middle.x;
        if (fabs(middle.y-r.y)<distance) r.y=middle.y;
        if (!memcmp(&app.ghost,&r,sizeof(r))) return;
        app.ghost=r;
        app.blocked=!moveStairs(plan,app.before,index,r) || !sameBounds(plan.spaces[index].bounds,r);
        if (app.blocked) {
            plan=app.before;
            Space moved=app.before.spaces[index];
            moved.bounds=r;
            app.refit=fits(plan,-1,r);
            if (app.refit) {
                app.conflict={};
                snprintf(app.refusal,sizeof(app.refusal),"Let go to move the other rooms around the stairs.");
            } else refuse(plan,boundaryConflict(plan,moved));
        }
        return;
    }
    app.ghost=r;
    bool limited=!preview && plan.plot.setbackMode==EnforceSetbacks;
    Plan last;
    if (limited) last=plan;
    Conflict conflict;
    app.refit=false;
    bool changed=editBounds(plan,app.before,index,r,app.drag==Resize && (preview || app.sharedWalls),&conflict);
    if (!changed && !preview && app.drag==Resize && app.sharedWalls && !app.wall.first)
        changed=editBounds(plan,app.before,index,r,false);
    if (!changed) refuse(plan,conflict);
    else {
        app.blocked=false;
        app.conflict={};
        if (limited) {
            conflict=projectionConflict(plan);
            BuildingLimit limit=conflict.type ? WithinLimits : limitBroken(plan,app.before);
            if (conflict.type) refuse(plan,conflict);
            else if (limit) {
                app.blocked=true;
                limitText(app.refusal,sizeof(app.refusal),plan,limit,true);
            }
            if (app.blocked) plan=last;
        }
    }
    if (app.drag==Move) {
        app.dropTarget=0;
        if (preview && app.blocked) {
            for (int i=0;i<plan.spaces.count;++i) plan.spaces[i].bounds=app.before.spaces[i].bounds;
        }
        if (app.blocked && app.before.spaces[index].kind!=Stairs) {
            Point cursor=world(p,app.view);
            for (int i=0;i<app.before.spaces.count;++i) {
                const Space &other=app.before.spaces[i];
                if (other.floor!=level || i==index || other.kind==Stairs) continue;
                Rect bounds=other.bounds;
                if (contains(inset(bounds,.14*fmin(bounds.w,bounds.h)),cursor)) {
                    app.dropTarget=other.id;
                    break;
                }
            }
        }
    }
}

void release(Point p) {
    if (app.menu==ViewDrawings) {releaseSheet(p);return;}
    if (app.ruler.active) {releaseMeasure(p);return;}
    if (app.walk.active) {releaseWalk(p);return;}
    if (app.drag==NoDrag) return;
    move(p);
    if (app.drag==TurnNorth) {
        app.drag=NoDrag;
        if (app.moved || app.northOpen) setSiteValue(TrueNorth,app.northAngle);
        app.northOpen=true;
        app.dirty=true;
        return;
    }
    if (app.drag==ScalePerson) {
        app.drag=NoDrag;
        Point position=world(p,app.view);
        int id=spaceAt(p);
        if (!contains(app.view.canvas,p) || hit(p).action || !id || !clearStep(position,position)) {
            notify("Drag the person onto clear floor to walk from there.");
            return;
        }
        app.wall={};
        startWalk(app.level,id);
        if (app.walk.active) {
            Rect room=app.plan.spaces[findSpace(app.plan,id)].bounds;
            app.walk.position=position;
            app.walk.bearing=app.walk.yaw=atan2(midX(room)-position.x,position.y-midY(room));
        }
        return;
    }
    if (app.drag==MoveFurniture) {releaseFurniture(false);return;}
    if (app.drag==MoveRoofItem) {
        app.drag=NoDrag;
        if (app.blocked) notify(app.refusal,true);
        app.blocked=false;
        if (app.moved) commit(app.before);
        return;
    }
    if (app.drag==MoveOpening) {finishOpeningShift();return;}
    if (app.drag==PullWall && app.grip.opening.room) {
        bool door=app.grip.opening.other;
        app.grip={};
        if (app.moved && door) {
            app.drag=NoDrag;
            app.blocked=false;
            updateDoor(app.menu==HouseIdeas ? proposedHome : app.plan,app.before,app.handle);
        } else if (app.moved) finishOpeningShift();
        else app.drag=Orbit;
        app.wall={};
        if (app.drag!=Orbit) return;
    }
    if (app.drag==PullWall) {
        app.grip={};
        if (app.moved) {
            app.drag=NoDrag;
            bool trial=app.menu==HouseIdeas;
            keepKitchenAccess(trial ? proposedHome : app.plan,app.before);
            if (trial) saveTrialEdit(app.before);
            else commit(app.before);
            return;
        }
        app.drag=Orbit;
    }
    if (app.drag==MoveDoor) {
        app.drag=NoDrag;
        if (app.moved) updateDoor(app.menu==HouseIdeas ? proposedHome : app.plan,app.before,app.handle);
        return;
    }
    if (app.drag==MoveBend) {
        app.drag=NoDrag;
        if (!app.moved) execute(EditField,BendOffset);
        else if (contains(app.view.canvas,p)) setSiteValue(BendOffset,app.bendPosition);
        return;
    }
    if (app.drag==MoveRoad) {
        if (!app.moved) execute(SelectBoundary,app.handle);
        else if (contains(app.view.canvas,p)) {
            Plot plot=(app.menu==HouseIdeas ? proposedHome : app.plan).plot;
            execute(ShiftRoad,nearestSide(plot,world(p,app.view)));
        }
        app.drag=NoDrag;
        return;
    }
    if (!app.moved && (app.drag==PlotWidth || app.drag==PlotDepth || app.drag==ChangeNotch || app.drag==SetGap)) {
        app.drag=NoDrag;
        execute(SelectEdge,app.handle);
        return;
    }
    if (app.drag==PickOnLand) {
        app.drag=NoDrag;
        if (app.moved) return;
        Point anchor=world(p,app.initialView);
        if (!app.plan.spaces.count) app.level=0;
        int id=spaceAt(p);
        if (!id && !placeAt(app.plan,app.level,Custom,anchor).w) {
            if (onPlot(app.plan.plot,anchor,false) && !onPlot(app.plan.plot,anchor,true)) {
                if (app.step==Land) execute(OpenSpaceTab);
                notify("This area is set aside. Drag an edge to change it.");
            } else if (onPlot(app.plan.plot,anchor,true)) notify("Too little room here. Try a larger open spot.",true);
            return;
        }
        if (id) execute(PickSpace,id);
        else {app.anchored=true;app.anchor=anchor;}
        return;
    }
    if (app.model) {
        bool pick=app.drag==Orbit && !app.moved && !app.room.id;
        if (app.drag==Orbit && !app.moved && !app.room.flat && !app.sitePanel) {
            OpeningPick opening=modelOpening(p);
            if (opening.room) {
                app.drag=NoDrag;
                if (opening.other) {selectDoorway(opening.room,opening.other);return;}
                execute(opening.entrance ? PickEntrance : PickWindow,opening.room*4+opening.side);
                return;
            }
        }
        if (!app.moved && !app.sitePanel && (app.drag==Orbit || (app.room.flat && app.drag==Pan)) &&
            !app.room.catalogue && !app.room.item && selectWall(p)) return;
        if (app.room.id && app.wall.first && !app.moved) app.wall={};
        else if (app.room.id && app.room.windowSide<0 && !app.moved) {
            app.room.catalogue=false;
            app.room.item=0;
            app.room.sizing=false;
            pickFixture(p);
        }
        app.drag=NoDrag;
        if (pick) {
            const Plan &source=app.menu==HouseIdeas ? proposedHome : app.plan;
            int id=modelSpace(p);
            int index=findSpace(source,id);
            if (index>=0) {
                int level=source.spaces[index].floor;
                if (app.menu==HouseIdeas) {
                    app.trialLand=false;
                    execute(ShowPlan);
                    execute(PreviewFloor,level);
                    app.ideaSelected=id;
                    execute(Fit);
                    execute(ChangeKind);
                }
                else {
                    execute(ShowPlan);
                    execute(ChangeFloor,level);
                    execute(PickSpace,id);
                    execute(Fit);
                }
            }
        }
        app.dirty=true;
        return;
    }
    if (!app.sharedWalls && !app.moved && !app.menu && (app.drag==Resize || app.drag==Move)) {
        auto drag=app.drag;
        app.drag=NoDrag;
        Wall wall=sharedWall(app.start);
        if (wall.first) {
            execute(PickSpace,wall.first);
            app.wall=wall;
            return;
        }
        app.drag=drag;
    }
    if (app.moved && app.blocked && (app.drag==Resize || app.drag==Move)) {
        bool trial=app.menu==HouseIdeas;
        int id=trial ? app.ideaSelected : app.selected;
        int index=findSpace(app.before,id);
        if (index>=0 && app.before.spaces[index].kind==Stairs && fits(app.before,-1,app.ghost)) {
            Plan edited=app.before;
            if (fitStairOpening(edited,index,app.ghost)) {
                proposedHome=edited;
                if (!trial) previewStairChanges(id);
                else {
                    app.blocked=false;
                    app.drag=NoDrag;
                    saveTrialEdit(app.before);
                }
                return;
            }
        }
    }
    if (app.drag==Resize && app.moved) keepKitchenAccess(app.menu==HouseIdeas ? proposedHome : app.plan,app.before);
    if (app.menu==HouseIdeas) {
        if (app.drag==SetGap) {
            if (app.before.plot!=proposedHome.plot) {
                remember(drafts,app.before);
                app.ideaSelected=0;app.ideaSwap=false;
                updateConnections(proposedHome);
                prepareLayouts();
                checkTrial();
            }
            if (app.blocked) notify(app.refusal,true);
        } else if (!app.moved && (app.drag==Move || (app.drag==Resize && !app.wall.first))) execute(ChangeKind);
        else if (app.drag==Move && app.dropTarget) execute(PickSpace,app.dropTarget);
        else if (app.drag==Move && app.blocked) notify(app.refusal,true);
        else if (app.drag==Move) {
            int index=findSpace(proposedHome,app.ideaSelected);
            if (index>=0 && memcmp(&proposedHome.spaces[index].bounds,&app.before.spaces[index].bounds,sizeof(Rect))) {
                if (proposedHome.spaces[index].kind!=Stairs) connectNearest(proposedHome,app.ideaSelected);
                saveTrialEdit(app.before);
            }
        } else if (app.drag==Resize && app.moved) saveTrialEdit(app.before);
        else if (app.drag==Pan && !app.moved) {
            Point at=world(p,app.view);
            int side=yardSide(p);
            if (side>=0) {execute(CloseSelection);editYard(side);}
            else if (!app.trialLand && !app.ideaSwap && onPlot(proposedHome.plot,at,true) &&
                placeAt(proposedHome,app.ideaLevel,Custom,at).w) {
                execute(AddSpace);
                app.anchor=at;app.anchored=true;
            } else execute(CloseSelection);
        }
        if (app.moved) app.wall={};
        app.dropTarget=0;app.drag=NoDrag;
        app.blocked=false;app.dirty=true;
        return;
    }
    if (app.drag==FromPalette) {
        app.drag=NoDrag;app.hasPreview=false;
        Target t=hit(p);
        if (!app.moved || (t.action==QuickAdd && t.value==app.handle)) execute(QuickAdd,app.handle);
        else if (contains(app.view.canvas,p)) {
            app.anchor=world(p,app.view);app.anchored=true;
            execute(QuickAdd,app.handle);
        }
        app.blocked=false;
        return;
    }
    if (app.moved) app.wall={};
    if (app.drag==Move && app.dropTarget) {
        app.plan=app.before;
        if (!swapSpaces(app.plan,app.selected,app.dropTarget)) notify("The car does not fit in that space.",true);
        app.dropTarget=0;
    } else if (app.drag==Place) {
        Rect r=app.ghost;
        if (!app.moved) {
            Point point=world(p,app.initialView);
            r=placeAt(app.plan,app.level,app.placing,point);
        }
        int id=addSpace(app.plan,app.level,app.placing,r);
        if (id) {
            connectNearest(app.plan,id);
            matchHomeStyle(app.plan,id);
            app.selected=id; app.placing=kindCount; app.scroll=0;
        } else {
            refusePlace(app.placing,r);
            notify(app.refusal,true);
        }
    } else if (app.blocked) notify(app.refusal,true);
    if (app.drag==Pan && !app.moved && !app.hand) {
        int side=yardSide(p);
        if (side>=0) editYard(side);
    }
    if (app.drag!=Pan) commit(app.before);
    app.drag=NoDrag;
    app.blocked=false;
    app.dirty=true;
}
