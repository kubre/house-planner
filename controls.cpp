#include "planner.h"
#include <stdlib.h>
#include <unistd.h>

Editor app;
static constexpr int historyLimit = 80;
static Plan history[historyLimit];
static int historyStart;
int undoCount, redoCount;

const char *levelName(int level) {
    static const char *names[] = {"Ground", "First", "Second", "Third", "Fourth", "Fifth", "Sixth", "Seventh"};
    return names[level];
}

const char *lengthUnit() { return app.plan.metric ? "m" : "ft"; }
const char *areaUnit() { return app.plan.metric ? "m²" : "ft²"; }
const char *spaceName(const Space &s) { return s.name[0] ? s.name : types[s.kind].name; }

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

void target(Rect r, Action action, int value, const char *tip) {
    if (app.targetCount < (int)(sizeof(app.targets)/sizeof(Target))) app.targets[app.targetCount++] = {r,action,value,tip};
}

void notify(const char *message, bool error) {
    snprintf(app.message,sizeof(app.message),"%s",message);
    app.messageUntil = now()+3600;
    app.error = error;
    app.dirty = true;
}

void initialize(bool load) {
    app = {};
    historyStart=undoCount=redoCount=0;
    app.grid = app.furniture = app.sharedWalls = true;
    app.zoom = 1;
    app.dirty = true;
    app.placing = kindCount;
    app.mouse = {-10,-10};
    starterPlan(app.plan);
    if (load) {
        char path[1200];
        snprintf(path,sizeof(path),"%sCurrent.house",saveDirectory);
        if (access(path,F_OK)!=0) autosave();
        else if (!loadPlan(path,app.plan)) {
            notify("Could not read your previous plan. Autosave is off.",true);
            saveDirectory[0]=0;
        } else app.saved = true;
    }
}

bool saveSession() {
    if (!app.saved || !saveDirectory[0]) return false;
    char path[1200];
    snprintf(path,sizeof(path),"%sPreview.session",saveDirectory);
    FILE *file=fopen(path,"w");
    if (!file) return false;
    fprintf(file,"%d %d %d %d %d %d %d %.12g %.12g %.12g %d %d\n",
        app.level,app.selected,app.spaces,app.grid,app.furniture,app.below,app.sharedWalls,
        app.zoom,app.offset.x,app.offset.y,undoCount,redoCount);
    for (int i=0;i<undoCount+redoCount;++i) writePlan(file,history[(historyStart+i)%historyLimit]);
    bool ok=!ferror(file);
    return fclose(file)==0 && ok;
}

void resumeSession() {
    char path[1200];
    snprintf(path,sizeof(path),"%sPreview.session",saveDirectory);
    FILE *file=fopen(path,"r");
    if (!file) return;
    int level,selected,spaces,grid,furniture,below,shared,undo,redo;
    double zoom,x,y;
    if (fscanf(file,"%d %d %d %d %d %d %d %lf %lf %lf %d %d",&level,&selected,&spaces,&grid,&furniture,&below,&shared,
        &zoom,&x,&y,&undo,&redo)==12 && level>=0 && level<app.plan.floors && zoom>=.35 && zoom<=8 &&
        isfinite(x) && isfinite(y) && undo>=0 && undo<=historyLimit && redo>=0 && redo<=historyLimit-undo) {
        app.level=level; app.spaces=spaces; app.grid=grid; app.furniture=furniture; app.below=below;
        app.sharedWalls=shared; app.zoom=zoom; app.offset={x,y};
        if (findSpace(app.plan,selected)>=0) app.selected=selected;
        bool valid=true;
        for (int i=0;i<undo+redo;++i) if (!readPlan(file,history[i])) {valid=false;break;}
        if (valid) {undoCount=undo; redoCount=redo;}
    }
    fclose(file);
    unlink(path);
}

static void commit(const Plan &before) {
    if (!memcmp(&before,&app.plan,sizeof(Plan))) return;
    if (undoCount==historyLimit) {
        historyStart = (historyStart+1)%historyLimit;
        --undoCount;
    }
    history[(historyStart+undoCount++)%historyLimit] = before;
    redoCount = 0;
    app.dirty = true;
    autosave();
}

static void restore(bool redo) {
    if ((redo && !redoCount) || (!redo && !undoCount)) return;
    int index = (historyStart + undoCount - (redo ? 0 : 1))%historyLimit;
    Plan old = app.plan;
    app.plan = history[index];
    history[index] = old;
    undoCount += redo ? 1 : -1;
    redoCount += redo ? -1 : 1;
    if (app.level>=app.plan.floors) app.level = app.plan.floors-1;
    app.selected = app.linkSource = 0;
    app.placing = kindCount;
    autosave();
}

void cancelEdit() {
    if (app.drag!=NoDrag && app.drag!=Pan) app.plan = app.before;
    app.drag = NoDrag;
    app.placing = kindCount;
    app.linkSource = 0;
    app.confirmation = None;
    app.field = NoField;
    app.messageUntil = 0;
    app.blocked = false;
    app.dirty = true;
}

static double fieldValue(Field field) {
    Plot p = app.plan.plot;
    double u = unit(app.plan);
    switch (field) {
        case Area: return p.area*u*u;
        case Width: return p.width*u;
        case Depth: return depth(p)*u;
        case Left: return p.left*u;
        case Right: return p.right*u;
        case Front: return p.front*u;
        case Back: return p.back*u;
        case CutDepth: return p.cutDepth*100;
        case CutWidth: return p.cutWidth*100;
        case SpaceWidth: case SpaceDepth: case Size: {
            int index = findSpace(app.plan,app.selected);
            if (index<0) return 0;
            Rect r = app.plan.spaces[index].bounds;
            return field==Size ? area(r)*u*u : (field==SpaceWidth ? r.w : r.h)*u;
        }
        default: return 0;
    }
}

static void edit(Field field) {
    app.field = field;
    app.replace = true;
    if (field==ProjectName) snprintf(app.input,sizeof(app.input),"%s",app.plan.name);
    else if (field==Name) {
        int index = findSpace(app.plan,app.selected);
        if (index>=0) snprintf(app.input,sizeof(app.input),"%s",spaceName(app.plan.spaces[index]));
    } else number(app.input,sizeof(app.input),fieldValue(field),4);
}

void setInput(const char *text) {
    if (!app.field) return;
    bool words = app.field==Name || app.field==ProjectName;
    if (strpbrk(text,"\r\n\t") || (!words && strspn(text,"0123456789.")!=strlen(text))) return;
    size_t old = app.replace ? 0 : strlen(app.input);
    if (old+strlen(text) >= (words ? 60u : 14u)) return;
    strcpy(app.input+old,text);
    app.replace = false;
    app.dirty = true;
}

bool finishField() {
    Field field = app.field;
    if (!field) return true;
    app.dirty = true;
    app.field = NoField;
    if (app.replace) return true;
    Plan &plan = app.plan;
    Plan before = plan;
    int index = findSpace(plan,app.selected);
    if (field==ProjectName || field==Name) {
        if (field==ProjectName && app.input[0]) snprintf(plan.name,sizeof(plan.name),"%s",app.input);
        if (field==Name && index>=0) snprintf(plan.spaces[index].name,sizeof(Space::name),"%.60s",app.input);
        commit(before);
        return true;
    }
    char *end;
    double value = strtod(app.input,&end);
    if (!app.input[0] || *end || !isfinite(value) || value<0) {
        notify("Enter a positive number.",true);
        return false;
    }
    double d = value/unit(plan);
    if (field==SpaceWidth || field==SpaceDepth || field==Size) {
        if (index<0) return false;
        Space &s = plan.spaces[index];
        Rect r = s.bounds;
        if (field==SpaceWidth) r.w = d;
        if (field==SpaceDepth) r.h = d;
        if (field==Size) {
            double scale = sqrt(value/(squareUnit(plan)*area(r)));
            r.w*=scale;
            r.h*=scale;
        }
        if (!editBounds(plan,before,index,r,app.sharedWalls) && !editBounds(plan,before,index,r,false)) {
            Rect previous = s.bounds;
            if (r.w>previous.w) r.x -= r.w-previous.w;
            if (r.h>previous.h) r.y -= r.h-previous.h;
            if (!editBounds(plan,before,index,r,app.sharedWalls) && !editBounds(plan,before,index,r,false)) {
                notify("That size crosses a wall or a setback.",true);
                return false;
            }
        }
    } else {
        Plot p = plan.plot;
        switch (field) {
            case Area: p.area=value/squareUnit(plan); p.width*=sqrt(p.area/plan.plot.area); break;
            case Width: p.width = d; break;
            case Depth: if (d>0) p.width*=depth(p)/d; else p.width=0; break;
            case Left: p.left=d; break;
            case Right: p.right=d; break;
            case Front: p.front=d; break;
            case Back: p.back=d; break;
            case CutWidth: p.cutWidth=value/100; break;
            case CutDepth: p.cutDepth=value/100; break;
            default: break;
        }
        if (!changePlot(plan,p)) {
            notify("That leaves too little space. Check the plot and setbacks.",true);
            return false;
        }
    }
    commit(before);
    return true;
}

void zoomAt(Point p, double factor) {
    double zoom = limit(app.zoom*factor,.35,8.);
    double ratio = zoom/app.zoom;
    app.offset.x += (p.x-midX(app.view.canvas)-app.offset.x)*(1-ratio);
    app.offset.y += (p.y-midY(app.view.canvas)-app.offset.y)*(1-ratio);
    app.zoom = zoom;
    app.dirty = true;
}

void execute(Action action, int value) {
    Plan &plan = app.plan;
    app.dirty = true;
    app.messageUntil = 0;
    if (app.field && !finishField()) return;
    int index = findSpace(plan,app.selected);
    Plan before = plan;
    switch (action) {
        case EditField:
            if (value>=Area && value<=CutDepth && app.spaces) {
                app.spaces=false; app.selected=0; app.linkSource=0; app.scroll=0;
            }
            edit((Field)value); return;
        case SetFeet: case SetMetres: plan.metric = action==SetMetres; break;
        case PlotTab: case SpacesTab:
            app.spaces = action==SpacesTab; app.selected=0; app.scroll=0;
            app.linkSource=0; app.placing=kindCount; app.hand=false; break;
        case ChangeFloor:
            if (value<0 || value>=plan.floors) return;
            app.level=value; app.selected=0; app.scroll=0; app.placing=kindCount; break;
        case NewFloor: case CopyFloor: {
            int count=plan.count;
            if (!addFloor(plan,action==NewFloor ? plan.floors-1 : app.level,action==CopyFloor)) {
                notify("Cannot add a floor. Check the floor and space limits.",true); return;
            }
            app.level=plan.floors-1; app.selected=0; app.spaces=true; app.scroll=0; app.placing=kindCount;
            if (action==NewFloor && count<plan.count) notify("New floor added. Stairs line up with the floor below.");
            break;
        }
        case PickCorner: case ShapeChoice: {
            Plot p = plan.plot;
            if (action==PickCorner) p.corner=value;
            else p.shape = (Shape)value;
            if (!changePlot(plan,p)) notify("This shape needs more room between the setbacks.",true);
            break;
        }
        case AddSpace: {
            if (plan.count==spaceLimit) { notify("The plan already has 128 spaces.",true); return; }
            app.selected=app.linkSource=0;
            app.hand=false; app.spaces=true; app.scroll=0;
            app.placing=(Kind)value;
            break;
        }
        case PickSpace:
            if (app.linkSource) {
                if (value!=app.linkSource) {
                    bool existed=linked(plan,app.linkSource,value);
                    if (toggleLink(plan,app.linkSource,value)) notify(existed ? "Connection removed." : "Spaces connected.");
                }
                app.linkSource=0;
            }
            app.selected=value; app.spaces=true; app.scroll=0; app.placing=kindCount; break;
        case Remove:
            if (index>=0) removeSpace(plan,app.selected);
            app.selected=app.linkSource=0; break;
        case Rotate:
            if (index>=0) plan.spaces[index].turns=(plan.spaces[index].turns+1)%4;
            break;
        case StartLink: app.linkSource=app.linkSource ? 0 : app.selected; break;
        case RemoveLink: toggleLink(plan,app.selected,value); break;
        case HandTool: case SelectTool: app.hand=action==HandTool; app.placing=kindCount; app.linkSource=0; break;
        case ZoomIn: case ZoomOut:
            zoomAt({midX(app.view.canvas),midY(app.view.canvas)},action==ZoomIn ? 1.2 : 1./1.2); return;
        case Fit: app.zoom=1; app.offset={}; break;
        case Undo: case Redo: restore(action==Redo); return;
        case ToggleFurniture: app.furniture=!app.furniture; break;
        case ToggleGrid: app.grid=!app.grid; break;
        case ShareWalls: app.sharedWalls=!app.sharedWalls; break;
        case ToggleBelow: app.below=!app.below; break;
        case Export: app.exporting=true; return;
        case ClearFloor: case StartOver: case DeleteFloor:
            app.placing=kindCount; app.confirmation=action; return;
        case Cancel: cancelEdit(); return;
        case Confirm:
            if (app.confirmation==ClearFloor) {
                for (int i=plan.count-1;i>=0;--i) if (plan.spaces[i].floor==app.level) removeSpace(plan,plan.spaces[i].id);
            }
            if (app.confirmation==StartOver) {
                plan.count=plan.linkCount=0; plan.floors=1; app.level=0;
            }
            if (app.confirmation==DeleteFloor) {
                removeFloor(plan,app.level);
                if (app.level>=plan.floors) --app.level;
            }
            app.selected=0; app.linkSource=0; app.confirmation=None; app.scroll=0;
            break;
        default: return;
    }
    commit(before);
}

static double snap(double d) {
    double step = app.plan.metric ? .1/metresPerFoot : .5;
    return round(d/step)*step;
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
    const Plan &reference=app.drag==Resize ? app.before : app.plan;
    for (int i=-1;i<reference.count;++i) {
        if (i>=0 && (reference.spaces[i].id==id || reference.spaces[i].floor!=app.level)) continue;
        Rect other = i<0 ? envelope(reference.plot) : reference.spaces[i].bounds;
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

void previewPlacement() {
    app.hasPreview=false;
    if (app.placing==kindCount || app.drag!=NoDrag || app.confirmation || !contains(app.view.canvas,app.mouse)) return;
    Point cursor=world(app.mouse,app.view);
    Rect r=placeAt(app.plan,app.level,app.placing,cursor);
    app.blocked=r.w<1-epsilon;
    if (app.blocked) {
        const SpaceType &type=types[app.placing];
        r={cursor.x-type.width*.5,cursor.y-type.depth*.5,type.width,type.depth};
    }
    app.ghost=r;
    app.hasPreview=true;
}

static int spaceAt(Point mouse) {
    Point p = world(mouse,app.view);
    for (int i=app.plan.count-1;i>=0;--i) {
        const Space &s = app.plan.spaces[i];
        if (s.floor==app.level && contains(s.bounds,p)) return s.id;
    }
    return 0;
}

void press(Point p, int button) {
    app.hoverSince=0;
    app.mouse = p;
    app.dirty = true;
    if (app.drag!=NoDrag) return;
    Target t = hit(p);
    if (app.field && t.action==EditField && t.value==app.field) return;
    if (!finishField()) return;
    if (t.action) { execute(t.action,t.value); return; }
    if (app.confirmation) { cancelEdit(); return; }
    if (!contains(app.view.canvas,p)) return;
    app.start=p;
    app.initialOffset=app.offset;
    app.initialView=app.view;
    app.moved=false;
    app.blocked=false;
    if (app.hand || button==2 || button==3) { app.drag=Pan; return; }
    app.before=app.plan;
    if (app.placing!=kindCount) { app.drag=Place; return; }
    int selected=findSpace(app.plan,app.selected);
    if (selected>=0 && !app.linkSource) {
        Rect r=screenRect(app.plan.spaces[selected].bounds);
        app.handle=resizeHandle(r,p);
        if (app.handle) { app.drag=Resize; return; }
    }
    if (!app.spaces) {
        Plot plot=app.plan.plot;
        Point w=screen(widthHandle(plot)),d=screen(depthHandle(plot));
        if (fabs(p.x-w.x)<12 && fabs(p.y-w.y)<19) {app.drag=PlotWidth;return;}
        if (fabs(p.y-d.y)<12 && fabs(p.x-d.x)<19) {app.drag=PlotDepth;return;}
        if (plot.shape!=Rectangle) {
            Point v=screen(cutPoint(plot,false));
            if (hypot(v.x-p.x,v.y-p.y)<13) {app.drag=ChangeNotch;return;}
        }
    }
    int id=spaceAt(p);
    if (id) {
        bool linking=app.linkSource!=0;
        execute(PickSpace,id);
        if (!linking) app.drag=Move;
    } else {
        app.selected=0; app.scroll=0; app.linkSource=0; app.drag=Pan;
    }
}

void move(Point p) {
    app.mouse=p;
    app.dirty=true;
    app.hoverSince=now();
    double dx=p.x-app.start.x,dy=p.y-app.start.y;
    if (app.drag==NoDrag) return;
    if (!app.moved && hypot(dx,dy)<3) return;
    app.moved=true;
    if (app.drag==Pan) {
        app.offset={app.initialOffset.x+dx,app.initialOffset.y+dy};
        return;
    }
    dx/=app.initialView.scale;
    dy/=app.initialView.scale;
    if (app.drag==PlotWidth || app.drag==PlotDepth || app.drag==ChangeNotch) {
        Plot previous=app.before.plot;
        Plot plot=previous;
        if (app.drag==PlotWidth) plot.width=fmax(3,snap(previous.width+dx/(plot.shape==Taper ? .5-.25*plot.cutWidth : .5)));
        if (app.drag==PlotDepth) plot.width*=depth(previous)/fmax(3,snap(depth(previous)+2*dy));
        if (app.drag==ChangeNotch) {
            double direction=plot.shape==Corner && (plot.corner&1) ? -1 : 1;
            plot.cutWidth=limit(previous.cutWidth-direction*dx/previous.width*(plot.shape==Corner ? 1 : 2),.05,.8);
            if (plot.shape==Corner) plot.cutDepth=limit(previous.cutDepth+dy/depth(previous)*(plot.corner&2 ? -1 : 1),.05,.8);
        }
        Plan candidate=app.before;
        app.blocked=!changePlot(candidate,plot);
        if (!app.blocked) app.plan=candidate;
        return;
    }
    if (app.drag==Place) {
        Point a=world(app.start,app.initialView);
        Point b=world(p,app.initialView);
        app.ghost={snap(fmin(a.x,b.x)),snap(fmin(a.y,b.y)),snap(fabs(dx)),snap(fabs(dy))};
        snapToWalls(app.ghost,0,5);
        snapToWalls(app.ghost,0,10);
        app.blocked=!fits(app.plan,app.level,app.ghost);
        return;
    }
    int index=findSpace(app.plan,app.selected);
    if (index<0) return;
    Rect r=app.before.spaces[index].bounds;
    if (app.drag==Move) { r.x=snap(r.x+dx); r.y=snap(r.y+dy); }
    else {
        if (app.handle&1) {double x=fmin(right(r)-1,snap(r.x+dx)); r.w+=r.x-x; r.x=x;}
        if (app.handle&2) r.w=fmax(1,snap(r.w+dx));
        if (app.handle&4) {double y=fmin(bottom(r)-1,snap(r.y+dy)); r.h+=r.y-y; r.y=y;}
        if (app.handle&8) r.h=fmax(1,snap(r.h+dy));
    }
    snapToWalls(r,app.selected,app.drag==Resize ? app.handle : 0);
    app.ghost=r;
    app.blocked=!editBounds(app.plan,app.before,index,r,app.drag==Resize && app.sharedWalls);
    if (app.blocked && app.drag==Resize && app.sharedWalls) app.blocked=!editBounds(app.plan,app.before,index,r,false);
}

void release(Point p) {
    if (app.drag==NoDrag) return;
    move(p);
    if (app.drag==Place) {
        Rect r=app.ghost;
        if (!app.moved) {
            Point point=world(p,app.initialView);
            r=placeAt(app.plan,app.level,app.placing,point);
        }
        int id=addSpace(app.plan,app.level,app.placing,r);
        if (id) {
            app.selected=id; app.placing=kindCount; app.scroll=0;
        } else notify("No room there. Drag a smaller space inside the dashed line.",true);
    } else if (app.blocked) notify("Stopped at the last size or position that fits.",true);
    if (app.drag!=Pan) commit(app.before);
    app.drag=NoDrag;
    app.blocked=false;
    app.dirty=true;
}
